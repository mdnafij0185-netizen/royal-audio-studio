#include "Document.h"

namespace ras
{
Buffer copyRange (const Buffer& source, int start, int length)
{
    start = juce::jlimit (0, source.getNumSamples(), start);
    length = juce::jlimit (0, source.getNumSamples() - start, length);

    Buffer out (source.getNumChannels(), length);
    for (int c = 0; c < out.getNumChannels(); ++c)
        if (length > 0)
            out.copyFrom (c, 0, source, c, start, length);

    return out;
}

Buffer withChannels (const Buffer& source, int channels)
{
    if (source.getNumChannels() == channels || source.getNumChannels() == 0)
        return source;

    Buffer out (channels, source.getNumSamples());
    out.clear();

    if (source.getNumSamples() == 0)
        return out;

    if (channels == 1)      // average all channels
    {
        for (int c = 0; c < source.getNumChannels(); ++c)
            out.addFrom (0, 0, source, c, 0, source.getNumSamples(), 1.0f / (float) source.getNumChannels());
    }
    else
    {
        for (int c = 0; c < channels; ++c)
            out.copyFrom (c, 0, source, juce::jmin (c, source.getNumChannels() - 1), 0, source.getNumSamples());
    }

    return out;
}

Document::Document() : audio (std::make_shared<Buffer> (1, 0)) {}

void Document::reset (Buffer newAudio, double sampleRate)
{
    audio = std::make_shared<Buffer> (std::move (newAudio));
    rate = sampleRate;
    undos.clear();
    redos.clear();
    ++version;
}

Document::Change Document::apply (int start, int removeLength, const Buffer& insert)
{
    const auto& old = *audio;
    start = juce::jlimit (0, old.getNumSamples(), start);
    removeLength = juce::jlimit (0, old.getNumSamples() - start, removeLength);

    const auto added = withChannels (insert, old.getNumChannels());
    const int addedLength = added.getNumSamples();
    const int tail = old.getNumSamples() - start - removeLength;

    auto next = std::make_shared<Buffer> (old.getNumChannels(), start + addedLength + tail);

    for (int c = 0; c < old.getNumChannels(); ++c)
    {
        if (start > 0)        next->copyFrom (c, 0, old, c, 0, start);
        if (addedLength > 0)  next->copyFrom (c, start, added, c, 0, addedLength);
        if (tail > 0)         next->copyFrom (c, start + addedLength, old, c, start + removeLength, tail);
    }

    Change inverse { start, addedLength, copyRange (old, start, removeLength) };
    audio = std::move (next);
    ++version;
    return inverse;
}

void Document::replace (int start, int removeLength, const Buffer& insert)
{
    undos.push_back (apply (start, removeLength, insert));
    redos.clear();
    trimHistory();
}

void Document::step (std::deque<Change>& from, std::deque<Change>& to)
{
    if (from.empty())
        return;

    const auto change = std::move (from.back());
    from.pop_back();
    to.push_back (apply (change.start, change.insertedLength, change.removed));
}

void Document::trimHistory()
{
    // Keep undo memory below about 800 MB, always allowing at least one step.
    constexpr juce::int64 limit = 200 * 1000 * 1000;    // float values
    juce::int64 total = 0;

    for (const auto& c : undos)
        total += (juce::int64) c.removed.getNumSamples() * c.removed.getNumChannels();

    while (undos.size() > 1 && (total > limit || undos.size() > 100))
    {
        total -= (juce::int64) undos.front().removed.getNumSamples() * undos.front().removed.getNumChannels();
        undos.pop_front();
    }
}
}
