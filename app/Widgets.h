#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "Commands.h"
#include "Theme.h"

namespace ras
{
    // A titled area of the window.
    class Panel : public juce::Component
    {
    public:
        explicit Panel (const char* titleKeyToUse) : titleKey (titleKeyToUse) {}
        void paint (juce::Graphics&) override;
        juce::Rectangle<int> body() const   { return getLocalBounds().withTrimmedTop (28).reduced (8); }

    private:
        const char* titleKey;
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

    // Toolbar button with a drawn icon, bound to a command.
    class IconButton : public juce::Button
    {
    public:
        explicit IconButton (juce::CommandID);
        void paintButton (juce::Graphics&, bool over, bool down) override;

    private:
        juce::CommandID command;
    };

    // Horizontal peak meter, -60 to 0 dB, with peak decay.
    class Meter : public juce::Component
    {
    public:
        void push (float peak);
        void paint (juce::Graphics&) override;

    private:
        float level = 0;
    };
}
