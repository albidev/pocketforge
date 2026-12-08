#define _XOPEN_SOURCE 700
#define _POSIX_C_SOURCE 200809L
#define _DARWIN_C_SOURCE
#define _FILE_OFFSET_BITS 64
#include "pf_process.h"
#include <errno.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <sys/resource.h>
#include <limits.h>
#ifdef __APPLE__
#include <libproc.h>
#endif
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

static unsigned scenarios;
static const char *scenario;
#define CHECK(expr) do { \
    if (!(expr)) { \
        fprintf(stderr, "FAIL %s:%d %s\n", scenario, __LINE__, #expr); \
        exit(1); \
    } \
} while (0)

static pf_runtime rt;
static pf_process process;
static char executable[PATH_MAX];
static char fixture[PATH_MAX];
static char work[PATH_MAX];
static char output[PATH_MAX];
static char *empty_env[] = {NULL};
static uint64_t now;
static uint64_t tick;
static unsigned grace_end;
static unsigned grace_reads;
static int term_acknowledged;
static unsigned grace_sleeps;

void pf_test_process_init(pf_runtime *runtime, pf_process *p, const pf_process_request *request,
                          pf_runtime_clock clock, void *ctx, uint64_t timeout_ms);

static int virtual_time;
static unsigned clock_calls;
static unsigned fail_clock_at;
static int fail_clock_errno = EFAULT;
static uint64_t wall;
static int deny_groups;
#ifdef __APPLE__
static int denied_signal;
static unsigned exit_delay;
static uint64_t denied_at;
static int observing_denial;
#endif
static uint64_t escalation;
static unsigned fragment_delay;
static unsigned reap_delay;

static uint64_t wall_ms(void) {
    struct timespec time;
    CHECK(clock_gettime(CLOCK_MONOTONIC, &time) == 0);
    return (uint64_t)time.tv_sec * 1000 + (uint64_t)time.tv_nsec / 1000000;
}

static void delay(void) {
    struct timespec nap = {0, 1000000};
    nanosleep(&nap, NULL);
}

static uint64_t clock_ms(void *context) {
    CHECK(context == &now);
    CHECK(pf_runtime_launch(&rt, 0) == PF_RUNTIME_ERR_REENTRANT);
    CHECK(pf_runtime_step(&rt) == PF_RUNTIME_ERR_REENTRANT);
    CHECK(pf_runtime_cancel(&rt) == PF_RUNTIME_ERR_REENTRANT);
    if (grace_end) {
        grace_reads++;
        if (grace_reads == 1) {
            return 0;
        }
        if (grace_reads == 2) {
            return PF_PROCESS_GRACE_MS - 1;
        }
        return grace_end + (grace_reads - 3);
    }
    uint64_t sample = now;
    now += tick;
    return sample;
}

static void setup_adapter(const char *name, char **args, int faults) {
    scenario = name;
    scenarios++;
    now = 0;
    tick = 0;
    grace_end = 0;
    grace_reads = 0;
    term_acknowledged = 0;
    pf_process_request req = {executable, work, args, empty_env};
    if (faults) {
        pf_test_process_init(&rt, &process, &req, clock_ms, &now, 100);
    } else {
        pf_process_runtime_init(&rt, &process, &req, clock_ms, &now, 100);
    }
    CHECK(pf_runtime_launch(&rt, PF_RUNTIME_RES_ALL) == PF_RUNTIME_OK);
}

static void setup(const char *name, char **args) {
    setup_adapter(name, args, 0);
}

static void restored_state(pf_runtime_result result) {
    CHECK(rt.state == PF_RUNTIME_IDLE);
    CHECK(rt.launcher_restored);
    CHECK(!rt.foreground_owner);
    CHECK(rt.held_resources == 0);
    CHECK(rt.last_result == result);
    CHECK(process.pid == 0);
}

static void restored(pf_runtime_result result) {
    restored_state(result);
    if (process.cleanup_errno) {
        fprintf(stderr, "cleanup_errno=%d wait_status=%d\n", process.cleanup_errno,
                process.wait_status);
    }
    CHECK(process.cleanup_errno == 0);
    pid_t residual = waitpid(-1, NULL, WNOHANG);
    if (residual != -1) {
        fprintf(stderr, "residual waitpid=%ld exec_errno=%d\n", (long)residual, process.exec_errno);
    }
    CHECK(residual == -1 && errno == ECHILD);
}

static void start(void) {
    CHECK(pf_runtime_step(&rt) == PF_RUNTIME_OK);
    CHECK(rt.state == PF_RUNTIME_RUNNING);
    CHECK(process.launch_status == PF_PROCESS_OK);
    CHECK(pf_runtime_launch(&rt, 0) == PF_RUNTIME_ERR_BUSY);
}

static void finish(pf_runtime_status status, pf_runtime_result result) {
    start();
    pf_runtime_status last = PF_RUNTIME_OK;
    for (unsigned i = 0; i < 2000 && rt.state == PF_RUNTIME_RUNNING; i++) {
        last = pf_runtime_step(&rt);
        if (rt.state == PF_RUNTIME_RUNNING) {
            delay();
        }
    }
    if (last != status) {
        fprintf(stderr, "step=%d result=%d exec_errno=%d cleanup_errno=%d wait_status=%d\n",
                last, rt.last_result, process.exec_errno, process.cleanup_errno,
                process.wait_status);
    }
    CHECK(last == status);
    restored(result);
}

static void test_exits(void) {
    char *codes[] = {"0", "1", "127", "255"};
    for (unsigned i = 0; i < sizeof codes / sizeof codes[0]; i++) {
        char *args[] = {"/synthetic", "exit", codes[i], NULL};
        setup("exit", args);
        finish(PF_RUNTIME_OK, i ? PF_RUNTIME_RESULT_FAILED : PF_RUNTIME_RESULT_EXITED);
        CHECK(WIFEXITED(process.wait_status));
        CHECK(WEXITSTATUS(process.wait_status) == atoi(codes[i]));
        CHECK(process.exec_errno == 0);
    }
    char *args[] = {"/synthetic", "abort", NULL};
    setup("abort", args);
    finish(PF_RUNTIME_ERR_ADAPTER, PF_RUNTIME_RESULT_CRASHED);
    CHECK(WIFSIGNALED(process.wait_status));
    CHECK(WTERMSIG(process.wait_status) == SIGABRT);
}

static void expect_string(FILE *file, const char *s) {
    do {
        CHECK(fgetc(file) == (unsigned char)*s);
    } while (*s++);
}

