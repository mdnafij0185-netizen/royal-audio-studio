#include <juce_gui_basics/juce_gui_basics.h>
#include <iostream>
#include <set>
#include "AppSettings.h"
#include "MainComponent.h"

namespace
{
    int failures = 0;

    void check (bool ok, const juce::String& what)
    {
        if (! ok)
        {
            ++failures;
            std::cout << "FAIL: " << what << std::endl;
        }
    }
}

int main()
{
    using namespace ras;

    // Every text exists in both languages.
    for (const auto& key : getStringKeys())
    {
        check (lookUp (key, Language::english).isNotEmpty(), "english " + key);
        check (lookUp (key, Language::bangla).isNotEmpty(), "bangla " + key);
    }

    // Commands: unique ids, translated names, readable and non-clashing shortcuts.
    std::set<juce::CommandID> ids;
    for (const auto& s : getCommandSpecs())
    {
        check (ids.insert (s.id).second, juce::String ("duplicate id ") + s.nameKey);
        check (getStringKeys().contains (s.nameKey), juce::String ("missing text ") + s.nameKey);
    }

    for (auto preset : { ShortcutPreset::premiere, ShortcutPreset::audacity })
    {
        juce::Array<juce::KeyPress> used;

        for (const auto& s : getCommandSpecs())
        {
            const bool wanted = juce::String (preset == ShortcutPreset::premiere ? s.premiereKey
                                                                                 : s.audacityKey).isNotEmpty();
            const auto key = getDefaultKey (s, preset);
            check (key.isValid() == wanted, juce::String ("unreadable shortcut ") + s.nameKey);

            if (key.isValid())
            {
                check (! used.contains (key), juce::String ("clashing shortcut ") + s.nameKey);
                used.add (key);
            }
        }
    }

    // Settings survive closing and reopening.
    const auto folder = juce::File::getSpecialLocation (juce::File::tempDirectory)
                            .getChildFile ("ras-test-" + juce::Uuid().toString());
    const auto data = AppSettings::chooseDataFolder (folder, folder.getChildFile ("fallback"));
    check (data == folder.getChildFile ("RoyalAudioStudioData"), "portable data folder");

    const auto file = data.getChildFile ("test.settings");
    {
        AppSettings s (file);
        check (s.getLanguage() == Language::bangla, "default language");
        check (s.isProMode(), "default mode");
        s.setLanguage (Language::english);
        s.setProMode (false);
        s.setShortcutPreset (ShortcutPreset::audacity);
        s.set ("leftWidth", 333);
        check (s.save(), "save");
    }
    {
        AppSettings s (file);
        check (s.getLanguage() == Language::english, "language kept");
        check (! s.isProMode(), "mode kept");
        check (s.getShortcutPreset() == ShortcutPreset::audacity, "preset kept");
        check (s.getInt ("leftWidth", 0) == 333, "layout kept");
    }

    // Main window: presets really change the keys, custom keys survive.
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        const auto uiFile = data.getChildFile ("ui.settings");
        const auto custom = juce::KeyPress::createFromDescription ("ctrl + alt + J");

        auto keysFor = [] (MainComponent& m, juce::CommandID id)
        {
            return m.getCommandManager().getKeyMappings()->getKeyPressesAssignedToCommand (id);
        };

        {
            AppSettings s (uiFile);
            MainComponent main (s);
            check (keysFor (main, CommandIDs::split).contains (juce::KeyPress::createFromDescription ("ctrl + K")),
                   "premiere split key");

            main.applyShortcutPreset (ShortcutPreset::audacity);
            check (keysFor (main, CommandIDs::split).contains (juce::KeyPress::createFromDescription ("ctrl + I")),
                   "audacity split key");

            main.getCommandManager().getKeyMappings()->addKeyPress (CommandIDs::about, custom);
            s.setLanguage (Language::english);
            main.refresh();
            check (keysFor (main, CommandIDs::about).contains (custom), "custom key kept on language change");
            check (main.getCommandManager().getNameOfCommand (CommandIDs::about) == "About", "name translated");
        }
        {
            AppSettings s (uiFile);
            MainComponent main (s);
            check (keysFor (main, CommandIDs::about).contains (custom), "custom key kept after restart");
            check (keysFor (main, CommandIDs::split).contains (juce::KeyPress::createFromDescription ("ctrl + I")),
                   "preset kept after restart");
        }
    }

    folder.deleteRecursively();     // temporary folder created above

    std::cout << (failures == 0 ? "All tests passed" : "Some tests failed") << std::endl;
    return failures == 0 ? 0 : 1;
}
