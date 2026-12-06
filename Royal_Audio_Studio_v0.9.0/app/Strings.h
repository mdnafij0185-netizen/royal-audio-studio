#pragma once
#include <juce_core/juce_core.h>

namespace ras
{
    enum class Language { english, bangla };

    void setLanguage (Language);
    Language getLanguage();

    // Returns the text for a key in the current language; the key itself if unknown.
    juce::String tr (const char* key);

    juce::StringArray getStringKeys();
    juce::String lookUp (const juce::String& key, Language);
}
