# Decisions
| Decision | Reason |
|---|---|
| C++ / JUCE 8 | Real-time audio, light on this PC, no later rewrite |
| AGPLv3, public repo | Free; user accepts open source |
| Online builds on GitHub | C: drive is small; free for public repos on standard runners |
| Settings beside the exe | Keeps data on D:, supports portable use |
| Unbuilt controls greyed out | Nothing pretends to work |
| Recording and music moved earlier | Early mic test; user priority |
| No VST2, no paid or cloud AI | Licensing and zero budget |
| Edit in memory, 90-minute limit | Simple and reliable for 10-30 min voiceover; revisit for multitrack |
| Phases 2, 3, 6 and part of 5 in one step | User asked for a usable editor now |
| Voice + music tracks instead of a free multitrack timeline | Covers voiceover with background music and ducking with far less risk; a timeline can follow |
| Shine for MP3 | Small, free, LGPL, plain C; LAME is larger and has licensing/patent history concerns |
| Music referenced by path | Saves disk space (user's request); missing files are reported |
