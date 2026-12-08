#define _GNU_SOURCE
#define _XOPEN_SOURCE 700
#define _POSIX_C_SOURCE 200809L
#define _DARWIN_C_SOURCE
#define _FILE_OFFSET_BITS 64
#include "pf_process.h"

#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <pthread.h>
#ifdef __linux__
#include <dirent.h>
#include <stddef.h>
#include <stdio.h>
#include <sys/syscall.h>
#elif defined(__APPLE__)
#include <libproc.h>
#include <sys/sysctl.h>
#endif
#include <signal.h>
#include <poll.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#define RETRY_EINTR(result, operation) do { \
    (result) = (operation); \
} while ((result) < 0 && errno == EINTR)

/* Reserve a waiter before spawning. Even a SIGKILLed child can be stuck in kernel I/O.
 * Its eventual wait must outlive the caller's timeout and the caller-owned context. */
struct pf_process_reaper {
    pthread_mutex_t mutex;
    pthread_cond_t ready;
    pid_t pid; /* -1 until handed off, 0 if already reaped */
};

static void *deferred_wait(void *context) {
    struct pf_process_reaper *r = context;
    pthread_mutex_lock(&r->mutex);
    while (r->pid < 0) {
        pthread_cond_wait(&r->ready, &r->mutex);
    }
    pid_t pid = r->pid;
    pthread_mutex_unlock(&r->mutex);
    if (pid > 0) {
        while (waitpid(pid, NULL, 0) < 0 && errno == EINTR) {
        }
    }
    pthread_cond_destroy(&r->ready);
    pthread_mutex_destroy(&r->mutex);
    free(r);
    return NULL;
}

static struct pf_process_reaper *reserve_waiter(int *error) {
    struct pf_process_reaper *r = malloc(sizeof *r);
    if (!r) {
        *error = ENOMEM;
        return NULL;
    }
    r->pid = -1;
    *error = pthread_mutex_init(&r->mutex, NULL);
    if (*error) {
        free(r);
        return NULL;
    }
    *error = pthread_cond_init(&r->ready, NULL);
    if (*error) {
        pthread_mutex_destroy(&r->mutex);
        free(r);
        return NULL;
    }
    pthread_t thread;
    *error = pthread_create(&thread, NULL, deferred_wait, r);
    if (*error) {
        pthread_cond_destroy(&r->ready);
        pthread_mutex_destroy(&r->mutex);
        free(r);
        return NULL;
    }
    pthread_detach(thread);
    return r;
}

static int valid_vector(char *const *items, int env) {
    if (!items || (!env && (!items[0] || items[0][0] != '/'))) {
        return 0;
    }
    for (size_t i = 0; items[i]; i++) {
        if (i == PF_PROCESS_VECTOR_MAX) {
            return 0;
        }
        size_t length = strnlen(items[i], PF_PROCESS_STRING_MAX + 1);
        if (length > PF_PROCESS_STRING_MAX) {
            return 0;
        }
        if (env && (items[i][0] == '=' || !memchr(items[i], '=', length))) {
            return 0;
        }
    }
    return 1;
}

static int failure_errno(void) {
    return errno ? errno : EIO;
}

static int path_error(const char *path, int directory) {
    struct stat st;
    int result;
    RETRY_EINTR(result, stat(path, &st));
    if (result < 0) {
        return failure_errno();
    }
    if (directory && !S_ISDIR(st.st_mode)) {
        return ENOTDIR;
    }
    if (!directory && !S_ISREG(st.st_mode)) {
        return S_ISDIR(st.st_mode) ? EISDIR : EACCES;
    }
    RETRY_EINTR(result, access(path, X_OK));
    return result < 0 ? failure_errno() : 0;
}

static pf_process_status executable_status(int error) {
    switch (error) {
    case ENOENT:
        return PF_PROCESS_MISSING_EXECUTABLE;
    case EACCES:
    case EPERM:
        return PF_PROCESS_PERMISSION_DENIED;
    case EISDIR:
        return PF_PROCESS_DIRECTORY_EXECUTABLE;
    case ENOEXEC:
        return PF_PROCESS_BAD_FORMAT;
    default:
        return PF_PROCESS_LAUNCH_ERROR;
    }
}

