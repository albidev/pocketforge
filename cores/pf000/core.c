#include "libretro.h"

enum { WIDTH = 320, HEIGHT = 240, BUTTONS = 16 };
static retro_environment_t environment;
static retro_input_poll_t poll_input;
static retro_input_state_t input_state;
static retro_video_refresh_t refresh;
static bool loaded;
static bool joypad = true;
static unsigned counter;
static uint16_t pixels[HEIGHT * WIDTH];
_Static_assert(sizeof(pixels) / sizeof(pixels[0]) == WIDTH * HEIGHT,
               "refresh exposes a single array of RGB565 pixels");

unsigned retro_api_version(void)
{
    return RETRO_API_VERSION;
}

void retro_set_environment(retro_environment_t cb)
{
    bool no_game = true;
    environment = cb;
    if (cb) cb(RETRO_ENVIRONMENT_SET_SUPPORT_NO_GAME, &no_game);
}

void retro_set_video_refresh(retro_video_refresh_t cb)
{
    refresh = cb;
}

void retro_set_input_poll(retro_input_poll_t cb)
{
    poll_input = cb;
}

void retro_set_input_state(retro_input_state_t cb)
{
    input_state = cb;
}

void retro_set_audio_sample(retro_audio_sample_t cb)
{
    (void)cb;
}

void retro_set_audio_sample_batch(retro_audio_sample_batch_t cb)
{
    (void)cb;
}

void retro_init(void)
{
    struct retro_log_callback sink = {0};
    if (environment && environment(RETRO_ENVIRONMENT_GET_LOG_INTERFACE, &sink) && sink.log) {
        sink.log(RETRO_LOG_INFO, "PF-000 ready\n");
    }
}

void retro_reset(void)
{
    counter = 0;
}

void retro_unload_game(void)
{
    loaded = false;
}

void retro_deinit(void)
{
    retro_unload_game();
    environment = NULL;
    refresh = NULL;
    poll_input = NULL;
    input_state = NULL;
    joypad = true;
}

void retro_get_system_info(struct retro_system_info *info)
{
    info->library_name = "PF-000";
    info->library_version = "1";
    info->valid_extensions = "";
    info->need_fullpath = false;
    info->block_extract = false;
}

void retro_get_system_av_info(struct retro_system_av_info *info)
{
    info->geometry.base_width = WIDTH;
    info->geometry.base_height = HEIGHT;
    info->geometry.max_width = WIDTH;
    info->geometry.max_height = HEIGHT;
    info->geometry.aspect_ratio = 4.0f / 3.0f;
    info->timing.fps = 60.0;
    info->timing.sample_rate = 48000.0;
}

bool retro_load_game(const struct retro_game_info *game)
{
    enum retro_pixel_format format = RETRO_PIXEL_FORMAT_RGB565;
    if (game || !environment) {
        return false;
    }
    if (!environment(RETRO_ENVIRONMENT_SET_PIXEL_FORMAT, &format)) {
        return false;
    }
    retro_reset();
    loaded = true;
    return true;
}

bool retro_load_game_special(unsigned type, const struct retro_game_info *info, size_t count)
{
    (void)type;
    (void)info;
    (void)count;
    return false;
}

void retro_set_controller_port_device(unsigned port, unsigned device)
{
    if (port == 0) joypad = device == RETRO_DEVICE_JOYPAD;
}

static void draw_bits(unsigned top, unsigned count, unsigned value)
{
    for (unsigned bit = 0; bit < count; bit++) {
        unsigned left = 4 + 20 * bit;
        uint16_t color = (value & (1u << bit)) ? 0xffff : 0;
        for (unsigned y = top; y < top + 16; y++) {
            for (unsigned x = left; x < left + 16; x++) {
                pixels[y * WIDTH + x] = color;
            }
        }
    }
}

void retro_run(void)
{
    static const uint16_t bars[] = {0xf800, 0x07e0, 0x001f, 0x8410};
    if (!loaded || !refresh || !poll_input || !input_state) return;
    poll_input();
    unsigned buttons = 0;
    for (unsigned id = 0; joypad && id < BUTTONS; id++) {
        if (input_state(0, RETRO_DEVICE_JOYPAD, 0, id)) {
            buttons |= 1u << id;
        }
    }
    for (unsigned y = 0; y < HEIGHT; y++) {
        for (unsigned x = 0; x < WIDTH; x++) {
            pixels[y * WIDTH + x] = bars[x / 80];
        }
    }
    draw_bits(48, 4, counter);
    draw_bits(144, BUTTONS, buttons);
    refresh(pixels, WIDTH, HEIGHT, WIDTH * sizeof(pixels[0]));
    counter = (counter + 1) % 16;
}

size_t retro_serialize_size(void)
{
    return 0;
}

bool retro_serialize(void *data, size_t size)
{
    (void)data;
    (void)size;
    return false;
}

bool retro_unserialize(const void *data, size_t size)
{
    (void)data;
    (void)size;
    return false;
}

void retro_cheat_reset(void)
{
}

void retro_cheat_set(unsigned index, bool enabled, const char *code)
{
    (void)index;
    (void)enabled;
    (void)code;
}

unsigned retro_get_region(void)
{
    return RETRO_REGION_NTSC;
}

void *retro_get_memory_data(unsigned id)
{
    (void)id;
    return NULL;
}

size_t retro_get_memory_size(unsigned id)
{
    (void)id;
    return 0;
}
