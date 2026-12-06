#include "Inspector.h"
#include "VoiceMatch.h"

namespace ras
{
namespace
{
// Tone curves: your voice (accent colour) and the reference (white), centred on their own average.
class SpectrumView : public juce::Component
{
public:
    void set (const float* mine, const float* ref)
    {
        hasMine = mine != nullptr;
        hasRef = ref != nullptr;
        for (int i = 0; i < ras::matchBands; ++i)
        {
            a[i] = hasMine ? mine[i] : 0;
            b[i] = hasRef ? ref[i] : 0;
        }
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        g.setColour (ras::Colours::background);
        g.fillRoundedRectangle (r, 5.0f);
        g.setColour (ras::Colours::outline);
        g.drawRoundedRectangle (r.reduced (0.5f), 5.0f, 1.0f);
        r = r.reduced (6.0f, 8.0f);

        for (int i = -1; i <= 1; ++i)
            g.drawHorizontalLine ((int) (r.getCentreY() - i * r.getHeight() * 0.33f), r.getX(), r.getRight());

        auto draw = [&] (const float* v, juce::Colour colour)
        {
            float mean = 0;
            for (int k = 3; k <= 14; ++k) mean += v[k] / 12.0f;
            juce::Path path;
            for (int k = 0; k < ras::matchBands; ++k)
            {
                const float x = r.getX() + r.getWidth() * (float) k / (ras::matchBands - 1);
                const float db = juce::jlimit (-15.0f, 15.0f, v[k] - mean);
                const float y = r.getCentreY() - db / 15.0f * r.getHeight() * 0.5f;
                k == 0 ? path.startNewSubPath (x, y) : path.lineTo (x, y);
            }
            g.setColour (colour);
            g.strokePath (path.createPathWithRoundedCorners (6.0f), juce::PathStrokeType (2.0f));
        };

        if (hasRef)  draw (b, juce::Colours::white.withAlpha (0.85f));
        if (hasMine) draw (a, ras::Colours::accent);
        g.setColour (ras::Colours::mutedText);
        g.setFont (juce::Font (juce::FontOptions (11.0f)));
        g.drawText ("100 Hz", getLocalBounds().reduced (6, 2), juce::Justification::bottomLeft);
        g.drawText ("10 kHz", getLocalBounds().reduced (6, 2), juce::Justification::bottomRight);
    }

private:
    float a[ras::matchBands] = {}, b[ras::matchBands] = {};
    bool hasMine = false, hasRef = false;
};
}

class Inspector::Content : public juce::Component
{
public:
    struct Control { const char* key; juce::Label label; juce::Slider slider; double initial; };

    struct Section
    {
        const char* titleKey;
        juce::Label title;
        juce::OwnedArray<Control> controls;
        juce::TextButton preview, apply, reset;
    };

