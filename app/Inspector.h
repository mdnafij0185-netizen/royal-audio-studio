#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "Processing.h"
#include "Mastering.h"
#include "Strings.h"
#include "Theme.h"

namespace ras
{
    enum class Effect { volume, eq, compressor, noise, match, deesser, limiter, loudness, silence, reverb, gate };

    // Sliders for the voice effects, each with Preview, Apply and Reset.
    class Inspector : public juce::Component
    {
    public:
        Inspector();
        ~Inspector() override;

        std::function<void (Effect, bool previewOnly)> onRun;
        std::function<void()> onLearnNoise;
        std::function<void()> onLoadReference, onCompare;

        float matchStrength() const;
        SilenceSettings silence() const;
        ReverbSettings reverb() const;
        GateSettings gateSettings() const;
        // Tone curves (dB per band, matchBands values) for the picture under the comparison text.
        void setSpectrum (const float* mine, const float* reference);
        std::function<juce::String()> loadUserPresets;                  // one preset per line: name|v1,v2,...
        std::function<void (const juce::String&)> storeUserPresets;
        DeEssSettings deEss() const;
        LimitSettings limiter() const;
        float loudnessTarget() const;
        juce::String referenceStartText() const;
        juce::String referenceEndText() const;
        void setMatchReport (const juce::String&);

        float gain() const;
        EqSettings eq() const;
        CompSettings comp() const;
        float noiseAmount() const;
        void retranslate();
        void reloadPresets();

        void paint (juce::Graphics&) override;
        void resized() override;

    private:
        class Content;
        juce::Viewport viewport;
        std::unique_ptr<Content> content;
    };
}
