#define _FILE_OFFSET_BITS 64
#define _XOPEN_SOURCE 700
#define _POSIX_C_SOURCE 200809L
#define _DARWIN_C_SOURCE
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

extern char **environ;

/* Every invocation appends exactly one NUL-delimited record to the emulator's own directory. */
int main(int argc, char **argv)
{
    char cwd[1024];
    if (argc != 3 || !getcwd(cwd, sizeof cwd)) {
        return 2;
    }
    FILE *file = fopen("calls", "ab");
    if (!file) {
        return 2;
    }
    if (!environ[0] || strcmp(environ[0], "LANG=C") || environ[1]) {
        return 2;
    }
    char *fields[] = {cwd, argv[0], argv[1], argv[2], environ[0]};
    for (size_t i = 0; i < sizeof fields / sizeof *fields; i++) {
        if (fwrite(fields[i], strlen(fields[i]) + 1, 1, file) != 1) {
            return 2;
        }
    }
    if (fclose(file)) {
        return 2;
    }
    if (!strcmp(argv[1], "signal")) {
        raise(SIGTERM);
    }
    if (!strcmp(argv[1], "sleep")) {
        /* Last resort if the harness dies. Q21 ordinarily cancels this waiting child. */
        const unsigned orphan_alarm_seconds = 120;
        alarm(orphan_alarm_seconds);
        for (;;) {
            pause();
        }
    }
    return !strcmp(argv[1], "record") ? 0 : atoi(argv[1]);
}