    explicit Content (Inspector& o) : owner (o)
    {
        auto& volume = addSection ("fx.volume", Effect::volume);
        addControl (volume, "fx.gain", -24, 24, 0.5, 0, " dB");

        auto& equaliser = addSection ("fx.eq", Effect::eq);
        addAndMakeVisible (lowCut);
        for (auto* key : { "fx.bass", "fx.mid", "fx.presence", "fx.treble" })
            addControl (equaliser, key, -12, 12, 0.5, 0, " dB");

        auto& compressor = addSection ("fx.comp", Effect::compressor);
        addControl (compressor, "fx.threshold", -48, 0, 1, -18, " dB");
        addControl (compressor, "fx.ratio", 1, 12, 0.1, 3, " : 1");
        addControl (compressor, "fx.attack", 1, 100, 1, 10, " ms");
        addControl (compressor, "fx.release", 20, 600, 5, 120, " ms");
        addControl (compressor, "fx.makeup", 0, 18, 0.5, 3, " dB");

        auto& noise = addSection ("fx.noise", Effect::noise);
        addControl (noise, "fx.amount", 0, 100, 1, 50, " %");
        auto& match = addSection ("fx.match", Effect::match);
        addControl (match, "fx.strength", 0, 100, 1, 70, " %");
        for (auto* b : { &loadRef, &compare })
        {
            addAndMakeVisible (b);
            b->setWantsKeyboardFocus (false);
        }
        loadRef.onClick = [this] { if (owner.onLoadReference) owner.onLoadReference(); };
        compare.onClick = [this] { if (owner.onCompare) owner.onCompare(); };
        for (auto* e : { &refStart, &refEnd })
        {
            e->setInputRestrictions (12, "0123456789.:");
            addAndMakeVisible (e);
        }
        for (auto* l : { &refStartLabel, &refEndLabel })
        {
            addAndMakeVisible (l);
            l->setColour (juce::Label::textColourId, Colours::mutedText);
            l->setFont (juce::Font (juce::FontOptions (13.0f)));
        }
        addAndMakeVisible (spectrum);
        addAndMakeVisible (report);
        report.setColour (juce::Label::textColourId, Colours::text);
        report.setFont (juce::Font (juce::FontOptions (13.0f)));
        report.setJustificationType (juce::Justification::topLeft);
        report.setMinimumHorizontalScale (1.0f);

        auto& deess = addSection ("fx.deess", Effect::deesser);
        addControl (deess, "fx.deessAmount", 0, 100, 1, 50, " %");
        addControl (deess, "fx.deessFreq", 4000, 10000, 100, 6000, " Hz");

        auto& limiter = addSection ("fx.limiter", Effect::limiter);
        addControl (limiter, "fx.ceiling", -12, 0, 0.1, -1, " dB");
        addControl (limiter, "fx.limRelease", 20, 500, 5, 100, " ms");

        auto& loudness = addSection ("fx.loudness", Effect::loudness);
        addControl (loudness, "fx.target", -24, -9, 0.5, -14, " LUFS");
        addControl (loudness, "fx.peakCeiling", -6, 0, 0.1, -1, " dB");

        auto& silence = addSection ("fx.silence", Effect::silence);
        addControl (silence, "fx.silThreshold", -60, -20, 1, -45, " dB");
        addControl (silence, "fx.silPause", 200, 2000, 50, 600, " ms");
        addControl (silence, "fx.silKeep", 100, 800, 50, 300, " ms");

        auto& reverbSection = addSection ("fx.reverb", Effect::reverb);
        addControl (reverbSection, "fx.revRoom", 0, 100, 1, 30, " %");
        addControl (reverbSection, "fx.revDamp", 0, 100, 1, 50, " %");
        addControl (reverbSection, "fx.revWet", 0, 100, 1, 15, " %");

        auto& gateSection = addSection ("fx.gate", Effect::gate);
        addControl (gateSection, "fx.gateThreshold", -70, -20, 1, -50, " dB");
        addControl (gateSection, "fx.gateReduction", 3, 40, 1, 18, " dB");
        addControl (gateSection, "fx.gateRelease", 30, 600, 10, 150, " ms");

        for (auto* b : { &savePreset, &deletePreset })
        {
            addAndMakeVisible (b);
            b->setWantsKeyboardFocus (false);
        }
        savePreset.onClick = [this] { askPresetName(); };
        deletePreset.onClick = [this] { deleteCurrentPreset(); };

        addAndMakeVisible (learn);
        learn.setWantsKeyboardFocus (false);
        learn.onClick = [this] { if (owner.onLearnNoise) owner.onLearnNoise(); };

        for (auto* label : { &hint, &noiseHint, &loudHint })
        {
            addAndMakeVisible (label);
            label->setColour (juce::Label::textColourId, Colours::mutedText);
            label->setFont (juce::Font (juce::FontOptions (13.0f)));
            label->setJustificationType (juce::Justification::topLeft);
        }

        addAndMakeVisible (lowCut);
        addAndMakeVisible (presetBox);
        presetBox.onChange = [this]
        {
            const int id = presetBox.getSelectedId();
            if (id >= 100)  applyUserPreset (id - 100);
            else            applyPreset (id - 2);
        };
        retranslate();
    }

    //==========================================================================
    // User presets: every slider (in order) plus the low-cut switch.
    std::vector<std::pair<juce::String, std::vector<double>>> userPresets;

    void loadPresetsFromSettings()
    {
        userPresets.clear();
        if (! owner.loadUserPresets)
            return;

        for (const auto& line : juce::StringArray::fromLines (owner.loadUserPresets()))
        {
            const auto name = line.upToFirstOccurrenceOf ("|", false, false);
            if (name.isEmpty() || ! line.contains ("|"))
                continue;

            std::vector<double> values;
            for (const auto& v : juce::StringArray::fromTokens (line.fromFirstOccurrenceOf ("|", false, false), ",", ""))
                values.push_back (v.getDoubleValue());
            userPresets.emplace_back (name, values);
        }
    }

