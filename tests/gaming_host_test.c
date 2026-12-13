/* Q30 host tests: POSIX save backend and the full Gaming Runtime lifecycle with the Q21
 * process adapter and a synthetic emulator. Uses only private temporary directories.
 * Usage: gaming-host-test </absolute/fake-game-emulator> | --save-only */
#define _XOPEN_SOURCE 700
#define _POSIX_C_SOURCE 200809L
#define _DARWIN_C_SOURCE
#define _FILE_OFFSET_BITS 64
#include "pf_game_posix.h"
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#define CHECK(test) do { \
    if (!(test)) { \
        fprintf(stderr, "%s:%d: %s (errno %d)\n", __func__, __LINE__, #test, errno); \
        exit(1); \
    } \
} while (0)

static char base[512];

static void path_of(char *out, size_t size, const char *relative)
{
    CHECK(snprintf(out, size, "%s/%s", base, relative) < (int)size);
}

static void make_dir(const char *relative)
{
    char path[1024];
    path_of(path, sizeof path, relative);
    CHECK(mkdir(path, 0755) == 0);
}

static void write_text(const char *relative, const char *text)
{
    char path[1024];
    path_of(path, sizeof path, relative);
    FILE *f = fopen(path, "wb");
    CHECK(f && fputs(text, f) >= 0 && fclose(f) == 0);
}

static int read_text(const char *relative, char *out, size_t size)
{
    char path[1024];
    path_of(path, sizeof path, relative);
    FILE *f = fopen(path, "rb");
    if (!f) {
        return 0;
    }
    size_t n = fread(out, 1, size - 1u, f);
    out[n] = '\0';
    fclose(f);
    return 1;
}

static int exists(const char *relative)
{
    char path[1024];
    struct stat info;
    path_of(path, sizeof path, relative);
    return lstat(path, &info) == 0;
}

