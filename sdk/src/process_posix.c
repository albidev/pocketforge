#define _XOPEN_SOURCE 700
#define _POSIX_C_SOURCE 200809L
#define _DARWIN_C_SOURCE
#define _FILE_OFFSET_BITS 64
#include "pf_process.h"

#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <signal.h>
#include <poll.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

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

static struct pf_process_reaper *reserve_waiter(void) {
    struct pf_process_reaper *r = malloc(sizeof *r);
    if (!r) {
        return NULL;
    }
    r->pid = -1;
    if (pthread_mutex_init(&r->mutex, NULL) != 0) {
        free(r);
        return NULL;
    }
    if (pthread_cond_init(&r->ready, NULL) != 0) {
        pthread_mutex_destroy(&r->mutex);
        free(r);
        return NULL;
    }
    pthread_t thread;
    if (pthread_create(&thread, NULL, deferred_wait, r) != 0) {
        pthread_cond_destroy(&r->ready);
        pthread_mutex_destroy(&r->mutex);
        free(r);
        return NULL;
    }
    pthread_detach(thread);
    return r;
}

static int valid_vector(char *const *items, int env) {
    if (!items || (!env && (!items[0] || !items[0][0]))) {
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

static pf_runtime_adapter_status prepare(void *context) {
    pf_process *p = context;
    const pf_process_request *r = &p->request;
    p->exec_errno = 0;
    p->wait_status = -1;
    p->cleanup_errno = 0;
    struct stat st;
    struct sigaction action;
    if (!r->executable || r->executable[0] != '/' || stat(r->executable, &st) < 0
        || !S_ISREG(st.st_mode) || access(r->executable, X_OK) < 0
        || !r->cwd || stat(r->cwd, &st) < 0 || !S_ISDIR(st.st_mode)
        || !valid_vector(r->argv, 0) || !valid_vector(r->envp, 1)
        || sigaction(SIGCHLD, NULL, &action) < 0 || action.sa_handler == SIG_IGN
        || (action.sa_flags & SA_NOCLDWAIT)) {
        return PF_RUNTIME_ADAPTER_FAILED;
    }
    return PF_RUNTIME_ADAPTER_OK;
}

static uint64_t monotonic_ms(void) {
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);
    return (uint64_t)now.tv_sec * 1000 + (uint64_t)now.tv_nsec / 1000000;
}

/* Only async-signal-safe operations between fork and exec. The single errno write is
 * atomic (smaller than PIPE_BUF). Successful exec closes report before user code runs. */
static void child_exec(const pf_process_request *r, int report) {
    struct sigaction action = {.sa_handler = SIG_DFL};
    sigemptyset(&action.sa_mask);
    if (setpgid(0, 0) == 0 && sigaction(SIGTERM, &action, NULL) == 0
        && sigprocmask(SIG_SETMASK, &action.sa_mask, NULL) == 0 && chdir(r->cwd) == 0) {
        int input;
        do {
            input = open("/dev/null", O_RDONLY);
        } while (input < 0 && errno == EINTR);
        if (input >= 0) {
            int copied;
            do {
                copied = dup2(input, STDIN_FILENO);
            } while (copied < 0 && errno == EINTR);
            if (copied >= 0) {
                if (input != STDIN_FILENO) {
                    close(input);
                }
                execve(r->executable, r->argv, r->envp);
            }
        }
    }
    int error = errno;
    while (write(report, &error, sizeof error) < 0 && errno == EINTR) {
    }
    _exit(127);
}

static int exec_result(int fd, int *child_failed) {
    struct pollfd pipe_fd = {.fd = fd, .events = POLLIN};
    uint64_t began = monotonic_ms();
    for (;;) {
        uint64_t elapsed = monotonic_ms() - began;
        if (elapsed >= 1000) {
            return ETIMEDOUT;
        }
        int ready = poll(&pipe_fd, 1, (int)(1000 - elapsed));
        if (ready > 0) {
            int error;
            ssize_t n = read(fd, &error, sizeof error);
            if (n == 0) {
                return 0;
            }
            if (n > 0) {
                if (n != sizeof error) {
                    return EIO;
                }
                *child_failed = 1;
                return error;
            }
        }
        if (ready == 0) {
            return ETIMEDOUT;
        }
        if (errno != EINTR) {
            return errno;
        }
    }
}

static pf_runtime_adapter_status start(void *context) {
    pf_process *p = context;
    p->reaper = reserve_waiter();
    if (!p->reaper) {
        return PF_RUNTIME_ADAPTER_FAILED;
    }
    int channel[2];
    if (pipe(channel) < 0) {
        p->exec_errno = errno;
        return PF_RUNTIME_ADAPTER_FAILED;
    }
    if (fcntl(channel[1], F_SETFD, FD_CLOEXEC) < 0) {
        p->exec_errno = errno;
    } else {
        pid_t child = fork();
        if (child == 0) {
            close(channel[0]);
            child_exec(&p->request, channel[1]);
        }
        if (child < 0) {
            p->exec_errno = errno;
        } else {
            p->pid = child;
        }
    }
    close(channel[1]);
    if (p->pid) {
        int child_failed = 0;
        p->exec_errno = exec_result(channel[0], &child_failed);
        p->group_possible = !child_failed;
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
static int group_exited(pid_t leader) {
    uint64_t wall = monotonic_ms();
    do {
        siginfo_t info = {0};
        if (waitid(P_PID, (id_t)leader, &info, WEXITED | WNOHANG | WNOWAIT) == 0) {
            if (info.si_pid == leader) {
                return 1;
            }
        } else if (errno != EINTR) {
            return 0;
        }
        pause_ms();
    } while (monotonic_ms() - wall < PF_PROCESS_GRACE_MS);
    return 0;
}
#endif

static void signal_group(pf_process *p, int sig) {
    if (kill(-p->pid, sig) < 0 && errno != ESRCH) {
        int error = errno;
#ifdef __APPLE__
        if (error == EPERM && group_exited(p->pid)) {
            return;
        }
#endif
        p->cleanup_errno = error;
    }
}

static void cancel(void *context) {
    pf_process *p = context;
    signal_group(p, SIGTERM);
    uint64_t start_ms = p->clock(p->clock_context);
    uint64_t wall = monotonic_ms();
    while (p->clock(p->clock_context) - start_ms < PF_PROCESS_GRACE_MS
           && monotonic_ms() - wall < PF_PROCESS_GRACE_MS) {
        pause_ms();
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
        p->cleanup_errno = errno;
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
        p->cleanup_errno = errno;
        if (errno == ECHILD) {
            p->pid = 0;
        }
        return PF_RUNTIME_ADAPTER_FAILED;
    }
    if (!info.si_pid) {
        return PF_RUNTIME_ADAPTER_RUNNING;
    }
    signal_group(p, SIGKILL);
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
        if (p->exec_errno) {
            /* The handshake can expire before the child has called setpgid. */
            kill(p->pid, SIGKILL);
        }
        if (p->group_possible) {
            signal_group(p, SIGKILL);
        }
        uint64_t wall = monotonic_ms();
        while (reap(p) == 0) {
            if (monotonic_ms() - wall >= 250) {
                p->cleanup_errno = ETIMEDOUT;
                break;
            }
            pause_ms();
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
