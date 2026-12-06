#include "MusicPanel.h"

namespace ras
{
namespace
{
    constexpr int rowHeight = 30;

    void styleSlider (juce::Slider& s, double low, double high, double step, double value, const char* unit, int box = 64)
    {
        s.setSliderStyle (juce::Slider::LinearHorizontal);
        s.setTextBoxStyle (juce::Slider::TextBoxRight, false, box, 22);
        s.setRange (low, high, step);
        s.setValue (value, juce::dontSendNotification);
        s.setTextValueSuffix (unit);
        s.setScrollWheelEnabled (false);
        s.setWantsKeyboardFocus (false);
    }
}

class MusicPanel::Row : public juce::Component
{
public:
    Row (MusicPanel& o, int i) : owner (o), index (i)
    {
        auto& t = owner.mix.tracks[(size_t) index];

        name.setText (t.name, juce::dontSendNotification);
        name.setTooltip (t.file.getFullPathName());
        addAndMakeVisible (name);

        styleSlider (gain, -40, 6, 0.5, t.gainDb, " dB");
        gain.setDoubleClickReturnValue (true, -14.0);
        gain.onValueChange = [this] { track().gainDb = (float) gain.getValue(); owner.changed(); };
        addAndMakeVisible (gain);

        styleSlider (start, 0, 3600, 0.1, t.startSeconds, " s", 72);
        start.setDoubleClickReturnValue (true, 0.0);
        start.onValueChange = [this] { track().startSeconds = start.getValue(); owner.changed(); };
        addAndMakeVisible (start);

        for (auto* b : { &loop, &mute })
        {
            b->setWantsKeyboardFocus (false);
            addAndMakeVisible (b);
        }

        loop.setToggleState (t.loop, juce::dontSendNotification);
        loop.onClick = [this] { track().loop = loop.getToggleState(); owner.changed(); };
        mute.setToggleState (t.mute, juce::dontSendNotification);
        mute.onClick = [this] { track().mute = mute.getToggleState(); owner.changed(); };

        remove.setWantsKeyboardFocus (false);
        remove.onClick = [safe = juce::Component::SafePointer<MusicPanel> (&owner), i = index]
        {
            // The row is deleted by this call, so let the click finish first.
            juce::MessageManager::callAsync ([safe, i]
            {
                if (safe != nullptr && safe->onRemove)
                    safe->onRemove (i);
            });
        };
        addAndMakeVisible (remove);

        loop.setButtonText (tr ("mix.loop"));
        mute.setButtonText (tr ("mix.mute"));
        remove.setButtonText (tr ("mix.remove"));
        start.setTooltip (tr ("mix.start"));
        gain.setTooltip (tr ("fx.volume"));
    }

    void resized() override
    {
        auto a = getLocalBounds().reduced (0, 2);
        remove.setBounds (a.removeFromRight (74).reduced (2, 0));
        mute.setBounds (a.removeFromRight (74));
        loop.setBounds (a.removeFromRight (70));
        start.setBounds (a.removeFromRight (200));
        gain.setBounds (a.removeFromRight (210));
        name.setBounds (a);
    }

private:
    MusicTrack& track()     { return owner.mix.tracks[(size_t) index]; }

    MusicPanel& owner;
    int index;
    juce::Label name;
    juce::Slider gain, start;
    juce::ToggleButton loop, mute;
    juce::TextButton remove;
};

class MusicPanel::Rows : public juce::Component
{
public:
    juce::OwnedArray<Row> list;

    void resized() override
    {
        for (int i = 0; i < list.size(); ++i)
            list[i]->setBounds (0, i * rowHeight, getWidth(), rowHeight);
    }
};

MusicPanel::MusicPanel (MixSettings& m) : mix (m), rows (std::make_unique<Rows>())
{
    addAndMakeVisible (voiceLabel);
    styleSlider (voiceGain, -24, 12, 0.5, mix.voiceGainDb, " dB");
    voiceGain.setDoubleClickReturnValue (true, 0.0);
    voiceGain.onValueChange = [this] { mix.voiceGainDb = (float) voiceGain.getValue(); changed(); };
    addAndMakeVisible (voiceGain);

    voiceMute.setWantsKeyboardFocus (false);
    voiceMute.onClick = [this] { mix.voiceMute = voiceMute.getToggleState(); changed(); };
    addAndMakeVisible (voiceMute);

    duck.setWantsKeyboardFocus (false);
    duck.onClick = [this] { mix.duck.enabled = duck.getToggleState(); changed(); };
    addAndMakeVisible (duck);

    styleSlider (duckAmount, -30, -3, 1, mix.duck.amountDb, " dB");
    duckAmount.setDoubleClickReturnValue (true, -12.0);
    duckAmount.onValueChange = [this] { mix.duck.amountDb = (float) duckAmount.getValue(); changed(); };
    addAndMakeVisible (duckAmount);

    add.setWantsKeyboardFocus (false);
    add.onClick = [this] { if (onAdd) onAdd(); };
    addAndMakeVisible (add);

    emptyLabel.setColour (juce::Label::textColourId, Colours::mutedText);
    addAndMakeVisible (emptyLabel);

    viewport.setViewedComponent (rows.get(), false);
    viewport.setScrollBarsShown (true, true);
    addAndMakeVisible (viewport);

    rebuild();
}

MusicPanel::~MusicPanel()   { viewport.setViewedComponent (nullptr, false); }

void MusicPanel::retranslate()
{
    voiceLabel.setText (tr ("mix.voice"), juce::dontSendNotification);
    voiceMute.setButtonText (tr ("mix.mute"));
    duck.setButtonText (tr ("mix.duck"));
    duckAmount.setTooltip (tr ("mix.duckAmount"));
    add.setButtonText (tr ("cmd.addMusic"));
    emptyLabel.setText (tr ("mix.empty"), juce::dontSendNotification);
    rebuild();
}

void MusicPanel::rebuild()
{
    voiceGain.setValue (mix.voiceGainDb, juce::dontSendNotification);
    voiceMute.setToggleState (mix.voiceMute, juce::dontSendNotification);
    duck.setToggleState (mix.duck.enabled, juce::dontSendNotification);
    duckAmount.setValue (mix.duck.amountDb, juce::dontSendNotification);

    rows->list.clear();
    for (int i = 0; i < (int) mix.tracks.size(); ++i)
    {
        auto* row = rows->list.add (new Row (*this, i));
        rows->addAndMakeVisible (row);
    }

    emptyLabel.setVisible (mix.tracks.empty());
    resized();
}

void MusicPanel::resized()
{
    auto a = getLocalBounds();
    auto top = a.removeFromTop (30);
    voiceLabel.setBounds (top.removeFromLeft (70));
    voiceGain.setBounds (top.removeFromLeft (230));
    voiceMute.setBounds (top.removeFromLeft (80));
    add.setBounds (top.removeFromRight (190).reduced (0, 2));

    auto second = a.removeFromTop (30);
    duck.setBounds (second.removeFromLeft (330));
    duckAmount.setBounds (second.removeFromLeft (230));

    viewport.setBounds (a);
    emptyLabel.setBounds (a.reduced (4, 0).withHeight (26));
    rows->setSize (juce::jmax (700, viewport.getMaximumVisibleWidth()), juce::jmax (1, (int) mix.tracks.size()) * rowHeight);
    rows->resized();        // the size may be unchanged while the rows are new
}
}