static void remove_entry(int parent, const char *name)
{
    struct stat info;
    if (fstatat(parent, name, &info, AT_SYMLINK_NOFOLLOW) != 0) {
        return;
    }
    if (S_ISDIR(info.st_mode)) {
        int fd = openat(parent, name, O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
        CHECK(fd >= 0);
        DIR *dir = fdopendir(fd);
        CHECK(dir);
        struct dirent *entry;
        while ((entry = readdir(dir))) {
            if (strcmp(entry->d_name, ".") && strcmp(entry->d_name, "..")) {
                remove_entry(dirfd(dir), entry->d_name);
            }
        }
        CHECK(closedir(dir) == 0);
        CHECK(unlinkat(parent, name, AT_REMOVEDIR) == 0);
    } else {
        CHECK(unlinkat(parent, name, 0) == 0);
    }
}

static void remove_tree(const char *path)
{
    struct stat info;
    if (lstat(path, &info) != 0) {
        return;
    }
    if (!S_ISDIR(info.st_mode)) {
        CHECK(unlink(path) == 0);
        return;
    }
    CHECK(chmod(path, 0700) == 0);
    DIR *dir = opendir(path);
    CHECK(dir);
    struct dirent *entry;
    while ((entry = readdir(dir))) {
        if (strcmp(entry->d_name, ".") && strcmp(entry->d_name, "..")) {
            remove_entry(dirfd(dir), entry->d_name);
        }
    }
    CHECK(closedir(dir) == 0);
    CHECK(rmdir(path) == 0);
}

static void fresh_base(void)
{
    if (base[0]) {
        remove_tree(base);
    }
    const char *tmp = getenv("TMPDIR");
    CHECK(snprintf(base, sizeof base, "%s/pf-gaming-XXXXXX", tmp && *tmp ? tmp : "/tmp") <
          (int)sizeof base);
    CHECK(mkdtemp(base));
    /* realpath: macOS TMPDIR goes through /var -> /private/var, a symlink hop. */
    char *real = realpath(base, NULL);
    CHECK(real && strlen(real) < sizeof base);
    strcpy(base, real);
    free(real);
}

static const char *abs_path(const char *relative)
{
    static char path[1024];
    path_of(path, sizeof path, relative);
    return path;
}

static void link_or_move(const char *from, const char *to, int symbolic)
{
    char a[1024];
    char b[1024];
    path_of(a, sizeof a, from);
    path_of(b, sizeof b, to);
    CHECK(symbolic ? symlink(a, b) == 0 : rename(a, b) == 0);
}

/* ---- pf_save_prepare / pf_save_assess ---- */
static void test_save_prepare(void)
{
    fresh_base();
    unsigned created = 99;
    char saves[1024];
    path_of(saves, sizeof saves, "saves");
    CHECK(pf_save_prepare(saves, "main/nes/a%save", &created) == PF_SAVE_ROOT_MISSING);
    CHECK(created == 0 && !exists("saves"));
    write_text("saves", "file");
    CHECK(pf_save_prepare(saves, "main/nes/a%save", &created) == PF_SAVE_ROOT_MISSING);
    CHECK(unlink(saves) == 0);
    make_dir("saves");
    CHECK(pf_save_prepare(saves, "main/nes/games/a%save", &created) == PF_SAVE_OK);
    CHECK(created == 4);
    struct stat info;
    CHECK(stat(abs_path("saves/main/nes/games/a%save"), &info) == 0 && S_ISDIR(info.st_mode));
    CHECK((info.st_mode & 0777) == 0700);
    /* Existing saves keep inode, size, mtime and bytes; a second prepare creates nothing. */
    write_text("saves/main/nes/games/a%save/slot.sav", "PROGRESS");
    CHECK(stat(abs_path("saves/main/nes/games/a%save/slot.sav"), &info) == 0);
    struct stat original = info;
    CHECK(pf_save_prepare(saves, "main/nes/games/a%save", &created) == PF_SAVE_OK);
    CHECK(created == 0);
    char text[64];
    CHECK(read_text("saves/main/nes/games/a%save/slot.sav", text, sizeof text));
    CHECK(strcmp(text, "PROGRESS") == 0);
    CHECK(stat(abs_path("saves/main/nes/games/a%save/slot.sav"), &info) == 0);
    CHECK(info.st_ino == original.st_ino && info.st_size == original.st_size);
    CHECK(info.st_mtime == original.st_mtime);
    /* NULL created is allowed. */
    CHECK(pf_save_prepare(saves, "main/nes/b%save", NULL) == PF_SAVE_OK);
    /* A symlinked root resolves to its canonical target. */
    make_dir("root-target");
    link_or_move("root-target", "root-link", 1);
    path_of(saves, sizeof saves, "root-link");
    CHECK(pf_save_prepare(saves, "main/nes/root%save", &created) == PF_SAVE_OK);
    CHECK(created == 3 && exists("root-target/main/nes/root%save"));
    CHECK(pf_save_assess(saves, "main/nes/root%save", &(pf_save_presence){0},
                         &(pf_save_inventory){0}) == PF_SAVE_OK);
    path_of(saves, sizeof saves, "saves");
    /* A symlinked component is never followed or written through. */
    make_dir("elsewhere");
    link_or_move("elsewhere", "saves/card", 1);
    CHECK(pf_save_prepare(saves, "card/nes/a%save", &created) == PF_SAVE_UNSAFE);
    CHECK(created == 0 && !exists("elsewhere/nes"));
    link_or_move("elsewhere", "saves/main/nes/c%save", 1);
    CHECK(pf_save_prepare(saves, "main/nes/c%save", &created) == PF_SAVE_UNSAFE);
    link_or_move("elsewhere", "saves/main/link", 1);
    CHECK(pf_save_prepare(saves, "main/link/deeper/save", &created) == PF_SAVE_UNSAFE);
    CHECK(!exists("elsewhere/deeper"));
    CHECK(symlink("missing-target", abs_path("dangling-root")) == 0);
    CHECK(pf_save_prepare(abs_path("dangling-root"), "a", &created) == PF_SAVE_ROOT_MISSING);
    /* A regular file in the way is UNSAFE and left untouched. */
    write_text("saves/main/gb", "not a directory");
    CHECK(pf_save_prepare(saves, "main/gb/a%save", &created) == PF_SAVE_UNSAFE);
    CHECK(read_text("saves/main/gb", text, sizeof text) && strcmp(text, "not a directory") == 0);
    /* Partial creation is counted on error. */
    write_text("saves/main/snes-file", "x");
    CHECK(pf_save_prepare(saves, "new/snes/a%save", &created) == PF_SAVE_OK && created == 3);
    if (geteuid() != 0) {
        mode_t old_mask = umask(0300 | 0077);
        CHECK(pf_save_prepare(saves, "partial/child/save", &created) == PF_SAVE_READ_ONLY);
        umask(old_mask);
        CHECK(created == 1 && exists("saves/partial"));
        CHECK(!exists("saves/partial/child"));
    } else {
        puts("partial-creation permission test skipped: running as root");
    }
    /* Read-only parent. Root bypasses permission bits, so the check needs a regular user. */
    if (geteuid() != 0) {
        make_dir("ro");
        CHECK(chmod(abs_path("ro"), 0500) == 0);
        CHECK(pf_save_prepare(abs_path("ro"), "main/nes/a%save", &created) ==
              PF_SAVE_READ_ONLY);
        CHECK(created == 0);
        CHECK(chmod(abs_path("ro"), 0700) == 0);
    }
    /* Argument errors. */
    CHECK(pf_save_prepare(NULL, "a", &created) == PF_SAVE_INVALID);
    CHECK(pf_save_prepare("saves", "a", &created) == PF_SAVE_INVALID);
    CHECK(pf_save_prepare(saves, NULL, &created) == PF_SAVE_INVALID);
    CHECK(pf_save_prepare(saves, "", &created) == PF_SAVE_INVALID);
    CHECK(pf_save_prepare(saves, "../escape", &created) == PF_SAVE_INVALID);
    CHECK(pf_save_prepare(saves, "a/../b", &created) == PF_SAVE_INVALID);
    const char invalid_utf8[] = {(char)0xff, '\0'};
    CHECK(pf_save_prepare(saves, invalid_utf8, &created) == PF_SAVE_INVALID);
    char component[PF_SAVE_MAX_COMPONENT + 2u];
    memset(component, 'c', PF_SAVE_MAX_COMPONENT + 1u);
    component[PF_SAVE_MAX_COMPONENT] = '\0';
    CHECK(pf_save_prepare(saves, component, &created) == PF_SAVE_OK);
    char component_path[1024];
    CHECK(snprintf(component_path, sizeof component_path, "%s/%s", saves, component) <
          (int)sizeof component_path);
    CHECK(created == 1 && lstat(component_path, &info) == 0 && S_ISDIR(info.st_mode));
    component[PF_SAVE_MAX_COMPONENT] = 'c';
    component[PF_SAVE_MAX_COMPONENT + 1u] = '\0';
    CHECK(pf_save_prepare(saves, component, &created) == PF_SAVE_LIMIT);
    CHECK(created == 0);
    char overlong[PF_SAVE_MAX_COMPONENT + 2u];
    memset(overlong, 'x', sizeof overlong - 1u);
    overlong[sizeof overlong - 1u] = '\0';
    CHECK(pf_save_prepare(saves, overlong, &created) == PF_SAVE_LIMIT);
    CHECK(created == 0);
    pf_save_presence presence;
    pf_save_inventory inventory;
    CHECK(pf_save_assess(saves, overlong, &presence, &inventory) == PF_SAVE_LIMIT);
    CHECK(presence == PF_SAVE_ABSENT && inventory.files == 0);
    CHECK(!exists("escape"));
}

static void make_save_suffix(char *out, size_t length)
{
    size_t used = 0;
    while (length - used > PF_SAVE_MAX_COMPONENT) {
        size_t component = PF_SAVE_MAX_COMPONENT;
        if (length - used - component == 1u) {
            component--;
        }
        memset(out + used, 'x', component);
        used += component;
        out[used++] = '/';
    }
    memset(out + used, 'x', length - used);
    out[length] = '\0';
}

static void test_save_assess(void)
{
    fresh_base();
    make_dir("saves");
    char saves[1024];
    path_of(saves, sizeof saves, "saves");
    pf_save_presence presence = PF_SAVE_PRESENT;
    pf_save_inventory inventory;
    memset(&inventory, 0xff, sizeof inventory);
    char max_path[PF_SAVE_PATH_CAPACITY];
    char over_path[PF_SAVE_PATH_CAPACITY];
    size_t max_suffix_length = PF_SAVE_PATH_CAPACITY - 2u - strlen(saves);
    make_save_suffix(max_path, max_suffix_length);
    CHECK(pf_save_assess(saves, max_path, &presence, &inventory) == PF_SAVE_OK);
    CHECK(presence == PF_SAVE_ABSENT && !exists("saves/x"));
    unsigned created = 0;
    CHECK(pf_save_prepare(saves, max_path, &created) == PF_SAVE_OK && created > 0);
    make_save_suffix(over_path, max_suffix_length + 1u);
    CHECK(pf_save_assess(saves, over_path, &presence, &inventory) == PF_SAVE_LIMIT);
    CHECK(presence == PF_SAVE_ABSENT && inventory.files == 0);
    CHECK(pf_save_prepare(saves, over_path, &created) == PF_SAVE_LIMIT);
    CHECK(created == 0);
    CHECK(pf_save_assess(saves, "main/nes/a%save", &presence, &inventory) == PF_SAVE_OK);
    char encoded_input[401];
    memset(encoded_input, 'Z', 80);
    for (size_t i = 80; i < 400; i += 80) {
        encoded_input[i] = '/';
        memset(encoded_input + i + 1u, 'Z', 79);
    }
    encoded_input[400] = '\0';
    char derived[PF_SAVE_PATH_CAPACITY];
    size_t offset;
    CHECK(pf_save_path(saves, strlen(saves), "main", 7, encoded_input, 400, derived,
                       sizeof derived, &offset) == PF_SAVE_OK);
    const char *suffix = derived + offset;
    CHECK(strlen(suffix) > 1023u);
    CHECK(pf_save_assess(saves, suffix, &presence, &inventory) == PF_SAVE_OK);
    CHECK(presence == PF_SAVE_ABSENT && !exists("saves/main"));
    CHECK(pf_save_prepare(saves, suffix, NULL) == PF_SAVE_OK);
    CHECK(pf_save_assess(saves, suffix, &presence, &inventory) == PF_SAVE_OK);
    CHECK(presence == PF_SAVE_EMPTY);
    char max_rom[PF_STORAGE_MAX_RELATIVE + 1u];
    size_t max_used = 0;
    for (unsigned part = 0; part < 11u; part++) {
        size_t component_size = part == 10u ? 79u : 85u;
        memset(max_rom + max_used, 'Q', component_size);
        max_used += component_size;
        max_rom[max_used++] = '/';
    }
    memset(max_rom + max_used, 'Q', 83u);
    max_used += 83u;
    CHECK(max_used == PF_STORAGE_MAX_RELATIVE);
    max_rom[max_used] = '\0';
    CHECK(pf_save_path("/", 1, "abcdefghijklmnopqrstuvwxyz012345", 13, max_rom,
                       max_used, derived, sizeof derived, &offset) == PF_SAVE_OK);
    const char *max_suffix = derived + offset;
    CHECK(strlen(max_suffix) == 3096u);
    CHECK(pf_save_assess(saves, max_suffix, &presence, &inventory) == PF_SAVE_OK);
    CHECK(presence == PF_SAVE_ABSENT);
    CHECK(pf_save_prepare(saves, max_suffix, NULL) == PF_SAVE_OK);
    CHECK(pf_save_assess(saves, max_suffix, &presence, &inventory) == PF_SAVE_OK);
    CHECK(presence == PF_SAVE_EMPTY);
    CHECK(pf_save_prepare(saves, "main/nes/a%save", NULL) == PF_SAVE_OK);
    CHECK(pf_save_assess(saves, "main/nes/a%save", &presence, &inventory) == PF_SAVE_OK);
    CHECK(presence == PF_SAVE_EMPTY && !inventory.truncated);
    write_text("saves/main/nes/a%save/slot.sav", "12345");
    make_dir("saves/main/nes/a%save/states");
    write_text("saves/main/nes/a%save/states/1.st", "123");
    write_text("outside.bin", "0123456789");
    link_or_move("outside.bin", "saves/main/nes/a%save/link", 1);
    CHECK(mkfifo(abs_path("saves/main/nes/a%save/fifo"), 0600) == 0);
    CHECK(pf_save_assess(saves, "main/nes/a%save", &presence, &inventory) == PF_SAVE_OK);
    CHECK(presence == PF_SAVE_PRESENT);
    CHECK(inventory.files == 2 && inventory.directories == 1 && inventory.other == 2);
    CHECK(inventory.bytes == 8 && !inventory.truncated); /* the symlink target is not counted */
    /* A symlinked save directory or component is UNSAFE; outputs stay zero. */
    link_or_move("saves/main/nes/a%save", "saves/main/nes/l%save", 1);
    CHECK(pf_save_assess(saves, "main/nes/l%save", &presence, &inventory) == PF_SAVE_UNSAFE);
    CHECK(presence == PF_SAVE_ABSENT && inventory.files == 0);
    write_text("saves/main/gb", "file");
    CHECK(pf_save_assess(saves, "main/gb/a%save", &presence, &inventory) == PF_SAVE_UNSAFE);
    CHECK(pf_save_assess(abs_path("missing"), "a", &presence, &inventory) ==
          PF_SAVE_ROOT_MISSING);
    CHECK(symlink("missing-target", abs_path("dangling-root")) == 0);
    CHECK(pf_save_assess(abs_path("dangling-root"), "a", &presence, &inventory) ==
          PF_SAVE_ROOT_MISSING);
    CHECK(pf_save_assess(saves, "a", NULL, &inventory) == PF_SAVE_INVALID);
    CHECK(pf_save_assess(saves, "a", &presence, NULL) == PF_SAVE_INVALID);
    CHECK(pf_save_assess(saves, "/a", &presence, &inventory) == PF_SAVE_INVALID);
    const char invalid_utf8[] = {(char)0xff, '\0'};
    CHECK(pf_save_assess(saves, invalid_utf8, &presence, &inventory) == PF_SAVE_INVALID);
    /* Depth bound: a directory at depth PF_SAVE_MAX_DEPTH is counted, not descended. */
    char deep[256] = "d";
    CHECK(pf_save_prepare(saves, deep, NULL) == PF_SAVE_OK);
    for (unsigned depth = 1; depth <= PF_SAVE_MAX_DEPTH; depth++) {
        strcat(deep, "/d");
        CHECK(pf_save_prepare(saves, deep, NULL) == PF_SAVE_OK);
    }
    char deep_file[300];
    snprintf(deep_file, sizeof deep_file, "saves/%s/x", deep);
    write_text(deep_file, "x");
    CHECK(pf_save_assess(saves, "d", &presence, &inventory) == PF_SAVE_OK);
    CHECK(inventory.directories == PF_SAVE_MAX_DEPTH && inventory.files == 0);
    CHECK(inventory.truncated == 1);
    deep[strlen(deep) - 2u] = '\0';
    snprintf(deep_file, sizeof deep_file, "saves/%s/y", deep);
    write_text(deep_file, "yy");
    CHECK(pf_save_assess(saves, "d", &presence, &inventory) == PF_SAVE_OK);
    CHECK(inventory.files == 1 && inventory.bytes == 2 && inventory.truncated == 1);
}

static void test_save_entry_bound(void)
{
    fresh_base();
    make_dir("saves");
    make_dir("saves/many");
    char saves[1024];
    path_of(saves, sizeof saves, "saves");
    char name[64];
    for (unsigned i = 0; i < PF_SAVE_MAX_ENTRIES; i++) {
        snprintf(name, sizeof name, "saves/many/%u", i);
        write_text(name, "");
    }
    pf_save_presence presence;
    pf_save_inventory inventory;
    CHECK(pf_save_assess(saves, "many", &presence, &inventory) == PF_SAVE_OK);
    CHECK(inventory.files == PF_SAVE_MAX_ENTRIES && !inventory.truncated);
    write_text("saves/many/extra", "");
    CHECK(pf_save_assess(saves, "many", &presence, &inventory) == PF_SAVE_OK);
    CHECK(inventory.files == PF_SAVE_MAX_ENTRIES && inventory.truncated == 1);
}

/* ---- full lifecycle with the process adapter ---- */
static const char map_text[] =
    "PFEM 1\n"
    "gb\tbin/fake-game\t\tfail\t{rom}\n"
    "gba\tbin/fake-game\t\tcrash\t{rom}\n"
    "nes\tbin/fake-game\t\tsave\t{rom}\n"
    "pce\tbin/fake-game\t\tnosave\t{rom}\n"
    "sms\tbin/fake-game\t\twipe\t{rom}\n"
    "snes\tbin/fake-game\t\tsleep\t{rom}\n"
    "wonderswan\tbin/missing\t\t{rom}\n";
enum { GB = 3, GBA = 4, NES = 7, PCE = 9, SMS = 11, SNES = 12, WS = 13 };

static pf_emulator_map map;
static pf_emu_registry registry;
static pf_game_session session;
static pf_game_posix posix;

static uint64_t monotonic_ms(void *context)
{
    (void)context;
    struct timespec now;
    CHECK(clock_gettime(CLOCK_MONOTONIC, &now) == 0);
    return (uint64_t)now.tv_sec * 1000u + (uint64_t)now.tv_nsec / 1000000u;
}

static void pause_ms(unsigned ms)
{
    struct timespec delay = {0, (long)ms * 1000000L};
    nanosleep(&delay, NULL);
}

static void copy_file(const char *from, const char *to, mode_t mode)
{
    int in = open(from, O_RDONLY | O_CLOEXEC);
    int out = open(to, O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, mode);
    CHECK(in >= 0 && out >= 0);
    char buffer[65536];
    ssize_t n;
    while ((n = read(in, buffer, sizeof buffer)) > 0) {
        CHECK(write(out, buffer, (size_t)n) == n);
    }
    CHECK(n == 0 && close(in) == 0 && close(out) == 0);
    CHECK(chmod(to, mode) == 0);
}

static pf_emulator_span span(const char *text)
{
    return (pf_emulator_span){text, strlen(text)};
}

static void lifecycle_setup(const char *fake)
{
    fresh_base();
    make_dir("emu");
    make_dir("emu/bin");
    copy_file(fake, abs_path("emu/bin/fake-game"), 0755);
    make_dir("roms");
    make_dir("roms/games");
    write_text("roms/games/Quest.nes", "synthetic rom");
    write_text("roms/Tetrominoes.gb", "synthetic rom");
    write_text("roms/Crash.gba", "synthetic rom");
    write_text("roms/Wipe.sms", "synthetic rom");
    write_text("roms/Long.sfc", "synthetic rom");
    write_text("roms/Free.pce", "synthetic rom");
    write_text("roms/Missing.ws", "synthetic rom");
    make_dir("saves");
    CHECK(pf_emulator_parse(&map, map_text, sizeof map_text - 1u) == PF_EMULATOR_OK);
    CHECK(pf_emu_registry_init(&registry, PF_EMU_ABI_HOST, PF_RUNTIME_RES_ALL) == PF_EMU_OK);
    CHECK(pf_emu_registry_add_pfem(&registry, &map, PF_EMU_ABI_HOST, PF_RUNTIME_RES_ALL) ==
          PF_EMU_OK);
    pf_emu_probe probe = {pf_game_posix_probe, NULL};
    char emu[1024];
    path_of(emu, sizeof emu, "emu");
    CHECK(pf_emu_registry_discover(&registry, span(emu), &probe) == PF_EMU_OK);
    for (size_t i = 0; i < registry.count; i++) {
        pf_emu_state expected = registry.records[i].system == WS ? PF_EMU_STATE_MISSING_EXECUTABLE
                                                                  : PF_EMU_STATE_AVAILABLE;
        CHECK(registry.records[i].state == expected);
    }
    pf_game_host host;
    pf_game_posix_host(&posix, &host);
    pf_game_session_init(&session, &registry, &host, monotonic_ms, NULL);
}

/* request_for reuses these buffers: build a fresh request for every play. */
static char rom_root[1024];
static char save_root[1024];
static char game_id[2048];

static pf_game_request request_for(uint32_t system, const char *relative)
{
    path_of(rom_root, sizeof rom_root, "roms");
    path_of(save_root, sizeof save_root, "saves");
    snprintf(game_id, sizeof game_id, "game:v1:main:%u:%s", (unsigned)system, relative);
    pf_game_request r = {0};
    r.game_id = game_id;
    r.system = system;
    r.rom_root = span(rom_root);
    r.relative = span(relative);
    r.save_mode = PF_GAME_SAVE_REQUIRED;
    r.save_root = span(save_root);
    r.timeout_ms = 20000;
    return r;
}

static pf_game_status play(pf_game_request r)
{
    pf_game_status status = pf_game_prepare(&session, &r);
    if (status != PF_GAME_OK) {
        return status;
    }
    status = pf_game_start(&session);
    for (unsigned i = 0; status == PF_GAME_OK && i < 2000; i++) {
        pause_ms(5);
        status = pf_game_step(&session);
    }
    CHECK(session.state == PF_GAME_FINISHED);
    CHECK(session.runtime.launcher_restored && session.runtime.held_resources == 0);
    CHECK(posix.process.pid == 0);
    return status;
}

static unsigned call_count(void)
{
    char text[8192];
    if (!read_text("emu/calls", text, sizeof text)) {
        return 0;
    }
    unsigned lines = 0;
    for (const char *p = text; *p; p++) {
        lines += *p == '\n';
    }
    return lines;
}

static void check_quest_save(const char *expected)
{
    char actual[8192];
    CHECK(read_text("saves/main/nes/games/%51uest.nes%save/slot.sav", actual,
                    sizeof actual));
    CHECK(strcmp(actual, expected) == 0);
}

static void prepare_long_rom_root(char *root, size_t target)
{
    size_t used = strlen(base);
    CHECK(used < target);
    memcpy(root, base, used);
    while (used < target) {
        root[used++] = '/';
        size_t part = target - used;
        if (part > 200u) {
            part = 200u;
        }
        memset(root + used, 'r', part);
        used += part;
        root[used] = '\0';
        if (mkdir(root, 0700) != 0) {
            struct stat info;
            CHECK(errno == EEXIST && stat(root, &info) == 0 && S_ISDIR(info.st_mode));
        }
    }
}

static void test_process_string_limit(const char *fake)
{
    lifecycle_setup(fake);
    char root[PF_EMULATOR_MAX_ROOT + 1u];
    prepare_long_rom_root(root, PF_PROCESS_STRING_MAX - 6u);
    char rom[PF_STORAGE_MAX_PATH];
    CHECK(snprintf(rom, sizeof rom, "%s/a.nes", root) < (int)sizeof rom);
    write_text("roms/unused", "unused");
    FILE *file = fopen(rom, "wb");
    CHECK(file && fputs("synthetic ROM", file) >= 0 && fclose(file) == 0);
    pf_game_request request = request_for(NES, "a.nes");
    request.rom_root = span(root);
    CHECK(pf_game_prepare(&session, &request) == PF_GAME_OK);
    CHECK(strlen(session.request.argv[2]) == PF_PROCESS_STRING_MAX);
    CHECK(session.report.save_directories_created == 3);
    CHECK(pf_game_cancel(&session) == PF_GAME_CANCELLED);
    prepare_long_rom_root(root, PF_PROCESS_STRING_MAX - 5u);
    request.rom_root = span(root);
    CHECK(pf_game_prepare(&session, &request) == PF_GAME_PLAN);
    CHECK(session.report.plan == PF_EMULATOR_LIMIT);
    CHECK(session.report.save_directories_created == 0);
}

static void test_lifecycle(const char *fake)
{
    lifecycle_setup(fake);
    /* First play creates the per-game directory and the emulator writes a save into it. */
    pf_game_request quest = request_for(NES, "games/Quest.nes");
    CHECK(play(quest) == PF_GAME_EXITED);
    CHECK(session.report.save_before == PF_SAVE_ABSENT);
    CHECK(session.report.save_directories_created == 4);
    CHECK(session.report.save_after == PF_SAVE_PRESENT);
    CHECK(session.report.inventory_after.files == 1);
    CHECK(!session.report.save_shrunk && strcmp(session.report.emulator_id, "nes") == 0);
    char text[8192];
    CHECK(read_text("saves/main/nes/games/%51uest.nes%save/slot.sav", text, sizeof text));
    char expected[8192];
    snprintf(expected, sizeof expected, "%s/games/Quest.nes\n", rom_root);
    CHECK(strcmp(text, expected) == 0);
    CHECK(read_text("emu/calls", text, sizeof text));
    snprintf(expected, sizeof expected,
             "%s/emu\tsave\t%s/games/Quest.nes\t%s/main/nes/games/%%51uest.nes%%save\n", base,
             rom_root, save_root);
    CHECK(strcmp(text, expected) == 0);
    /* Repeated launch: the save is preserved and extended, nothing is recreated. */
    CHECK(play(quest) == PF_GAME_EXITED);
    CHECK(session.report.save_before == PF_SAVE_PRESENT);
    CHECK(session.report.save_directories_created == 0);
    size_t line = strlen(rom_root) + strlen("/games/Quest.nes\n");
    CHECK(session.report.inventory_before.bytes == line);
    CHECK(session.report.inventory_after.bytes == 2u * line);
    char quest_snapshot[8192];
    CHECK(read_text("saves/main/nes/games/%51uest.nes%save/slot.sav", quest_snapshot,
                    sizeof quest_snapshot));
    CHECK(!session.report.save_shrunk && call_count() == 2);
    /* Nonzero exit and crash are reported; the launcher is restored each time. */
    CHECK(play(request_for(GB, "Tetrominoes.gb")) == PF_GAME_FAILED);
    check_quest_save(quest_snapshot);
    CHECK(session.report.runtime_result == PF_RUNTIME_RESULT_FAILED);
    CHECK(play(request_for(GBA, "Crash.gba")) == PF_GAME_CRASHED);
    check_quest_save(quest_snapshot);
    CHECK(session.report.runtime_result == PF_RUNTIME_RESULT_CRASHED);
    CHECK(call_count() == 4);
    /* SAVE_NONE exports no PF_SAVE_DIR (the fake exits 96 otherwise). */
    pf_game_request free_play = request_for(PCE, "Free.pce");
    free_play.save_mode = PF_GAME_SAVE_NONE;
    CHECK(play(free_play) == PF_GAME_EXITED);
    CHECK(!exists("saves/main/pce"));
    /* An emulator that truncates its save is flagged; PocketForge does not repair it. */
    CHECK(pf_save_prepare(save_root, "main/sms/%57ipe.sms%save", NULL) == PF_SAVE_OK);
    write_text("saves/main/sms/%57ipe.sms%save/slot.sav", "OLD PROGRESS");
    CHECK(play(request_for(SMS, "Wipe.sms")) == PF_GAME_EXITED);
    CHECK(session.report.save_shrunk == 1);
    CHECK(session.report.inventory_before.bytes == 12 && session.report.inventory_after.bytes == 1);
    /* Unavailable emulator and missing ROM fail before any process starts. */
    unsigned before = call_count();
    CHECK(play(request_for(WS, "Missing.ws")) == PF_GAME_NO_EMULATOR);
    CHECK(session.report.selection == PF_EMU_NONE_AVAILABLE);
    CHECK(session.report.emulator_state == PF_EMU_STATE_MISSING_EXECUTABLE);
    CHECK(play(request_for(NES, "games/Absent.nes")) == PF_GAME_ROM_MISSING);
    CHECK(session.report.rom == PF_EMU_PROBE_MISSING);
    CHECK(!exists("saves/main/nes/games/%41bsent.nes%save"));
    CHECK(call_count() == before);
    /* Executable removed after discovery: the adapter reports a launch failure. */
    link_or_move("emu/bin/fake-game", "emu/bin/moved", 0);
    CHECK(play(request_for(NES, "games/Quest.nes")) == PF_GAME_LAUNCH);
    check_quest_save(quest_snapshot);
    CHECK(session.report.runtime_result == PF_RUNTIME_RESULT_FAILED);
    link_or_move("emu/bin/moved", "emu/bin/fake-game", 0);
    /* Cancellation of a running game. */
    pf_game_request sleeper = request_for(SNES, "Long.sfc");
    CHECK(pf_game_prepare(&session, &sleeper) == PF_GAME_OK);
    CHECK(pf_game_start(&session) == PF_GAME_OK);
    for (unsigned i = 0; i < 400 && call_count() == before; i++) {
        pause_ms(5);
        CHECK(pf_game_step(&session) == PF_GAME_OK);
    }
    CHECK(call_count() == before + 1u);
    CHECK(pf_game_cancel(&session) == PF_GAME_CANCELLED);
    CHECK(session.runtime.launcher_restored && posix.process.pid == 0);
    CHECK(session.report.runtime_result == PF_RUNTIME_RESULT_CANCELLED);
    check_quest_save(quest_snapshot);
    /* Timeout. */
    sleeper.timeout_ms = 100;
    CHECK(play(sleeper) == PF_GAME_TIMEOUT);
    check_quest_save(quest_snapshot);
    /* The original save survived every failure path above. */
    CHECK(read_text("saves/main/nes/games/%51uest.nes%save/slot.sav", text, sizeof text));
    CHECK(strlen(text) == 2u * (strlen(rom_root) + strlen("/games/Quest.nes\n")));
}

int main(int argc, char **argv)
{
    /* --save-only skips process launches (qemu-user cannot execve the target binary). */
    int save_only = argc == 2 && strcmp(argv[1], "--save-only") == 0;
    if (argc != 2 || (!save_only && argv[1][0] != '/')) {
        fprintf(stderr, "usage: %s /absolute/fake-game-emulator | --save-only\n", argv[0]);
        return 2;
    }
    test_save_prepare();
    test_save_assess();
    test_save_entry_bound();
    if (!save_only) {
        test_process_string_limit(argv[1]);
        test_lifecycle(argv[1]);
    }
    remove_tree(base);
    puts(save_only ? "gaming host (save only): ok" : "gaming host: ok");
    return 0;
}
