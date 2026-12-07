#include "SelectionBar.h"

namespace ras
{
SelectionBar::SelectionBar (Waveform& w) : waveform (w)
{
    for (auto* l : { &startLabel, &endLabel, &lengthLabel, &rateLabel })
        addAndMakeVisible (l);

    int which = 0;
    for (auto* e : { &startEdit, &endEdit, &lengthEdit })
    {
        e->setMultiLine (false);
        e->setSelectAllWhenFocused (true);
        e->setJustification (juce::Justification::centredLeft);
        e->setFont (juce::Font (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), 14.0f, juce::Font::plain)));
        e->onReturnKey = [this, which] { commit (which); };
        e->onFocusLost = [this, which] { commit (which); };
        addAndMakeVisible (e);
        ++which;
    }

    unitBox.addItem ("-", 1);
    unitBox.addItem ("-", 2);
    unitBox.addItem ("-", 3);
    unitBox.setSelectedId (1, juce::dontSendNotification);
    unitBox.onChange = [this]
    {
        unit = (TimeUnit) (unitBox.getSelectedId() - 1);
        waveform.setTimeUnit (unit);
        update();

        if (onUnitChanged)
            onUnitChanged (unit);
    };
    addAndMakeVisible (unitBox);

    snap.setWantsKeyboardFocus (false);
    snap.onClick = [this]
    {
        waveform.setSnapToZero (snap.getToggleState());

        if (onSnapChanged)
            onSnapChanged (snap.getToggleState());
    };
    addAndMakeVisible (snap);
    restyle();
}

void SelectionBar::restyle()
{
    for (auto* l : { &startLabel, &endLabel, &lengthLabel, &rateLabel })
        l->setColour (juce::Label::textColourId, Colours::mutedText);

    for (auto* e : { &startEdit, &endEdit, &lengthEdit })
    {
        e->applyColourToAllText (Colours::text);
        e->setColour (juce::TextEditor::backgroundColourId, Colours::background);
        e->setColour (juce::TextEditor::outlineColourId, Colours::outline);
    }
}

void SelectionBar::retranslate()
{
    startLabel.setText (tr ("sel.start"), juce::dontSendNotification);
    endLabel.setText (tr ("sel.end"), juce::dontSendNotification);
    lengthLabel.setText (tr ("sel.length"), juce::dontSendNotification);
    snap.setButtonText (tr ("sel.snap"));
    snap.setTooltip (tr ("sel.snapTip"));
    unitBox.changeItemText (1, tr ("sel.unitTime"));
    unitBox.changeItemText (2, tr ("sel.unitSamples"));
    unitBox.changeItemText (3, tr ("sel.unitSeconds"));
    unitBox.setSelectedId ((int) unit + 1, juce::dontSendNotification);
    update();
}

void SelectionBar::setUnit (TimeUnit u)
{
    unit = u;
    unitBox.setSelectedId ((int) unit + 1, juce::dontSendNotification);
    waveform.setTimeUnit (unit);
    update();
}

void SelectionBar::setSnap (bool on)
{
    snap.setToggleState (on, juce::dontSendNotification);
    waveform.setSnapToZero (on);
}

void SelectionBar::update()
{
    const double rate = waveform.sampleRate();
    const bool hasAudio = waveform.totalLength() > 0;
    const int precision = 5;

    for (auto* e : { &startEdit, &endEdit, &lengthEdit })
        e->setEnabled (hasAudio);

    auto show = [&] (juce::TextEditor& e, juce::int64 value)
    {
        if (! e.hasKeyboardFocus (true))
            e.setText (hasAudio ? formatPosition (value, rate, unit, precision) : juce::String(), false);
    };

    show (startEdit, waveform.selectionStart());
    show (endEdit, waveform.selectionEnd());
    show (lengthEdit, waveform.selectionEnd() - waveform.selectionStart());
    rateLabel.setText (hasAudio ? juce::String (rate / 1000.0, 1) + " kHz" : juce::String(), juce::dontSendNotification);
}

void SelectionBar::commit (int which)
{
    const double rate = waveform.sampleRate();
    juce::TextEditor* editors[] = { &startEdit, &endEdit, &lengthEdit };
    juce::int64 value = 0;

    if (waveform.totalLength() == 0)
        return;

    if (! parsePosition (editors[which]->getText(), rate, unit, value))
    {
        update();       // not a valid position: put the old text back
        return;
    }

    const int total = waveform.totalLength();
    int start = waveform.selectionStart(), end = waveform.selectionEnd();
    const int v = (int) juce::jlimit<juce::int64> (0, total, value);

    if (which == 0)         { start = v; end = juce::jmax (end, start); }
    else if (which == 1)    { end = v; start = juce::jmin (start, end); }
    else                    { end = juce::jmin (total, start + v); }

    waveform.setSelection (start, end);
    update();
}

void SelectionBar::paint (juce::Graphics& g)
{
    g.fillAll (Colours::panel);
    g.setColour (Colours::outline);
    g.fillRect (0, 0, getWidth(), 1);
}

void SelectionBar::resized()
{
    auto a = getLocalBounds().reduced (8, 5);
    auto place = [&a] (juce::Label& label, juce::TextEditor& edit)
    {
        label.setBounds (a.removeFromLeft (juce::GlyphArrangement::getStringWidthInt (label.getFont(), label.getText()) + 12));
        edit.setBounds (a.removeFromLeft (112));
        a.removeFromLeft (10);
    };
    place (startLabel, startEdit);
    place (endLabel, endEdit);
    place (lengthLabel, lengthEdit);
    unitBox.setBounds (a.removeFromLeft (150));
    a.removeFromLeft (12);
    snap.setBounds (a.removeFromLeft (juce::jmax (60, a.getWidth() - 90)));
    rateLabel.setBounds (a.removeFromRight (74));
}
}
