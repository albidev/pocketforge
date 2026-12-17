/* Synthetic data only, including in QEMU. */
#include "snapshot.h"
#include "retro.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

void retro_init(void);
void retro_deinit(void);
void retro_set_environment(retro_environment_t);
void retro_set_video_refresh(retro_video_refresh_t);
bool retro_load_game(const struct retro_game_info *);
void retro_unload_game(void);
void retro_run(void);
void retro_reset(void);

static unsigned reads, frames;
static int missing, unit, cells = 1, bytes = 8;
static unsigned char reg[] = {0,0,0,0,0x0a,0xf9,0x1e,0x50};
static const char *mem = "MemTotal:    143280 kB\nMemFree: 0 kB\n";
static const char *cmd = "root=/dev/ram0 token=private init=/linuxrc console=tty1\n";
static const char *mount_table = "rootfs / rootfs rw 0 0\n/dev/mmcblk0p1 /mnt/sdcard vfat rw,noexec,nodev 0 0\n";
static const char *comm = "init\n";

int read_probe(const char *path, unsigned char *data, size_t limit)
{
    reads++;
    if (missing) return -1;
    const unsigned char one[] = {0,0,0,(unsigned char)cells};
    const void *value = NULL;
    size_t n = 0;
    if (!strcmp(path, "/proc/meminfo")) value = mem;
    else if (!strcmp(path, "/proc/cmdline")) value = cmd;
    else if (!strcmp(path, "/proc/self/mounts")) value = mount_table;
    else if (!strcmp(path, "/proc/1/comm")) value = comm;
    else if (!strcmp(path, "/proc/device-tree/#address-cells") ||
             !strcmp(path, "/proc/device-tree/#size-cells")) {
        value = one; n = sizeof one;
    } else if (!strcmp(path, "/proc/device-tree/memory/reg") ||
               !strcmp(path, "/proc/device-tree/memory@0/reg")) {
        if (unit != 2 && (!!strchr(path, '@') != unit)) return -1;
        value = reg; n = (size_t)bytes;
    } else assert(0);
    if (!n) n = strlen(value);
    if (n > limit) return -1;
    memcpy(data, value, n);
    return (int)n;
}

static bool env(unsigned op, void *arg)
{
    assert(op == 10 && *(enum retro_pixel_format *)arg == RETRO_PIXEL_FORMAT_RGB565);
    return true;
}

static void video(const void *p, unsigned w, unsigned h, size_t pitch)
{
    assert(p && w == 640 && h == 480 && pitch == 1280);
    const uint16_t *f = p;
    assert(f[0] == (frames < 2 ? 0x10a2 : 0x0842));
    if (!frames) {
        FILE *out = fopen("build/synthetic.rgb565", "wb");
        assert(out && fwrite(f, 2, w*h, out) == w*h && !fclose(out));
    }
    frames++;
}

int main(void)
{
    pf_snapshot snap;
    const char *ok[] = {"143280 KIB","0AF91E50","RAM0","LINUXRC","INIT","ROOTFS","PRESENT"};
    pf_collect(&snap, read_probe);
    for (int i = 0; i < FIELD_COUNT; i++) assert(!strcmp(snap.value[i], ok[i]));
    struct retro_game_info game = {.path = "fixture.nes"};
    retro_init();
    assert(!retro_load_game(&game));
    retro_set_video_refresh(video);
    retro_set_environment(env);
    assert(!retro_load_game(NULL));
    reads = 0;
    assert(retro_load_game(&game));
    assert(reads == 8);
    retro_run(); retro_reset(); retro_run(); retro_unload_game(); retro_run();
    assert(reads == 8 && frames == 2);
    missing = 1;
    retro_set_environment(NULL);
    assert(retro_load_game(&game));
    retro_run(); retro_deinit(); retro_run();
    assert(frames == 3 && reads > 8);
    pf_collect(&snap, read_probe);
    for (int i = 0; i < FIELD_COUNT; i++) assert(!strcmp(snap.value[i], "UNKNOWN"));
    missing = 0; unit = 1; reg[4] = 2;
    cmd = "xroot=/dev/ram0 root=/private init=/secret -- root=/dev/ram0\n";
    comm = "private\n";
    mount_table = "dev /mnt/sdcard2 vfat noexec 0 0\ndev /mnt/sdcard vfat rw,noexecx 0 0\n";
    mem = "MemTotal: 4294967296 kB\n";
    pf_collect(&snap, read_probe);
    const char *alt[] = {"UNKNOWN","02F91E50","OTHER","OTHER","OTHER","UNKNOWN","NOT LISTED"};
    for (int i = 0; i < FIELD_COUNT; i++) assert(!strcmp(snap.value[i], alt[i]));
    unit = 2;
    cmd = "root=/dev/ram0 root=/dev/ram0 init=/linuxrc init=/linuxrc\n";
    mount_table = "dev / tmpfs rw 0 0\ndev / ext4 rw 0 0\n";
    pf_collect(&snap, read_probe);
    assert(!strcmp(snap.value[DT_LENGTH], "UNKNOWN"));
    assert(!strcmp(snap.value[ROOT_ARG], "MULTIPLE"));
    assert(!strcmp(snap.value[INIT_ARG], "MULTIPLE"));
    assert(!strcmp(snap.value[ROOT_FS], "MULTIPLE"));
    unit = 0; bytes = 7; cmd = "root=/dev/ram0";
    mount_table = "dev /mnt/sdcard vfat rw 0";
    pf_collect(&snap, read_probe);
    assert(!strcmp(snap.value[DT_LENGTH], "UNKNOWN"));
    assert(!strcmp(snap.value[ROOT_ARG], "UNKNOWN"));
    assert(!strcmp(snap.value[SD_EXEC], "UNKNOWN"));
    bytes = 8; cells = 2;
    static char large[9000];
    memset(large, 'x', sizeof large - 1);
    cmd = large;
    pf_collect(&snap, read_probe);
    assert(!strcmp(snap.value[DT_LENGTH], "UNKNOWN"));
    assert(!strcmp(snap.value[ROOT_ARG], "UNKNOWN"));
    puts("[PASS] B09 synthetic profiles, redaction, lifecycle and frame formats");
    return 0;
}
