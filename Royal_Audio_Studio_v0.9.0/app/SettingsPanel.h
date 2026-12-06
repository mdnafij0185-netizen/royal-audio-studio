#pragma once
#include <juce_gui_extra/juce_gui_extra.h>
#include "AppSettings.h"

namespace ras
{
    class SettingsPanel : public juce::Component
    {
    public:
        SettingsPanel (AppSettings&, juce::ApplicationCommandManager&,
                       std::function<void (ShortcutPreset)> onPreset, std::function<void()> onChange);
        ~SettingsPanel() override;
        void resized() override;
        void showTab (int index)    { tabs.setCurrentTabIndex (index); }

    private:
        class General;
        void rebuild();

        AppSettings& settings;
        juce::ApplicationCommandManager& commands;
        std::function<void (ShortcutPreset)> onPreset;
        std::function<void()> onChange;
        juce::TabbedComponent tabs { juce::TabbedButtonBar::TabsAtTop };

        JUCE_DECLARE_WEAK_REFERENCEABLE (SettingsPanel)
    };
}
