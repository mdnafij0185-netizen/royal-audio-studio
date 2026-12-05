#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

namespace ras
{
    namespace Colours
    {
        const juce::Colour background { 0xff101412 };
        const juce::Colour panel      { 0xff181e1b };
        const juce::Colour header     { 0xff202824 };
        const juce::Colour outline    { 0xff2f3a34 };
        const juce::Colour accent     { 0xff2ecc71 };
        const juce::Colour text       { 0xffe6ede9 };
        const juce::Colour mutedText  { 0xff8fa097 };
    }

    // Dark theme with a green accent.
    class Theme : public juce::LookAndFeel_V4
    {
    public:
        Theme() : juce::LookAndFeel_V4 (juce::LookAndFeel_V4::ColourScheme (
                      Colours::background, Colours::panel, Colours::header,
                      Colours::outline, Colours::text, Colours::accent,
                      juce::Colour (0xff06210f), Colours::accent, Colours::text))
        {
           #if JUCE_WINDOWS
            setDefaultSansSerifTypefaceName ("Nirmala UI");   // has both Bangla and Latin letters
           #endif
        }

        // JUCE's default tab text drops the last letters of Bangla words, so draw it ourselves.
        void drawTabButton (juce::TabBarButton& button, juce::Graphics& g, bool, bool) override
        {
            const auto area = button.getActiveArea();
            g.setColour (button.isFrontTab() ? Colours::header : Colours::panel);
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
