#include "Engine.h"

namespace ras
{
void Engine::play (BufferPtr buffer, double bufferRate, int start, int end, bool loop)
{
    const juce::SpinLock::ScopedLockType sl (lock);
    source = std::move (buffer);
    sourceRate = bufferRate;
    const int length = source != nullptr ? source->getNumSamples() : 0;
    rangeStart = juce::jlimit (0, length, start);
    rangeEnd = juce::jlimit (rangeStart, length, end);
    readPosition = rangeStart;
    looping = loop;
    hasPosition = true;
    playing = rangeEnd > rangeStart;
}

void Engine::resume()
{
    if (paused())
        playing = true;
}

bool Engine::paused() const     { return hasPosition; }

void Engine::stop()
{
    playing = false;
    hasPosition = false;
}

void Engine::startRecording()
{
    fifo.reset();
    overflow = false;
    recordPaused = false;
    recording = true;
}

void Engine::drain (std::vector<float>& destination)
{
    const auto scope = fifo.read (fifo.getNumReady());
    destination.insert (destination.end(), fifoData.begin() + scope.startIndex1,
                        fifoData.begin() + scope.startIndex1 + scope.blockSize1);
    destination.insert (destination.end(), fifoData.begin() + scope.startIndex2,
                        fifoData.begin() + scope.startIndex2 + scope.blockSize2);
}

void Engine::prepare (double sampleRate)    { outputRate = sampleRate; }

void Engine::audioDeviceAboutToStart (juce::AudioIODevice* device)    { prepare (device->getCurrentSampleRate()); }

void Engine::audioDeviceIOCallbackWithContext (const float* const* input, int numInputs,
                                               float* const* output, int numOutputs, int numSamples,
                                               const juce::AudioIODeviceCallbackContext&)
{
    for (int c = 0; c < numOutputs; ++c)
        if (output[c] != nullptr)
            juce::FloatVectorOperations::clear (output[c], numSamples);

    if (numInputs > 0 && input[0] != nullptr)
    {
        const auto range = juce::FloatVectorOperations::findMinAndMax (input[0], numSamples);
        const float peak = juce::jmax (-range.getStart(), range.getEnd());
        inputPeak = juce::jmax (inputPeak.load(), peak);

        if (recording && ! recordPaused)
        {
            if (fifo.getFreeSpace() < numSamples)
            {
                overflow = true;
            }
            else
            {
                const auto scope = fifo.write (numSamples);
                std::copy (input[0], input[0] + scope.blockSize1, fifoData.begin() + scope.startIndex1);
                std::copy (input[0] + scope.blockSize1, input[0] + scope.blockSize1 + scope.blockSize2,
                           fifoData.begin() + scope.startIndex2);
            }
        }
    }

    if (! playing)
        return;

    const juce::SpinLock::ScopedTryLockType sl (lock);

    if (! sl.isLocked() || source == nullptr || source->getNumChannels() == 0)
        return;

    const double step = sourceRate / outputRate.load();
    const float gain = volume;
    double position = readPosition;
    float peak = 0;

    for (int i = 0; i < numSamples; ++i)
    {
        if (position >= rangeEnd)
        {
            if (! looping)
            {
                playing = false;
                hasPosition = false;
                break;
            }

            position = rangeStart;
        }

        const int index = (int) position;
        const int next = juce::jmin (index + 1, rangeEnd - 1);
        const float frac = (float) (position - index);

        for (int c = 0; c < numOutputs; ++c)
            if (output[c] != nullptr)
            {
                const float* data = source->getReadPointer (juce::jmin (c, source->getNumChannels() - 1));
                const float value = gain * (data[index] + frac * (data[next] - data[index]));
                output[c][i] = value;
                peak = juce::jmax (peak, std::abs (value));
            }

        position += step;
    }

    readPosition = juce::jmin (position, (double) rangeEnd);
    outputPeak = juce::jmax (outputPeak.load(), peak);
}
}
