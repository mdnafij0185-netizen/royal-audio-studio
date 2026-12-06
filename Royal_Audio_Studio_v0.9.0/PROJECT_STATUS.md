# Project status (2026-12-06)

- Version: 0.9.0 (written)
- User reported 0.1.0 working on Windows. 0.2.0 and 0.3.0 have not yet been reported on.
- **Not complete**: Windows build and user test of 0.2.0-0.9.0 pending.

## Done (in code)
0.2.0: import (WAV/MP3/FLAC/OGG/AIFF), waveform, play/pause/stop/loop, mic recording, cut/copy/paste/delete/trim/
silence/undo/redo, fade, normalize, reverse, gain/EQ/compressor/noise reduction with preview, project save/open,
autosave and recovery, WAV/FLAC export, recent files, drag and drop, shortcuts, Bangla/English.
0.3.0: music tracks (any number) under the voice with volume, start time, loop, fade, mute; automatic music ducking;
voice gain and mute; mix playback and export; MP3 export (Shine encoder, 128-320 kbps); projects store the music list.

## Not done
Free-form multitrack timeline (clips anywhere, several voice tracks), pan, per-track effects, music waveform display,
pitch, de-esser, limiter, reverb, delay, echo reduction, LUFS, presets, reference matching, installer, update notice,
cache folder choice, M4A/AAC.

## Last successful test
Linux (GCC 13, JUCE 8.0.17-security): Release build, `ctest` passed (includes ducking, loop, start time, MP3 round trip,
project with music), UI screenshots checked. Audio devices untested (none here). MSVC/Windows never built for 0.2.0-0.9.0.