    void storePresets()
    {
        juce::StringArray lines;
        for (const auto& p : userPresets)
        {
            juce::StringArray values;
            for (double v : p.second) values.add (juce::String (v));
            lines.add (p.first + "|" + values.joinIntoString (","));
        }
        if (owner.storeUserPresets)
            owner.storeUserPresets (lines.joinIntoString ("\n"));
    }

    void fillPresetBox (int select)
    {
        presetBox.clear (juce::dontSendNotification);
        presetBox.addItem (tr ("preset.none"), 1);
        int id = 2;
        for (auto* key : { "preset.clean", "preset.warm", "preset.bright", "preset.deep", "preset.youtube", "preset.full" })
            presetBox.addItem (tr (key), id++);
        if (! userPresets.empty())
            presetBox.addSeparator();
        for (size_t i = 0; i < userPresets.size(); ++i)
            presetBox.addItem (userPresets[i].first, 100 + (int) i);
        presetBox.setSelectedId (select, juce::dontSendNotification);
    }

    void askPresetName()
    {
        auto* w = new juce::AlertWindow (tr ("preset.save"), tr ("preset.name"), juce::MessageBoxIconType::QuestionIcon, this);
        w->addTextEditor ("name", "", "");
        w->addButton ("OK", 1, juce::KeyPress (juce::KeyPress::returnKey));
        w->addButton (tr ("preset.cancel"), 0, juce::KeyPress (juce::KeyPress::escapeKey));
        w->enterModalState (true, juce::ModalCallbackFunction::create ([this, w, safe = juce::Component::SafePointer<Content> (this)] (int result)
        {
            if (safe == nullptr || result != 1)
                return;

            const auto name = w->getTextEditorContents ("name").trim().replaceCharacter ('|', ' ').replaceCharacter ('\n', ' ');
            if (name.isEmpty())
                return;

            std::vector<double> values;
            for (auto* s : sections)
                for (auto* c : s->controls)
                    values.push_back (c->slider.getValue());
            values.push_back (lowCut.getToggleState() ? 1.0 : 0.0);

            int index = -1;
            for (size_t i = 0; i < userPresets.size(); ++i)
                if (userPresets[i].first == name) index = (int) i;

            if (index < 0) { userPresets.emplace_back (name, values); index = (int) userPresets.size() - 1; }
            else           { userPresets[(size_t) index].second = values; }

            storePresets();
            fillPresetBox (100 + index);
        }), true);
    }

    void deleteCurrentPreset()
    {
        const int id = presetBox.getSelectedId();
        if (id < 100 || id - 100 >= (int) userPresets.size())
            return;

        userPresets.erase (userPresets.begin() + (id - 100));
        storePresets();
        fillPresetBox (1);
    }

    void applyUserPreset (int index)
    {
        if (index < 0 || index >= (int) userPresets.size())
            return;

        const auto& values = userPresets[(size_t) index].second;
        size_t k = 0;
        for (auto* s : sections)
            for (auto* c : s->controls)
                if (k < values.size())
                    c->slider.setValue (values[k++]);

        if (k < values.size())
            lowCut.setToggleState (values[k] > 0.5, juce::dontSendNotification);
    }

    // Built-in voice presets: sets the sliders only; the user still previews and applies.
    void applyPreset (int index)
    {
        struct Preset { bool lowCut; double eq[4]; double comp[5]; double noise; };
        static const Preset presets[] = {
            { true,  { 0, 0, 1, 0.5 },   { -18, 2.5, 10, 120, 2 }, 40 },    // clean
            { true,  { 3, 0, -1, -1 },   { -20, 3, 15, 150, 3 },   30 },    // warm
            { true,  { 0, -1, 3, 3 },    { -18, 3, 8, 100, 3 },    35 },    // bright
            { false, { 4, 1, -1, -2 },   { -20, 3, 12, 150, 3 },   30 },    // deep
            { true,  { 2, -1, 3, 2 },    { -22, 4, 8, 100, 5 },    40 },    // youtube
            { true,  { 5, 2, 1, 0 },     { -20, 3, 12, 140, 4 },   35 } };  // fuller

        if (index < 0 || index >= (int) std::size (presets))
            return;

        const auto& p = presets[index];
        lowCut.setToggleState (p.lowCut, juce::dontSendNotification);

        for (int i = 0; i < 4; ++i)
            sections[1]->controls[i]->slider.setValue (p.eq[i]);

        for (int i = 0; i < 5; ++i)
            sections[2]->controls[i]->slider.setValue (p.comp[i]);

        sections[3]->controls[0]->slider.setValue (p.noise);
    }

