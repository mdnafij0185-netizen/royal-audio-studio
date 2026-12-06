#pragma once
#include "Processing.h"

namespace ras
{
    struct DeEssSettings { float amount = 50; float frequency = 6000; };       // amount 0..100 (%), frequency in Hz
    struct LimitSettings { float ceilingDb = -1.0f; float releaseMs = 100; };

    // Turns down harsh "s" sounds only (the band above the frequency), leaving the rest untouched.
    void deEss (Buffer&, double rate, const DeEssSettings&);

    // Look-ahead peak limiter: the output never goes above the ceiling.
    void limit (Buffer&, double rate, const LimitSettings&);

    struct GateSettings { float thresholdDb = -50; float reductionDb = 18; float releaseMs = 150; };
    // Noise gate / expander: turns quiet gaps down by reductionDb (smoothly, with a short hold) so breaths and room noise fade away.
    void gate (Buffer&, double rate, const GateSettings&);

    struct ReverbSettings { float room = 30; float damping = 50; float wet = 15; };   // all 0..100 %
    // Adds a light room sound. The output keeps the same length (the tail is not extended).
    void addReverb (Buffer&, double rate, const ReverbSettings&);

    struct SilenceSettings { float thresholdDb = -45; float minPauseMs = 600; float keepMs = 300; };
    // Shortens long pauses to `keepMs` (the result is shorter than the input).
    void shortenPauses (Buffer&, double rate, const SilenceSettings&);

    // Integrated loudness in LUFS (ITU-R BS.1770 style: K-weighting, gated). -100 if too short or silent.
    float measureLoudness (const Buffer&, double rate);

    // Moves the loudness to the target (YouTube about -14, podcasts about -16) and then keeps peaks under the ceiling.
    void normaliseLoudness (Buffer&, double rate, float targetLufs, float ceilingDb);
}