static pf_runtime_adapter_status prepare(void *context) {
    pf_process *p = context;
    const pf_process_request *r = &p->request;
    p->launch_status = PF_PROCESS_INVALID_REQUEST;
    p->error_stage = PF_PROCESS_NONE;
    p->exec_errno = 0;
    p->wait_status = -1;
    p->cleanup_errno = 0;
    struct sigaction action;
    if (!r->executable || r->executable[0] != '/' || !r->cwd
        || !valid_vector(r->argv, 0) || !valid_vector(r->envp, 1)
        || sigaction(SIGCHLD, NULL, &action) < 0 || action.sa_handler == SIG_IGN
        || (action.sa_flags & SA_NOCLDWAIT)) {
        return PF_RUNTIME_ADAPTER_FAILED;
    }
    p->exec_errno = path_error(r->executable, 0);
    if (p->exec_errno) {
        p->launch_status = executable_status(p->exec_errno);
        p->error_stage = PF_PROCESS_CHECK_EXEC;
        return PF_RUNTIME_ADAPTER_FAILED;
    }
    p->exec_errno = path_error(r->cwd, 1);
    if (p->exec_errno) {
        p->launch_status = PF_PROCESS_BAD_CWD;
        p->error_stage = PF_PROCESS_CHECK_CWD;
        return PF_RUNTIME_ADAPTER_FAILED;
    }
    p->launch_status = PF_PROCESS_OK;
    return PF_RUNTIME_ADAPTER_OK;
}

struct interval {
    uint64_t began;
    int error;
};

static int monotonic_ms(uint64_t *value) {
    struct timespec now;
    if (clock_gettime(CLOCK_MONOTONIC, &now) < 0) {
        return failure_errno();
    }
    *value = (uint64_t)now.tv_sec * 1000 + (uint64_t)now.tv_nsec / 1000000;
    return 0;
}

static struct interval begin_interval(void) {
    struct interval wall = {0};
    wall.error = monotonic_ms(&wall.began);
    return wall;
}

static int remaining_ms(struct interval *wall, unsigned budget) {
    uint64_t now = 0;
    if (!wall->error) {
        wall->error = monotonic_ms(&now);
        if (!wall->error) {
            uint64_t elapsed = now - wall->began;
            return elapsed < budget ? (int)(budget - elapsed) : 0;
        }
    }
    return 0;
}

/* Only async-signal-safe operations between fork and exec. */
struct launch_error {
    pf_process_status status;
    pf_process_stage stage;
    int number;
};

static void child_error(int report, pf_process_stage stage, pf_process_status status) {
    struct launch_error error = {status, stage, failure_errno()};
    size_t sent = 0;
    while (sent < sizeof error) {
        ssize_t n;
        RETRY_EINTR(n, write(report, (const char *)&error + sent, sizeof error - sent));
        if (n <= 0) {
            break;
        }
        sent += (size_t)n;
    }
    _exit(127);
}

/* Called in the single-threaded child with signals blocked. Both bounds describe the
 * inherited table, including open descriptors above a subsequently lowered soft limit. */
static int child_fd_limit(void) {
#ifdef __APPLE__
    /* Darwin's proc_pidinfo is a wrapper around the proc_info system call. */
    struct proc_bsdinfo info;
    if (proc_pidinfo(getpid(), PROC_PIDTBSDINFO, 0, &info, sizeof info) != sizeof info
        || info.pbi_nfiles > INT_MAX) {
        errno = EIO;
        return -1;
    }
    return (int)info.pbi_nfiles;
#elif defined(__linux__)
    int dir;
    RETRY_EINTR(dir, open("/proc/self/fd", O_RDONLY | O_DIRECTORY | O_CLOEXEC));
    if (dir < 0) {
        return -1;
    }
    int limit = 4;
    /* getdents64 returns aligned dirent64 records. procfs names are decimal int fds
     * plus "." and "..". Avoid opendir/readdir allocations after fork. */
    char entries[1024];
    for (;;) {
        long size;
        RETRY_EINTR(size, syscall(SYS_getdents64, dir, entries, sizeof entries));
        if (size <= 0) {
            int error = size < 0 ? failure_errno() : 0;
            close(dir);
            errno = error;
            return size < 0 ? -1 : limit;
        }
        for (long offset = 0; offset < size;) {
            const char *entry = entries + offset;
            unsigned short length;
            memcpy(&length, entry + offsetof(struct dirent64, d_reclen), sizeof length);
            const char *name = entry + offsetof(struct dirent64, d_name);
            if (name[0] != '.') {
                int fd = 0;
                for (const char *p = name; *p; p++) {
                    fd = fd * 10 + (*p - '0');
                }
                if (fd >= limit) {
                    limit = fd + 1;
                }
            }
            offset += length;
        }
    }
#else
    errno = ENOTSUP;
    return -1;
#endif
}

