#pragma once
#include <juce_dsp/juce_dsp.h>
#include "Document.h"

namespace ras
{
    struct EqSettings { bool lowCut = false; float bass = 0, mid = 0, presence = 0, treble = 0; };   // dB
    struct CompSettings { float threshold = -18, ratio = 3, attackMs = 10, releaseMs = 120, makeup = 0; };

    void applyGain (Buffer&, float decibels);
    void normalise (Buffer&, float peakDecibels);
    void fade (Buffer&, bool fadeIn);
    void reverse (Buffer&);
    void equalise (Buffer&, double rate, const EqSettings&);
    void compress (Buffer&, double rate, const CompSettings&);

    // Average spectrum of a noise-only stretch; empty if the stretch is too short.
    std::vector<float> learnNoise (const Buffer&);
    // amount 0..1: how strongly bins close to the noise level are turned down.
    void reduceNoise (Buffer&, const std::vector<float>& profile, float amount);

    Buffer resample (const Buffer&, double fromRate, double toRate);

    // Fades between original and processed at both ends so a partial edit does not click.
    void blendEdges (Buffer& processed, const Buffer& original, int rampSamples, bool atStart, bool atEnd);
}
