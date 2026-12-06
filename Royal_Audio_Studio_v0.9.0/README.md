# Royal Audio Studio

Windows 11 desktop audio workstation (C++17, JUCE 8). Version 0.9.0 (gate, tone graph, installer, reverb, pause remover, user presets, de-esser, limiter, loudness, reference voice matching, themes, sample-precise cutting, presets): voice editor and recorder with background music.

Import or record a voice, edit the waveform, apply volume/EQ/compressor/noise reduction, add background music
(volume, start time, loop, mute, automatic lowering while the voice speaks), save a project, export WAV, FLAC or MP3.
The voice is one track; music tracks sit under it. There is no free-form multitrack timeline yet.

## Get the Windows app
1. Open the **Actions** tab on GitHub and pick the newest "Build Windows app" run.
2. When it is green, download **RoyalAudioStudio-windows** under *Artifacts* (you must be signed in).
3. Extract to a folder on D: and run `Royal Audio Studio.exe`.

The app keeps its settings in `RoyalAudioStudioData` beside the exe.

## Build locally (optional)
    cmake -S . -B build -A x64
    cmake --build build --config Release
    ctest --test-dir build -C Release

## Licence
GNU AGPL v3 (JUCE is used under its AGPLv3 option). Add the licence text as `LICENSE`
(GitHub: Add file > Create new file > name it LICENSE > Choose a license template).

Handing over to another AI: start with `AI_HANDOFF.md` and `NEXT_AI_PROMPT.md`.