    void retranslate()
    {
        for (auto* s : sections)
        {
            s->title.setText (tr (s->titleKey), juce::dontSendNotification);
            s->preview.setButtonText (tr ("fx.preview"));
            s->apply.setButtonText (tr ("fx.apply"));
            s->reset.setButtonText (tr ("fx.reset"));

            for (auto* c : s->controls)
                c->label.setText (tr (c->key), juce::dontSendNotification);
        }

        loadRef.setButtonText (tr ("vm.load"));
        compare.setButtonText (tr ("vm.compare"));
        refStartLabel.setText (tr ("vm.from"), juce::dontSendNotification);
        refEndLabel.setText (tr ("vm.to"), juce::dontSendNotification);
        refStart.setTooltip (tr ("vm.rangeTip"));
        refEnd.setTooltip (tr ("vm.rangeTip"));
        if (report.getText().isEmpty())
            report.setText (tr ("vm.hint"), juce::dontSendNotification);
        loudHint.setText (tr ("fx.loudHint"), juce::dontSendNotification);
        lowCut.setButtonText (tr ("fx.lowCut"));
        learn.setButtonText (tr ("cmd.learn"));
        hint.setText (tr ("fx.hint"), juce::dontSendNotification);
        savePreset.setButtonText (tr ("preset.save"));
        deletePreset.setButtonText (tr ("preset.delete"));
        loadPresetsFromSettings();
        fillPresetBox (1);
        noiseHint.setText (tr ("fx.noiseHint"), juce::dontSendNotification);
    }

    float value (int section, int control) const
    {
        return (float) sections[section]->controls[control]->slider.getValue();
    }

    int layout (int width)
    {
        int y = 6;
        auto row = [&] (juce::Component& c, int height) { c.setBounds (8, y, width - 16, height); y += height; };

        row (hint, 42);
        row (presetBox, 28);
        y += 4;
        {
            const int half = (width - 16) / 2;
            savePreset.setBounds (8, y, half - 3, 26);
            deletePreset.setBounds (8 + half, y, width - 16 - half, 26);
            y += 26;
        }
        y += 4;

        for (int i = 0; i < sections.size(); ++i)
        {
            auto* s = sections[i];
            y += 6;
            row (s->title, 26);

            if (i == 1)
                row (lowCut, 24);

            if (i == 4)
            {
                const int half = (width - 16) / 2;
                loadRef.setBounds (8, y, half - 3, 28);
                compare.setBounds (8 + half, y, width - 16 - half, 28);
                y += 34;
                refStartLabel.setBounds (8, y, 44, 24);
                refStart.setBounds (52, y, 60, 24);
                refEndLabel.setBounds (122, y, 44, 24);
                refEnd.setBounds (166, y, 60, 24);
                y += 30;
                row (report, 150);
                row (spectrum, 100);
                y += 4;
            }

            if (i == 7)
            {
                row (loudHint, 34);
            }

            if (i == 3)
            {
                row (noiseHint, 62);
                row (learn, 28);
                y += 4;
            }

            for (auto* c : s->controls)
            {
                row (c->label, 18);
                row (c->slider, 24);
            }

            y += 4;
            const int third = (width - 16) / 3;
            s->preview.setBounds (8, y, third - 3, 28);
            s->apply.setBounds (8 + third, y, third - 3, 28);
            s->reset.setBounds (8 + 2 * third, y, width - 16 - 2 * third, 28);
            y += 36;
        }

        return y;
    }

    void paint (juce::Graphics& g) override
    {
        g.setColour (Colours::outline);
        for (auto* s : sections)
            g.fillRect (8, s->title.getY() - 4, getWidth() - 16, 1);
    }

