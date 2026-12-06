#include "Waveform.h"

namespace ras
{
Waveform::Waveform (const Document& d) : document (d)
{
    addAndMakeVisible (scroll);
    scroll.addListener (this);
    scroll.setAutoHide (false);
    setWantsKeyboardFocus (true);
}

Waveform::~Waveform()   { scroll.removeListener (this); }

void Waveform::documentChanged (bool isNew)
{
    buildPeaks();

    if (isNew)
    {
        selStart = selEnd = anchor = 0;
        viewStart = 0;
        viewLength = juce::jmax (1, document.length());
    }

    selStart = juce::jlimit (0, document.length(), selStart);
    selEnd = juce::jlimit (selStart, document.length(), selEnd);
    limitView();
}

void Waveform::buildPeaks()
{
    const auto audio = document.get();
    peaks.assign ((size_t) audio->getNumChannels(), {});

    for (int c = 0; c < audio->getNumChannels(); ++c)
        for (int i = 0; i < audio->getNumSamples(); i += block)
            peaks[(size_t) c].push_back (juce::FloatVectorOperations::findMinAndMax (
                audio->getReadPointer (c, i), juce::jmin (block, audio->getNumSamples() - i)));
}

juce::Range<float> Waveform::peaksFor (int channel, int from, int to) const
{
    const auto audio = document.get();
    from = juce::jlimit (0, audio->getNumSamples() - 1, from);
    to = juce::jlimit (from + 1, audio->getNumSamples(), to);

    if (to - from < block * 2)
        return juce::FloatVectorOperations::findMinAndMax (audio->getReadPointer (channel, from), to - from);

    const auto& list = peaks[(size_t) channel];
    auto range = list[(size_t) (from / block)];

    for (int i = from / block + 1; i <= (to - 1) / block; ++i)
        range = range.getUnionWith (list[(size_t) i]);

    return range;
}

void Waveform::limitView()
{
    const double total = juce::jmax (1, document.length());
    viewLength = juce::jlimit (juce::jmin (minimumView, total), total, viewLength);
    viewStart = juce::jlimit (0.0, total - viewLength, viewStart);
    scroll.setRangeLimits (0.0, total, juce::dontSendNotification);
    scroll.setCurrentRange (viewStart, viewLength, juce::dontSendNotification);
    repaint();
}

void Waveform::ensureVisible (int sample)
{
    if (sample < viewStart || sample > viewStart + viewLength)
    {
        viewStart = sample - viewLength / 2;
        limitView();
    }
}

void Waveform::scrollBarMoved (juce::ScrollBar*, double newStart)
{
    viewStart = newStart;
    repaint();
}

void Waveform::setSelection (int start, int end)
{
    selStart = juce::jlimit (0, document.length(), juce::jmin (start, end));
    selEnd = juce::jlimit (0, document.length(), juce::jmax (start, end));
    repaint();

    if (onSelectionChange)
        onSelectionChange();
}

void Waveform::setPlayhead (int sample)
{
    if (sample == playhead)
        return;

    playhead = sample;

    if (playhead >= 0 && (playhead > viewStart + viewLength || playhead < viewStart))
    {
        viewStart = playhead;
        limitView();
    }

    repaint();
}

void Waveform::zoom (double factor, int anchorSample)
{
    const double position = juce::jlimit (0.0, 1.0, (anchorSample - viewStart) / viewLength);
    viewLength *= factor;
    viewStart = anchorSample - position * viewLength;
    limitView();
}

void Waveform::zoomToFit()
{
    viewStart = 0;
    viewLength = juce::jmax (1, document.length());
    limitView();
}

int Waveform::snapSample (int sample) const
{
    const auto audio = document.get();
    const int n = audio->getNumSamples();
    sample = juce::jlimit (0, n, sample);

    if (! snapToZero || n < 2)
        return sample;

    auto value = [&audio] (int i)
    {
        float v = 0;
        for (int c = 0; c < audio->getNumChannels(); ++c)
            v += audio->getSample (c, i);
        return v;
    };

    // A crossing lies between i and i + 1 when the sign changes; pick the sample closer to zero.
    auto crossing = [&] (int i, int& found)
    {
        if (i < 0 || i + 1 >= n)
            return false;

        const float a = value (i), b = value (i + 1);

        if (a == 0.0f || (a < 0) != (b < 0))
        {
            found = std::abs (a) <= std::abs (b) ? i : i + 1;
            return true;
        }

        return false;
    };

    const int reach = (int) (document.getRate() * 0.01);
    int found = sample;

    for (int d = 0; d <= reach; ++d)
        if (crossing (sample + d, found) || crossing (sample - d, found))
            return found;

    return sample;
}

void Waveform::resized()    { scroll.setBounds (getLocalBounds().removeFromBottom (barHeight)); }

void Waveform::paint (juce::Graphics& g)
{
    g.fillAll (Colours::waveBack);
    auto area = getLocalBounds().withTrimmedBottom (barHeight);

    if (document.isEmpty())
    {
        g.setColour (Colours::mutedText);
        g.setFont (juce::Font (juce::FontOptions (18.0f)));
        g.drawFittedText (emptyText, area.reduced (30), juce::Justification::centred, 3);
        return;
    }

    const double rate = document.getRate();
    auto ruler = area.removeFromTop (rulerHeight);
    g.setColour (Colours::header);
    g.fillRect (ruler);
    g.setColour (Colours::outline);
    g.fillRect (ruler.removeFromBottom (1));

    // Ruler: the smallest round step that leaves about 90 pixels between labels.
    const double samplesPerPixel = viewLength / juce::jmax (1, getWidth());
    std::vector<double> steps;

    if (unit == TimeUnit::samples)
    {
        for (double p = 1; p < 1.0e10; p *= 10)
            for (double m : { 1.0, 2.0, 5.0 })
                steps.push_back (p * m);
    }
    else
    {
        for (double seconds : { 0.0001, 0.0002, 0.0005, 0.001, 0.002, 0.005, 0.01, 0.02, 0.05, 0.1, 0.2, 0.5, 1.0, 2.0, 5.0,
                                10.0, 15.0, 30.0, 60.0, 120.0, 300.0, 600.0, 1800.0, 3600.0 })
            steps.push_back (seconds * rate);
    }

    double step = steps.back();
    for (double candidate : steps)
        if (candidate / samplesPerPixel >= 90.0)
        {
            step = candidate;
            break;
        }

    const double stepSeconds = step / rate;
    const int decimals = unit == TimeUnit::samples ? 0 : stepSeconds >= 1.0 ? 0 : stepSeconds >= 0.1 ? 1
                       : stepSeconds >= 0.01 ? 2 : stepSeconds >= 0.001 ? 3 : 4;
    const double minor = step / 5.0;

    g.setFont (juce::Font (juce::FontOptions (12.0f)));
    for (double t = std::floor (viewStart / minor) * minor; t <= viewStart + viewLength; t += minor)
    {
        const float x = sampleToX (t);
        const bool major = std::abs (std::fmod (t + step * 0.5, step) - step * 0.5) < minor * 0.01;

        if (minor / samplesPerPixel >= 8.0 || major)
        {
            g.setColour (major ? Colours::mutedText : Colours::outline);
            g.drawVerticalLine ((int) x, (float) (rulerHeight - (major ? 12 : 5)), (float) rulerHeight);
        }

        if (major)
        {
            g.setColour (Colours::outline);
            g.drawVerticalLine ((int) x, (float) rulerHeight, (float) area.getBottom());
            g.setColour (Colours::mutedText);
            g.drawText (formatPosition ((juce::int64) std::llround (t), rate, unit, decimals),
                        (int) x + 4, 0, 110, rulerHeight - 10, juce::Justification::centredLeft, false);
        }
    }

    const int channelCount = document.channels();
    const int laneHeight = area.getHeight() / channelCount;

    if (hasSelection())
    {
        const auto box = juce::Rectangle<float>::leftTopRightBottom (sampleToX (selStart), (float) area.getY(),
                                                                      sampleToX (selEnd), (float) area.getBottom());
        g.setColour (Colours::accent.withAlpha (0.16f));
        g.fillRect (box);
        g.setColour (Colours::accent.withAlpha (0.9f));
        g.fillRect (box.getX() - 1.0f, (float) area.getY(), 2.0f, (float) area.getHeight());
        g.fillRect (box.getRight() - 1.0f, (float) area.getY(), 2.0f, (float) area.getHeight());
        g.fillRect (box.getX(), 0.0f, 7.0f, 4.0f);
        g.fillRect (box.getRight() - 7.0f, 0.0f, 7.0f, 4.0f);
    }

    const double pixelsPerSample = 1.0 / juce::jmax (1.0e-9, samplesPerPixel);
    const auto audio = document.get();

    for (int c = 0; c < channelCount; ++c)
    {
        const auto lane = area.withY (area.getY() + c * laneHeight).withHeight (laneHeight).toFloat();
        const float middle = lane.getCentreY(), half = lane.getHeight() * 0.46f;

        // Level guides at 100%, 50% and zero.
        g.setColour (Colours::outline.withAlpha (0.55f));
        for (float level : { -1.0f, -0.5f, 0.5f, 1.0f })
            g.drawHorizontalLine ((int) (middle - half * level), 0.0f, (float) getWidth());
        g.setColour (Colours::outline);
        g.drawHorizontalLine ((int) middle, 0.0f, (float) getWidth());

        g.setColour (Colours::accent);

        if (pixelsPerSample >= 1.0)         // individual samples
        {
            juce::Path path;
            const int first = juce::jmax (0, (int) std::floor (viewStart) - 1);
            const int last = juce::jmin (audio->getNumSamples() - 1, (int) std::ceil (viewStart + viewLength) + 1);
            bool started = false;

            for (int i = first; i <= last; ++i)
            {
                const float x = sampleToX (i);
                const float y = middle - half * juce::jlimit (-1.0f, 1.0f, audio->getSample (c, i));

                if (! started) { path.startNewSubPath (x, y); started = true; }
                else           { path.lineTo (x, y); }

                if (pixelsPerSample >= 6.0)
                {
                    g.drawVerticalLine ((int) x, juce::jmin (y, middle), juce::jmax (y, middle));
                    g.fillEllipse (x - 3.0f, y - 3.0f, 6.0f, 6.0f);
                }
            }

            g.strokePath (path, juce::PathStrokeType (1.6f));
        }
        else
        {
            for (int x = 0; x < getWidth(); ++x)
            {
                const int from = (int) xToSample ((float) x);
                if (from >= document.length())
                    break;

                const auto range = peaksFor (c, from, (int) xToSample ((float) x + 1.0f));
                const float top = middle - half * juce::jlimit (-1.0f, 1.0f, range.getEnd());
                const float bottom = middle - half * juce::jlimit (-1.0f, 1.0f, range.getStart());
                g.drawVerticalLine (x, top, juce::jmax (bottom, top + 1.0f));
            }
        }

        if (c + 1 < channelCount)
        {
            g.setColour (Colours::outline);
            g.drawHorizontalLine ((int) lane.getBottom(), 0.0f, (float) getWidth());
        }
    }

    // Cursor (start of the selection).
    g.setColour (juce::Colours::white.withAlpha (0.9f));
    g.drawVerticalLine ((int) sampleToX (selStart), (float) area.getY(), (float) area.getBottom());

    if (playhead >= 0)
    {
        g.setColour (juce::Colour (0xffffc857));
        g.fillRect (sampleToX (playhead) - 1.0f, 0.0f, 2.0f, (float) area.getBottom());
    }
}

bool Waveform::nearEdge (float x, int sample) const
{
    return std::abs (sampleToX (sample) - x) <= (float) edgeGrab;
}

void Waveform::mouseMove (const juce::MouseEvent& e)
{
    const bool onEdge = hasSelection() && (nearEdge (e.position.x, selStart) || nearEdge (e.position.x, selEnd));
    setMouseCursor (onEdge ? juce::MouseCursor::LeftRightResizeCursor : juce::MouseCursor::NormalCursor);
}

void Waveform::mouseDown (const juce::MouseEvent& e)
{
    grabKeyboardFocus();

    if (document.isEmpty())
        return;

    const int sample = snapSample ((int) std::llround (xToSample (e.position.x)));

    if (hasSelection() && nearEdge (e.position.x, selStart))
        anchor = selEnd;                    // drag the left edge
    else if (hasSelection() && nearEdge (e.position.x, selEnd))
        anchor = selStart;                  // drag the right edge
    else if (e.mods.isShiftDown())          // extend from the far end
    {
        anchor = std::abs (sample - selStart) > std::abs (sample - selEnd) ? selStart : selEnd;
        setSelection (anchor, sample);
    }
    else
    {
        anchor = sample;
        setSelection (anchor, sample);
    }
}

void Waveform::mouseDrag (const juce::MouseEvent& e)
{
    if (! document.isEmpty())
        setSelection (anchor, snapSample ((int) std::llround (xToSample (juce::jlimit (0.0f, (float) getWidth(), e.position.x)))));
}

void Waveform::mouseDoubleClick (const juce::MouseEvent&)   { setSelection (0, document.length()); }

void Waveform::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    if (document.isEmpty())
        return;

