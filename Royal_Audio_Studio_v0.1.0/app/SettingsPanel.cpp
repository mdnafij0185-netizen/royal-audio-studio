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
    juce::Label languageLabel, modeLabel, presetLabel, note, folder;
    juce::ComboBox language, mode, preset;
    std::vector<std::pair<juce::Component*, juce::Component*>> rows;
};

SettingsPanel::SettingsPanel (AppSettings& s, juce::ApplicationCommandManager& c,
                              std::function<void (ShortcutPreset)> presetChosen, std::function<void()> changed)
    : settings (s), commands (c), onPreset (std::move (presetChosen)), onChange (std::move (changed))
{
    addAndMakeVisible (tabs);
    rebuild();
    setSize (640, 480);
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
