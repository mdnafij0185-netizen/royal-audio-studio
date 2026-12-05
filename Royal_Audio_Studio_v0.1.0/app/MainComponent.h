#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "AppSettings.h"
#include "Theme.h"

namespace ras
{
    // A titled area of the window. Real content replaces the note in later phases.
    class Panel : public juce::Component
    {
    public:
        Panel (const char* titleKeyToUse, const char* noteKeyToUse) : titleKey (titleKeyToUse), noteKey (noteKeyToUse) {}
        void paint (juce::Graphics&) override;

    private:
        const char* titleKey;
        const char* noteKey;
    };

    // A draggable divider between two panels.
    class Splitter : public juce::Component
    {
    public:
        explicit Splitter (bool isVerticalBar);
        std::function<void()> onDragStart;
        std::function<void (int)> onDrag;       // pixels moved since the drag started
        std::function<void()> onDragEnd;

        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDrag (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;

    private:
        bool vertical;
    };

    class MainComponent : public juce::Component,
                          public juce::ApplicationCommandTarget,
                          public juce::MenuBarModel
    {
    public:
        explicit MainComponent (AppSettings&);
        ~MainComponent() override;

        void resized() override;
        void paint (juce::Graphics&) override;

        juce::ApplicationCommandTarget* getNextCommandTarget() override { return nullptr; }
        void getAllCommands (juce::Array<juce::CommandID>&) override;
        void getCommandInfo (juce::CommandID, juce::ApplicationCommandInfo&) override;
        bool perform (const InvocationInfo&) override;

        juce::StringArray getMenuBarNames() override;
        juce::PopupMenu getMenuForIndex (int, const juce::String&) override;
        void menuItemSelected (int, int) override {}

        void showSettings (int tabIndex = 0);
        void saveState();
        void refresh();
        void applyShortcutPreset (ShortcutPreset);      // replaces custom shortcuts
        juce::ApplicationCommandManager& getCommandManager()    { return commands; }

    private:
        void registerCommands (bool keepCustomKeys);
        void togglePanel (const char* key);
        void resetLayout();
        void setUpSplitter (Splitter&, const char* key, int fallback, int direction);

        AppSettings& settings;
        juce::ApplicationCommandManager commands;
        juce::MenuBarComponent menuBar;
        juce::OwnedArray<juce::TextButton> toolbar;
        juce::TooltipWindow tooltips { this };

        Panel left   { "panel.left",   "panel.left.note" };
        Panel center { "panel.center", "panel.center.note" };
        Panel right  { "panel.right",  "panel.right.note" };
        Panel bottom { "panel.bottom", "panel.bottom.note" };

        Splitter leftBar { true }, rightBar { true }, bottomBar { false };
        int dragStartSize = 0;

        juce::Component::SafePointer<juce::DialogWindow> settingsWindow;
        juce::ScopedMessageBox messageBox;
    };
}
