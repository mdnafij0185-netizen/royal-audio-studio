#pragma once
#include <juce_audio_formats/juce_audio_formats.h>
#include "Document.h"
#include "Mixer.h"

namespace ras
{
    constexpr double maxMinutes = 90.0;     // audio is edited in memory

    struct LoadResult
{
    Buffer audio;
    double rate = 0;
    juce::String errorKey;      // empty = ok
    MixSettings mix;            // projects only
    int missingMusic = 0;       // music files that could not be found or read
};

    juce::String importWildcard();
    LoadResult loadAudio (const juce::File&);

    // .wav (16, 24 or 32-bit float) or .flac (16/24). Writes a temporary file first,
    // so an existing file survives if writing fails.
    bool writeAudio (const juce::File&, const Buffer&, double rate, int bits);

    bool writeMp3 (const juce::File&, const Buffer&, double rate, int kbps);
    // Chooses the format from the extension: wav, flac or mp3.
    bool exportFile (const juce::File&, const Buffer&, double rate, int bits, int kbps);

    // A project is a small XML file plus a 32-bit float WAV beside it. Music files are
    // referenced by path (absolute and relative to the project), not copied.
    juce::File projectAudioFile (const juce::File& project);
    bool saveProject (const juce::File& project, const Buffer&, double rate, const MixSettings& mix = {});
    LoadResult loadProject (const juce::File& project);
}