static void test_transport(void) {
    char *args[] = {"/alias name", "record", output, "two words", "'quoted\"", ";", "$(false)",
                    "`false`", "*", "星", "", NULL};
    char *env[] = {"PF_EMPTY=", "PF_LITERAL=a=b $HOME", NULL};
    for (int i = 0; i < 2; i++) {
        setup("record", args);
        process.request.envp = i ? env : empty_env;
        finish(PF_RUNTIME_OK, PF_RUNTIME_RESULT_EXITED);
        FILE *file = fopen(output, "rb");
        CHECK(file);
        expect_string(file, work);
        for (char **p = args; *p; p++) {
            expect_string(file, *p);
        }
        for (char *const *p = process.request.envp; *p; p++) {
            expect_string(file, *p);
        }
        CHECK(fgetc(file) == EOF && !ferror(file));
        CHECK(fclose(file) == 0);
        CHECK(unlink(output) == 0);
    }
    setup("inherited descriptors", args);
    int inherited = open(work, O_RDONLY);
    CHECK(inherited >= 3 && fcntl(inherited, F_GETFD) == 0);
    char *list[] = {"/alias", "list-fds", output, NULL};
    process.request.argv = list;
    int sentinel = dup(inherited);
    CHECK(sentinel > inherited && close(sentinel) == 0);
    finish(PF_RUNTIME_OK, PF_RUNTIME_RESULT_EXITED);
    FILE *report = fopen(output, "r");
    CHECK(report);
    char report_line[64];
    CHECK(fgets(report_line, sizeof report_line, report));
    CHECK(strcmp(report_line, "0 1 2 ") == 0);
    CHECK(fclose(report) == 0 && unlink(output) == 0);
    CHECK(fcntl(sentinel, F_GETFD) == -1 && errno == EBADF);
    CHECK(close(inherited) == 0);
    setup("cloexec", args);
    char descriptor[32];
    int fd = open(work, O_RDONLY | O_CLOEXEC);
    CHECK(fd >= 0);
    snprintf(descriptor, sizeof descriptor, "%d", fd);
    char *check[] = {"/alias", "cloexec", descriptor, NULL};
    process.request.argv = check;
    finish(PF_RUNTIME_OK, PF_RUNTIME_RESULT_EXITED);
    CHECK(close(fd) == 0);
}

static void test_report_at_three(void) {
    char *args[] = {"/alias", "cloexec", "3", NULL};
    setup("original report writer at fd 3", args);
    int input = fcntl(STDIN_FILENO, F_DUPFD, 4);
    CHECK(input >= 4);
    int flags = fcntl(3, F_GETFD);
    int saved = -1;
    if (flags >= 0) {
        saved = fcntl(3, F_DUPFD, 4);
        CHECK(saved >= 4 && close(3) == 0);
    }
    CHECK(close(STDIN_FILENO) == 0);
    finish(PF_RUNTIME_OK, PF_RUNTIME_RESULT_EXITED);
    CHECK(dup2(input, STDIN_FILENO) == STDIN_FILENO && close(input) == 0);
    if (saved >= 0) {
        CHECK(dup2(saved, 3) == 3 && fcntl(3, F_SETFD, flags) == 0);
        CHECK(close(saved) == 0);
    }
}

static void test_descriptor_edges(void) {
    char *args[] = {"/alias", "closed-stdout", NULL};
    setup_adapter("closed stdout at exec boundary", args, 1);
    int saved = dup(STDOUT_FILENO);
    CHECK(saved >= 3 && close(STDOUT_FILENO) == 0);
    finish(PF_RUNTIME_OK, PF_RUNTIME_RESULT_EXITED);
    CHECK(dup2(saved, STDOUT_FILENO) == STDOUT_FILENO && close(saved) == 0);

    int high = fcntl(STDOUT_FILENO, F_DUPFD, 128);
    CHECK(high >= 128);
    char descriptor[32];
    snprintf(descriptor, sizeof descriptor, "%d", high);
    char *check[] = {"/alias", "cloexec", descriptor, NULL};
    setup("descriptor above lowered soft limit", check);
    struct rlimit original;
    CHECK(getrlimit(RLIMIT_NOFILE, &original) == 0);
    struct rlimit limited = original;
    limited.rlim_cur = 64;
    CHECK(setrlimit(RLIMIT_NOFILE, &limited) == 0);
    finish(PF_RUNTIME_OK, PF_RUNTIME_RESULT_EXITED);
    CHECK(setrlimit(RLIMIT_NOFILE, &original) == 0 && close(high) == 0);
}

static struct rlimit child_limit;

static void lower_child_limit(void) {
    if (child_limit.rlim_cur && setrlimit(RLIMIT_NOFILE, &child_limit) < 0) {
        _exit(122);
    }
}

#ifdef __APPLE__
int pf_test_proc_pidinfo(int pid, int flavor, uint64_t arg, void *buffer, int size) {
    if (child_limit.rlim_cur) {
        /* Model the descriptor Linux needs to enumerate /proc/self/fd. */
        int dir = open(".", O_RDONLY | O_DIRECTORY | O_CLOEXEC);
        if (dir < 0) {
            return -1;
        }
        close(dir);
    }
    return proc_pidinfo(pid, flavor, arg, buffer, size);
}

static void test_last_darwin_slot(void) {
    struct proc_bsdinfo info;
    CHECK(proc_pidinfo(getpid(), PROC_PIDTBSDINFO, 0, &info, sizeof info) == sizeof info);
    CHECK(info.pbi_nfiles > 4 && info.pbi_nfiles <= INT_MAX);
    int last = (int)info.pbi_nfiles - 1;
    CHECK(fcntl(STDERR_FILENO, F_DUPFD, last) == last);
    char descriptor[32];
    snprintf(descriptor, sizeof descriptor, "%d", last);
    char *args[] = {"/alias", "cloexec", descriptor, NULL};
    setup("last inherited Darwin descriptor slot", args);
    finish(PF_RUNTIME_OK, PF_RUNTIME_RESULT_EXITED);
    CHECK(close(last) == 0);
}
#endif

static void test_full_low_fds(void) {
    char *args[] = {"/alias", "cloexec", "4", NULL};
    setup_adapter("fallback with all low descriptors occupied", args, 1);
    int added[2];
    for (int fd = 3; fd <= 4; fd++) {
        added[fd - 3] = fcntl(fd, F_GETFD) < 0;
        if (added[fd - 3]) {
            CHECK(fcntl(STDERR_FILENO, F_DUPFD, fd) == fd);
        }
    }
    CHECK(getrlimit(RLIMIT_NOFILE, &child_limit) == 0 && child_limit.rlim_cur >= 7);
    child_limit.rlim_cur = 5;
    finish(PF_RUNTIME_OK, PF_RUNTIME_RESULT_EXITED);
    child_limit.rlim_cur = 0;
    for (int fd = 3; fd <= 4; fd++) {
        if (added[fd - 3]) {
            CHECK(close(fd) == 0);
        }
    }
}

static struct rlimit late_limit;
static int add_late_fd;
static int late_fd;

static void open_late_fd(void) {
    if (add_late_fd && setrlimit(RLIMIT_NOFILE, &late_limit) == 0) {
        late_fd = fcntl(STDERR_FILENO, F_DUPFD, 512);
    }
}

