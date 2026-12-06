#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "Waveform.h"
#include "Strings.h"

namespace ras
{
    // Exact start, end and length of the selection, in time, samples or seconds.
    class SelectionBar : public juce::Component
    {
    public:
        explicit SelectionBar (Waveform&);

        std::function<void (TimeUnit)> onUnitChanged;
        std::function<void (bool)> onSnapChanged;

        void setUnit (TimeUnit);
        TimeUnit getUnit() const        { return unit; }
        void setSnap (bool);
        void update();                  // call when the selection or the audio changed
        void retranslate();
        void restyle();

        void paint (juce::Graphics&) override;
        void resized() override;

    private:
        void commit (int which);        // 0 start, 1 end, 2 length

        Waveform& waveform;
        TimeUnit unit = TimeUnit::time;
        juce::Label startLabel, endLabel, lengthLabel, rateLabel;
        juce::TextEditor startEdit, endEdit, lengthEdit;
        juce::ComboBox unitBox;
        juce::ToggleButton snap;
    };
}
