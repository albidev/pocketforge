#include "audio_bridge.h"
#include <string.h>

void pf_audio_reset(pf_audio_buffer *b)
{
    if (b)
        memset(b, 0, sizeof *b);
}

size_t pf_audio_write(
    pf_audio_buffer *b,
    const int16_t *samples,
    size_t frames)
{
    if (!b || !samples)
        return 0;

    size_t available = PF_AUDIO_CAPACITY - b->count;

    if (frames > available)
        frames = available;

    for (size_t i = 0; i < frames; ++i) {
        size_t pos = b->write_pos * 2;

        b->samples[pos] = samples[i * 2];
        b->samples[pos + 1] = samples[i * 2 + 1];

        b->write_pos =
            (b->write_pos + 1) % PF_AUDIO_CAPACITY;
    }

    b->count += frames;
    return frames;
}

size_t pf_audio_read(
    pf_audio_buffer *b,
    int16_t *samples,
    size_t frames)
{
    if (!b || !samples)
        return 0;

    if (frames > b->count)
        frames = b->count;

    for (size_t i = 0; i < frames; ++i) {
        size_t pos = b->read_pos * 2;

        samples[i * 2] = b->samples[pos];
        samples[i * 2 + 1] = b->samples[pos + 1];

        b->read_pos =
            (b->read_pos + 1) % PF_AUDIO_CAPACITY;
    }

    b->count -= frames;
    return frames;
}
