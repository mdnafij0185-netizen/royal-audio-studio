#include <juce_gui_basics/juce_gui_basics.h>
#include <iostream>
#include <set>
#include "AppSettings.h"
#include "AudioFiles.h"
#include "Engine.h"
#include "Processing.h"
#include "Mixer.h"
#include "MainComponent.h"
#include "TimeFormat.h"
#include "VoiceMatch.h"
#include "Mastering.h"

namespace
{
    int failures = 0;

    void check (bool ok, const juce::String& what)
    {
        if (! ok)
        {
            ++failures;
            std::cout << "FAIL: " << what << std::endl;
        }
    }
}

int main()
{
    using namespace ras;

    // Every text exists in both languages.
    for (const auto& key : getStringKeys())
    {
        check (lookUp (key, Language::english).isNotEmpty(), "english " + key);
        check (lookUp (key, Language::bangla).isNotEmpty(), "bangla " + key);
    }

    // Commands: unique ids, translated names, readable and non-clashing shortcuts.
    std::set<juce::CommandID> ids;
    for (const auto& s : getCommandSpecs())
    {
        check (ids.insert (s.id).second, juce::String ("duplicate id ") + s.nameKey);
        check (getStringKeys().contains (s.nameKey), juce::String ("missing text ") + s.nameKey);
    }

    for (auto preset : { ShortcutPreset::premiere, ShortcutPreset::audacity })
    {
        juce::Array<juce::KeyPress> used;

        for (const auto& s : getCommandSpecs())
        {
            const bool wanted = juce::String (preset == ShortcutPreset::premiere ? s.premiereKey
                                                                                 : s.audacityKey).isNotEmpty();
            const auto key = getDefaultKey (s, preset);
            check (key.isValid() == wanted, juce::String ("unreadable shortcut ") + s.nameKey);

            if (key.isValid())
            {
                check (! used.contains (key), juce::String ("clashing shortcut ") + s.nameKey);
                used.add (key);
            }
        }
    }

    // Settings survive closing and reopening.
    const auto folder = juce::File::getSpecialLocation (juce::File::tempDirectory)
                            .getChildFile ("ras-test-" + juce::Uuid().toString());
    const auto data = AppSettings::chooseDataFolder (folder, folder.getChildFile ("fallback"));
    check (data == folder.getChildFile ("RoyalAudioStudioData"), "portable data folder");

    const auto file = data.getChildFile ("test.settings");
    {
        AppSettings s (file);
        check (s.getLanguage() == Language::bangla, "default language");
        check (s.isProMode(), "default mode");
        s.setLanguage (Language::english);
        s.setProMode (false);
        s.setShortcutPreset (ShortcutPreset::audacity);
        s.set ("leftWidth", 333);
        check (s.save(), "save");
    }
    {
        AppSettings s (file);
        check (s.getLanguage() == Language::english, "language kept");
        check (! s.isProMode(), "mode kept");
        check (s.getShortcutPreset() == ShortcutPreset::audacity, "preset kept");
        check (s.getInt ("leftWidth", 0) == 333, "layout kept");
    }

    // Main window: presets really change the keys, custom keys survive.
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        const auto uiFile = data.getChildFile ("ui.settings");
        const auto custom = juce::KeyPress::createFromDescription ("ctrl + alt + J");

        auto keysFor = [] (MainComponent& m, juce::CommandID id)
        {
            return m.getCommandManager().getKeyMappings()->getKeyPressesAssignedToCommand (id);
        };

        {
            AppSettings s (uiFile);
            MainComponent main (s, false);
            check (keysFor (main, CommandIDs::split).contains (juce::KeyPress::createFromDescription ("ctrl + K")),
                   "premiere split key");

            main.applyShortcutPreset (ShortcutPreset::audacity);
            check (keysFor (main, CommandIDs::split).contains (juce::KeyPress::createFromDescription ("ctrl + I")),
                   "audacity split key");

            main.getCommandManager().getKeyMappings()->addKeyPress (CommandIDs::about, custom);
            s.setLanguage (Language::english);
            main.refresh();
            check (keysFor (main, CommandIDs::about).contains (custom), "custom key kept on language change");
            check (main.getCommandManager().getNameOfCommand (CommandIDs::about) == "About", "name translated");
        }
        {
            AppSettings s (uiFile);
            MainComponent main (s, false);
            check (keysFor (main, CommandIDs::about).contains (custom), "custom key kept after restart");
            check (keysFor (main, CommandIDs::split).contains (juce::KeyPress::createFromDescription ("ctrl + I")),
                   "preset kept after restart");
        }
    }


    // Editing and undo.
    {
        Document d;
        Buffer ramp (1, 100);
        for (int i = 0; i < 100; ++i)
            ramp.setSample (0, i, (float) i / 100.0f);

        d.reset (ramp, 48000.0);
        d.replace (10, 20, Buffer (1, 0));
        check (d.length() == 80 && d.get()->getSample (0, 10) == ramp.getSample (0, 30), "delete");
        d.replace (0, 0, copyRange (ramp, 0, 5));
        check (d.length() == 85 && d.get()->getSample (0, 5) == 0.0f, "paste");
        d.undo();
        d.undo();
        bool same = d.length() == 100;
        for (int i = 0; same && i < 100; ++i)
            same = d.get()->getSample (0, i) == ramp.getSample (0, i);
        check (same, "undo restores audio");
        d.redo();
        check (d.length() == 80, "redo");

        Buffer stereo (2, 10);
        stereo.clear();
        d.replace (0, 0, stereo);
        check (d.channels() == 1 && d.length() == 90, "stereo into mono");
    }

    // Effects.
    const double rate = 48000.0;
    auto sine = [rate] (double hz, float level, int samples)
    {
        Buffer b (1, samples);
        for (int i = 0; i < samples; ++i)
            b.setSample (0, i, level * (float) std::sin (juce::MathConstants<double>::twoPi * hz * i / rate));
        return b;
    };
    auto rms = [] (const Buffer& b) { return b.getRMSLevel (0, 4800, b.getNumSamples() - 9600); };
    {
        auto a = sine (1000, 0.25f, 48000);
        normalise (a, -1.0f);
        check (std::abs (a.getMagnitude (0, 48000) - juce::Decibels::decibelsToGain (-1.0f)) < 0.001f, "normalise");

        auto low = sine (40, 0.5f, 48000);
        const float before = rms (low);
        EqSettings eq;
        eq.lowCut = true;
        equalise (low, rate, eq);
        check (rms (low) < before * 0.4f, "low cut");

        auto loud = sine (1000, 0.8f, 48000);
        const float loudBefore = rms (loud);
        compress (loud, rate, CompSettings());
        check (rms (loud) < loudBefore * 0.6f, "compressor");

        // Noise reduction: hiss drops, a strong tone stays.
        juce::Random random (1);
        auto hiss = [&random] (int samples)
        {
            Buffer b (1, samples);
            for (int i = 0; i < samples; ++i)
                b.setSample (0, i, 0.02f * (random.nextFloat() * 2.0f - 1.0f));
            return b;
        };
        const auto profile = learnNoise (hiss (48000));
        check (! profile.empty(), "noise profile");
        auto noisy = hiss (48000);
        const float hissBefore = rms (noisy);
        reduceNoise (noisy, profile, 0.8f);
        check (rms (noisy) < hissBefore * 0.3f, "noise reduced");

        auto tone = sine (440, 0.5f, 48000);
        const float toneBefore = rms (tone);
        reduceNoise (tone, profile, 0.8f);
        check (std::abs (rms (tone) - toneBefore) < toneBefore * 0.05f, "tone kept");

        const auto converted = resample (sine (1000, 0.5f, 44100), 44100.0, 48000.0);
        check (converted.getNumSamples() == 48000, "resample length");
    }

    // Files and projects.
    {
        const auto audio = sine (500, 0.5f, 4800);
        for (const char* name : { "a.wav", "a.flac" })
        {
            const auto f = data.getChildFile (name);
            check (writeAudio (f, audio, rate, 24), juce::String ("write ") + name);
            const auto r = loadAudio (f);
            check (r.errorKey.isEmpty() && r.audio.getNumSamples() == 4800 && r.rate == rate
                     && std::abs (r.audio.getSample (0, 100) - audio.getSample (0, 100)) < 0.0001f,
                   juce::String ("read ") + name);
        }

        const auto project = data.getChildFile ("p.rasproj");
        check (saveProject (project, audio, rate), "save project");
        check (loadProject (project).audio.getNumSamples() == 4800, "open project");

        const auto junk = data.getChildFile ("junk.wav");
        junk.replaceWithText ("not audio");
        check (loadAudio (junk).errorKey == "error.format", "invalid file");
        check (loadAudio (data.getChildFile ("none.wav")).errorKey == "error.missing", "missing file");
    }

    // Playback and recording through the audio callback, without a device.
    {
        Engine engine;
        engine.prepare (rate);
        Buffer out (2, 512);
        float* outputs[] = { out.getWritePointer (0), out.getWritePointer (1) };
        const auto input = sine (200, 0.3f, 512);
        const float* inputs[] = { input.getReadPointer (0) };
        const juce::AudioIODeviceCallbackContext context;

        const auto source = std::make_shared<Buffer> (sine (1000, 0.5f, 1000));
        engine.play (source, rate, 0, 1000, false);
        engine.startRecording();
        engine.audioDeviceIOCallbackWithContext (inputs, 1, outputs, 2, 512, context);
        check (std::abs (out.getSample (1, 100) - source->getSample (0, 100)) < 0.0001f, "playback samples");
        check (engine.position() == 512, "playback position");
        engine.audioDeviceIOCallbackWithContext (inputs, 1, outputs, 2, 512, context);
        check (! engine.isPlaying(), "stops at end");

        std::vector<float> taken;
        engine.stopRecording();
        engine.drain (taken);
        check (taken.size() == 1024 && taken[600] == input.getSample (0, 88), "recording samples");
    }


    // Mixer: ducking, looping, start time, MP3 and projects with music.
    {
        auto tone = [rate] (double hz, float level, int samples)
        {
            Buffer b (1, samples);
            for (int i = 0; i < samples; ++i)
                b.setSample (0, i, level * (float) std::sin (juce::MathConstants<double>::twoPi * hz * i / rate));
            return b;
        };
        auto section = [] (const Buffer& b, double from, double to)
        {
            return b.getRMSLevel (0, (int) (from * 48000.0), (int) ((to - from) * 48000.0));
        };

        // Voice speaks for the first second of three; the music should dip and then recover.
        Buffer voice (1, 3 * 48000);
        voice.clear();
        voice.copyFrom (0, 0, tone (200, 0.5f, 48000), 0, 0, 48000);

        MixSettings mix;
        MusicTrack music;
        music.audio = std::make_shared<Buffer> (tone (1000, 0.5f, 48000));
        music.rate = rate;
        music.gainDb = 0.0f;
        music.fadeSeconds = 0.0f;
        mix.tracks.push_back (music);
        mix.voiceMute = true;       // hear the music alone

        const auto ducked = renderMix (voice, rate, mix);
        check (ducked.getNumSamples() == 3 * 48000 && ducked.getNumChannels() == 1, "mix length");
        check (section (ducked, 0.5, 0.9) < section (ducked, 2.8, 2.95) * 0.4f, "music ducks under voice");
        check (section (ducked, 2.8, 2.95) > 0.25f, "music recovers after voice");

        mix.duck.enabled = false;
        const auto plain = renderMix (voice, rate, mix);
        check (std::abs (section (plain, 0.5, 0.9) - section (plain, 2.8, 2.95)) < 0.02f, "no ducking when off");

        mix.tracks[0].loop = false;
        check (section (renderMix (voice, rate, mix), 2.5, 2.9) < 0.001f, "no loop: music ends");

        mix.tracks[0].loop = false;
        mix.tracks[0].startSeconds = 1.5;
        const auto late = renderMix (voice, rate, mix);
        check (section (late, 0.2, 1.4) < 0.001f && section (late, 1.6, 2.4) > 0.25f, "start time");

        mix.tracks[0].startSeconds = 2.5;       // music running past the voice lengthens the mix
        check (renderMix (voice, rate, mix).getNumSamples() == 3 * 48000 + 24000, "mix extends");

        mix.tracks[0].mute = true;
        check (! hasAudibleMusic (mix), "muted music is not audible");

        // Loud sum is kept below full scale.
        MixSettings loud;
        MusicTrack t2 = music;
        t2.gainDb = 6.0f;
        loud.tracks.push_back (t2);
        loud.duck.enabled = false;
        check (renderMix (voice, rate, loud).getMagnitude (0, 3 * 48000) <= 0.99f, "no clipping");

        // MP3 round trip.
        const auto mp3 = data.getChildFile ("t.mp3");
        const auto source = tone (1000, 0.5f, 2 * 48000);
        check (writeMp3 (mp3, source, rate, 128), "write mp3");
        const auto back = loadAudio (mp3);
        check (back.errorKey.isEmpty() && std::abs (back.audio.getNumSamples() - 96000) < 6000
                 && std::abs (back.rate - rate) < 1, "read mp3");
        check (back.audio.getNumSamples() > 20000 && std::abs (back.audio.getRMSLevel (0, 20000, 40000) - 0.354f) < 0.08f,
               "mp3 sounds right");
        check (mp3.getSize() > 10000 && mp3.getSize() < 40000, "mp3 size for 128 kbps");

        // Project keeps music, and reports music that went missing.
        const auto musicFile = data.getChildFile ("music.wav");
        check (writeAudio (musicFile, tone (300, 0.3f, 4800), rate, 24), "write music");
        MixSettings saved;
        MusicTrack m;
        m.name = "music.wav";
        m.file = musicFile;
        m.startSeconds = 1.5;
        m.gainDb = -10.0f;
        m.loop = false;
        saved.tracks.push_back (m);
        MusicTrack gone = m;
        gone.file = data.getChildFile ("gone.wav");
        saved.tracks.push_back (gone);
        saved.duck.amountDb = -9.0f;
        saved.voiceGainDb = 2.0f;

        const auto project = data.getChildFile ("m.rasproj");
        check (saveProject (project, tone (500, 0.5f, 4800), rate, saved), "save project with music");
        const auto loaded = loadProject (project);
        check (loaded.errorKey.isEmpty() && loaded.mix.tracks.size() == 1 && loaded.missingMusic == 1, "music loaded, missing counted");
        check (loaded.mix.tracks.size() == 1 && loaded.mix.tracks[0].audio->getNumSamples() == 4800
                 && std::abs (loaded.mix.tracks[0].startSeconds - 1.5) < 1.0e-6 && ! loaded.mix.tracks[0].loop
                 && std::abs (loaded.mix.tracks[0].gainDb + 10.0f) < 1.0e-3f, "music settings kept");
        check (std::abs (loaded.mix.duck.amountDb + 9.0f) < 1.0e-3f && std::abs (loaded.mix.voiceGainDb - 2.0f) < 1.0e-3f,
               "mixer settings kept");
    }

    // Main window commands on real audio.
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        AppSettings s (data.getChildFile ("edit.settings"));
        MainComponent main (s, false);
        main.getDocument().reset (sine (500, 0.5f, 48000), rate);
        main.documentEdited (true);
        auto run = [&main] (juce::CommandID id) { return main.getCommandManager().invokeDirectly (id, false); };

        // Precise positions and zoom.
        {
            juce::int64 v = 0;
            check (formatPosition (48000 * 65 + 24, 48000.0, TimeUnit::time, 3) == "1:05.001", "format time");
            check (formatPosition (12345, 48000.0, TimeUnit::samples) == "12345", "format samples");
            check (parsePosition ("1:05.5", 48000.0, TimeUnit::time, v) && v == 48000 * 65 + 24000, "parse time");
            check (parsePosition ("12345", 48000.0, TimeUnit::samples, v) && v == 12345, "parse samples");
            check (! parsePosition ("1.5", 48000.0, TimeUnit::samples, v), "samples reject decimals");
            check (! parsePosition ("abc", 48000.0, TimeUnit::time, v), "reject letters");
            auto& w = main.getWaveform();
            w.setSize (1000, 300);
            w.zoom (1.0e-9, 100);
            check (w.getViewLength() == Waveform::minimumView, "zoom reaches single samples");
            w.zoomToFit();
            check (w.getViewLength() == (double) main.getDocument().length(), "zoom to fit");
            w.setSelection (7, 7 + 5);
            check (w.selectionEnd() - w.selectionStart() == 5, "one-sample precision selection");
        }

        main.getWaveform().setSelection (1000, 3000);
        run (CommandIDs::cut);
        check (main.getDocument().length() == 46000, "cut command");
        run (CommandIDs::paste);
        check (main.getDocument().length() == 48000, "paste command");
        run (CommandIDs::trim);
        check (main.getDocument().length() == 2000, "trim command");
        run (CommandIDs::undo);
        check (main.getDocument().length() == 48000, "undo command");
    }

    // Reference voice matching: a dark, quiet voice moves toward a bright, louder one.
    {
        const double r = 48000.0;
        juce::Random rnd (7);
        Buffer ref (1, (int) (r * 8)), mine (1, (int) (r * 8));
        float lp = 0;
        for (int i = 0; i < ref.getNumSamples(); ++i)
        {
            const bool talking = (i / (int) (r * 0.4)) % 2 == 0;
            const float n = (rnd.nextFloat() * 2.0f - 1.0f) * (talking ? 1.0f : 0.01f);
            ref.setSample (0, i, n * 0.3f);
            lp += 0.15f * (n - lp);
            mine.setSample (0, i, lp * 0.1f);
        }
        const auto pr = analyseVoice (ref, r);
        const auto pm = analyseVoice (mine, r);
        check (pr.valid && pm.valid, "voice analysis works");
        const auto plan = makeMatchPlan (pm, pr, 1.0f);
        check (plan.valid && plan.bandGainDb[20] > 3.0f, "plan lifts the treble of a dark voice");
        Buffer out = mine;
        applyMatchPlan (out, r, plan);
        const auto po = analyseVoice (out, r);
        check (std::abs (toneOf (po, ToneGroup::treble) - toneOf (pr, ToneGroup::treble))
                 < std::abs (toneOf (pm, ToneGroup::treble) - toneOf (pr, ToneGroup::treble)), "treble moves toward reference");
        check (std::abs (po.loudnessDb - pr.loudnessDb) < std::abs (pm.loudnessDb - pr.loudnessDb), "loudness moves toward reference");
        check (out.getMagnitude (0, out.getNumSamples()) <= 0.981f, "matching never clips");
        check (! makeMatchPlan (pm, pr, 0.0f).useCompressor, "zero strength adds no compression");
    }

    // Mastering: limiter, loudness, de-esser.
    {
        const double r = 48000.0;
        juce::Random rnd (3);
        Buffer v (1, (int) (r * 6));
        for (int i = 0; i < v.getNumSamples(); ++i)
        {
            const float env = ((i / (int) (r * 0.5)) % 2 == 0) ? 1.0f : 0.05f;
            v.setSample (0, i, env * (0.9f * std::sin (i * 0.05f) + 0.3f * (rnd.nextFloat() - 0.5f)));
        }

        Buffer lim = v;
        limit (lim, r, { -6.0f, 100.0f });
        check (lim.getMagnitude (0, lim.getNumSamples()) <= juce::Decibels::decibelsToGain (-6.0f) + 1.0e-4f, "limiter keeps the ceiling");
        Buffer quiet = v;
        applyGain (quiet, -30.0f);
        const float before = measureLoudness (quiet, r);
        normaliseLoudness (quiet, r, -16.0f, -1.0f);
        const float after = measureLoudness (quiet, r);
        check (before < -25.0f && std::abs (after + 16.0f) < 1.5f, "loudness reaches target");
        check (quiet.getMagnitude (0, quiet.getNumSamples()) <= juce::Decibels::decibelsToGain (-1.0f) + 1.0e-4f, "loudness keeps ceiling");

        Buffer hiss (1, (int) (r * 3)), tone (1, (int) (r * 3));
        for (int i = 0; i < hiss.getNumSamples(); ++i)
        {
            const float bur = (i / 6000) % 4 == 0 ? 1.0f : 0.1f;
            hiss.setSample (0, i, 0.3f * std::sin (i * 0.03f) + bur * 0.3f * (rnd.nextFloat() * 2.0f - 1.0f));
            tone.setSample (0, i, 0.3f * std::sin (i * 0.03f));
        }
        Buffer d = hiss;
        deEss (d, r, { 100.0f, 6000.0f });
        check (d.getRMSLevel (0, 0, d.getNumSamples()) < hiss.getRMSLevel (0, 0, hiss.getNumSamples()), "de-esser lowers harsh bursts");
        Buffer d2 = tone;
        deEss (d2, r, { 100.0f, 6000.0f });
        check (std::abs (d2.getRMSLevel (0, 0, d2.getNumSamples()) - tone.getRMSLevel (0, 0, tone.getNumSamples())) < 0.01f, "de-esser leaves low tones");
    }

    // Reverb adds energy after a click but never clips.
    {
        Buffer c (1, 48000);
        c.clear();
        c.setSample (0, 100, 0.8f);
        addReverb (c, 48000.0, { 60.0f, 30.0f, 50.0f });
        check (c.getMagnitude (0, 20000, 20000) > 0.001f, "reverb adds a tail");
        check (c.getMagnitude (0, 48000) <= 0.981f, "reverb never clips");
    }

    // Gate turns down quiet gaps but keeps loud speech.
    {
        const double r = 48000.0;
        Buffer g (1, (int) (r * 2));
        for (int i = 0; i < g.getNumSamples(); ++i)
            g.setSample (0, i, i < (int) r ? 0.5f * std::sin (i * 0.05f) : 0.003f * std::sin (i * 0.07f));
        gate (g, r, { -40.0f, 18.0f, 100.0f });
        check (g.getMagnitude (0, (int) (r * 0.2), (int) (r * 0.5)) > 0.4f, "gate keeps speech");
        check (g.getMagnitude (0, (int) (r * 1.5), (int) (r * 0.4)) < 0.0015f, "gate lowers gaps");
    }

    // Pause removal.
    {
        const double r = 48000.0;
        Buffer v (1, (int) (r * 6));
        v.clear();
        for (int i = 0; i < (int) r; ++i)                      v.setSample (0, i, 0.5f * std::sin (i * 0.05f));
        for (int i = (int) (r * 5); i < (int) (r * 6); ++i)    v.setSample (0, i, 0.5f * std::sin (i * 0.05f));
        const int before = v.getNumSamples();
        shortenPauses (v, r, { -45.0f, 600.0f, 300.0f });
        check (v.getNumSamples() < before - (int) (r * 3.0), "long pause shortened");
        check (v.getNumSamples() > (int) (r * 2.2), "speech and kept pause remain");
        Buffer w (1, (int) (r * 2));
        for (int i = 0; i < w.getNumSamples(); ++i) w.setSample (0, i, 0.5f * std::sin (i * 0.05f));
        shortenPauses (w, r, { -45.0f, 600.0f, 300.0f });
        check (w.getNumSamples() == (int) (r * 2), "no pauses: nothing removed");
    }

    folder.deleteRecursively();     // temporary folder created above

    std::cout << (failures == 0 ? "All tests passed" : "Some tests failed") << std::endl;
    return failures == 0 ? 0 : 1;
}
