/* Compile these same assertions in the native frontend and in the o32 frontend. */
#include "../cores/pf000/libretro.h"

#define SIZE(type, n) _Static_assert(sizeof(struct type) == (n), #type " size")
#define FIELD(type, member, offset, expected) \
    _Static_assert(offsetof(struct type, member) == (offset), #type "." #member " offset"); \
    _Static_assert(_Generic(&((struct type *)0)->member, expected *: 1, default: 0), \
                   #type "." #member " type")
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
_Static_assert(RETRO_DEVICE_ID_JOYPAD_B == 0, "RETRO_DEVICE_ID_JOYPAD_B");
_Static_assert(RETRO_DEVICE_ID_JOYPAD_Y == 1, "RETRO_DEVICE_ID_JOYPAD_Y");
_Static_assert(RETRO_DEVICE_ID_JOYPAD_SELECT == 2, "RETRO_DEVICE_ID_JOYPAD_SELECT");
_Static_assert(RETRO_DEVICE_ID_JOYPAD_START == 3, "RETRO_DEVICE_ID_JOYPAD_START");
_Static_assert(RETRO_DEVICE_ID_JOYPAD_UP == 4, "RETRO_DEVICE_ID_JOYPAD_UP");
_Static_assert(RETRO_DEVICE_ID_JOYPAD_DOWN == 5, "RETRO_DEVICE_ID_JOYPAD_DOWN");
_Static_assert(RETRO_DEVICE_ID_JOYPAD_LEFT == 6, "RETRO_DEVICE_ID_JOYPAD_LEFT");
_Static_assert(RETRO_DEVICE_ID_JOYPAD_RIGHT == 7, "RETRO_DEVICE_ID_JOYPAD_RIGHT");
_Static_assert(RETRO_DEVICE_ID_JOYPAD_A == 8, "RETRO_DEVICE_ID_JOYPAD_A");
_Static_assert(RETRO_DEVICE_ID_JOYPAD_X == 9, "RETRO_DEVICE_ID_JOYPAD_X");
_Static_assert(RETRO_DEVICE_ID_JOYPAD_L == 10, "RETRO_DEVICE_ID_JOYPAD_L");
_Static_assert(RETRO_DEVICE_ID_JOYPAD_R == 11, "RETRO_DEVICE_ID_JOYPAD_R");
_Static_assert(RETRO_DEVICE_ID_JOYPAD_L2 == 12, "RETRO_DEVICE_ID_JOYPAD_L2");
_Static_assert(RETRO_DEVICE_ID_JOYPAD_R2 == 13, "RETRO_DEVICE_ID_JOYPAD_R2");
_Static_assert(RETRO_DEVICE_ID_JOYPAD_L3 == 14, "RETRO_DEVICE_ID_JOYPAD_L3");
_Static_assert(RETRO_DEVICE_ID_JOYPAD_R3 == 15, "RETRO_DEVICE_ID_JOYPAD_R3");
_Static_assert(RETRO_MEMORY_SAVE_RAM == 0, "RETRO_MEMORY_SAVE_RAM");
_Static_assert(RETRO_MEMORY_RTC == 1, "RETRO_MEMORY_RTC");
_Static_assert(RETRO_MEMORY_SYSTEM_RAM == 2, "RETRO_MEMORY_SYSTEM_RAM");
_Static_assert(RETRO_MEMORY_VIDEO_RAM == 3, "RETRO_MEMORY_VIDEO_RAM");
_Static_assert(RETRO_MEMORY_ROM == 4, "RETRO_MEMORY_ROM");
_Static_assert(RETRO_MEMORY_MASK == 255, "RETRO_MEMORY_MASK");
FIELD(retro_system_info, library_name, 0, const char *);
FIELD(retro_system_info, library_version, PTR, const char *);
FIELD(retro_system_info, valid_extensions, 2 * PTR, const char *);
FIELD(retro_system_info, need_fullpath, 3 * PTR, bool);
FIELD(retro_system_info, block_extract, 3 * PTR + 1, bool);
SIZE(retro_system_info, 4 * PTR);
FIELD(retro_game_info, path, 0, const char *);
FIELD(retro_game_info, data, PTR, const void *);
FIELD(retro_game_info, size, 2 * PTR, size_t);
FIELD(retro_game_info, meta, 3 * PTR, const char *);
SIZE(retro_game_info, 4 * PTR);
FIELD(retro_game_geometry, base_width, 0, unsigned);
FIELD(retro_game_geometry, base_height, 4, unsigned);
FIELD(retro_game_geometry, max_width, 8, unsigned);
FIELD(retro_game_geometry, max_height, 12, unsigned);
FIELD(retro_game_geometry, aspect_ratio, 16, float);
SIZE(retro_game_geometry, 20);
FIELD(retro_system_timing, fps, 0, double);
FIELD(retro_system_timing, sample_rate, 8, double);
SIZE(retro_system_timing, 16);
FIELD(retro_system_av_info, geometry, 0, struct retro_game_geometry);
FIELD(retro_system_av_info, timing, 24, struct retro_system_timing);
SIZE(retro_system_av_info, 40);
FIELD(retro_log_callback, log, 0, retro_log_printf_t);
SIZE(retro_log_callback, PTR);
#undef PTR
#undef SIZE
#undef FIELD
