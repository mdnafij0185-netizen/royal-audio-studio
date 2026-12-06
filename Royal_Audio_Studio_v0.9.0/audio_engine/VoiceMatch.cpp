#include "VoiceMatch.h"
#include <complex>

namespace ras
{
namespace
{
    constexpr int fftOrder = 12, fftSize = 1 << fftOrder, hop = fftSize / 4;

    int groupFirst (ToneGroup g)    { return g == ToneGroup::bass ? 0 : g == ToneGroup::mid ? 5 : g == ToneGroup::presence ? 14 : 19; }
    int groupLast (ToneGroup g)     { return g == ToneGroup::bass ? 4 : g == ToneGroup::mid ? 13 : g == ToneGroup::presence ? 18 : 20; }

    float shapeMean (const VoiceProfile& p)
    {
        float sum = 0;
        for (int b = 3; b <= 14; ++b)
            sum += p.bandDb[b];
        return sum / 12.0f;
    }

    std::vector<float> mono (const Buffer& b)
    {
        std::vector<float> m ((size_t) b.getNumSamples(), 0.0f);
        for (int c = 0; c < b.getNumChannels(); ++c)
            for (int i = 0; i < b.getNumSamples(); ++i)
                m[(size_t) i] += b.getSample (c, i) / (float) b.getNumChannels();
        return m;
    }

    std::vector<float> hann()
    {
        std::vector<float> w (fftSize);
        for (int i = 0; i < fftSize; ++i)
            w[(size_t) i] = 0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * (float) i / (float) fftSize);
        return w;
    }

    float toDb (double power)   { return (float) (10.0 * std::log10 (juce::jmax (power, 1.0e-12))); }
}

float matchBandCentre (int band)    { return 100.0f * std::pow (2.0f, (float) band / 3.0f); }

float toneOf (const VoiceProfile& p, ToneGroup g)
{
    float sum = 0;
    for (int b = groupFirst (g); b <= groupLast (g); ++b)
        sum += p.bandDb[b];
    return sum / (float) (groupLast (g) - groupFirst (g) + 1) - shapeMean (p);
}

VoiceProfile analyseVoice (const Buffer& audio, double rate)
{
    VoiceProfile profile;
    const auto x = mono (audio);

    if ((int) x.size() < fftSize * 2 || rate <= 0)
        return profile;

    juce::dsp::FFT fft (fftOrder);
    const auto window = hann();
    std::vector<std::complex<float>> in (fftSize), out (fftSize);

    struct Frame { float level; std::array<double, matchBands> power; };
    std::vector<Frame> frames;
    float peak = 0;
    for (float v : x)
        peak = juce::jmax (peak, std::abs (v));

    for (size_t pos = 0; pos + fftSize <= x.size(); pos += hop * 2)
    {
        double energy = 0;
        for (int i = 0; i < fftSize; ++i)
        {
            const float v = x[pos + (size_t) i] * window[(size_t) i];
            in[(size_t) i] = { v, 0.0f };
            energy += (double) x[pos + (size_t) i] * x[pos + (size_t) i];
        }

        Frame f;
        f.level = toDb (energy / fftSize);
        f.power.fill (0.0);

        if (f.level < -70.0f)
            continue;

        fft.perform (in.data(), out.data(), false);
        std::array<int, matchBands> counts {};

        for (int k = 1; k < fftSize / 2; ++k)
        {
            const double freq = k * rate / fftSize;

            for (int b = 0; b < matchBands; ++b)
            {
                const double fc = matchBandCentre (b);
                if (freq >= fc / 1.1225 && freq < fc * 1.1225)
                {
                    f.power[(size_t) b] += std::norm (out[(size_t) k]);
                    ++counts[(size_t) b];
                }
            }
        }

        for (int b = 0; b < matchBands; ++b)
            if (counts[(size_t) b] > 0)
                f.power[(size_t) b] /= counts[(size_t) b];

        frames.push_back (f);
    }

    if (frames.size() < 4)
        return profile;

    std::vector<float> levels;
    for (const auto& f : frames)
        levels.push_back (f.level);
    std::sort (levels.begin(), levels.end());
    const float top = levels[(size_t) ((levels.size() - 1) * 0.95)];

    std::array<double, matchBands> sum {};
    std::vector<float> active;
    double powerSum = 0;

    for (const auto& f : frames)
        if (f.level > top - 20.0f)          // the speaking parts, not pauses
        {
            active.push_back (f.level);
            powerSum += std::pow (10.0, f.level / 10.0);
            for (int b = 0; b < matchBands; ++b)
                sum[(size_t) b] += f.power[(size_t) b];
        }

    if (active.size() < 3)
        return profile;

    std::sort (active.begin(), active.end());
    for (int b = 0; b < matchBands; ++b)
        profile.bandDb[b] = toDb (sum[(size_t) b] / (double) active.size());

    profile.loudnessDb = toDb (powerSum / (double) active.size());
    profile.rangeDb = active[(size_t) ((active.size() - 1) * 0.95)] - active[(size_t) ((active.size() - 1) * 0.10)];
    profile.peakDb = juce::Decibels::gainToDecibels (peak);
    profile.valid = true;
    return profile;
}