static void child_exec(const pf_process_request *r, int report) {
    /* Keep a single CLOEXEC writer at fd 3. The reader is already closed. */
    if (report != 3) {
        int copy;
        RETRY_EINTR(copy, dup2(report, 3));
        if (copy < 0 || fcntl(3, F_SETFD, FD_CLOEXEC) < 0) {
            child_error(report, PF_PROCESS_SETUP, PF_PROCESS_LAUNCH_ERROR);
        }
        close(report);
        report = 3;
    }
    /* Leave a low slot for procfs even if an at-fork handler lowered RLIMIT_NOFILE. */
    close(STDIN_FILENO);
#if defined(SYS_close_range) && !defined(PF_PROCESS_NO_CLOSE_RANGE)
    if (syscall(SYS_close_range, 4u, UINT_MAX, 0u) < 0)
#endif
    {
        int fd_limit = child_fd_limit();
        if (fd_limit < 0) {
            child_error(report, PF_PROCESS_SETUP, PF_PROCESS_LAUNCH_ERROR);
        }
        for (int fd = 4; fd < fd_limit; fd++) {
            close(fd);
        }
    }
    struct sigaction action = {.sa_handler = SIG_DFL};
    sigemptyset(&action.sa_mask);
    for (int sig = 1; sig < NSIG; sig++) {
        if (sig != SIGKILL && sig != SIGSTOP && sigaction(sig, &action, NULL) < 0
            && errno != EINVAL) {
            child_error(report, PF_PROCESS_SETUP, PF_PROCESS_LAUNCH_ERROR);
        }
    }
    if (setpgid(0, 0) < 0 || sigprocmask(SIG_SETMASK, &action.sa_mask, NULL) < 0) {
        child_error(report, PF_PROCESS_SETUP, PF_PROCESS_LAUNCH_ERROR);
    }
    int result;
    RETRY_EINTR(result, chdir(r->cwd));
    if (result < 0) {
        child_error(report, PF_PROCESS_CHDIR, PF_PROCESS_BAD_CWD);
    }
    int input;
    RETRY_EINTR(input, open("/dev/null", O_RDONLY | O_CLOEXEC));
    if (input < 0) {
        child_error(report, PF_PROCESS_SETUP, PF_PROCESS_LAUNCH_ERROR);
    }
    if (input != STDIN_FILENO) {
        RETRY_EINTR(result, dup2(input, STDIN_FILENO));
        if (result < 0) {
            child_error(report, PF_PROCESS_SETUP, PF_PROCESS_LAUNCH_ERROR);
        }
        close(input);
    } else if (fcntl(input, F_SETFD, 0) < 0) {
        child_error(report, PF_PROCESS_SETUP, PF_PROCESS_LAUNCH_ERROR);
    }
    RETRY_EINTR(result, execve(r->executable, r->argv, r->envp));
    int error = failure_errno();
    pf_process_status status = executable_status(error);
    if (error == EACCES) {
        struct stat st;
        RETRY_EINTR(result, stat(r->executable, &st));
        if (result == 0 && S_ISDIR(st.st_mode)) {
            status = PF_PROCESS_DIRECTORY_EXECUTABLE;
        }
    }
    errno = error;
    child_error(report, PF_PROCESS_EXEC, status);
}

/* EOF also occurs on _exit or signal death. The owned PID remains inspectable until reap. */
static int image_executed(pid_t pid, int *executed) {
#ifdef __APPLE__
    int mib[] = {CTL_KERN, KERN_PROC, KERN_PROC_PID, pid};
    struct kinfo_proc info;
    size_t size = sizeof info;
    if (sysctl(mib, 4, &info, &size, NULL, 0) < 0) {
        return failure_errno();
    }
    if (size != sizeof info) {
        return EIO;
    }
    *executed = (info.kp_proc.p_flag & P_EXEC) != 0;
    return 0;
#elif defined(__linux__)
    char path[64];
    snprintf(path, sizeof path, "/proc/%ld/stat", (long)pid);
    FILE *stat_file = fopen(path, "re");
    if (!stat_file) {
        return failure_errno();
    }
    char stat_text[512];
    size_t count = fread(stat_text, 1, sizeof stat_text - 1, stat_file);
    int error = ferror(stat_file) ? failure_errno() : 0;
    fclose(stat_file);
    if (error) {
        return error;
    }
    stat_text[count] = 0;
    const char *end = strrchr(stat_text, ')');
    unsigned flags;
    if (!end || sscanf(end + 1, " %*c %*d %*d %*d %*d %*d %u", &flags) != 1) {
        return EIO;
    }
    /* Linux /proc/<pid>/stat field 9, PF_FORKNOEXEC from linux/sched.h. */
    *executed = (flags & 0x40u) == 0;
    return 0;
#else
    (void)pid;
    (void)executed;
    return ENOTSUP;
#endif
}

