#include "Widgets.h"
#include <juce_audio_basics/juce_audio_basics.h>
#include "Strings.h"

namespace ras
{
void Panel::paint (juce::Graphics& g)
{
    g.fillAll (Colours::panel);
    auto head = getLocalBounds().removeFromTop (28);
    g.setColour (Colours::header);
    g.fillRect (head);
    g.setColour (Colours::outline);
    g.fillRect (head.removeFromBottom (1));
    g.setColour (Colours::accent);
    g.fillRoundedRectangle ((float) head.getX() + 9.0f, (float) head.getCentreY() - 4.0f, 8.0f, 8.0f, 2.0f);
    g.setColour (Colours::text);
    g.setFont (juce::Font (juce::FontOptions (14.0f)));
    g.drawText (tr (titleKey), head.withTrimmedLeft (24), juce::Justification::centredLeft);
    g.setColour (Colours::outline);
    g.drawRect (getLocalBounds());
}

Splitter::Splitter (bool isVerticalBar) : vertical (isVerticalBar)
{
    setMouseCursor (vertical ? juce::MouseCursor::LeftRightResizeCursor
                             : juce::MouseCursor::UpDownResizeCursor);
}

void Splitter::paint (juce::Graphics& g)    { g.fillAll (isMouseOverOrDragging() ? Colours::accent : Colours::background); }
void Splitter::mouseDown (const juce::MouseEvent&)  { if (onDragStart) onDragStart(); }
void Splitter::mouseUp (const juce::MouseEvent&)    { if (onDragEnd) onDragEnd(); }

void Splitter::mouseDrag (const juce::MouseEvent& e)
{
    // Screen coordinates: the bar itself moves while being dragged.
    const auto moved = e.getScreenPosition() - e.getMouseDownScreenPosition();
    if (onDrag) onDrag (vertical ? moved.x : moved.y);
}

namespace
{
    // Original icons on a 24 x 24 grid.
    juce::Path icon (juce::CommandID id)
    {
        using namespace CommandIDs;
        juce::Path p;
        auto line = [&p] (float x1, float y1, float x2, float y2) { p.addLineSegment ({ x1, y1, x2, y2 }, 2.0f); };
        auto page = [&] { line (6, 3, 14, 3); line (14, 3, 19, 8); line (19, 8, 19, 21); line (19, 21, 6, 21); line (6, 21, 6, 3); };
        auto glass = [&] { juce::Path c; c.addEllipse (3, 3, 14, 14); juce::PathStrokeType (2.0f).createStrokedPath (c, c);
                           p.addPath (c); line (15, 15, 21, 21); line (7, 10, 13, 10); };

        switch (id)
        {
            case newProject:    page(); line (9.5f, 14, 15.5f, 14); line (12.5f, 11, 12.5f, 17); break;
            case openProject:   line (3, 6, 9, 6); line (9, 6, 11, 9); line (11, 9, 21, 9); line (21, 9, 21, 19);
                                line (21, 19, 3, 19); line (3, 19, 3, 6); break;
            case saveProject:   line (4, 4, 17, 4); line (17, 4, 20, 7); line (20, 7, 20, 20); line (20, 20, 4, 20);
                                line (4, 20, 4, 4); p.addRectangle (8, 13, 8, 7); p.addRectangle (8, 4, 6, 4); break;
            case importAudio:   line (12, 3, 12, 14); line (7, 9, 12, 14); line (17, 9, 12, 14); line (4, 20, 20, 20); break;
            case exportAudio:   line (12, 15, 12, 4); line (7, 9, 12, 4); line (17, 9, 12, 4); line (4, 20, 20, 20); break;
            case undo:          line (4, 10, 17, 10); line (17, 10, 20, 13); line (20, 13, 20, 18);
                                line (4, 10, 9, 5); line (4, 10, 9, 15); break;
            case redo:          line (20, 10, 7, 10); line (7, 10, 4, 13); line (4, 13, 4, 18);
                                line (20, 10, 15, 5); line (20, 10, 15, 15); break;
            case cut:           p.addEllipse (3, 15, 6, 6); p.addEllipse (15, 15, 6, 6); line (7, 16, 18, 3); line (17, 16, 6, 3); break;
            case copy:          line (4, 4, 15, 4); line (4, 4, 4, 16); line (9, 8, 20, 8); line (20, 8, 20, 21);
                                line (20, 21, 9, 21); line (9, 21, 9, 8); break;
            case paste:         line (5, 5, 19, 5); line (19, 5, 19, 21); line (19, 21, 5, 21); line (5, 21, 5, 5);
                                p.addRectangle (9, 2, 6, 5); break;
            case trim:          line (6, 2, 6, 18); line (6, 18, 22, 18); line (2, 6, 18, 6); line (18, 6, 18, 22); break;
            case play:          p.addTriangle (7, 4, 20, 12, 7, 20); break;
            case pause:         p.addRectangle (6, 4, 4, 16); p.addRectangle (14, 4, 4, 16); break;
            case stop:          p.addRectangle (5, 5, 14, 14); break;
            case record:        p.addEllipse (4, 4, 16, 16); break;
            case loop:          line (5, 8, 19, 8); line (19, 8, 19, 12); line (19, 16, 5, 16); line (5, 16, 5, 12);
                                line (15, 4, 19, 8); line (9, 20, 5, 16); break;
            case zoomIn:        glass(); line (10, 7, 10, 13); break;
            case zoomOut:       glass(); break;
            case zoomFit:       line (3, 4, 3, 20); line (21, 4, 21, 20); line (6, 12, 18, 12); line (6, 12, 10, 8);
                                line (6, 12, 10, 16); line (18, 12, 14, 8); line (18, 12, 14, 16); break;
            default:            p.addRectangle (6, 6, 12, 12); break;
        }

        p.setUsingNonZeroWinding (true);
        return p;
    }
}

IconButton::IconButton (juce::CommandID id) : juce::Button ({}), command (id)
{
    setWantsKeyboardFocus (false);
}

void IconButton::paintButton (juce::Graphics& g, bool over, bool down)
{
    const auto area = getLocalBounds().toFloat().reduced (1.0f);

    if (isEnabled() && (over || down || getToggleState()))
    {
        g.setColour (down || getToggleState() ? Colours::accent.withAlpha (0.28f) : Colours::raised);
        g.fillRoundedRectangle (area, 6.0f);
    }

    auto colour = command == CommandIDs::record ? juce::Colour (0xffff5c5c)
                : command == CommandIDs::play   ? Colours::accent
                                                : Colours::text;
    g.setColour (isEnabled() ? colour : Colours::mutedText.withAlpha (0.35f));

    const auto path = icon (command);
    const float size = juce::jmin (area.getWidth(), area.getHeight()) * 0.62f;
    const auto target = area.withSizeKeepingCentre (size, size);
    g.fillPath (path, juce::AffineTransform::scale (size / 24.0f).translated (target.getX(), target.getY()));
}

void Meter::push (float peak)
{
    const float next = juce::jmax (peak, level * 0.82f);

    if (std::abs (next - level) > 0.0005f)
    {
        level = next;
        repaint();
    }
}

void Meter::paint (juce::Graphics& g)
{
    auto area = getLocalBounds().toFloat();
    g.setColour (Colours::background);
    g.fillRoundedRectangle (area, 3.0f);

    const float db = juce::Decibels::gainToDecibels (level, -60.0f);
    const float amount = juce::jlimit (0.0f, 1.0f, (db + 60.0f) / 60.0f);
    g.setColour (db > -1.0f ? juce::Colour (0xffff5c5c) : db > -9.0f ? juce::Colour (0xffffc857) : Colours::accent);
    g.fillRoundedRectangle (area.withWidth (area.getWidth() * amount), 3.0f);
}
}
