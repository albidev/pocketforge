#define _XOPEN_SOURCE 700
#define _POSIX_C_SOURCE 200809L
#define _DARWIN_C_SOURCE
#define _FILE_OFFSET_BITS 64
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <unistd.h>

extern char **environ;

static int put_string(FILE *out, const char *s) {
    size_t size = strlen(s) + 1;
    return fwrite(s, 1, size, out) == size;
}

static int record(int argc, char **argv) {
    char cwd[PATH_MAX];
    if (!getcwd(cwd, sizeof cwd)) {
        return 2;
    }
    FILE *out = fopen(argv[2], "wb");
    if (!out || !put_string(out, cwd)) {
        return 2;
    }
    for (int i = 0; i < argc; i++) {
        if (!put_string(out, argv[i])) {
            return 2;
        }
    }
    for (char **entry = environ; *entry; entry++) {
        if (!put_string(out, *entry)) {
            return 2;
        }
    }
    return fclose(out) == 0 ? 0 : 2;
}

static volatile sig_atomic_t term_marker;

static void record_term(int sig) {
    (void)sig;
    char byte = 'T';
    if (write(term_marker, &byte, 1) != 1) {
        _exit(2);
    }
}

static int sleeper(const char *mode, const char *ready) {
    int notify = -1;
    if (strcmp(mode, "grandchild") == 0 || strcmp(mode, "orphan") == 0) {
        int ready_pipe[2];
        if (pipe(ready_pipe) < 0) {
            return 2;
        }
        pid_t child = fork();
        if (child < 0) {
            return 2;
        }
        if (child > 0) {
            close(ready_pipe[1]);
            if (strcmp(mode, "orphan") == 0) {
                char byte;
                return read(ready_pipe[0], &byte, 1) == 1 ? 0 : 2;
            }
            for (;;) {
                pause();
            }
        }
        close(ready_pipe[0]);
        notify = ready_pipe[1];
        alarm(5);
    }
    if (strcmp(mode, "sleep") != 0 && signal(SIGTERM, SIG_IGN) == SIG_ERR) {
        return 2;
    }
    int fd = open(ready, O_CREAT | O_WRONLY, 0600);
    struct flock lock = {.l_type = F_WRLCK, .l_whence = SEEK_SET};
    if (fd < 0) {
        return 2;
    }
    if (strcmp(mode, "grandchild") == 0) {
        term_marker = fd;
        if (signal(SIGTERM, record_term) == SIG_ERR) {
            return 2;
        }
    }
    if (fcntl(fd, F_SETLK, &lock) < 0) {
        return 2;
    }
    if (notify >= 0) {
        if (strcmp(mode, "orphan") == 0 && write(notify, "r", 1) != 1) {
            return 2;
        }
        close(notify);
    }
    for (;;) {
        pause();
    }
}

int main(int argc, char **argv) {
    if (argc == 2 && !strcmp(argv[1], "--exec-probe")) {
        const char *code = getenv("PF_TEST_PROBE_EXIT");
        return code ? atoi(code) : 0;
    }
    struct stat input;
    struct stat null_device;
    if (getpgrp() != getpid() || fstat(STDIN_FILENO, &input) || stat("/dev/null", &null_device)
        || !S_ISCHR(input.st_mode) || input.st_rdev != null_device.st_rdev || argc < 2) {
        return 2;
    }
    alarm(5);
    if (argc >= 3 && strcmp(argv[1], "exit") == 0) {
        return atoi(argv[2]);
    }
    if (argc == 2 && strcmp(argv[1], "closed-stdout") == 0) {
        return fcntl(STDOUT_FILENO, F_GETFD) >= 0 || errno != EBADF;
    }
    if (argc == 2 && strcmp(argv[1], "signal-state") == 0) {
        struct sigaction action;
        sigset_t mask;
        return sigaction(SIGUSR1, NULL, &action) || action.sa_handler != SIG_DFL
               || sigprocmask(SIG_BLOCK, NULL, &mask) || sigismember(&mask, SIGUSR1);
    }
    if (argc == 2 && strcmp(argv[1], "abort") == 0) {
        struct rlimit limit = {0, 0};
        if (setrlimit(RLIMIT_CORE, &limit)) {
            return 2;
        }
        abort();
    }
    if (argc >= 3 && strcmp(argv[1], "record") == 0) {
        return record(argc, argv);
    }
    if (argc == 3 && strcmp(argv[1], "list-fds") == 0) {
        FILE *report = fopen(argv[2], "w");
        long limit = sysconf(_SC_OPEN_MAX);
        if (!report || limit < 3) {
            return 2;
        }
        for (long fd = 0; fd < limit; fd++) {
            if (fd != fileno(report) && fcntl((int)fd, F_GETFD) >= 0) {
                fprintf(report, "%ld ", fd);
            }
        }
        return fclose(report) != 0;
    }
    if (argc == 3 && strcmp(argv[1], "cloexec") == 0) {
        return fcntl(atoi(argv[2]), F_GETFD) == -1 && errno == EBADF ? 0 : 2;
    }
    if (argc == 3 && (!strcmp(argv[1], "sleep") || !strcmp(argv[1], "ignore")
                      || !strcmp(argv[1], "grandchild") || !strcmp(argv[1], "orphan"))) {
        return sleeper(argv[1], argv[2]);
    }
    return 2;
}
