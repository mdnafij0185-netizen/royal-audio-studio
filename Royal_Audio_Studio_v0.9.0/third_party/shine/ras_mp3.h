#pragma once
#ifdef __cplusplus
extern "C" {
#endif
#include <stdint.h>

typedef void (*ras_mp3_sink) (const unsigned char* data, int size, void* user);

/* Encodes interleaved 16-bit PCM (1 or 2 channels) to MP3. Returns 0 on success. */
int ras_mp3_encode (const int16_t* pcm, int frames, int channels, int sampleRate, int kbps,
                    ras_mp3_sink sink, void* user);
#ifdef __cplusplus
}
#endif
