#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

namespace ras
{
    // Colours of the current theme. They are changed by applyTheme().
    namespace Colours
    {
        inline juce::Colour background { 0xff0f1214 };      // window behind the panels
        inline juce::Colour waveBack   { 0xff0a0d0f };      // waveform area
        inline juce::Colour panel      { 0xff161a1d };
        inline juce::Colour header     { 0xff1e2428 };
        inline juce::Colour raised     { 0xff252c32 };      // buttons and fields
        inline juce::Colour outline    { 0xff2e373e };
        inline juce::Colour accent     { 0xff34d399 };
        inline juce::Colour text       { 0xffe9eef1 };
        inline juce::Colour mutedText  { 0xff8b98a3 };
    }

    enum { themeCount = 3 };

    inline void applyTheme (int index)
    {
        using juce::Colour;

        switch (index)
        {
            case 1:     // Midnight
                Colours::background = Colour (0xff0d1017);  Colours::waveBack = Colour (0xff090c12);
                Colours::panel = Colour (0xff141a24);       Colours::header = Colour (0xff1b2231);
                Colours::raised = Colour (0xff232c3e);      Colours::outline = Colour (0xff2c374c);
                Colours::accent = Colour (0xff5da2ff);      Colours::text = Colour (0xffe8edf6);
                Colours::mutedText = Colour (0xff8794ad);
                break;

            case 2:     // Royal gold
                Colours::background = Colour (0xff100f0c);  Colours::waveBack = Colour (0xff0b0a08);
                Colours::panel = Colour (0xff181610);       Colours::header = Colour (0xff211e15);
                Colours::raised = Colour (0xff2b271b);      Colours::outline = Colour (0xff3a3422);
                Colours::accent = Colour (0xffe3b452);      Colours::text = Colour (0xfff3eee2);
                Colours::mutedText = Colour (0xff9d9578);
                break;

            default:    // Emerald
                Colours::background = Colour (0xff0f1214);  Colours::waveBack = Colour (0xff0a0d0f);
                Colours::panel = Colour (0xff161a1d);       Colours::header = Colour (0xff1e2428);
                Colours::raised = Colour (0xff252c32);      Colours::outline = Colour (0xff2e373e);
                Colours::accent = Colour (0xff34d399);      Colours::text = Colour (0xffe9eef1);
                Colours::mutedText = Colour (0xff8b98a3);
                break;
        }
    }

    // Dark look with the colours above.
    class Theme : public juce::LookAndFeel_V4
    {
    public:
        Theme()
        {
           #if JUCE_WINDOWS
            setDefaultSansSerifTypefaceName ("Nirmala UI");   // has both Bangla and Latin letters
           #endif
            refresh();
        }

        // Call after applyTheme().
        void refresh()
        {
            setColourScheme (juce::LookAndFeel_V4::ColourScheme (
                Colours::background, Colours::panel, Colours::header, Colours::outline, Colours::text,
                Colours::accent, Colours::background, Colours::accent, Colours::text));

            setColour (juce::TextButton::buttonColourId, Colours::raised);
            setColour (juce::TextButton::buttonOnColourId, Colours::accent.withAlpha (0.35f));
            setColour (juce::TextButton::textColourOffId, Colours::text);
            setColour (juce::ComboBox::backgroundColourId, Colours::raised);
            setColour (juce::ComboBox::outlineColourId, Colours::outline);
            setColour (juce::TextEditor::backgroundColourId, Colours::background);
            setColour (juce::TextEditor::outlineColourId, Colours::outline);
            setColour (juce::TextEditor::focusedOutlineColourId, Colours::accent);
            setColour (juce::TextEditor::textColourId, Colours::text);
            setColour (juce::Slider::backgroundColourId, Colours::outline);
            setColour (juce::Slider::trackColourId, Colours::accent);
            setColour (juce::Slider::thumbColourId, Colours::text);
            setColour (juce::Slider::textBoxBackgroundColourId, Colours::background);
            setColour (juce::Slider::textBoxOutlineColourId, Colours::outline);
            setColour (juce::ToggleButton::tickColourId, Colours::accent);
            setColour (juce::ScrollBar::thumbColourId, Colours::accent.withAlpha (0.55f));
            setColour (juce::PopupMenu::backgroundColourId, Colours::header);
            setColour (juce::PopupMenu::highlightedBackgroundColourId, Colours::accent.withAlpha (0.28f));
            setColour (juce::PopupMenu::highlightedTextColourId, Colours::text);
            setColour (juce::ListBox::backgroundColourId, Colours::background);
        }

        // JUCE's default tab text drops the last letters of Bangla words, so draw it ourselves.
        void drawTabButton (juce::TabBarButton& button, juce::Graphics& g, bool, bool) override
        {
            const auto area = button.getActiveArea();
            g.setColour (button.isFrontTab() ? Colours::raised : Colours::panel);
            g.fillRect (area);

            if (button.isFrontTab())
            {
                g.setColour (Colours::accent);
                g.fillRect (area.withTop (area.getBottom() - 2));
            }

            g.setColour (button.isFrontTab() ? Colours::text : Colours::mutedText);
            g.setFont (juce::Font (juce::FontOptions (15.0f)));
            g.drawText (button.getButtonText(), area, juce::Justification::centred, false);
        }

        // The default width calculation cuts off Bangla words, so measure the shaped text.
        int getTabButtonBestWidth (juce::TabBarButton& button, int tabDepth) override
        {
            juce::GlyphArrangement glyphs;
            glyphs.addLineOfText (juce::Font (juce::FontOptions (15.0f)), button.getButtonText(), 0.0f, 0.0f);
            return (int) std::ceil (glyphs.getBoundingBox (0, -1, true).getWidth()) + tabDepth + 24;
        }
    };
}
