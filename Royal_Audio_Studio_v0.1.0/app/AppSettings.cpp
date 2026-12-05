#include "AppSettings.h"

namespace ras
{
juce::PropertiesFile::Options AppSettings::makeOptions()
{
    juce::PropertiesFile::Options o;
    o.applicationName = "RoyalAudioStudio";
    o.filenameSuffix = ".settings";
    o.millisecondsBeforeSaving = 1000;
    o.storageFormat = juce::PropertiesFile::storeAsXML;
    return o;
}

AppSettings::AppSettings (const juce::File& settingsFile) : props (settingsFile, makeOptions()) {}

juce::File AppSettings::chooseDataFolder (const juce::File& programFolder, const juce::File& fallback)
{
    const auto portable = programFolder.getChildFile ("RoyalAudioStudioData");

    if (portable.createDirectory().wasOk())
    {
        const auto probe = portable.getChildFile (".write-test");

        if (probe.replaceWithText ("ok"))
        {
            probe.deleteFile();     // our own probe file only
            return portable;
        }
    }

    fallback.createDirectory();
    return fallback;
}

Language AppSettings::getLanguage() const
{
    return props.getValue ("language", "bn") == "en" ? Language::english : Language::bangla;
}

void AppSettings::setLanguage (Language l)  { props.setValue ("language", l == Language::english ? "en" : "bn"); }

bool AppSettings::isProMode() const         { return props.getBoolValue ("proMode", true); }
void AppSettings::setProMode (bool pro)     { props.setValue ("proMode", pro); }

ShortcutPreset AppSettings::getShortcutPreset() const
{
    return props.getValue ("shortcutPreset") == "audacity" ? ShortcutPreset::audacity : ShortcutPreset::premiere;
}

void AppSettings::setShortcutPreset (ShortcutPreset p)
{
    props.setValue ("shortcutPreset", p == ShortcutPreset::audacity ? "audacity" : "premiere");
}
}