    juce::ToggleButton lowCut;
    SpectrumView spectrum;
    juce::Label report;
    juce::TextEditor refStart, refEnd;

private:
    Section& addSection (const char* key, Effect effect)
    {
        auto* s = sections.add (new Section());
        s->titleKey = key;
        s->title.setColour (juce::Label::textColourId, Colours::accent);
        s->title.setFont (juce::Font (juce::FontOptions (16.0f)));
        addAndMakeVisible (s->title);

        for (auto* b : { &s->preview, &s->apply, &s->reset })
        {
            addAndMakeVisible (b);
            b->setWantsKeyboardFocus (false);
        }

        s->preview.onClick = [this, effect] { if (owner.onRun) owner.onRun (effect, true); };
        s->apply.onClick = [this, effect] { if (owner.onRun) owner.onRun (effect, false); };
        s->reset.onClick = [this, s, effect]
        {
            for (auto* c : s->controls)
                c->slider.setValue (c->initial);

            if (effect == Effect::eq)
                lowCut.setToggleState (false, juce::dontSendNotification);
        };

        return *s;
    }

    void addControl (Section& s, const char* key, double low, double high, double step, double initial, const char* unit)
    {
        auto* c = s.controls.add (new Control());
        c->key = key;
        c->initial = initial;
        c->label.setFont (juce::Font (juce::FontOptions (13.0f)));
        c->slider.setSliderStyle (juce::Slider::LinearHorizontal);
        c->slider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 68, 20);
        c->slider.setRange (low, high, step);
        c->slider.setValue (initial);
        c->slider.setTextValueSuffix (unit);
        c->slider.setDoubleClickReturnValue (true, initial);
        c->slider.setScrollWheelEnabled (false);       // the wheel scrolls the panel
        addAndMakeVisible (c->label);
        addAndMakeVisible (c->slider);
    }

    Inspector& owner;
    juce::OwnedArray<Section> sections;
    juce::TextButton learn;
    juce::Label hint, noiseHint, loudHint, refStartLabel, refEndLabel;
    juce::ComboBox presetBox;
    juce::TextButton savePreset, deletePreset;
    juce::TextButton loadRef, compare;
};

Inspector::Inspector() : content (std::make_unique<Content> (*this))
{
    viewport.setViewedComponent (content.get(), false);
    viewport.setScrollBarsShown (true, false);
    addAndMakeVisible (viewport);
}

Inspector::~Inspector() = default;

float Inspector::gain() const           { return content->value (0, 0); }
float Inspector::noiseAmount() const    { return content->value (3, 0) / 100.0f; }
DeEssSettings Inspector::deEss() const      { return { content->value (5, 0), content->value (5, 1) }; }
LimitSettings Inspector::limiter() const    { return { content->value (6, 0), content->value (6, 1) }; }
float Inspector::loudnessTarget() const     { return content->value (7, 0); }
GateSettings Inspector::gateSettings() const { return { content->value (10, 0), content->value (10, 1), content->value (10, 2) }; }
void Inspector::setSpectrum (const float* mine, const float* ref)    { content->spectrum.set (mine, ref); }
ReverbSettings Inspector::reverb() const    { return { content->value (9, 0), content->value (9, 1), content->value (9, 2) }; }
SilenceSettings Inspector::silence() const    { return { content->value (8, 0), content->value (8, 1), content->value (8, 2) }; }
float Inspector::matchStrength() const  { return content->value (4, 0) / 100.0f; }
juce::String Inspector::referenceStartText() const  { return content->refStart.getText(); }
juce::String Inspector::referenceEndText() const    { return content->refEnd.getText(); }
void Inspector::setMatchReport (const juce::String& t)  { content->report.setText (t, juce::dontSendNotification); }
void Inspector::reloadPresets()  { content->loadPresetsFromSettings(); content->fillPresetBox (1); }
void Inspector::retranslate()           { content->retranslate(); repaint(); }

EqSettings Inspector::eq() const
{
    return { content->lowCut.getToggleState(), content->value (1, 0), content->value (1, 1),
             content->value (1, 2), content->value (1, 3) };
}

CompSettings Inspector::comp() const
{
    return { content->value (2, 0), content->value (2, 1), content->value (2, 2),
             content->value (2, 3), content->value (2, 4) };
}

void Inspector::paint (juce::Graphics& g)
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
    g.drawText (tr ("panel.right"), head.withTrimmedLeft (24), juce::Justification::centredLeft);
}

void Inspector::resized()
{
    viewport.setBounds (getLocalBounds().withTrimmedTop (28));
    const int width = juce::jmax (150, viewport.getWidth() - viewport.getScrollBarThickness());
    content->setSize (width, content->layout (width));
}
}
