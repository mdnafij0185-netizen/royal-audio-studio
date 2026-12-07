# Technical architecture

- C++17, JUCE 8.0.17-security (fetched by CMake). JUCE 9 exists; do not switch without approval.
- Modules: gui_extra, audio_utils, audio_formats, dsp. MP3 encoding: Shine (vendored, static library `ras_shine`). MP3 decoding: JUCE's own reader.
- Build: CMake; GitHub Actions `windows-latest`; static MSVC runtime.
- AI/cloud: none. Reference matching is planned as local DSP analysis.

## Files
- `app/Main.cpp` start-up, window, developer `--screenshot` option
- `app/MainComponent.*` menus, toolbar, panels, splitters, commands
- `app/SettingsPanel.*` preferences and shortcut editor
- `app/AppSettings.*` saved preferences and data-folder choice
- `app/Commands.*` command table and shortcut presets (add new commands here)
- `app/Strings.*` all user-facing text, English and Bangla
- `app/Theme.h` colours and look
- `app/Waveform.*`, `app/Inspector.*`, `app/Widgets.*` editor view, effect controls, icons and meters
- `audio_engine/Document.*` immutable audio buffers with segment-based undo
- `audio_engine/Processing.*` effects; `AudioFiles.*` import/export/project; `Engine.*` playback and recording
- `audio_engine/Mixer.*` music tracks, ducking, mix rendering; `app/MusicPanel.*` mixer panel UI
- `third_party/shine/` Shine 3.1.1 MP3 encoder (LGPL 2) with our C wrapper `ras_mp3.c`
- `tests/CoreTests.cpp` automated checks

## Notes
- JUCE's command manager caches names and default keys: re-register after language or preset change.
- Default JUCE tab drawing cut off Bangla text; `Theme` draws tabs itself.
- The audio callback never allocates or blocks. Long jobs use `runInBackground`.
- Audio is in memory for now; multitrack should move to streaming.
- Linux build needs: -DJUCE_ALSA=0 -DJUCE_JACK=0 -DJUCE_USE_XRANDR=0 -DJUCE_USE_XINERAMA=0 -DJUCE_USE_XCURSOR=0 if headers are missing (set in CXXFLAGS).
