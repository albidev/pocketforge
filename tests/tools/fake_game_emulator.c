/* Q30 synthetic emulator for Gaming Runtime host tests. Not an emulator: it records how it
 * was launched and touches only the save directory it was given.
 * argv: <exe> <mode> <rom>. Environment must be exactly LANG=C and PF_SAVE_DIR=<dir>, or
 * only LANG=C for mode "nosave". Appends "<cwd>\t<mode>\t<rom>\t<save dir>\n" to ./calls.
 * Modes: save (append the ROM path to <save>/slot.sav, exit 0), nosave (exit 0), fail
 * (exit 3), crash (SIGSEGV), sleep (wait for a signal), wipe (truncate slot.sav, exit 0). */
#define _POSIX_C_SOURCE 200809L
#include <fcntl.h>
#include <limits.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

extern char **environ;

static const char *save_dir(void)
{
    static const char prefix[] = "PF_SAVE_DIR=";
    if (!environ || !environ[0] || strcmp(environ[0], "LANG=C") != 0) {
        return NULL;
    }
    if (!environ[1]) {
        return "";
    }
    if (environ[2] || strncmp(environ[1], prefix, sizeof prefix - 1u) != 0) {
        return NULL;
    }
    return environ[1] + sizeof prefix - 1u;
}

static int write_all(int fd, const char *text, size_t length)
{
    while (length) {
        ssize_t n = write(fd, text, length);
        if (n <= 0) {
            return 0;
        }
        text += n;
        length -= (size_t)n;
    }
    return 1;
}

static int append_line(const char *path, const char *a, const char *b, const char *c,
                       const char *d, int flags)
{
    int fd = open(path, O_WRONLY | O_CREAT | O_CLOEXEC | flags, 0600);
    if (fd < 0) {
        return 0;
    }
    const char *fields[] = {b, c, d};
    int ok = write_all(fd, a, strlen(a));
    for (size_t i = 0; i < sizeof fields / sizeof *fields && ok && fields[i]; i++) {
        ok = write_all(fd, "\t", 1) && write_all(fd, fields[i], strlen(fields[i]));
    }
    ok = ok && write_all(fd, "\n", 1);
    return close(fd) == 0 && ok;
}

int main(int argc, char **argv)
{
    char cwd[PATH_MAX];
    const char *save = save_dir();
    if (argc != 3 || !save || !getcwd(cwd, sizeof cwd)) {
        return 97;
    }
    const char *mode = argv[1];
    if (!append_line("calls", cwd, mode, argv[2], save, O_APPEND)) {
        return 98;
    }
    char slot[PATH_MAX];
    if (snprintf(slot, sizeof slot, "%s/slot.sav", save) >= (int)sizeof slot) {
        return 99;
    }
    if (strcmp(mode, "nosave") == 0) {
        return *save ? 96 : 0;
    }
    if (!*save) {
        return 96;
    }
    if (strcmp(mode, "save") == 0) {
        return append_line(slot, argv[2], NULL, NULL, NULL, O_APPEND) ? 0 : 95;
    }
    if (strcmp(mode, "wipe") == 0) {
        return append_line(slot, "", NULL, NULL, NULL, O_TRUNC) ? 0 : 95;
    }
    if (strcmp(mode, "fail") == 0) {
        return 3;
    }
    if (strcmp(mode, "crash") == 0) {
        signal(SIGSEGV, SIG_DFL);
        raise(SIGSEGV);
        return 94;
    }
    if (strcmp(mode, "sleep") == 0) {
        alarm(120);
        for (;;) {
            pause();
        }
    }
    return 93;
}
