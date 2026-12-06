#include "SettingsPanel.h"
#include "Theme.h"

namespace ras
{
class SettingsPanel::General : public juce::Component
{
public:
    explicit General (SettingsPanel& o) : owner (o)
    {
        auto& s = owner.settings;

        addRow (themeLabel, tr ("settings.theme"), theme);
        theme.addItem (tr ("theme.emerald"), 1);
        theme.addItem (tr ("theme.midnight"), 2);
        theme.addItem (tr ("theme.gold"), 3);
        theme.setSelectedId (s.getInt ("theme", 0) + 1, juce::dontSendNotification);
        theme.onChange = [this]
        {
            owner.settings.set ("theme", theme.getSelectedId() - 1);
            apply (true);
        };

        addRow (languageLabel, tr ("settings.language"), language);
        language.addItem ("English", 1);
        language.addItem (juce::String::fromUTF8 ("বাংলা"), 2);
        language.setSelectedId (s.getLanguage() == Language::english ? 1 : 2, juce::dontSendNotification);
        language.onChange = [this]
        {
            owner.settings.setLanguage (language.getSelectedId() == 1 ? Language::english : Language::bangla);
            apply (true);
        };

        addRow (modeLabel, tr ("settings.mode"), mode);
        mode.addItem (tr ("settings.mode.simple"), 1);
        mode.addItem (tr ("settings.mode.pro"), 2);
        mode.setSelectedId (s.isProMode() ? 2 : 1, juce::dontSendNotification);
        mode.onChange = [this]
        {
            owner.settings.setProMode (mode.getSelectedId() == 2);
            apply (false);
        };

        addRow (presetLabel, tr ("settings.preset"), preset);
        preset.addItem ("Premiere Pro style", 1);
        preset.addItem ("Audacity style", 2);
        preset.setSelectedId (s.getShortcutPreset() == ShortcutPreset::premiere ? 1 : 2, juce::dontSendNotification);
        preset.onChange = [this]
        {
            owner.onPreset (preset.getSelectedId() == 1 ? ShortcutPreset::premiere
                                                        : ShortcutPreset::audacity);
            apply (true);
        };

        addRow (autosaveLabel, tr ("settings.autosave"), autosave);
        autosave.addItem (tr ("settings.off"), 100);
        for (int minutes : { 1, 2, 5, 10 })
            autosave.addItem (juce::String (minutes) + " " + tr ("settings.minutes"), minutes);
        autosave.setSelectedId (s.getAutosaveMinutes() == 0 ? 100 : s.getAutosaveMinutes(), juce::dontSendNotification);
        autosave.onChange = [this]
        {
            const int id = autosave.getSelectedId();
            owner.settings.set ("autosaveMinutes", id == 100 ? 0 : id);
            apply (false);
        };

        addRow (bitsLabel, tr ("settings.bits"), bits);
        bits.addItem ("16-bit", 16);
        bits.addItem ("24-bit", 24);
        bits.addItem ("32-bit float (WAV)", 32);
        bits.setSelectedId (s.getInt ("exportBits", 24), juce::dontSendNotification);
        bits.onChange = [this]
        {
            owner.settings.set ("exportBits", bits.getSelectedId());
            apply (false);
        };

        addRow (mp3Label, tr ("settings.mp3"), mp3);
        for (int kbps : { 128, 192, 256, 320 })
            mp3.addItem (juce::String (kbps) + " kbps", kbps);
        mp3.setSelectedId (s.getInt ("mp3Kbps", 192), juce::dontSendNotification);
        mp3.onChange = [this]
        {
            owner.settings.set ("mp3Kbps", mp3.getSelectedId());
            apply (false);
        };

        note.setText (tr ("settings.presetNote"), juce::dontSendNotification);
        note.setColour (juce::Label::textColourId, Colours::mutedText);
        addAndMakeVisible (note);

        folder.setText (tr ("settings.dataFolder") + ": " + s.getFile().getParentDirectory().getFullPathName(),
                        juce::dontSendNotification);
        folder.setColour (juce::Label::textColourId, Colours::mutedText);
        addAndMakeVisible (folder);
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced (20);

        for (auto& row : rows)
        {
            auto line = area.removeFromTop (32);
            row.first->setBounds (line.removeFromLeft (190));
            row.second->setBounds (line.removeFromLeft (260));
            area.removeFromTop (12);
        }

        note.setBounds (area.removeFromTop (28));
        folder.setBounds (area.removeFromTop (60));
    }

private:
    void addRow (juce::Label& label, const juce::String& textToShow, juce::Component& control)
    {
        label.setText (textToShow, juce::dontSendNotification);
        addAndMakeVisible (label);
        addAndMakeVisible (control);
        rows.push_back ({ &label, &control });
    }

    void apply (bool needsRebuild)
    {
        owner.settings.save();
        owner.onChange();

        // Rebuilding deletes this object, so do it after the current callback returns.
        if (needsRebuild)
            juce::MessageManager::callAsync ([weak = juce::WeakReference<SettingsPanel> (&owner)]
            {
                if (weak != nullptr)
                    weak->rebuild();
            });
    }

    SettingsPanel& owner;
    juce::Label themeLabel, languageLabel, modeLabel, presetLabel, autosaveLabel, bitsLabel, mp3Label, note, folder;
    juce::ComboBox theme, language, mode, preset, autosave, bits, mp3;
    std::vector<std::pair<juce::Component*, juce::Component*>> rows;
};

SettingsPanel::SettingsPanel (AppSettings& s, juce::ApplicationCommandManager& c,
                              std::function<void (ShortcutPreset)> presetChosen, std::function<void()> changed)
    : settings (s), commands (c), onPreset (std::move (presetChosen)), onChange (std::move (changed))
{
    addAndMakeVisible (tabs);
    rebuild();
    setSize (640, 600);
}

SettingsPanel::~SettingsPanel() { settings.save(); }

void SettingsPanel::rebuild()
{
    const int selected = juce::jmax (0, tabs.getCurrentTabIndex());
    tabs.clearTabs();
    tabs.addTab (tr ("settings.general"), Colours::panel, new General (*this), true);
    tabs.addTab (tr ("settings.shortcuts"), Colours::panel,
                 new juce::KeyMappingEditorComponent (*commands.getKeyMappings(), true), true);
    tabs.setCurrentTabIndex (selected);
}

void SettingsPanel::resized() { tabs.setBounds (getLocalBounds()); }
}
