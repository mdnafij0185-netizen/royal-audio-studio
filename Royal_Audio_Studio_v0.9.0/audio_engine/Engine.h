#pragma once
#include <juce_audio_devices/juce_audio_devices.h>
#include <atomic>
#include "Document.h"

namespace ras
{
    // Playback and recording. The audio callback never allocates and never waits.
    class Engine : public juce::AudioIODeviceCallback
    {
    public:
        // Playback of [start, end) from a buffer that stays unchanged while playing.
        void play (BufferPtr, double bufferRate, int start, int end, bool loop);
        void pause()                    { playing = false; }
        void resume();
        void stop();
        bool isPlaying() const          { return playing; }
        bool isPaused() const           { return ! playing && paused(); }
        int position() const            { return (int) readPosition.load(); }
        void setLoop (bool shouldLoop)  { looping = shouldLoop; }
        void setVolume (float gain)     { volume = gain; }

        // Recording: mono, from the first active input.
        void startRecording();
        void stopRecording()            { recording = false; recordPaused = false; }
        void setRecordPaused (bool p)   { recordPaused = p; }
        bool isRecording() const        { return recording; }
        bool isRecordPaused() const     { return recordPaused; }
        bool hasOverflowed() const      { return overflow; }
        void drain (std::vector<float>& destination);   // call often from the message thread

        double deviceRate() const       { return outputRate; }
        float takeInputPeak()           { return inputPeak.exchange (0.0f); }
        float takeOutputPeak()          { return outputPeak.exchange (0.0f); }

        void audioDeviceAboutToStart (juce::AudioIODevice*) override;
        void audioDeviceStopped() override {}
        void audioDeviceIOCallbackWithContext (const float* const* input, int numInputs,
                                               float* const* output, int numOutputs, int numSamples,
                                               const juce::AudioIODeviceCallbackContext&) override;
        void prepare (double sampleRate);

    private:
        bool paused() const;

        juce::SpinLock lock;
        BufferPtr source;
        double sourceRate = 48000.0;
        int rangeStart = 0, rangeEnd = 0;

        std::atomic<double> readPosition { 0 }, outputRate { 48000.0 };
        std::atomic<bool> playing { false }, looping { false }, hasPosition { false };
        std::atomic<bool> recording { false }, recordPaused { false }, overflow { false };
        std::atomic<float> volume { 1.0f }, inputPeak { 0 }, outputPeak { 0 };

        juce::AbstractFifo fifo { 1 << 21 };        // about 40 seconds at 48 kHz
        std::vector<float> fifoData = std::vector<float> (1 << 21);
    };
}
