#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <deque>

namespace ras
{
    using Buffer = juce::AudioBuffer<float>;
    using BufferPtr = std::shared_ptr<const Buffer>;

    Buffer copyRange (const Buffer&, int start, int length);
    Buffer withChannels (const Buffer&, int channels);

    // The audio being edited. A buffer is never changed after it is published, so the
    // audio thread and background workers can read it safely. Undo keeps only the
    // part each edit removed. The imported file on disk is never touched.
    class Document
    {
    public:
        Document();

        BufferPtr get() const           { return audio; }
        double getRate() const          { return rate; }
        int length() const              { return audio->getNumSamples(); }
        int channels() const            { return audio->getNumChannels(); }
        bool isEmpty() const            { return length() == 0; }
        juce::uint64 revision() const   { return version; }

        void reset (Buffer, double sampleRate);     // new document, history cleared
        void replace (int start, int removeLength, const Buffer& insert);

        bool canUndo() const            { return ! undos.empty(); }
        bool canRedo() const            { return ! redos.empty(); }
        void undo()                     { step (undos, redos); }
        void redo()                     { step (redos, undos); }

    private:
        struct Change { int start; int insertedLength; Buffer removed; };

        Change apply (int start, int removeLength, const Buffer& insert);
        void step (std::deque<Change>& from, std::deque<Change>& to);
        void trimHistory();

        BufferPtr audio;
        double rate = 48000.0;
        juce::uint64 version = 0;
        std::deque<Change> undos, redos;
    };
}
