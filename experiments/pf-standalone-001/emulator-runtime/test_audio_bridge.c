#include "audio_bridge.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

static pf_audio_buffer buffer;

static int16_t source[PF_AUDIO_CAPACITY * 2];
static int16_t output[PF_AUDIO_CAPACITY * 2];

int main(void)
{
    pf_audio_reset(&buffer);

    assert(pf_audio_read(&buffer, output, 1) == 0);

    puts("[PASS] Empty buffer underrun");

    for (unsigned i = 0; i < PF_AUDIO_CAPACITY; ++i) {
        source[i * 2] = (int16_t)i;
        source[i * 2 + 1] = -(int16_t)i;
    }

    assert(pf_audio_write(
        &buffer, source, PF_AUDIO_CAPACITY)
        == PF_AUDIO_CAPACITY);

    assert(buffer.count == PF_AUDIO_CAPACITY);

    assert(!pf_audio_write(&buffer, source, 1));

    puts("[PASS] Full buffer overflow rejected");

    assert(pf_audio_read(
        &buffer, output, PF_AUDIO_CAPACITY)
        == PF_AUDIO_CAPACITY);

    assert(!memcmp(source, output, sizeof source));

    puts("[PASS] Stereo PCM round-trip");

    assert(!buffer.count);

    pf_audio_reset(&buffer);

    assert(pf_audio_write(&buffer, source, 4000) == 4000);
    assert(pf_audio_read(&buffer, output, 3900) == 3900);

    assert(pf_audio_write(&buffer, source, 300) == 300);
    assert(buffer.count == 400);

    assert(pf_audio_read(&buffer, output, 400) == 400);

    assert(!memcmp(
        output,
        source + 3900 * 2,
        100 * 2 * sizeof(int16_t)));

    assert(!memcmp(
        output + 100 * 2,
        source,
        300 * 2 * sizeof(int16_t)));

    puts("[PASS] Ring buffer wraparound");

    pf_audio_reset(&buffer);

    assert(pf_audio_write(&buffer, source, 4000) == 4000);
    assert(pf_audio_write(&buffer, source, 300) == 96);
    assert(buffer.count == PF_AUDIO_CAPACITY);

    puts("[PASS] Partial write and backpressure");

    pf_audio_reset(&buffer);

    assert(pf_audio_write(&buffer, source, 800) == 800);
    assert(pf_audio_read(&buffer, output, 1000) == 800);

    puts("[PASS] Partial read and underrun");

    for (unsigned frame = 0; frame < 600; ++frame) {
        assert(pf_audio_write(&buffer, source, 800) == 800);
        assert(pf_audio_read(&buffer, output, 800) == 800);

        assert(!memcmp(
            source, output,
            800 * 2 * sizeof(int16_t)));
    }

    puts("[PASS] 600-frame deterministic audio stream");

    pf_audio_reset(&buffer);

    assert(!buffer.count);
    assert(!buffer.read_pos);
    assert(!buffer.write_pos);

    puts("[PASS] Audio reset");

    assert(!pf_audio_write(NULL, source, 1));
    assert(!pf_audio_write(&buffer, NULL, 1));
    assert(!pf_audio_read(NULL, output, 1));
    assert(!pf_audio_read(&buffer, NULL, 1));

    puts("[PASS] Invalid arguments rejected");

    return 0;
}
