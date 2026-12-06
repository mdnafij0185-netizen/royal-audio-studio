#pragma once
#include <juce_core/juce_core.h>

namespace ras
{
    enum class TimeUnit { time = 0, samples = 1, seconds = 2 };

    // Sample number -> text. time: m:ss.fff, seconds: 83.456, samples: 4005888.
    juce::String formatPosition (juce::int64 sample, double rate, TimeUnit, int decimals = 3);

    // Text -> sample number, rounded to the nearest sample. False if the text is not a valid position.
    bool parsePosition (const juce::String& text, double rate, TimeUnit, juce::int64& sample);
}