static void test_atfork_descriptor(int faults) {
    char *args[] = {"/alias", "cloexec", "512", NULL};
    setup_adapter(faults ? "atfork descriptor with fallback" : "descriptor opened during fork",
                  args, faults);
    struct rlimit original;
    CHECK(getrlimit(RLIMIT_NOFILE, &original) == 0);
    late_limit = original;
    late_limit.rlim_cur = 513;
    struct rlimit low = original;
    low.rlim_cur = 64;
    CHECK(setrlimit(RLIMIT_NOFILE, &low) == 0);
    add_late_fd = 1;
    finish(PF_RUNTIME_OK, PF_RUNTIME_RESULT_EXITED);
    add_late_fd = 0;
    CHECK(late_fd == 512 && close(late_fd) == 0);
    CHECK(setrlimit(RLIMIT_NOFILE, &original) == 0);
}

static void rejected_errno(int error) {
    CHECK(pf_runtime_step(&rt) == PF_RUNTIME_ERR_ADAPTER);
    restored(PF_RUNTIME_RESULT_FAILED);
    CHECK(process.exec_errno == error);
}

static void rejected(void) {
    rejected_errno(0);
}

static void test_validation(void) {
    char *args[] = {"/alias", "exit", "0", NULL};
    FILE *file = fopen(output, "wb");
    CHECK(file);
    CHECK(fputs("exit 0\n", file) >= 0);
    CHECK(fclose(file) == 0);
    CHECK(chmod(output, 0600) == 0);
    const char *bad_paths[] = {NULL, "", "fake-child", work, output};
    for (unsigned i = 0; i < sizeof bad_paths / sizeof bad_paths[0]; i++) {
        setup("executable", args);
        process.request.executable = bad_paths[i];
        rejected_errno(i == 3 ? EISDIR : i == 4 ? EACCES : 0);
        const pf_process_status want[] = {
            PF_PROCESS_INVALID_REQUEST, PF_PROCESS_INVALID_REQUEST, PF_PROCESS_INVALID_REQUEST,
            PF_PROCESS_DIRECTORY_EXECUTABLE, PF_PROCESS_PERMISSION_DENIED
        };
        CHECK(process.launch_status == want[i]);
        CHECK(process.error_stage == (i >= 3 ? PF_PROCESS_CHECK_EXEC : PF_PROCESS_NONE));
    }
    char saved[PATH_MAX];
    CHECK(getcwd(saved, sizeof saved));
    CHECK(chdir(fixture) == 0);
    setup("existing relative executable", args);
    process.request.executable = "fake-child";
    rejected();
    CHECK(chdir(saved) == 0);
    const char *bad_dirs[] = {NULL, "", executable};
    for (unsigned i = 0; i < sizeof bad_dirs / sizeof bad_dirs[0]; i++) {
        setup("cwd", args);
        process.request.cwd = bad_dirs[i];
        rejected_errno(i == 1 ? ENOENT : i == 2 ? ENOTDIR : 0);
        CHECK(process.error_stage == (i ? PF_PROCESS_CHECK_CWD : PF_PROCESS_NONE));
    }
    setup("exec format", args);
    CHECK(chmod(output, 0700) == 0);
    process.request.executable = output;
    CHECK(pf_runtime_step(&rt) == PF_RUNTIME_ERR_ADAPTER);
    restored(PF_RUNTIME_RESULT_FAILED);
    CHECK(process.launch_status == PF_PROCESS_BAD_FORMAT);
    CHECK(process.exec_errno == ENOEXEC && process.error_stage == PF_PROCESS_EXEC);
    scenario = "relaunch after exec failure";
    scenarios++;
    process.request.executable = executable;
    CHECK(pf_runtime_launch(&rt, 0) == PF_RUNTIME_OK);
    finish(PF_RUNTIME_OK, PF_RUNTIME_RESULT_EXITED);
    CHECK(process.exec_errno == 0 && process.wait_status == 0);
    CHECK(process.error_stage == PF_PROCESS_NONE);
    CHECK(unlink(output) == 0);
    setup("missing executable", args);
    process.request.executable = output;
    rejected_errno(ENOENT);
    CHECK(process.launch_status == PF_PROCESS_MISSING_EXECUTABLE);
    CHECK(process.error_stage == PF_PROCESS_CHECK_EXEC);
    setup("missing cwd", args);
    process.request.cwd = output;
    rejected_errno(ENOENT);
    CHECK(process.launch_status == PF_PROCESS_BAD_CWD);
    CHECK(process.error_stage == PF_PROCESS_CHECK_CWD);
    setup("null argv", NULL);
    rejected();
    setup("no argv zero", empty_env);
    rejected();
    args[0] = "";
    setup("empty argv zero", args);
    rejected();
    args[0] = "alias";
    setup("relative argv zero", args);
    rejected();
    args[0] = "/alias";
    setup("null envp", args);
    process.request.envp = NULL;
    rejected();
    char *bad[] = {"", "noequal", "=value"};
    for (unsigned i = 0; i < sizeof bad / sizeof bad[0]; i++) {
        for (int j = 0; j < 2; j++) {
            char *env[] = {"A=1", "B=2", NULL};
            env[j] = bad[i];
            setup("environment entry", args);
            process.request.envp = env;
            rejected();
        }
    }
}

enum fork_action { KEEP, REMOVE, DISABLE, DIRECTORY, REMOVE_CWD, STOP, QUEUE_SIGNAL };
static enum fork_action action;
static int fork_error;

static void change_file(void) {
    if (action == REMOVE_CWD) {
        fork_error = rmdir(output);
    } else if (action == REMOVE || action == DIRECTORY) {
        fork_error = unlink(output);
    } else if (action == DISABLE) {
        fork_error = chmod(output, 0600);
    }
    if (!fork_error && action == DIRECTORY) {
        fork_error = mkdir(output, 0700);
    }
}

static void stop_before_group(void) {
    if (action == QUEUE_SIGNAL) {
        raise(SIGUSR1);
    }
    if (action == STOP) {
        raise(SIGSTOP);
    }
}

