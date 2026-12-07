#include "Processing.h"

namespace ras
{
void applyGain (Buffer& b, float db)    { b.applyGain (juce::Decibels::decibelsToGain (db)); }

void normalise (Buffer& b, float peakDb)
{
    const float peak = b.getMagnitude (0, b.getNumSamples());
    if (peak > 1.0e-6f)
        b.applyGain (juce::Decibels::decibelsToGain (peakDb) / peak);
}

void fade (Buffer& b, bool fadeIn)
{
    if (b.getNumSamples() > 0)
        b.applyGainRamp (0, b.getNumSamples(), fadeIn ? 0.0f : 1.0f, fadeIn ? 1.0f : 0.0f);
}

void reverse (Buffer& b)
{
    if (b.getNumSamples() > 0)
        b.reverse (0, b.getNumSamples());
}

void equalise (Buffer& b, double rate, const EqSettings& s)
{
    std::vector<juce::IIRCoefficients> stages;
    auto gain = [] (float db) { return juce::Decibels::decibelsToGain (db); };
    auto safe = [rate] (double hz) { return juce::jmin (hz, rate * 0.45); };

    if (s.lowCut)           stages.push_back (juce::IIRCoefficients::makeHighPass (rate, 80.0));
    if (std::abs (s.bass) > 0.01f)        stages.push_back (juce::IIRCoefficients::makeLowShelf (rate, safe (150), 0.707, gain (s.bass)));
    if (std::abs (s.mid) > 0.01f)         stages.push_back (juce::IIRCoefficients::makePeakFilter (rate, safe (600), 0.9, gain (s.mid)));
    if (std::abs (s.presence) > 0.01f)    stages.push_back (juce::IIRCoefficients::makePeakFilter (rate, safe (4000), 0.9, gain (s.presence)));
    if (std::abs (s.treble) > 0.01f)      stages.push_back (juce::IIRCoefficients::makeHighShelf (rate, safe (9000), 0.707, gain (s.treble)));

    for (const auto& stage : stages)
        for (int c = 0; c < b.getNumChannels(); ++c)
        {
            juce::IIRFilter filter;
            filter.setCoefficients (stage);
            filter.processSamples (b.getWritePointer (c), b.getNumSamples());
        }
}

void compress (Buffer& b, double rate, const CompSettings& s)
{
    const auto coefficient = [rate] (float ms) { return (float) std::exp (-1.0 / (0.001 * juce::jmax (0.1f, ms) * rate)); };
    const float attack = coefficient (s.attackMs), release = coefficient (s.releaseMs);
    const float slope = 1.0f - 1.0f / juce::jmax (1.0f, s.ratio);
    float envelope = 0;

    for (int i = 0; i < b.getNumSamples(); ++i)
    {
        float level = 0;
        for (int c = 0; c < b.getNumChannels(); ++c)
            level = juce::jmax (level, std::abs (b.getSample (c, i)));

        const float k = level > envelope ? attack : release;
        envelope = k * envelope + (1.0f - k) * level;

        const float over = juce::Decibels::gainToDecibels (envelope) - s.threshold;
        const float gain = juce::Decibels::decibelsToGain (s.makeup - (over > 0 ? over * slope : 0.0f));

        for (int c = 0; c < b.getNumChannels(); ++c)
            b.setSample (c, i, b.getSample (c, i) * gain);
    }
}

namespace
{
    constexpr int order = 11, size = 1 << order, hop = size / 4, bins = size / 2 + 1;

