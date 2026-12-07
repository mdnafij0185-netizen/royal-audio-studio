#pragma once
#include <juce_data_structures/juce_data_structures.h>
#include "Commands.h"
#include "Strings.h"

namespace ras
{
    // All user preferences, stored in one XML file.
    class AppSettings
    {
    public:
        explicit AppSettings (const juce::File& settingsFile);

        // "RoyalAudioStudioData" next to the program (so a copy on D: keeps its data on D:),
        // falling back to the user's app-data folder if that place is read-only.
        static juce::File chooseDataFolder (const juce::File& programFolder, const juce::File& fallback);

        Language getLanguage() const;
        void setLanguage (Language);
        bool isProMode() const;
        void setProMode (bool);
        ShortcutPreset getShortcutPreset() const;
        void setShortcutPreset (ShortcutPreset);

        int getInt (const juce::String& key, int fallback) const    { return props.getIntValue (key, fallback); }
        bool getBool (const juce::String& key, bool fallback) const { return props.getBoolValue (key, fallback); }
        juce::String getString (const juce::String& key) const      { return props.getValue (key); }
        void set (const juce::String& key, const juce::var& value)  { props.setValue (key, value); }
        void remove (const juce::String& key)                       { props.removeValue (key); }

        std::unique_ptr<juce::XmlElement> getXml (const juce::String& key) { return props.getXmlValue (key); }
        void setXml (const juce::String& key, const juce::XmlElement* xml) { props.setValue (key, xml); }

        int getAutosaveMinutes() const      { return getInt ("autosaveMinutes", 1); }     // 0 = off
        juce::File getDataFolder() const    { return getFile().getParentDirectory(); }

        bool save()                         { return props.save(); }
        juce::File getFile() const          { return props.getFile(); }

    private:
        static juce::PropertiesFile::Options makeOptions();
        juce::PropertiesFile props;
    };
}
