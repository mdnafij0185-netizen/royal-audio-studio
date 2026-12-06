#pragma once
#include "Processing.h"

namespace ras
{
    // Reference voice matching: measures the tone, loudness and dynamics of a voice and
    // derives gentle corrections that move another voice toward it. Only EQ, compression
    // and gain are used, so the speaker's own voice identity stays (no cloning).
    constexpr int matchBands = 21;          // third-octave bands, 100 Hz .. about 10 kHz

    struct VoiceProfile
    {
        bool valid = false;
        float bandDb[matchBands] = {};      // average level per band while speaking
        float loudnessDb = -100;            // average level of the speaking parts
        float rangeDb = 0;                  // loud-to-quiet spread of the speaking parts
        float peakDb = -100;
    };

    struct MatchPlan
    {
        bool valid = false;
        float bandGainDb[matchBands] = {};
        bool useCompressor = false;
        CompSettings comp;
        float loudnessGainDb = 0;
    };

    float matchBandCentre (int band);
    VoiceProfile analyseVoice (const Buffer&, double rate);
    MatchPlan makeMatchPlan (const VoiceProfile& mine, const VoiceProfile& reference, float strength);   // strength 0..1
    void applyMatchPlan (Buffer&, double rate, const MatchPlan&);

    // The tone of a group of bands relative to the voice's own middle, in dB.
    enum class ToneGroup { bass, mid, presence, treble };
    float toneOf (const VoiceProfile&, ToneGroup);
}
