#pragma once
#include "Document.h"

namespace ras
{
    struct MusicTrack
    {
        juce::String name;
        juce::File file;            // the music file is referenced, never copied or changed
        BufferPtr audio;
        double rate = 48000.0;
        double startSeconds = 0;
        float gainDb = -14.0f;
        float fadeSeconds = 1.0f;   // fade in at the start, fade out at the end
        bool loop = true;           // repeat until the voice ends
        bool mute = false;
    };

    // Lowers the music while the voice is present.
    struct DuckSettings
    {
        bool enabled = true;
        float amountDb = -12.0f;    // music level while the voice speaks, relative to normal
        float thresholdDb = -40.0f; // voice level that counts as "speaking"
        float attackMs = 40.0f;     // how fast the music goes down
        float releaseMs = 500.0f;   // how fast it comes back
    };

    struct MixSettings
    {
        std::vector<MusicTrack> tracks;
        DuckSettings duck;
        float voiceGainDb = 0.0f;
        bool voiceMute = false;
    };

    bool hasAudibleMusic (const MixSettings&);

    // The voice (one document) plus music tracks. Output uses the voice's sample rate and has
    // 1 channel, or 2 if any audible music is stereo. If the sum would clip, the whole mix is
    // lowered to just below full scale.
    Buffer renderMix (const Buffer& voice, double rate, const MixSettings&);
}
