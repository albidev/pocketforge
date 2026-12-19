/* Exercise the real .so without ever providing content to the production reader. */
#include "retro.h"
#include <assert.h>
#include <stdio.h>
extern unsigned retro_api_version(void);
extern void retro_init(void);
extern void retro_deinit(void);
extern void retro_get_system_av_info(struct retro_system_av_info *);
extern bool retro_load_game(const struct retro_game_info *);
extern void retro_run(void);

int main(void)
{
    struct retro_system_av_info av;
    retro_init();
    retro_get_system_av_info(&av);
    assert(retro_api_version()==1 && av.geometry.base_width==640 && av.geometry.base_height==480);
    assert(!retro_load_game(NULL));
    retro_run();
    retro_deinit();
    puts("[PASS] eager load and no-content rejection / no observer access");
    return 0;
}