static void test_start_races(void) {
    struct {
        enum fork_action action;
        int error;
    } races[] = {{REMOVE, ENOENT}, {DISABLE, EACCES}, {DIRECTORY, EISDIR},
                 {REMOVE_CWD, ENOENT}, {STOP, ETIMEDOUT}};
    char *probe[] = {"/alias", NULL};
    CHECK(execve(work, probe, empty_env) == -1);
    races[2].error = errno;
    CHECK(pthread_atfork(change_file, NULL, stop_before_group) == 0);
    for (unsigned i = 0; i < sizeof races / sizeof races[0]; i++) {
        char *args[] = {"/alias", "exit", "0", NULL};
        int fd = open(output, O_WRONLY | O_CREAT | O_EXCL, 0700);
        CHECK(fd >= 0);
        CHECK(close(fd) == 0);
        setup("post-prepare failure", args);
        process.request.executable = output;
        if (races[i].action == REMOVE_CWD) {
            CHECK(unlink(output) == 0 && mkdir(output, 0700) == 0);
            process.request.executable = executable;
            process.request.cwd = output;
        }
        action = races[i].action;
        CHECK(pf_runtime_step(&rt) == PF_RUNTIME_ERR_ADAPTER);
        action = KEEP;
        CHECK(!fork_error);
        CHECK(process.exec_errno == races[i].error);
        const pf_process_status want[] = {
            PF_PROCESS_MISSING_EXECUTABLE, PF_PROCESS_PERMISSION_DENIED,
            PF_PROCESS_DIRECTORY_EXECUTABLE, PF_PROCESS_BAD_CWD, PF_PROCESS_LAUNCH_ERROR
        };
        CHECK(process.launch_status == want[i]);
        pf_process_stage stage = PF_PROCESS_EXEC;
        if (races[i].action == REMOVE_CWD) {
            stage = PF_PROCESS_CHDIR;
        } else if (races[i].action == STOP) {
            stage = PF_PROCESS_HANDSHAKE;
        }
        CHECK(process.error_stage == stage);
        restored(PF_RUNTIME_RESULT_FAILED);
        if (races[i].action == DIRECTORY) {
            CHECK(rmdir(output) == 0);
        } else if (races[i].action != REMOVE && races[i].action != REMOVE_CWD) {
            CHECK(unlink(output) == 0);
        }
    }
}

static void inherited_handler(int signal_number) {
    (void)signal_number;
    _exit(121);
}

static void test_signal_inheritance(void) {
    char *args[] = {"/alias", "signal-state", NULL};
    struct sigaction old;
    struct sigaction policy = {.sa_handler = inherited_handler};
    sigemptyset(&policy.sa_mask);
    CHECK(sigaction(SIGUSR1, &policy, &old) == 0);
    setup("queued pre-exec signal", args);
    action = QUEUE_SIGNAL;
    CHECK(pf_runtime_step(&rt) == PF_RUNTIME_ERR_ADAPTER);
    action = KEEP;
    CHECK(process.error_stage == PF_PROCESS_HANDSHAKE && process.exec_errno == ECHILD);
    restored(PF_RUNTIME_RESULT_FAILED);
    CHECK(WIFSIGNALED(process.wait_status) && WTERMSIG(process.wait_status) == SIGUSR1);
    policy.sa_handler = SIG_IGN;
    CHECK(sigaction(SIGUSR1, &policy, NULL) == 0);
    setup("reset ignored signal", args);
    finish(PF_RUNTIME_OK, PF_RUNTIME_RESULT_EXITED);
    sigset_t current;
    CHECK(pthread_sigmask(SIG_BLOCK, NULL, &current) == 0);
    CHECK(sigismember(&current, SIGUSR1) == 0);
    CHECK(sigaction(SIGUSR1, &old, NULL) == 0);
}

static void test_child_ownership(void) {
    char *args[] = {"/alias", "exit", "0", NULL};
    struct sigaction old;
    struct sigaction policy = {.sa_handler = SIG_IGN};
    sigemptyset(&policy.sa_mask);
    CHECK(sigaction(SIGCHLD, &policy, &old) == 0);
    setup("ignored SIGCHLD", args);
    rejected();
    policy.sa_handler = SIG_DFL;
    policy.sa_flags = SA_NOCLDWAIT;
    CHECK(sigaction(SIGCHLD, &policy, NULL) == 0);
    setup("automatic reaping", args);
    rejected();
    CHECK(sigaction(SIGCHLD, &old, NULL) == 0);

    pid_t other = fork();
    CHECK(other >= 0);
    if (!other) {
        _exit(43);
    }
    siginfo_t info;
    CHECK(waitid(P_PID, (id_t)other, &info, WEXITED | WNOWAIT) == 0);
    setup("unrelated child", args);
    start();
    for (unsigned i = 0; i < 2000 && rt.state == PF_RUNTIME_RUNNING; i++) {
        CHECK(pf_runtime_step(&rt) == PF_RUNTIME_OK);
        delay();
    }
    int status;
    CHECK(waitpid(other, &status, 0) == other);
    CHECK(WIFEXITED(status) && WEXITSTATUS(status) == 43);
    restored(PF_RUNTIME_RESULT_EXITED);

    for (int i = 0; i < 2; i++) {
        int saved = dup(STDIN_FILENO);
        CHECK(saved >= 0);
        CHECK(close(STDIN_FILENO) == 0);
        if (i == 0) {
            CHECK(open(executable, O_RDONLY) == STDIN_FILENO);
        }
        setup("redirect stdin", args);
        finish(PF_RUNTIME_OK, PF_RUNTIME_RESULT_EXITED);
        CHECK(dup2(saved, STDIN_FILENO) == STDIN_FILENO);
        CHECK(close(saved) == 0);
    }
}

static void test_bounds(void) {
    char bytes[PF_PROCESS_STRING_MAX + 1];
    char *vector[PF_PROCESS_VECTOR_MAX + 1];
    char *args[] = {"/alias", "exit", "0", NULL};
    for (int env = 0; env < 2; env++) {
        for (unsigned i = 0; i < PF_PROCESS_VECTOR_MAX; i++) {
            vector[i] = env ? "A=b" : "arg";
        }
        if (!env) {
            vector[0] = "/arg";
            vector[1] = "exit";
            vector[2] = "0";
        }
        vector[PF_PROCESS_VECTOR_MAX] = NULL;
        setup("full vector", env ? args : vector);
        process.request.envp = env ? vector : empty_env;
        finish(PF_RUNTIME_OK, PF_RUNTIME_RESULT_EXITED);
        vector[PF_PROCESS_VECTOR_MAX] = "X=y";
        setup("oversize vector", env ? args : vector);
        process.request.envp = env ? vector : empty_env;
        rejected();
        for (int index = 0; index < 2; index++) {
            memset(bytes, 'x', sizeof bytes);
            bytes[0] = env ? 'x' : '/';
            bytes[1] = '=';
            char *items[] = {"A=x", "B=x", NULL};
            items[0] = env ? "A=x" : "/alias";
            items[index] = bytes;
            for (int over = 0; over < 2; over++) {
                bytes[PF_PROCESS_STRING_MAX] = over ? 'y' : 0;
                setup("string limit", env ? args : items);
                process.request.envp = env ? items : empty_env;
                if (over) {
                    rejected();
                } else {
                    pf_runtime_result want = env ? PF_RUNTIME_RESULT_EXITED
                                                 : PF_RUNTIME_RESULT_FAILED;
                    finish(PF_RUNTIME_OK, want);
                }
            }
        }
    }
}