MatchPlan makeMatchPlan (const VoiceProfile& mine, const VoiceProfile& ref, float strength)
{
    MatchPlan plan;

    if (! mine.valid || ! ref.valid)
        return plan;

    strength = juce::jlimit (0.0f, 1.0f, strength);
    const float myMean = shapeMean (mine), refMean = shapeMean (ref);
    float raw[matchBands];

    for (int b = 0; b < matchBands; ++b)
    {
        float g = ((ref.bandDb[b] - refMean) - (mine.bandDb[b] - myMean));
        g = juce::jlimit (-9.0f, 9.0f, g);
        if (matchBandCentre (b) < 130.0f)
            g = juce::jmin (g, 3.0f);        // never boost the rumble region much
        raw[b] = g;
    }

    for (int pass = 0; pass < 2; ++pass)         // smooth: avoid narrow, unnatural peaks
    {
        float copy[matchBands];
        for (int b = 0; b < matchBands; ++b)
            copy[b] = 0.25f * raw[juce::jmax (0, b - 1)] + 0.5f * raw[b] + 0.25f * raw[juce::jmin (matchBands - 1, b + 1)];
        std::copy (copy, copy + matchBands, raw);
    }

    double before = 0, after = 0;
    for (int b = 0; b < matchBands; ++b)
    {
        plan.bandGainDb[b] = raw[b] * strength;
        const double p = std::pow (10.0, mine.bandDb[b] / 10.0);
        before += p;
        after += p * std::pow (10.0, plan.bandGainDb[b] / 10.0);
    }

    const float eqChange = (float) (10.0 * std::log10 (after / juce::jmax (1.0e-12, before)));

    if (mine.rangeDb > ref.rangeDb + 3.0f && strength > 0.05f)
    {
        plan.useCompressor = true;
        plan.comp.ratio = juce::jlimit (1.5f, 5.0f, 1.0f + (mine.rangeDb / juce::jmax (4.0f, ref.rangeDb) - 1.0f) * strength * 2.0f);
        plan.comp.threshold = mine.loudnessDb + eqChange - 3.0f;
        plan.comp.attackMs = 10;
        plan.comp.releaseMs = 150;
        plan.comp.makeup = 0;
    }

    plan.loudnessGainDb = juce::jlimit (-12.0f, 12.0f, ref.loudnessDb - (mine.loudnessDb + eqChange));
    plan.valid = true;
    return plan;
}

void applyMatchPlan (Buffer& b, double rate, const MatchPlan& plan)
{
    if (! plan.valid || b.getNumSamples() < 2)
        return;

    // Response: anchors in dB at each band centre, interpolated over log frequency.
    std::vector<std::pair<float, float>> anchors { { 30.0f, 0.0f } };
    for (int k = 0; k < matchBands; ++k)
        anchors.push_back ({ matchBandCentre (k), plan.bandGainDb[k] });
    anchors.push_back ({ 16000.0f, 0.0f });

    std::vector<float> response (fftSize / 2 + 1, 1.0f);
    for (int k = 1; k <= fftSize / 2; ++k)
    {
        const float f = (float) (k * rate / fftSize);
        float db = 0;
        if (f > anchors.front().first && f < anchors.back().first)
        {
            size_t i = 1;
            while (anchors[i].first < f) ++i;
            const float t = std::log2 (f / anchors[i - 1].first) / std::log2 (anchors[i].first / anchors[i - 1].first);
            db = anchors[i - 1].second + t * (anchors[i].second - anchors[i - 1].second);
        }
        response[(size_t) k] = juce::Decibels::decibelsToGain (db);
    }

    juce::dsp::FFT fft (fftOrder);
    const auto window = hann();
    std::vector<std::complex<float>> in (fftSize), out (fftSize);
    const int n = b.getNumSamples();
    const int padded = n + 2 * fftSize;

    for (int c = 0; c < b.getNumChannels(); ++c)
    {
        std::vector<float> source ((size_t) padded, 0.0f), result ((size_t) padded, 0.0f);
        std::copy (b.getReadPointer (c), b.getReadPointer (c) + n, source.begin() + fftSize);

        for (int pos = 0; pos + fftSize <= padded; pos += hop)
        {
            for (int i = 0; i < fftSize; ++i)
                in[(size_t) i] = { source[(size_t) (pos + i)] * window[(size_t) i], 0.0f };

            fft.perform (in.data(), out.data(), false);

            for (int k = 0; k <= fftSize / 2; ++k)
            {
                out[(size_t) k] *= response[(size_t) k];
                if (k > 0 && k < fftSize / 2)
                    out[(size_t) (fftSize - k)] *= response[(size_t) k];
            }

            fft.perform (out.data(), in.data(), true);

            for (int i = 0; i < fftSize; ++i)
                result[(size_t) (pos + i)] += in[(size_t) i].real() * 0.5f;   // Hann at 75% overlap sums to 2
        }

        std::copy (result.begin() + fftSize, result.begin() + fftSize + n, b.getWritePointer (c));
    }

    if (plan.useCompressor)
        compress (b, rate, plan.comp);

    applyGain (b, plan.loudnessGainDb);

    const float peak = b.getMagnitude (0, b.getNumSamples());
    if (peak > 0.98f)
        b.applyGain (0.98f / peak);     // never clip
}
}
