/* External synthetic frontend. Link against the actual R5 shared library. */
#include "retro.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

extern unsigned retro_api_version(void);
extern void retro_init(void);
extern void retro_deinit(void);
extern void retro_set_video_refresh(retro_video_refresh_t);
extern void retro_set_input_poll(retro_input_poll_t);
extern void retro_set_input_state(retro_input_state_t);
extern bool retro_load_game(const struct retro_game_info *);
extern void retro_run(void);
extern void retro_unload_game(void);

static unsigned frames, polls;

static void video(const void *p, unsigned w, unsigned h, size_t pitch)
{
    assert(p && w==640 && h==480 && pitch==1280);
    ++frames;
}

static void poll_input(void) { ++polls; }

static int16_t button(unsigned port, unsigned device, unsigned index, unsigned id)
{
    assert(!port && device==1 && !index && (id==2 || id==3 || id==8));
    return polls==2 && (id==2 || id==3);
}

int main(int argc, char **argv)
{
    assert(argc==2 && retro_api_version()==1);
    int reverse = !strcmp(argv[1],"reverse");
    assert(reverse || !strcmp(argv[1],"normal"));
    struct retro_game_info game = {.path="synthetic.nes"};
    retro_set_video_refresh(video);
    retro_set_input_poll(poll_input);
    retro_set_input_state(button);
    retro_init();
    assert(retro_load_game(&game));
    retro_run();
    retro_run();
    if (reverse) retro_deinit();
    retro_unload_game();
    if (!reverse) retro_deinit();
    retro_run();
    assert(frames==2 && polls==2);
    puts("[PASS] shared core callbacks, two frames, no X");
    return 0;
}
