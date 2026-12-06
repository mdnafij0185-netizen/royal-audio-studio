#include <stdlib.h>
#include <string.h>
#include "ras_mp3.h"
#include "src/layer3.h"

int ras_mp3_encode (const int16_t* pcm, int frames, int channels, int sampleRate, int kbps,
                    ras_mp3_sink sink, void* user)
{
    shine_config_t config;
    shine_t encoder;
    int perPass, position, written;
    int16_t* block;
    unsigned char* data;

    if (channels < 1 || channels > 2 || frames <= 0)
        return -1;

    memset (&config, 0, sizeof (config));
    shine_set_config_mpeg_defaults (&config.mpeg);
    config.wave.channels = channels == 2 ? PCM_STEREO : PCM_MONO;
    config.wave.samplerate = sampleRate;
    config.mpeg.mode = channels == 2 ? JOINT_STEREO : MONO;
    config.mpeg.bitr = kbps;

    if (shine_check_config (config.wave.samplerate, config.mpeg.bitr) < 0)
        return -2;

    encoder = shine_initialise (&config);
    if (encoder == NULL)
        return -3;

    perPass = shine_samples_per_pass (encoder);
    block = (int16_t*) calloc ((size_t) perPass * (size_t) channels, sizeof (int16_t));
    if (block == NULL)
    {
        shine_close (encoder);
        return -4;
    }

    for (position = 0; position < frames; position += perPass)
    {
        int count = frames - position < perPass ? frames - position : perPass;
        memset (block, 0, (size_t) perPass * (size_t) channels * sizeof (int16_t));
        memcpy (block, pcm + (size_t) position * (size_t) channels, (size_t) count * (size_t) channels * sizeof (int16_t));
        data = shine_encode_buffer_interleaved (encoder, block, &written);
        if (written > 0 && data != NULL)
            sink (data, written, user);
    }

    data = shine_flush (encoder, &written);
    if (written > 0 && data != NULL)
        sink (data, written, user);

    free (block);
    shine_close (encoder);
    return 0;
}
