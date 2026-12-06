#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "Document.h"
#include "TimeFormat.h"
#include "Theme.h"

namespace ras
{
    // Time ruler, waveform, selection, cursor and playhead, with zoom (down to single samples) and scroll.
    class Waveform : public juce::Component, private juce::ScrollBar::Listener
    {
    public:
        explicit Waveform (const Document&);
        ~Waveform() override;

        std::function<void()> onSelectionChange;

        void documentChanged (bool isNewDocument);
        void setSelection (int start, int end);
        int selectionStart() const      { return selStart; }
        int selectionEnd() const        { return selEnd; }
        bool hasSelection() const       { return selEnd > selStart; }
        double sampleRate() const       { return document.getRate(); }
        int totalLength() const         { return document.length(); }
        void setPlayhead (int sample);  // -1 hides it
        void zoom (double factor, int anchorSample);
        void zoomToFit();
        void setEmptyText (const juce::String& t)   { emptyText = t; repaint(); }
        void setTimeUnit (TimeUnit u)   { unit = u; repaint(); }
        void setSnapToZero (bool snap)  { snapToZero = snap; }
        double getViewLength() const    { return viewLength; }

        // Nearest zero crossing within 10 ms (the sample itself if there is none, or snapping is off).
        int snapSample (int sample) const;
        static constexpr double minimumView = 8.0;      // samples visible at the highest zoom

        void paint (juce::Graphics&) override;
        void resized() override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDrag (const juce::MouseEvent&) override;
        void mouseMove (const juce::MouseEvent&) override;
        void mouseDoubleClick (const juce::MouseEvent&) override;
        void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
        bool keyPressed (const juce::KeyPress&) override;

    private:
        static constexpr int rulerHeight = 28, barHeight = 14, block = 256, edgeGrab = 6;

        void scrollBarMoved (juce::ScrollBar*, double newStart) override;
        void buildPeaks();
        void limitView();
        void ensureVisible (int sample);
        bool nearEdge (float x, int sample) const;
        juce::Range<float> peaksFor (int channel, int from, int to) const;
        double xToSample (float x) const    { return viewStart + x * viewLength / juce::jmax (1, getWidth()); }
        float sampleToX (double s) const    { return (float) ((s - viewStart) * getWidth() / juce::jmax (1.0, viewLength)); }

        const Document& document;
        juce::ScrollBar scroll { false };
        std::vector<std::vector<juce::Range<float>>> peaks;
        double viewStart = 0, viewLength = 1;
        int selStart = 0, selEnd = 0, anchor = 0, playhead = -1;
        TimeUnit unit = TimeUnit::time;
        bool snapToZero = false;
        juce::String emptyText;
    };
}
