# Shine MP3 encoder (version 3.1.1)
Source: https://github.com/toots/shine (tag 3.1.1, commit 97f188efc3dc90315b79a2af1f477c0c18d85e82).
Licence: GNU LGPL 2 (see COPYING). Only change: `__attribute__((unused))` replaced by the macro RAS_UNUSED
(defined in src/types.h) so the code also compiles with Visual Studio. `ras_mp3.c` is our own small wrapper.
