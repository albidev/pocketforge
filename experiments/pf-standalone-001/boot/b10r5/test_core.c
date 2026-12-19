#define main r2_regression
#include "../b10r2/test.c"
#undef main
#include "trace.h"

void simulated_frontend(unsigned cycle)
{
    struct retro_game_info game = {.path="synthetic.nes"};
    retro_set_environment(environment);
    retro_set_video_refresh(capture);
    retro_set_audio_sample_batch(sound);
    retro_set_input_poll(poll_input);
    retro_set_input_state(button);
    retro_init();
    assert(retro_load_game(&game));
    step(0);
    menu_sequence(select_key);
    assert(!probe.runs);
    teardown(cycle);
}

void saturated(void)
{
    int fd = socket(AF_UNIX, SOCK_DGRAM|SOCK_NONBLOCK|SOCK_CLOEXEC, 0);
    assert(fd>=0 && !bind(fd, (const struct sockaddr *)&channel, R5_LEN));
    /* Never drain the socket. Any blocking send would hang this test. */
    assert(!r2_regression());
    close(fd);
}
