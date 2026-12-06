#include "AudioFiles.h"
#include "Processing.h"
#include "ras_mp3.h"

namespace ras
{
juce::String importWildcard()
{
    juce::AudioFormatManager formats;
    formats.registerBasicFormats();
    return formats.getWildcardForAllFormats();
}

LoadResult loadAudio (const juce::File& file)
{
    LoadResult result;

    if (! file.existsAsFile())
    {
        result.errorKey = "error.missing";
        return result;
    }

    juce::AudioFormatManager formats;
    formats.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (file));

    if (reader == nullptr || reader->sampleRate <= 0 || reader->lengthInSamples <= 0 || reader->numChannels == 0)
    {
        result.errorKey = "error.format";
        return result;
    }

    if ((double) reader->lengthInSamples / reader->sampleRate > maxMinutes * 60.0)
    {
        result.errorKey = "error.tooLong";
        return result;
    }

    try
    {
        const int channels = juce::jmin (2, (int) reader->numChannels);
        result.audio.setSize (channels, (int) reader->lengthInSamples);

        if (! reader->read (&result.audio, 0, result.audio.getNumSamples(), 0, true, channels > 1))
            result.errorKey = "error.format";
        else
            result.rate = reader->sampleRate;
    }
    catch (const std::bad_alloc&)
    {
        result.errorKey = "error.memory";
    }

    return result;
}

bool writeAudio (const juce::File& file, const Buffer& audio, double rate, int bits)
{
    juce::WavAudioFormat wav;
    juce::FlacAudioFormat flac;
    const bool isFlac = file.hasFileExtension ("flac");
    juce::AudioFormat& format = isFlac ? static_cast<juce::AudioFormat&> (flac) : wav;

    auto options = juce::AudioFormatWriterOptions{}
                       .withSampleRate (rate)
                       .withNumChannels (audio.getNumChannels())
                       .withBitsPerSample (isFlac ? juce::jmin (bits, 24) : bits);

    if (! isFlac && bits == 32)
        options = options.withSampleFormat (juce::AudioFormatWriterOptions::SampleFormat::floatingPoint);

    juce::TemporaryFile temp (file);
    {
        std::unique_ptr<juce::OutputStream> stream = temp.getFile().createOutputStream();
        if (stream == nullptr)
            return false;

        auto writer = format.createWriterFor (stream, options);

        if (writer == nullptr || ! writer->writeFromAudioSampleBuffer (audio, 0, audio.getNumSamples()))
            return false;
    }

    return temp.overwriteTargetFileWithTemporary();
}

namespace
{
    void collect (const unsigned char* data, int size, void* user)
    {
        static_cast<juce::OutputStream*> (user)->write (data, (size_t) size);
    }
}

bool writeMp3 (const juce::File& file, const Buffer& source, double rate, int kbps)
{
    if (source.getNumSamples() == 0)
        return false;

    Buffer audio = source;
    if (std::abs (rate - 32000.0) > 1 && std::abs (rate - 44100.0) > 1 && std::abs (rate - 48000.0) > 1)
    {
        audio = resample (source, rate, 48000.0);
        rate = 48000.0;
    }

    const int channels = juce::jmin (2, audio.getNumChannels());
    const int frames = audio.getNumSamples();
    std::vector<int16_t> pcm ((size_t) frames * (size_t) channels);

    for (int c = 0; c < channels; ++c)
    {
        const float* in = audio.getReadPointer (c);
        for (int i = 0; i < frames; ++i)
            pcm[(size_t) i * (size_t) channels + (size_t) c] =
                (int16_t) juce::jlimit (-32768, 32767, (int) std::lround (in[i] * 32767.0f));
    }

    juce::TemporaryFile temp (file);
    {
        juce::FileOutputStream stream (temp.getFile());
        if (! stream.openedOk())
            return false;

        stream.setPosition (0);
        stream.truncate();

        if (ras_mp3_encode (pcm.data(), frames, channels, (int) std::lround (rate), kbps, collect, &stream) != 0)
            return false;

        stream.flush();
        if (stream.getStatus().failed())
            return false;
    }

    return temp.overwriteTargetFileWithTemporary();
}