    if (e.mods.isCommandDown())             // Ctrl + wheel: zoom around the mouse
    {
        const double amount = std::abs (wheel.deltaY);
        const double factor = std::pow (0.7, juce::jlimit (0.5, 3.0, amount * 8.0));
        zoom (wheel.deltaY > 0 ? factor : 1.0 / factor, (int) xToSample (e.position.x));
    }
    else
    {
        const float delta = std::abs (wheel.deltaX) > std::abs (wheel.deltaY) ? wheel.deltaX : wheel.deltaY;
        viewStart -= delta * viewLength * 0.4;
        limitView();
    }
}

// Left/Right move the cursor by one pixel's worth of audio, Ctrl + arrow by exactly one sample.
// Shift extends the selection. Home and End jump to the start and the end.
bool Waveform::keyPressed (const juce::KeyPress& key)
{
    if (document.isEmpty())
        return false;

    const int code = key.getKeyCode();
    const bool shift = key.getModifiers().isShiftDown();
    const int step = key.getModifiers().isCommandDown() ? 1 : juce::jmax (1, (int) (viewLength / juce::jmax (1, getWidth())));
    int target;

    if (code == juce::KeyPress::leftKey)        target = (shift ? (selEnd == anchor ? selStart : selEnd) : (hasSelection() ? selStart : selStart)) - step;
    else if (code == juce::KeyPress::rightKey)  target = (shift ? (selEnd == anchor ? selStart : selEnd) : (hasSelection() ? selEnd : selStart)) + step;
    else if (code == juce::KeyPress::homeKey)   target = 0;
    else if (code == juce::KeyPress::endKey)    target = document.length();
    else                                        return false;

    target = juce::jlimit (0, document.length(), target);

    if (shift)
    {
        if (! hasSelection())
            anchor = selStart;

        setSelection (anchor, target);
    }
    else
    {
        anchor = target;
        setSelection (target, target);
    }

    ensureVisible (target);
    return true;
}
}