static void pause_ms(void);

static int exec_result(int fd, pf_process *p) {
    struct pollfd pipe_fd = {.fd = fd, .events = POLLIN};
    struct launch_error error;
    size_t received = 0;
    struct interval wall = begin_interval();
    for (;;) {
        int left = remaining_ms(&wall, PF_PROCESS_START_MS);
        if (!left) {
            return wall.error ? wall.error : ETIMEDOUT;
        }
        int ready = poll(&pipe_fd, 1, left);
        if (ready > 0) {
            ssize_t n = read(fd, (char *)&error + received, sizeof error - received);
            if (n == 0) {
                if (received) {
                    return EIO;
                }
                siginfo_t info = {0};
                if (waitid(P_PID, (id_t)p->pid, &info, WEXITED | WNOWAIT | WNOHANG) < 0) {
                    if (errno == EINTR) {
                        continue;
                    }
                    return failure_errno();
                }
                int executed = 0;
                int observation = image_executed(p->pid, &executed);
                if (observation) {
                    return observation;
                }
                if (executed) {
                    p->error_stage = PF_PROCESS_NONE;
                    p->launch_status = PF_PROCESS_OK;
                    return 0;
                }
                if (info.si_pid == p->pid) {
                    return ECHILD;
                }
                pause_ms();
                continue;
            }
            if (n > 0) {
                received += (size_t)n;
                if (received < sizeof error) {
                    continue;
                }
                p->error_stage = error.stage;
                p->launch_status = error.status;
                return error.number;
            }
        }
        if (ready == 0) {
            return ETIMEDOUT;
        }
        if (errno != EINTR) {
            return failure_errno();
        }
    }
}

static pf_runtime_adapter_status start(void *context) {
    pf_process *p = context;
    p->launch_status = PF_PROCESS_LAUNCH_ERROR;
    p->error_stage = PF_PROCESS_SETUP;
    p->reaper = reserve_waiter(&p->exec_errno);
    if (!p->reaper) {
        return PF_RUNTIME_ADAPTER_FAILED;
    }
    int channel[2];
    if (pipe(channel) < 0) {
        p->exec_errno = failure_errno();
        return PF_RUNTIME_ADAPTER_FAILED;
    }
    int result;
    RETRY_EINTR(result, fcntl(channel[1], F_SETFD, FD_CLOEXEC));
    if (result >= 0) {
        RETRY_EINTR(result, fcntl(channel[0], F_SETFD, FD_CLOEXEC));
    }
    if (result < 0) {
        p->exec_errno = failure_errno();
    } else {
        sigset_t all;
        sigset_t previous;
        sigfillset(&all);
        p->exec_errno = pthread_sigmask(SIG_BLOCK, &all, &previous);
        if (!p->exec_errno) {
            pid_t child = fork();
            if (child == 0) {
                close(channel[0]);
                child_exec(&p->request, channel[1]);
            }
            int fork_errno = child < 0 ? failure_errno() : 0;
            pthread_sigmask(SIG_SETMASK, &previous, NULL);
            if (child < 0) {
                p->exec_errno = fork_errno;
            } else {
                p->pid = child;
            }
        }
    }
    close(channel[1]);
    if (p->pid) {
        p->error_stage = PF_PROCESS_HANDSHAKE;
        p->exec_errno = exec_result(channel[0], p);
        p->group_possible = !p->exec_errno || p->error_stage == PF_PROCESS_HANDSHAKE;
    }
    close(channel[0]);
    return p->exec_errno ? PF_RUNTIME_ADAPTER_FAILED : PF_RUNTIME_ADAPTER_OK;
}

static void pause_ms(void) {
    struct timespec nap = {0, 1000000};
    nanosleep(&nap, NULL);
}

#ifdef __APPLE__
/* Darwin can return EPERM for an exiting group before it publishes the leader's wait
 * status. Keep the PID reserved and distinguish that interval from a live denial. */
static int group_exited(pf_process *p, struct interval *wall, const uint64_t *grace) {
    pid_t leader = p->pid;
    do {
        siginfo_t info = {0};
        if (waitid(P_PID, (id_t)leader, &info, WEXITED | WNOHANG | WNOWAIT) == 0) {
            if (info.si_pid == leader) {
                return 1;
            }
        } else if (errno != EINTR) {
            return 0;
        }
        if (!remaining_ms(wall, PF_PROCESS_GRACE_MS)
            || (grace && p->clock(p->clock_context) - *grace >= PF_PROCESS_GRACE_MS)) {
            break;
        }
        pause_ms();
    } while (1);
    return 0;
}
#endif

