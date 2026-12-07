/* Compile these same assertions in the native frontend and in the o32 frontend. */
#include "../cores/pf000/libretro.h"

#define SIZE(type, n) _Static_assert(sizeof(struct type) == (n), #type " size")
#define FIELD(type, member, n) _Static_assert(offsetof(struct type, member) == (n), #member)
#define PTR sizeof(void *)
_Static_assert(PTR == 4 || PTR == 8, "Libretro frontend pointer width");
#ifdef __mips__
_Static_assert(PTR == 4, "expected o32");
#endif
_Static_assert(sizeof(bool) == 1 && sizeof(unsigned) == 4 && sizeof(size_t) == PTR, "scalars");
_Static_assert(RETRO_API_VERSION == 1 && RETRO_DEVICE_JOYPAD == 1, "v1 joypad");
_Static_assert(RETRO_ENVIRONMENT_SET_PIXEL_FORMAT == 10, "set pixel format");
_Static_assert(RETRO_ENVIRONMENT_SET_SUPPORT_NO_GAME == 18, "support no game");
_Static_assert(RETRO_ENVIRONMENT_GET_LOG_INTERFACE == 27, "get log interface");
_Static_assert(sizeof(enum retro_pixel_format) == 4 && RETRO_PIXEL_FORMAT_RGB565 == 2, "RGB565");
_Static_assert(sizeof(enum retro_log_level) == 4 && RETRO_LOG_INFO == 1, "info severity");
_Static_assert(RETRO_REGION_NTSC == 0, "region");
FIELD(retro_system_info, library_name, 0);
FIELD(retro_system_info, library_version, PTR);
FIELD(retro_system_info, valid_extensions, 2 * PTR);
FIELD(retro_system_info, need_fullpath, 3 * PTR);
FIELD(retro_system_info, block_extract, 3 * PTR + 1);
SIZE(retro_system_info, 4 * PTR);
FIELD(retro_game_info, path, 0);
FIELD(retro_game_info, data, PTR);
FIELD(retro_game_info, size, 2 * PTR);
FIELD(retro_game_info, meta, 3 * PTR);
SIZE(retro_game_info, 4 * PTR);
FIELD(retro_game_geometry, base_width, 0);
FIELD(retro_game_geometry, base_height, 4);
FIELD(retro_game_geometry, max_width, 8);
FIELD(retro_game_geometry, max_height, 12);
FIELD(retro_game_geometry, aspect_ratio, 16);
SIZE(retro_game_geometry, 20);
FIELD(retro_system_timing, fps, 0);
FIELD(retro_system_timing, sample_rate, 8);
SIZE(retro_system_timing, 16);
FIELD(retro_system_av_info, geometry, 0);
FIELD(retro_system_av_info, timing, 24);
SIZE(retro_system_av_info, 40);
FIELD(retro_log_callback, log, 0);
SIZE(retro_log_callback, PTR);
#undef PTR
#undef SIZE
#undef FIELD