static int locked(void) {
    int fd = open(output, O_RDWR);
    if (fd < 0) {
        CHECK(errno == ENOENT);
        return 0;
    }
    struct flock lock = {.l_type = F_WRLCK, .l_whence = SEEK_SET};
    CHECK(fcntl(fd, F_GETLK, &lock) == 0);
    CHECK(close(fd) == 0);
    return lock.l_type != F_UNLCK;
}

static void wait_lock(int want) {
    uint64_t began = wall_ms();
    while (wall_ms() - began < 5000) {
        if (locked() == want) {
            return;
        }
        delay();
    }
    CHECK(locked() == want);
}

static void test_cancel(void) {
    struct sigaction old;
    struct sigaction ignore = {.sa_handler = SIG_IGN};
    sigemptyset(&ignore.sa_mask);
    CHECK(sigaction(SIGTERM, &ignore, &old) == 0);
    sigset_t blocked;
    sigset_t previous;
    sigemptyset(&blocked);
    sigaddset(&blocked, SIGTERM);
    CHECK(pthread_sigmask(SIG_BLOCK, &blocked, &previous) == 0);
    char *modes[] = {"sleep", "ignore", "grandchild", "ignore"};
    for (size_t i = 0; i < sizeof modes / sizeof modes[0]; i++) {
        char *args[] = {"/alias", modes[i], output, NULL};
        setup_adapter(modes[i], args, 1);
        start();
        wait_lock(1);
        CHECK(pf_runtime_step(&rt) == PF_RUNTIME_OK && rt.state == PF_RUNTIME_RUNNING);
        now = 100;
        tick = i >= 2 ? 0 : 10;
        term_acknowledged = 0;
        virtual_time = 1;
        wall = 0;
        if (i == 0) {
            CHECK(pf_runtime_step(&rt) == PF_RUNTIME_ERR_TIMEOUT);
            restored(PF_RUNTIME_RESULT_TIMEOUT);
        } else {
            CHECK(pf_runtime_cancel(&rt) == PF_RUNTIME_ERR_CANCELLED);
            restored(PF_RUNTIME_RESULT_CANCELLED);
        }
        virtual_time = 0;
        CHECK(wall <= PF_PROCESS_GRACE_MS + PF_PROCESS_REAP_MS);
        if (!tick) {
            CHECK(escalation == PF_PROCESS_GRACE_MS);
        }
        CHECK(WIFSIGNALED(process.wait_status));
        CHECK(WTERMSIG(process.wait_status) == (i == 1 || i == 3 ? SIGKILL : SIGTERM));
        if (i == 1) {
            CHECK(now >= 100 + PF_PROCESS_GRACE_MS);
            CHECK(now <= 100 + PF_PROCESS_GRACE_MS + 20);
        }
        wait_lock(0);
        if (i == 2) {
            CHECK(term_acknowledged);
            FILE *marker = fopen(output, "rb");
            CHECK(marker && fgetc(marker) == 'T');
            CHECK(fclose(marker) == 0);
        }
        CHECK(unlink(output) == 0);
    }
    CHECK(pthread_sigmask(SIG_SETMASK, &previous, NULL) == 0);
    CHECK(sigaction(SIGTERM, &old, NULL) == 0);
    char *args[] = {"/alias", "orphan", output, NULL};
    setup("descendant after exit", args);
    finish(PF_RUNTIME_OK, PF_RUNTIME_RESULT_EXITED);
    CHECK(access(output, F_OK) == 0);
    wait_lock(0);
    CHECK(unlink(output) == 0);
}

static void test_grace_edge(void) {
    for (unsigned delta = 0; delta <= 1; delta++) {
        char *args[] = {"/alias", "ignore", output, NULL};
        setup_adapter("grace edge", args, 1);
        start();
        wait_lock(1);
        virtual_time = 1;
        wall = 0;
        grace_sleeps = 0;
        grace_end = PF_PROCESS_GRACE_MS + delta;
        CHECK(pf_runtime_cancel(&rt) == PF_RUNTIME_ERR_CANCELLED);
        CHECK(grace_reads == 3);
        CHECK(grace_sleeps == 1);
        virtual_time = 0;
        grace_end = 0;
        restored(PF_RUNTIME_RESULT_CANCELLED);
        CHECK(WIFSIGNALED(process.wait_status) && WTERMSIG(process.wait_status) == SIGKILL);
        CHECK(unlink(output) == 0);
    }
}

static void wait_released(pid_t pid) {
    /* Observe without reaping. The suite watchdog bounds a broken waiter. */
    siginfo_t info;
    for (;;) {
        if (waitid(P_PID, (id_t)pid, &info, WNOWAIT | WEXITED) == 0) {
            delay();
        } else if (errno != EINTR) {
            CHECK(errno == ECHILD);
            return;
        }
    }
}

static void fast_cancel_once(void) {
    start();
    wait_lock(1);
    pid_t pid = process.pid;
    tick = PF_PROCESS_GRACE_MS;
    CHECK(pf_runtime_cancel(&rt) == PF_RUNTIME_ERR_CANCELLED);
    if (process.cleanup_errno == ETIMEDOUT) {
        restored_state(PF_RUNTIME_RESULT_CANCELLED);
        CHECK(process.wait_status == -1);
    } else {
        restored(PF_RUNTIME_RESULT_CANCELLED);
        CHECK(WIFSIGNALED(process.wait_status));
    }
    wait_released(pid);
    CHECK(unlink(output) == 0);
}

static void test_fast_cancel(void) {
    char *args[] = {"/alias", "sleep", output, NULL};
    setup("immediate deadline", args);
    for (unsigned i = 0; i < 32; i++) {
        if (i) {
            CHECK(pf_runtime_launch(&rt, 0) == PF_RUNTIME_OK);
        }
        fast_cancel_once();
    }
    setup_adapter("fast cancel with deferred reap", args, 1);
    virtual_time = 1;
    reap_delay = PF_PROCESS_REAP_MS;
    fast_cancel_once();
    virtual_time = 0;
    CHECK(process.cleanup_errno == ETIMEDOUT);
}

static pid_t owned_pid;
static int wait_interrupts;
static int blocking_interrupted;

int pf_test_clock_gettime(clockid_t clock_id, struct timespec *sample) {
    if (fail_clock_at && ++clock_calls == fail_clock_at) {
        errno = fail_clock_errno;
        return -1;
    }
    if (!virtual_time) {
        return clock_gettime(clock_id, sample);
    }
    sample->tv_sec = (time_t)(wall / 1000);
    sample->tv_nsec = (long)(wall % 1000) * 1000000;
    return 0;
}

int pf_test_nanosleep(const struct timespec *duration, struct timespec *remaining) {
    if (!virtual_time) {
        return nanosleep(duration, remaining);
    }
    if (grace_end) {
        grace_sleeps++;
    }
    wall += (uint64_t)duration->tv_nsec / 1000000;
    return 0;
}