    std::vector<float> makeWindow()     // square root of a periodic Hann window
    {
        std::vector<float> w (size);
        for (int i = 0; i < size; ++i)
            w[(size_t) i] = (float) std::sqrt (0.5 - 0.5 * std::cos (juce::MathConstants<double>::twoPi * i / size));
        return w;
    }
}

std::vector<float> learnNoise (const Buffer& noise)
{
    if (noise.getNumSamples() < size * 2)
        return {};

    juce::dsp::FFT fft (order);
    const auto window = makeWindow();
    const auto mono = withChannels (noise, 1);
    std::vector<float> data (size * 2), profile (bins, 0.0f);
    int frames = 0;

    for (int start = 0; start + size <= mono.getNumSamples(); start += hop, ++frames)
    {
        std::fill (data.begin(), data.end(), 0.0f);
        for (int i = 0; i < size; ++i)
            data[(size_t) i] = mono.getSample (0, start + i) * window[(size_t) i];

        fft.performRealOnlyForwardTransform (data.data(), true);

        for (int k = 0; k < bins; ++k)
            profile[(size_t) k] += std::hypot (data[(size_t) (2 * k)], data[(size_t) (2 * k + 1)]);
    }

    for (auto& v : profile)
        v /= (float) frames;

    return profile;
}

void reduceNoise (Buffer& b, const std::vector<float>& profile, float amount)
{
    if ((int) profile.size() != bins || b.getNumSamples() == 0)
        return;

    amount = juce::jlimit (0.0f, 1.0f, amount);
    const float floorGain = juce::Decibels::decibelsToGain (-30.0f * amount);

    juce::dsp::FFT fft (order);
    const auto window = makeWindow();
    const int n = b.getNumSamples();

    for (int c = 0; c < b.getNumChannels(); ++c)
    {
        auto* samples = b.getWritePointer (c);
        std::vector<float> out ((size_t) n, 0.0f), data (size * 2), gains (bins, 1.0f);

        // Start before the first sample so every sample is covered by four windows.
        for (int start = hop - size; start < n; start += hop)
        {
            std::fill (data.begin(), data.end(), 0.0f);
            for (int i = 0; i < size; ++i)
                if (start + i >= 0 && start + i < n)
                    data[(size_t) i] = samples[start + i] * window[(size_t) i];

            fft.performRealOnlyForwardTransform (data.data(), true);

            for (int k = 0; k < bins; ++k)
            {
                const float magnitude = std::hypot (data[(size_t) (2 * k)], data[(size_t) (2 * k + 1)]);
                const float threshold = profile[(size_t) k] * (1.5f + 1.5f * amount);
                const float target = magnitude > threshold ? 1.0f - (threshold / magnitude) * (threshold / magnitude)
                                                           : 0.0f;
                const float wanted = juce::jmax (floorGain, target);
                auto& gain = gains[(size_t) k];
                gain = wanted > gain ? wanted : 0.6f * gain + 0.4f * wanted;   // open fast, close gently
                data[(size_t) (2 * k)] *= gain;
                data[(size_t) (2 * k + 1)] *= gain;
            }

            fft.performRealOnlyInverseTransform (data.data());

            for (int i = 0; i < size; ++i)
                if (start + i >= 0 && start + i < n)
                    out[(size_t) (start + i)] += data[(size_t) i] * window[(size_t) i] * 0.5f;
        }

        std::copy (out.begin(), out.end(), samples);
    }
}

Buffer resample (const Buffer& source, double fromRate, double toRate)
{
    if (std::abs (fromRate - toRate) < 0.5 || source.getNumSamples() == 0)
        return source;

    const double ratio = fromRate / toRate;
    const int length = (int) std::floor (source.getNumSamples() / ratio);
    Buffer out (source.getNumChannels(), length);

    for (int c = 0; c < source.getNumChannels(); ++c)
    {
        juce::WindowedSincInterpolator interpolator;
        const int latency = (int) std::round (interpolator.getBaseLatency() / ratio);
        std::vector<float> temp ((size_t) (length + latency), 0.0f);
        std::vector<float> padded ((size_t) source.getNumSamples() + (size_t) std::ceil ((latency + 4) * ratio) + 512, 0.0f);
        std::copy (source.getReadPointer (c), source.getReadPointer (c) + source.getNumSamples(), padded.begin());
        interpolator.process (ratio, padded.data(), temp.data(), (int) temp.size());
        std::copy (temp.begin() + latency, temp.end(), out.getWritePointer (c));
    }

    return out;
}

void blendEdges (Buffer& processed, const Buffer& original, int ramp, bool atStart, bool atEnd)
{
    const int n = juce::jmin (processed.getNumSamples(), original.getNumSamples());
    ramp = juce::jmin (ramp, n / 2);

    for (int c = 0; c < processed.getNumChannels(); ++c)
        for (int i = 0; i < ramp; ++i)
        {
            const float wet = (float) i / (float) ramp;

            if (atStart)
                processed.setSample (c, i, wet * processed.getSample (c, i) + (1 - wet) * original.getSample (c, i));

            if (atEnd)
            {
                const int j = n - 1 - i;
                processed.setSample (c, j, wet * processed.getSample (c, j) + (1 - wet) * original.getSample (c, j));
            }
        }
}
}
