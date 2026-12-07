#include "Mixer.h"
#include "Processing.h"

namespace ras
{
bool hasAudibleMusic (const MixSettings& mix)
{
    for (const auto& t : mix.tracks)
        if (! t.mute && t.audio != nullptr && t.audio->getNumSamples() > 0)
            return true;

    return false;
}

Buffer renderMix (const Buffer& voice, double rate, const MixSettings& mix)
{
    struct Part { Buffer audio; int start; int fade; float gain; bool loop; };
    std::vector<Part> parts;
    int channels = juce::jmax (1, voice.getNumChannels());
    int total = voice.getNumSamples();
    const int voiceLength = total;

    for (const auto& t : mix.tracks)
        if (! t.mute && t.audio != nullptr && t.audio->getNumSamples() > 0)
            channels = juce::jmax (channels, juce::jmin (2, t.audio->getNumChannels()));

    for (const auto& t : mix.tracks)
    {
        if (t.mute || t.audio == nullptr || t.audio->getNumSamples() == 0)
            continue;

        Part p { withChannels (resample (*t.audio, t.rate, rate), channels),
                 juce::jmax (0, (int) std::llround (t.startSeconds * rate)),
                 juce::jmax (0, (int) std::llround (t.fadeSeconds * rate)),
                 juce::Decibels::decibelsToGain (t.gainDb), t.loop };

        if (! p.loop)
            total = juce::jmax (total, p.start + p.audio.getNumSamples());

        parts.push_back (std::move (p));
    }

    Buffer out (channels, total);
    out.clear();

    // Voice.
    const auto fitted = withChannels (voice, channels);
    const float voiceGain = mix.voiceMute ? 0.0f : juce::Decibels::decibelsToGain (mix.voiceGainDb);
    for (int c = 0; c < channels && voiceLength > 0; ++c)
        out.addFrom (c, 0, fitted, c, 0, voiceLength, voiceGain);

    // Ducking curve, driven by the voice before its gain setting.
    std::vector<float> duck ((size_t) total, 1.0f);

    if (mix.duck.enabled && voiceLength > 0)
    {
        const auto coefficient = [rate] (float ms) { return (float) std::exp (-1.0 / (0.001 * juce::jmax (1.0f, ms) * rate)); };
        const float threshold = juce::Decibels::decibelsToGain (mix.duck.thresholdDb);
        const float low = juce::Decibels::decibelsToGain (juce::jmin (0.0f, mix.duck.amountDb));
        const float down = coefficient (mix.duck.attackMs), up = coefficient (mix.duck.releaseMs);
        const float hold = coefficient (100.0f);
        float envelope = 0, gain = 1;

        for (int i = 0; i < total; ++i)
        {
            float level = 0;
            if (i < voiceLength)
                for (int c = 0; c < channels; ++c)
                    level = juce::jmax (level, std::abs (fitted.getSample (c, i)));

            envelope = juce::jmax (level, envelope * hold);
            const float target = envelope > threshold ? low : 1.0f;
            const float k = target < gain ? down : up;
            gain = k * gain + (1.0f - k) * target;
            duck[(size_t) i] = gain;
        }
    }

    for (const auto& p : parts)
    {
        const int length = p.audio.getNumSamples();
        const int end = p.loop ? total : juce::jmin (total, p.start + length);

        for (int i = p.start; i < end; ++i)
        {
            const int local = i - p.start;
            float gain = p.gain * duck[(size_t) i];

            if (p.fade > 0)
                gain *= juce::jmin (1.0f, (float) local / (float) p.fade, (float) (end - i) / (float) p.fade);

            const int index = p.loop ? local % length : local;

            for (int c = 0; c < channels; ++c)
                out.getWritePointer (c)[i] += gain * p.audio.getReadPointer (c)[index];
        }
    }

    const float peak = out.getMagnitude (0, total);
    if (peak > 1.0f)
        out.applyGain (0.98f / peak);

    return out;
}
}
