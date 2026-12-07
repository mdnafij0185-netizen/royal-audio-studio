#include "Mastering.h"
#include <deque>

namespace ras
{
namespace
{
    using Filter = juce::dsp::IIR::Filter<float>;

    void runFilter (Filter& f, std::vector<float>& x)
    {
        for (auto& v : x)
            v = f.processSample (v);
    }
}

void deEss (Buffer& b, double rate, const DeEssSettings& s)
{
    if (b.getNumSamples() < 2 || s.amount <= 0)
        return;

    const float maxReduction = s.amount * 0.12f;      // 100 % = up to 12 dB
    const float attack = (float) std::exp (-1.0 / (0.0005 * rate)), release = (float) std::exp (-1.0 / (0.03 * rate));
    const int n = b.getNumSamples();
    std::vector<std::vector<float>> high ((size_t) b.getNumChannels());
    std::vector<float> level ((size_t) n, 0.0f);

    for (int c = 0; c < b.getNumChannels(); ++c)
    {
        auto& h = high[(size_t) c];
        h.assign (b.getReadPointer (c), b.getReadPointer (c) + n);
        Filter f1, f2;     // two steps: steeper cut-off
        f1.coefficients = juce::dsp::IIR::Coefficients<float>::makeHighPass (rate, s.frequency, 0.707f);
        f2.coefficients = f1.coefficients;
        runFilter (f1, h);
        runFilter (f2, h);

        for (int i = 0; i < n; ++i)
            level[(size_t) i] = juce::jmax (level[(size_t) i], std::abs (h[(size_t) i]));
    }

    // Threshold: relative to the typical level of the high band while speaking.
    std::vector<float> sorted;
    for (int i = 0; i < n; i += 16)
        sorted.push_back (level[(size_t) i]);
    std::sort (sorted.begin(), sorted.end());
    const float typical = sorted[(size_t) ((sorted.size() - 1) * 0.7)];
    const float threshold = juce::jmax (1.0e-4f, typical * 1.5f);

    float envelope = 0;
    for (int i = 0; i < n; ++i)
    {
        const float x = level[(size_t) i];
        const float k = x > envelope ? attack : release;
        envelope = k * envelope + (1.0f - k) * x;
        const float over = envelope > threshold ? juce::Decibels::gainToDecibels (envelope / threshold) : 0.0f;
        const float reductionDb = juce::jmin (maxReduction, over);
        const float gain = juce::Decibels::decibelsToGain (-reductionDb);

        for (int c = 0; c < b.getNumChannels(); ++c)
        {
            const float h = high[(size_t) c][(size_t) i];
            b.setSample (c, i, b.getSample (c, i) - h * (1.0f - gain));      // only the high band is reduced
        }
    }
}

void limit (Buffer& b, double rate, const LimitSettings& s)
{
    const int n = b.getNumSamples();
    if (n < 2)
        return;

    const float ceiling = juce::Decibels::decibelsToGain (juce::jlimit (-24.0f, 0.0f, s.ceilingDb));
    const int look = juce::jmax (2, (int) (rate * 0.005));
    std::vector<float> need ((size_t) n, 1.0f);

    for (int i = 0; i < n; ++i)
    {
        float peak = 0;
        for (int c = 0; c < b.getNumChannels(); ++c)
            peak = juce::jmax (peak, std::abs (b.getSample (c, i)));
        if (peak > ceiling)
            need[(size_t) i] = ceiling / peak;
    }

    // Lowest required gain within the next `look` samples (sliding minimum).
    std::vector<float> low ((size_t) n, 1.0f);
    std::deque<int> window;
    for (int i = n - 1; i >= 0; --i)
    {
        while (! window.empty() && need[(size_t) window.back()] >= need[(size_t) i]) window.pop_back();
        window.push_back (i);
        while (window.front() > i + look) window.pop_front();
        low[(size_t) i] = need[(size_t) window.front()];
    }

    std::vector<float> gain ((size_t) n, 1.0f);

    // Simple and safe form: centred moving average of the minimum filter, never above `need`.
    std::vector<double> prefix ((size_t) n + 1, 0.0);
    for (int i = 0; i < n; ++i)
        prefix[(size_t) i + 1] = prefix[(size_t) i] + low[(size_t) i];

    const float releaseCoef = (float) std::exp (-1.0 / (0.001 * juce::jmax (5.0f, s.releaseMs) * rate));
    float previous = 1.0f;

    for (int i = 0; i < n; ++i)
    {
        const int from = juce::jmax (0, i - look), to = i;           // average of the minimum curve before the sample
        const float average = (float) ((prefix[(size_t) to + 1] - prefix[(size_t) from]) / (to - from + 1));
        const float g = juce::jmin (average, need[(size_t) i]);
        previous = g < previous ? g : previous * releaseCoef + g * (1.0f - releaseCoef);
        previous = juce::jmin (previous, need[(size_t) i]);
        gain[(size_t) i] = previous;
    }

    for (int c = 0; c < b.getNumChannels(); ++c)
        for (int i = 0; i < n; ++i)
            b.setSample (c, i, juce::jlimit (-ceiling, ceiling, b.getSample (c, i) * gain[(size_t) i]));
}

void gate (Buffer& b, double rate, const GateSettings& s)
{
    const int n = b.getNumSamples();
    if (n < 2)
        return;

    const float threshold = juce::Decibels::decibelsToGain (s.thresholdDb);
    const float closed = juce::Decibels::decibelsToGain (-juce::jlimit (0.0f, 60.0f, s.reductionDb));
    const float openCoef = (float) std::exp (-1.0 / (0.002 * rate));
    const float closeCoef = (float) std::exp (-1.0 / (0.001 * juce::jmax (10.0f, s.releaseMs) * rate));
    const int hold = (int) (rate * 0.06);
    const int look = (int) (rate * 0.004);          // opens just before a word starts
    std::vector<float> level ((size_t) n, 0.0f);

    for (int c = 0; c < b.getNumChannels(); ++c)
        for (int i = 0; i < n; ++i)
            level[(size_t) i] = juce::jmax (level[(size_t) i], std::abs (b.getSample (c, i)));

    float envelope = 0, gain = closed;
    int holdLeft = 0;
    for (int i = 0; i < n; ++i)
    {
        const float x = level[(size_t) juce::jmin (n - 1, i + look)];
        envelope = x > envelope ? x : envelope * 0.9995f;
        if (envelope > threshold)
            holdLeft = hold;
        const float target = holdLeft > 0 ? 1.0f : closed;
        if (holdLeft > 0) --holdLeft;
        const float k = target > gain ? openCoef : closeCoef;
        gain = k * gain + (1.0f - k) * target;

        for (int c = 0; c < b.getNumChannels(); ++c)
            b.setSample (c, i, b.getSample (c, i) * gain);
    }
}

void addReverb (Buffer& b, double rate, const ReverbSettings& s)
{
    if (b.getNumSamples() < 2 || s.wet <= 0 || b.getNumChannels() > 2)
        return;

    juce::Reverb reverb;
    reverb.setSampleRate (rate);
    juce::Reverb::Parameters p;
    p.roomSize = s.room / 100.0f;
    p.damping = s.damping / 100.0f;
    p.wetLevel = s.wet / 100.0f * 0.5f;
    p.dryLevel = 1.0f;
    p.width = 1.0f;
    reverb.setParameters (p);

    if (b.getNumChannels() == 1)
        reverb.processMono (b.getWritePointer (0), b.getNumSamples());
    else
        reverb.processStereo (b.getWritePointer (0), b.getWritePointer (1), b.getNumSamples());

    const float peak = b.getMagnitude (0, b.getNumSamples());
    if (peak > 0.98f)
        b.applyGain (0.98f / peak);
}

void shortenPauses (Buffer& b, double rate, const SilenceSettings& s)
{
    const int n = b.getNumSamples();
    const int frame = juce::jmax (1, (int) (rate * 0.01));
    const int frames = n / frame;
    const float threshold = juce::Decibels::decibelsToGain (s.thresholdDb);
    const int minFrames = juce::jmax (1, (int) (s.minPauseMs / 10.0f)), keepFrames = juce::jmax (0, (int) (s.keepMs / 10.0f));

    if (frames < 2)
        return;

    std::vector<char> quiet ((size_t) frames, 0);
    for (int f = 0; f < frames; ++f)
    {
        float peak = 0;
        for (int c = 0; c < b.getNumChannels(); ++c)
            peak = juce::jmax (peak, b.getMagnitude (c, f * frame, frame));
        quiet[(size_t) f] = peak < threshold;
    }

    // Mark the frames to drop: the middle of each long pause.
    std::vector<char> drop ((size_t) frames, 0);
    for (int f = 0; f < frames;)
    {
        if (! quiet[(size_t) f]) { ++f; continue; }
        int e = f;
        while (e < frames && quiet[(size_t) e]) ++e;
        if (e - f >= minFrames && e - f > keepFrames)
        {
            const int headKeep = keepFrames / 2, tailKeep = keepFrames - headKeep;
            for (int k = f + headKeep; k < e - tailKeep; ++k)
                drop[(size_t) k] = 1;
        }
        f = e;
    }

    int keptFrames = 0;
    for (char d : drop) keptFrames += d ? 0 : 1;
    const int outLength = keptFrames * frame + (n - frames * frame);
    Buffer out (b.getNumChannels(), outLength);
    int pos = 0;
    const int ramp = juce::jmin (frame, (int) (rate * 0.004));

    for (int f = 0; f < frames; ++f)
    {
        if (drop[(size_t) f])
            continue;

        for (int c = 0; c < b.getNumChannels(); ++c)
            out.copyFrom (c, pos, b, c, f * frame, frame);

        const bool joinStart = f > 0 && drop[(size_t) f - 1], joinEnd = f + 1 < frames && drop[(size_t) f + 1];
        if (joinStart)  out.applyGainRamp (pos, ramp, 0.0f, 1.0f);
        if (joinEnd)    out.applyGainRamp (pos + frame - ramp, ramp, 1.0f, 0.0f);
        pos += frame;
    }

    for (int c = 0; c < b.getNumChannels(); ++c)
        out.copyFrom (c, pos, b, c, frames * frame, n - frames * frame);

    b = std::move (out);
}

float measureLoudness (const Buffer& audio, double rate)
{
    const int n = audio.getNumSamples();
    const int blockLen = (int) (rate * 0.4), step = blockLen / 4;

    if (n < blockLen || audio.getNumChannels() < 1)
        return -100.0f;

    // K-weighting: a high shelf (about +4 dB) and a gentle low cut.
    std::vector<std::vector<float>> weighted;
    for (int c = 0; c < audio.getNumChannels(); ++c)
    {
        std::vector<float> x (audio.getReadPointer (c), audio.getReadPointer (c) + n);
        Filter shelf, low;
        shelf.coefficients = juce::dsp::IIR::Coefficients<float>::makeHighShelf (rate, 1681.0, 0.707f, 1.585f);
        low.coefficients = juce::dsp::IIR::Coefficients<float>::makeHighPass (rate, 38.0, 0.5f);
        runFilter (shelf, x);
        runFilter (low, x);
        weighted.push_back (std::move (x));
    }

    std::vector<double> blocks;
    for (int start = 0; start + blockLen <= n; start += step)
    {
        double power = 0;
        for (const auto& ch : weighted)
        {
            double sum = 0;
            for (int i = start; i < start + blockLen; ++i)
                sum += (double) ch[(size_t) i] * ch[(size_t) i];
            power += sum / blockLen;
        }
        blocks.push_back (power);
    }

    auto toLufs = [] (double p) { return -0.691 + 10.0 * std::log10 (juce::jmax (p, 1.0e-12)); };
    double absSum = 0;
    int absCount = 0;
    for (double p : blocks)
        if (toLufs (p) > -70.0) { absSum += p; ++absCount; }

    if (absCount == 0)
        return -100.0f;

    const double relativeGate = toLufs (absSum / absCount) - 10.0;
    double sum = 0;
    int count = 0;
    for (double p : blocks)
        if (toLufs (p) > -70.0 && toLufs (p) > relativeGate) { sum += p; ++count; }

    return count == 0 ? -100.0f : (float) toLufs (sum / count);
}

void normaliseLoudness (Buffer& b, double rate, float targetLufs, float ceilingDb)
{
    const float now = measureLoudness (b, rate);
    if (now < -99.0f)
        return;

    applyGain (b, juce::jlimit (-20.0f, 20.0f, targetLufs - now));
    limit (b, rate, { ceilingDb, 100.0f });
}
}
