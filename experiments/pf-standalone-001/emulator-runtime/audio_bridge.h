#ifndef PF_EMU_AUDIO_BRIDGE_H
#define PF_EMU_AUDIO_BRIDGE_H

#include <stdint.h>
#include <stddef.h>

#define PF_AUDIO_CAPACITY 4096u

typedef struct {
    int16_t samples[PF_AUDIO_CAPACITY * 2];
    size_t read_pos;
    size_t write_pos;
    size_t count;
} pf_audio_buffer;

void pf_audio_reset(pf_audio_buffer *buffer);

size_t pf_audio_write(
    pf_audio_buffer *buffer,
    const int16_t *samples,
    size_t frames);

size_t pf_audio_read(
    pf_audio_buffer *buffer,
    int16_t *samples,
    size_t frames);

#endif
