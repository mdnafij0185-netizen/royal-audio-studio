# Technical architecture

- C++17, JUCE 8.0.17-security (fetched by CMake). JUCE 9 exists; do not switch without approval.
- Modules now: juce_gui_extra. Audio modules are added in Phase 2.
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
- `tests/CoreTests.cpp` automated checks

## Notes
- JUCE's command manager caches names and default keys: re-register after language or preset change.
- Default JUCE tab drawing cut off Bangla text; `Theme` draws tabs itself.
- Audio engine (Phase 2+) goes in `audio_engine/`, separate from UI. Stream large files; never block the audio thread.