bool exportFile (const juce::File& file, const Buffer& audio, double rate, int bits, int kbps)
{
    return file.hasFileExtension ("mp3") ? writeMp3 (file, audio, rate, kbps) : writeAudio (file, audio, rate, bits);
}

juce::File projectAudioFile (const juce::File& project)
{
    return project.getSiblingFile (project.getFileNameWithoutExtension() + ".rasaudio.wav");
}

bool saveProject (const juce::File& project, const Buffer& audio, double rate, const MixSettings& mix)
{
    if (! writeAudio (projectAudioFile (project), audio, rate, 32))
        return false;

    juce::XmlElement xml ("RoyalAudioProject");
    xml.setAttribute ("version", 1);
    xml.setAttribute ("audio", projectAudioFile (project).getFileName());     // relative: folder can move

    auto* m = xml.createNewChildElement ("Mix");
    m->setAttribute ("voiceGainDb", (double) mix.voiceGainDb);
    m->setAttribute ("voiceMute", mix.voiceMute);
    m->setAttribute ("duck", mix.duck.enabled);
    m->setAttribute ("duckAmountDb", (double) mix.duck.amountDb);
    m->setAttribute ("duckThresholdDb", (double) mix.duck.thresholdDb);
    m->setAttribute ("duckAttackMs", (double) mix.duck.attackMs);
    m->setAttribute ("duckReleaseMs", (double) mix.duck.releaseMs);

    for (const auto& t : mix.tracks)
    {
        auto* e = m->createNewChildElement ("Music");
        e->setAttribute ("name", t.name);
        e->setAttribute ("file", t.file.getFullPathName());
        e->setAttribute ("relative", t.file.getRelativePathFrom (project.getParentDirectory()));
        e->setAttribute ("start", t.startSeconds);
        e->setAttribute ("gainDb", (double) t.gainDb);
        e->setAttribute ("fade", (double) t.fadeSeconds);
        e->setAttribute ("loop", t.loop);
        e->setAttribute ("mute", t.mute);
    }

    return xml.writeTo (project);
}

LoadResult loadProject (const juce::File& project)
{
    const auto xml = juce::parseXML (project);

    if (xml == nullptr || ! xml->hasTagName ("RoyalAudioProject"))
    {
        LoadResult bad;
        bad.errorKey = "error.project";
        return bad;
    }

    auto result = loadAudio (project.getSiblingFile (xml->getStringAttribute ("audio")));

    if (result.errorKey.isNotEmpty())
        return result;

    if (auto* m = xml->getChildByName ("Mix"))
    {
        result.mix.voiceGainDb = (float) m->getDoubleAttribute ("voiceGainDb", 0.0);
        result.mix.voiceMute = m->getBoolAttribute ("voiceMute", false);
        result.mix.duck.enabled = m->getBoolAttribute ("duck", true);
        result.mix.duck.amountDb = (float) m->getDoubleAttribute ("duckAmountDb", -12.0);
        result.mix.duck.thresholdDb = (float) m->getDoubleAttribute ("duckThresholdDb", -40.0);
        result.mix.duck.attackMs = (float) m->getDoubleAttribute ("duckAttackMs", 40.0);
        result.mix.duck.releaseMs = (float) m->getDoubleAttribute ("duckReleaseMs", 500.0);

        for (auto* e : m->getChildWithTagNameIterator ("Music"))
        {
            auto file = juce::File (e->getStringAttribute ("file"));

            if (! file.existsAsFile())
                file = project.getParentDirectory().getChildFile (e->getStringAttribute ("relative"));

            auto music = loadAudio (file);

            if (music.errorKey.isNotEmpty())
            {
                ++result.missingMusic;
                continue;
            }

            MusicTrack t;
            t.name = e->getStringAttribute ("name", file.getFileName());
            t.file = file;
            t.audio = std::make_shared<Buffer> (std::move (music.audio));
            t.rate = music.rate;
            t.startSeconds = e->getDoubleAttribute ("start", 0.0);
            t.gainDb = (float) e->getDoubleAttribute ("gainDb", -14.0);
            t.fadeSeconds = (float) e->getDoubleAttribute ("fade", 1.0);
            t.loop = e->getBoolAttribute ("loop", true);
            t.mute = e->getBoolAttribute ("mute", false);
            result.mix.tracks.push_back (std::move (t));
        }
    }

    return result;
}
}
