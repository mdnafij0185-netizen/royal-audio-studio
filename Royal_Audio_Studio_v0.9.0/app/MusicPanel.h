#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "Mixer.h"
#include "Strings.h"
#include "Theme.h"

namespace ras
{
    // Voice level, music tracks and ducking. Edits go straight into the MixSettings.
    class MusicPanel : public juce::Component
    {
    public:
        explicit MusicPanel (MixSettings&);
        ~MusicPanel() override;

        std::function<void()> onChanged, onAdd;
        std::function<void (int)> onRemove;

        void rebuild();             // after tracks were added, removed or loaded
        void retranslate();
        void resized() override;

    private:
        class Row;
        class Rows;

        MixSettings& mix;
        juce::Label voiceLabel, emptyLabel;
        juce::Slider voiceGain, duckAmount;
        juce::ToggleButton voiceMute, duck;
        juce::TextButton add;
        juce::Viewport viewport;
        std::unique_ptr<Rows> rows;

        void changed()  { if (onChanged) onChanged(); }
    };
}
