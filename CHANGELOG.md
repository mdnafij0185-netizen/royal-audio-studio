# Changelog
## 0.9.0 - 2026-12-06
- Noise Gate (quiet gaps fade down, short hold, opens slightly before a word).
- Tone graph under the Compare report: your voice vs the reference voice; the report now also shows LUFS and peak of your audio.
## 0.8.0 - 2026-12-06
- Windows installer (Setup.exe) built by GitHub Actions with free Inno Setup (artifact RoyalAudioStudio-installer; optional step, the plain exe artifact is still produced). Choose the install folder, e.g. D:\RoyalAudioStudio.
- Reverb (light room) effect in the Inspector.
## 0.7.0 - 2026-12-06
- "Remove long pauses" tool (voiceover time saver): threshold, minimum pause length, how much to keep.
- Your own voice presets: Save preset... / Delete under the preset box (stored in the settings file; include every slider).
## 0.6.0 - 2026-12-06
- Mastering tools in the Inspector: De-Esser (softens harsh S), Limiter (look-ahead, never above the ceiling),
  Loudness (LUFS meter-style measurement and target, e.g. YouTube -14). New audio_engine/Mastering.*.
## 0.5.0 - 2026-12-06
- Reference voice matching (Inspector > Match to Reference Voice): load a reference voice (optional from/to seconds so only voice-only
  parts count), Compare shows bass/mid/presence/treble, loudness and dynamics of both voices, Strength slider, Preview/Apply.
  Uses only EQ + compression + gain (no cloning). New audio_engine/VoiceMatch.*.
## 0.4.0 - 2026-12-06
- New themes (Emerald, Midnight blue, Royal gold; Settings > Theme) and a cleaner panel style.
- Precise cutting: zoom (Ctrl + wheel, or the zoom buttons) down to 8 samples, sample dots when zoomed in,
  unit-aware ruler, drag selection edges, Left/Right arrows (Ctrl = exactly 1 sample, Shift extends, Home/End),
  Start/End/Length boxes in time, samples or seconds, optional "snap to zero crossing".
- Voice presets in the Inspector (Clean, Warm, Bright, Deep, YouTube narration, Fuller).
## 0.3.0 - 2026-12-06
- Music tracks, ducking, mix playback/export, MP3 export (Shine, LGPL), mixer panel, projects store music list.
## 0.2.0 - 2026-12-05
- Audio engine, waveform editor, recording, effects, projects, autosave, export, new toolbar and layout.
## 0.1.0 - 2026-12-05
- First application foundation (see PROJECT_STATUS.md).