static void signal_group(pf_process *p, int sig, struct interval *wall, const uint64_t *grace) {
    (void)wall;
    (void)grace;
    if (kill(-p->pid, sig) < 0 && errno != ESRCH) {
        int error = failure_errno();
#ifdef __APPLE__
        if (error == EPERM && (!wall || group_exited(p, wall, grace))) {
            return;
        }
#endif
        p->cleanup_errno = error;
    }
}

static void cancel(void *context) {
    pf_process *p = context;
    uint64_t start_ms = p->clock(p->clock_context);
    struct interval wall = begin_interval();
    signal_group(p, SIGTERM, &wall, &start_ms);
    while (p->clock(p->clock_context) - start_ms < PF_PROCESS_GRACE_MS
           && remaining_ms(&wall, PF_PROCESS_GRACE_MS)) {
        pause_ms();
    }
    if (wall.error) {
        p->cleanup_errno = wall.error;
    }
    /* cleanup escalates before reaping, including when the leader already exited. */
}

static int reap(pf_process *p) {
    int status;
    pid_t result = waitpid(p->pid, &status, WNOHANG);
    if (result > 0) {
        p->wait_status = status;
        p->pid = 0;
    } else if (result < 0 && errno != EINTR) {
        p->cleanup_errno = failure_errno();
        if (errno == ECHILD) {
            p->pid = 0;
        }
        return -1;
    }
    return result > 0;
}

static pf_runtime_adapter_status poll_child(void *context) {
    pf_process *p = context;
    siginfo_t info = {0};
    /* Keep the leader waitable until the last group signal, pinning the PGID against reuse. */
    if (waitid(P_PID, (id_t)p->pid, &info, WEXITED | WNOHANG | WNOWAIT) < 0) {
        if (errno == EINTR) {
            return PF_RUNTIME_ADAPTER_RUNNING;
        }
        p->cleanup_errno = failure_errno();
        if (errno == ECHILD) {
            p->pid = 0;
        }
        return PF_RUNTIME_ADAPTER_FAILED;
    }
    if (!info.si_pid) {
        return PF_RUNTIME_ADAPTER_RUNNING;
    }
    signal_group(p, SIGKILL, NULL, NULL);
    int done = reap(p);
    if (done == 0) {
        return PF_RUNTIME_ADAPTER_RUNNING;
    }
    if (done < 0) {
        return PF_RUNTIME_ADAPTER_FAILED;
    }
    if (WIFSIGNALED(p->wait_status)) {
        return PF_RUNTIME_ADAPTER_CRASHED;
    }
    return WEXITSTATUS(p->wait_status) ? PF_RUNTIME_ADAPTER_EXIT_NONZERO
                                       : PF_RUNTIME_ADAPTER_EXITED;
}

static pf_runtime_adapter_status cleanup(void *context) {
    pf_process *p = context;
    if (p->pid) {
        struct interval wall = begin_interval();
        if (p->exec_errno) {
            /* The handshake can expire before the child has called setpgid. */
            kill(p->pid, SIGKILL);
        }
        if (p->group_possible) {
            signal_group(p, SIGKILL, &wall, NULL);
        }
        while (reap(p) == 0) {
            if (!remaining_ms(&wall, PF_PROCESS_REAP_MS)) {
                p->cleanup_errno = ETIMEDOUT;
                break;
            }
            pause_ms();
        }
        if (wall.error) {
            p->cleanup_errno = wall.error;
        }
    }
    if (p->reaper) {
        struct pf_process_reaper *r = p->reaper;
        pthread_mutex_lock(&r->mutex);
        r->pid = p->pid;
        pthread_cond_signal(&r->ready);
        pthread_mutex_unlock(&r->mutex);
        p->reaper = NULL;
        p->pid = 0;
    }
    return p->cleanup_errno ? PF_RUNTIME_ADAPTER_FAILED : PF_RUNTIME_ADAPTER_OK;
}

static int host_lease(void *context, pf_runtime_resource resource) {
    (void)context;
    (void)resource;
    return 1;
}

void pf_process_runtime_init(pf_runtime *runtime, pf_process *process,
                             const pf_process_request *request, pf_runtime_clock clock,
                             void *clock_context, uint64_t timeout_ms) {
    static const pf_runtime_adapter adapter = {
        prepare, start, poll_child, cancel, cleanup, host_lease, host_lease
    };
    *process = (pf_process){.request = *request, .wait_status = -1, .clock = clock,
                            .clock_context = clock_context};
    pf_runtime_init(runtime, &adapter, process, clock, clock_context, timeout_ms);
}