int pf_test_kill(pid_t pid, int sig) {
#ifdef __APPLE__
    if (denied_signal && pid < 0) {
        observing_denial = sig == denied_signal;
        if (observing_denial) {
            denied_at = wall;
            errno = EPERM;
            return -1;
        }
    }
#endif
    if (deny_groups && pid < 0) {
        if (sig == SIGKILL) {
            escalation = wall;
            CHECK(kill(pid, sig) == 0);
            siginfo_t info;
            CHECK(waitid(P_PID, (id_t)-pid, &info, WEXITED | WNOWAIT) == 0);
        }
        errno = EPERM;
        return -1;
    }
    int result = kill(pid, sig);
    int error = errno;
    if (virtual_time && pid > 0 && sig == SIGKILL) {
        siginfo_t info;
        CHECK(waitid(P_PID, (id_t)pid, &info, WEXITED | WNOWAIT) == 0);
    }
    if (virtual_time && pid < 0) {
        if (sig == SIGKILL) {
            escalation = wall;
        }
        if (sig == SIGTERM && !strcmp(scenario, "grandchild")) {
            int fd = open(output, O_RDONLY);
            CHECK(fd >= 0);
            char byte = 0;
            uint64_t began = wall_ms();
            while (pread(fd, &byte, 1, 0) == 0 && wall_ms() - began < 5000) {
                delay();
            }
            CHECK(byte == 'T');
            CHECK(close(fd) == 0);
            term_acknowledged = 1;
        }
#ifdef __APPLE__
        if (denied_signal == SIGKILL && sig == SIGTERM) {
            siginfo_t info;
            CHECK(waitid(P_PID, (id_t)-pid, &info, WEXITED | WNOWAIT) == 0);
        }
#endif
        if (sig == SIGKILL || !strcmp(scenario, "sleep") || term_acknowledged) {
            siginfo_t info;
            CHECK(waitid(P_PID, (id_t)-pid, &info, WEXITED | WNOWAIT) == 0);
        }
    }
    errno = error;
    return result;
}

int pf_test_waitid(idtype_t type, id_t pid, siginfo_t *info, int options) {
#ifdef __APPLE__
    if (observing_denial) {
        unsigned budget = denied_signal == SIGTERM ? PF_PROCESS_GRACE_MS : PF_PROCESS_REAP_MS;
        CHECK(wall - denied_at <= budget);
    }
    if (observing_denial && wall - denied_at < exit_delay) {
        info->si_pid = 0;
        return 0;
    }
#endif
    if (deny_groups && (!escalation || wall - escalation < 40)) {
        info->si_pid = 0;
        return 0;
    }
    return waitid(type, pid, info, options);
}

enum pipe_fault {
    PIPE_OK, SPLIT_READ, SPLIT_WRITE, TRUNCATE, READ_ERROR, READ_NO_ERRNO, INTERRUPT
};
static enum pipe_fault pipe_fault;

ssize_t pf_test_read(int fd, void *buffer, size_t count) {
    /* The parent is reading the live report pipe. The child already closed its reader. */
    int flags = fcntl(fd, F_GETFD);
    CHECK(flags >= 0 && (flags & FD_CLOEXEC));
    if (pipe_fault == READ_NO_ERRNO) {
        errno = 0;
        return -1;
    }
    if (pipe_fault == READ_ERROR || pipe_fault == INTERRUPT) {
        errno = pipe_fault == READ_ERROR ? EBADF : EINTR;
        pipe_fault = PIPE_OK;
        return -1;
    }
    ssize_t n = read(fd, buffer, pipe_fault == SPLIT_READ && count > 1 ? 1 : count);
    if (n > 0) {
        wall += fragment_delay;
        fragment_delay = 0;
    }
    return n;
}

ssize_t pf_test_write(int fd, const void *buffer, size_t count) {
    if (pipe_fault == INTERRUPT) {
        pipe_fault = PIPE_OK;
        errno = EINTR;
        return -1;
    }
    if (pipe_fault == TRUNCATE) {
        ssize_t sent = write(fd, buffer, 1);
        _exit(sent == 1 ? 127 : 2);
    }
    return write(fd, buffer, pipe_fault == SPLIT_WRITE && count > 1 ? 1 : count);
}

static int fail_chdir_without_errno;

int pf_test_chdir(const char *path) {
    if (fail_chdir_without_errno) {
        errno = 0;
        return -1;
    }
    return chdir(path);
}

int pf_test_execve(const char *path, char *const argv[], char *const envp[]) {
    /* Runs only in the forked child; its private copy starts at zero on every launch. */
    if (!strcmp(argv[1], "closed-stdout")) {
        CHECK(fcntl(STDOUT_FILENO, F_GETFD) < 0 && errno == EBADF);
    }
    if (!strcmp(argv[1], "exec-without-errno")) {
        errno = 0;
        return -1;
    }
    if (!strcmp(argv[1], "die-before-exec")) {
        _exit(127);
    }
    static int interrupted;
    if (!interrupted) {
        interrupted = 1;
        errno = EINTR;
        return -1;
    }
    return execve(path, argv, envp);
}

pid_t pf_test_waitpid(pid_t pid, int *status, int options) {
#ifdef __APPLE__
    if (options == WNOHANG && observing_denial && wall - denied_at < exit_delay) {
        return 0;
    }
#endif
    if (options == WNOHANG && reap_delay) {
        wall += reap_delay;
        reap_delay = 0;
        return 0;
    }
    if (options == WNOHANG && fail_clock_at && clock_calls < fail_clock_at) {
        errno = EINTR;
        return -1;
    }
    if (options == WNOHANG && deny_groups && wall - escalation < 260) {
        errno = EINTR;
        return -1;
    }
    if (!owned_pid) {
        return waitpid(pid, status, options);
    }
    CHECK(pid == owned_pid);
    if (options == WNOHANG || !blocking_interrupted) {
        if (options == WNOHANG) {
            wait_interrupts++;
        } else {
            blocking_interrupted = 1;
        }
        errno = EINTR;
        return -1;
    }
    return waitpid(pid, status, options);
}

#ifdef __APPLE__
static void test_delayed_group_exit(void) {
    const struct {
        const char *name;
        int sig;
        unsigned delay_ms;
        unsigned budget;
    } cases[] = {
        {"TERM delayed exit", SIGTERM, PF_PROCESS_GRACE_MS, PF_PROCESS_GRACE_MS},
        {"KILL delayed exit", SIGKILL, PF_PROCESS_REAP_MS, PF_PROCESS_REAP_MS},
        {"TERM denial on live group", SIGTERM, PF_PROCESS_GRACE_MS + 1, PF_PROCESS_GRACE_MS},
        {"KILL deferred exit", SIGKILL, PF_PROCESS_REAP_MS + 1, PF_PROCESS_REAP_MS}
    };
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        char *args[] = {"/alias", "sleep", output, NULL};
        setup_adapter(cases[i].name, args, 1);
        start();
        wait_lock(1);
        pid_t pid = process.pid;
        denied_signal = cases[i].sig;
        exit_delay = cases[i].delay_ms;
        /* For a benign TERM denial, the leader is already exiting when cancel sends TERM. */
        if (denied_signal == SIGTERM && exit_delay <= cases[i].budget) {
            CHECK(kill(pid, SIGTERM) == 0);
            siginfo_t info;
            CHECK(waitid(P_PID, (id_t)pid, &info, WEXITED | WNOWAIT) == 0);
        }
        virtual_time = 1;
        wall = 0;
        tick = PF_PROCESS_GRACE_MS;
        CHECK(pf_runtime_cancel(&rt) == PF_RUNTIME_ERR_CANCELLED);
        int expected = 0;
        if (exit_delay > cases[i].budget) {
            expected = denied_signal == SIGTERM ? EPERM : ETIMEDOUT;
        }
        CHECK(process.cleanup_errno == expected);
        CHECK(wall - denied_at == cases[i].budget);
        restored_state(PF_RUNTIME_RESULT_CANCELLED);
        if (expected == ETIMEDOUT) {
            CHECK(process.wait_status == -1);
        } else {
            CHECK(WIFSIGNALED(process.wait_status));
            CHECK(WTERMSIG(process.wait_status) == (expected == EPERM ? SIGKILL : SIGTERM));
        }
        observing_denial = 0;
        denied_signal = 0;
        virtual_time = 0;
        wait_released(pid);
        CHECK(unlink(output) == 0);
    }
}

static void test_retry_budget(void) {
    char *args[] = {"/alias", "ignore", output, NULL};
    setup_adapter("Darwin signal retry budget", args, 1);
    start();
    wait_lock(1);
    virtual_time = 1;
    wall = 0;
    escalation = 0;
    deny_groups = 1;
    pid_t pid = process.pid;
    CHECK(pf_runtime_cancel(&rt) == PF_RUNTIME_ERR_CANCELLED);
    CHECK(escalation == PF_PROCESS_GRACE_MS);
    CHECK(wall == escalation + 250);
    CHECK(process.cleanup_errno == ETIMEDOUT && process.pid == 0);
    deny_groups = 0;
    virtual_time = 0;
    wait_released(pid);
    CHECK(unlink(output) == 0);
}
#endif

static void test_clock_failures(void) {
    /* A failure that leaves errno at 0 must still be reported, as EIO. */
    static const int errors[] = {EFAULT, 0};
    for (size_t e = 0; e < sizeof errors / sizeof errors[0]; e++) {
        int expected = errors[e] ? errors[e] : EIO;
        fail_clock_errno = errors[e];
        for (unsigned sample = 1; sample <= 2; sample++) {
            char *args[] = {"/alias", "exit", "0", NULL};
            setup_adapter("handshake clock failure", args, 1);
            clock_calls = 0;
            fail_clock_at = sample;
            CHECK(pf_runtime_step(&rt) == PF_RUNTIME_ERR_ADAPTER);
            fail_clock_at = 0;
            CHECK(process.exec_errno == expected);
            CHECK(process.error_stage == PF_PROCESS_HANDSHAKE);
            restored(PF_RUNTIME_RESULT_FAILED);
        }
        for (unsigned sample = 1; sample <= 4; sample++) {
            char *args[] = {"/alias", "ignore", output, NULL};
            setup_adapter("termination clock failure", args, 1);
            start();
            wait_lock(1);
            virtual_time = 1;
            clock_calls = 0;
            pid_t pid = process.pid;
            /* Begin/sample grace, then begin/sample cleanup. */
            fail_clock_at = sample <= 2 ? sample : PF_PROCESS_GRACE_MS + sample;
            CHECK(pf_runtime_cancel(&rt) == PF_RUNTIME_ERR_CANCELLED);
            virtual_time = 0;
            fail_clock_at = 0;
            CHECK(process.cleanup_errno == expected);
            CHECK(rt.state == PF_RUNTIME_IDLE && process.pid == 0);
            wait_released(pid);
            CHECK(unlink(output) == 0);
        }
    }
    fail_clock_errno = EFAULT;
}

static void test_pipe_records(void) {
    char *args[] = {"/alias", "exit", "0", NULL};
    int fd = open(output, O_CREAT | O_EXCL | O_WRONLY, 0700);
    CHECK(fd >= 0 && close(fd) == 0);
    const struct {
        enum pipe_fault fault;
        const char *name;
        int error;
        pf_process_stage stage;
    } cases[] = {
        {SPLIT_READ, "split report read", ENOEXEC, PF_PROCESS_EXEC},
        {SPLIT_WRITE, "split report write", ENOEXEC, PF_PROCESS_EXEC},
        {TRUNCATE, "truncated report", EIO, PF_PROCESS_HANDSHAKE},
        {READ_ERROR, "report read error", EBADF, PF_PROCESS_HANDSHAKE},
        {READ_NO_ERRNO, "report read without errno", EIO, PF_PROCESS_HANDSHAKE},
        {INTERRUPT, "interrupted report", ENOEXEC, PF_PROCESS_EXEC}
    };
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        setup_adapter(cases[i].name, args, 1);
        process.request.executable = output;
        pipe_fault = cases[i].fault;
        CHECK(pf_runtime_step(&rt) == PF_RUNTIME_ERR_ADAPTER);
        pipe_fault = PIPE_OK;
        CHECK(process.exec_errno == cases[i].error);
        CHECK(process.error_stage == cases[i].stage);
        restored(PF_RUNTIME_RESULT_FAILED);
    }
    CHECK(unlink(output) == 0);
}

static void test_phase_edges(void) {
    for (int delta = -1; delta <= 1; delta++) {
        char *args[] = {"/alias", "exit", "0", NULL};
        int fd = open(output, O_CREAT | O_EXCL | O_WRONLY, 0700);
        CHECK(fd >= 0 && close(fd) == 0);
        setup_adapter("fragment at handshake deadline", args, 1);
        process.request.executable = output;
        wall = 0;
        fragment_delay = PF_PROCESS_START_MS + delta;
        pipe_fault = SPLIT_READ;
        virtual_time = 1;
        CHECK(pf_runtime_step(&rt) == PF_RUNTIME_ERR_ADAPTER);
        virtual_time = 0;
        pipe_fault = PIPE_OK;
        CHECK(process.exec_errno == (delta < 0 ? ENOEXEC : ETIMEDOUT));
        restored(PF_RUNTIME_RESULT_FAILED);
        CHECK(unlink(output) == 0);

        args[1] = "ignore";
        args[2] = output;
        setup_adapter("owned reap deadline", args, 1);
        start();
        wait_lock(1);
        pid_t pid = process.pid;
        virtual_time = 1;
        reap_delay = PF_PROCESS_REAP_MS + delta;
        CHECK(pf_runtime_cancel(&rt) == PF_RUNTIME_ERR_CANCELLED);
        virtual_time = 0;
        CHECK(process.cleanup_errno == (delta < 0 ? 0 : ETIMEDOUT));
        CHECK(process.pid == 0 && rt.launcher_restored);
        wait_released(pid);
        CHECK(unlink(output) == 0);
    }
}

static void test_chdir_without_errno(void) {
    char *args[] = {"/alias", "exit", "0", NULL};
    setup_adapter("chdir without errno", args, 1);
    fail_chdir_without_errno = 1;
    CHECK(pf_runtime_step(&rt) == PF_RUNTIME_ERR_ADAPTER);
    fail_chdir_without_errno = 0;
    CHECK(process.exec_errno == EIO && process.error_stage == PF_PROCESS_CHDIR);
    CHECK(process.launch_status == PF_PROCESS_BAD_CWD);
    restored(PF_RUNTIME_RESULT_FAILED);
}

static void test_exec_without_errno(void) {
    char *args[] = {"/alias", "exec-without-errno", NULL};
    setup_adapter("exec without errno", args, 1);
    CHECK(pf_runtime_step(&rt) == PF_RUNTIME_ERR_ADAPTER);
    CHECK(process.exec_errno == EIO && process.error_stage == PF_PROCESS_EXEC);
    restored(PF_RUNTIME_RESULT_FAILED);
}

static void test_pre_exec_exit(void) {
    char *args[] = {"/alias", "die-before-exec", NULL};
    setup_adapter("exit at exec boundary", args, 1);
    CHECK(pf_runtime_step(&rt) == PF_RUNTIME_ERR_ADAPTER);
    restored(PF_RUNTIME_RESULT_FAILED);
    CHECK(process.exec_errno == ECHILD && process.error_stage == PF_PROCESS_HANDSHAKE);
    CHECK(WIFEXITED(process.wait_status) && WEXITSTATUS(process.wait_status) == 127);
}

static void test_deferred_reap(void) {
    scenario = "deferred reap";
    scenarios++;
    char *args[] = {"/alias", "ignore", output, NULL};
    pf_process_request req = {executable, work, args, empty_env};
    pf_test_process_init(&rt, &process, &req, clock_ms, &now, 0);
    CHECK(pf_runtime_launch(&rt, 0) == PF_RUNTIME_OK);
    start();
    wait_lock(1);
    owned_pid = process.pid;
    tick = PF_PROCESS_GRACE_MS;
    CHECK(pf_runtime_cancel(&rt) == PF_RUNTIME_ERR_CANCELLED);
    CHECK(rt.state == PF_RUNTIME_IDLE && rt.launcher_restored && !rt.foreground_owner);
    CHECK(rt.last_result == PF_RUNTIME_RESULT_CANCELLED);
    CHECK(process.cleanup_errno == ETIMEDOUT && process.wait_status == -1);
    CHECK(process.pid == 0 && wait_interrupts > 1);
    wait_released(owned_pid);
    CHECK(unlink(output) == 0);
}

static int probe_exec(const char *path) {
    int channel[2];
    CHECK(pipe(channel) == 0);
    CHECK(fcntl(channel[1], F_SETFD, FD_CLOEXEC) == 0);
    pid_t pid = fork();
    CHECK(pid >= 0);
    if (!pid) {
        close(channel[0]);
        execl(path, path, "--exec-probe", (char *)NULL);
        if (errno == ENOEXEC) {
            ssize_t n;
            do {
                n = write(channel[1], "E", 1);
            } while (n < 0 && errno == EINTR);
            _exit(n == 1 ? 77 : 1);
        }
        _exit(1);
    }
    close(channel[1]);
    int status;
    pid_t reaped;
    do {
        reaped = waitpid(pid, &status, 0);
    } while (reaped < 0 && errno == EINTR);
    CHECK(reaped == pid);
    char byte;
    ssize_t n;
    do {
        n = read(channel[0], &byte, 1);
    } while (n < 0 && errno == EINTR);
    close(channel[0]);
    if (n == 1 && byte == 'E' && WIFEXITED(status) && WEXITSTATUS(status) == 77) {
        puts("process-test: exec probe received ENOEXEC");
        return 77;
    }
    return n == 0 && WIFEXITED(status) && WEXITSTATUS(status) == 0 ? 0 : 1;
}

static void test_probe(void) {
    scenario = "supervised probe";
    scenarios++;
    CHECK(setenv("PF_TEST_PROBE_EXIT", "77", 1) == 0);
    pid_t pid = fork();
    CHECK(pid >= 0);
    if (!pid) {
        _exit(probe_exec(executable));
    }
    int status;
    CHECK(waitpid(pid, &status, 0) == pid);
    CHECK(WIFEXITED(status) && WEXITSTATUS(status) == 1);
    CHECK(unsetenv("PF_TEST_PROBE_EXIT") == 0);
    int fd = open(output, O_CREAT | O_WRONLY | O_EXCL, 0700);
    CHECK(fd >= 0 && close(fd) == 0);
    CHECK(probe_exec(output) == 77);
    CHECK(unlink(output) == 0);
    CHECK(probe_exec(output) == 1);
    CHECK(probe_exec(executable) == 0);
}

int main(int argc, char **argv) {
    scenario = "fixtures";
    alarm(60);
    CHECK(argc == 2 || (argc == 3 && !strcmp(argv[2], "--probe-exec")));
    CHECK(realpath(argv[1], fixture) != NULL);
    CHECK(snprintf(executable, sizeof executable, "%s/fake-child", fixture)
          < (int)sizeof executable);
    if (argc == 3) {
        return probe_exec(executable);
    }
    CHECK(snprintf(work, sizeof work, "%s/run-XXXXXX", fixture) < (int)sizeof work);
    CHECK(mkdtemp(work));
    CHECK(snprintf(output, sizeof output, "%s/result", work) < (int)sizeof output);
    test_probe();
    test_exits();
    test_transport();
    CHECK(pthread_atfork(open_late_fd, NULL, lower_child_limit) == 0);
#ifdef __APPLE__
    test_last_darwin_slot();
#endif
    test_atfork_descriptor(0);
#ifdef __linux__
    test_atfork_descriptor(1);
#endif
    test_full_low_fds();
    test_report_at_three();
    test_descriptor_edges();
    test_validation();
    test_start_races();
    test_signal_inheritance();
    test_child_ownership();
    test_bounds();
    test_cancel();
    test_grace_edge();
    test_fast_cancel();
    test_phase_edges();
    test_clock_failures();
    test_pipe_records();
    test_chdir_without_errno();
    test_exec_without_errno();
    test_pre_exec_exit();
#ifdef __APPLE__
    test_delayed_group_exit();
    test_retry_budget();
#endif
    test_deferred_reap();
    CHECK(rmdir(work) == 0);
    printf("process-test: %u scenarios passed\n", scenarios);
    return 0;
}
