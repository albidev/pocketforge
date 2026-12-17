/* Synthetic input and host-only paths. Inspect the core's private state
 * without adding any exports to the production .so. */
#define _POSIX_C_SOURCE 200809L
#include "core.c"
#include <assert.h>
#include <errno.h>
#include <signal.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

static unsigned keys, frames;
static bool rgb = true;
static int16_t button(unsigned port, unsigned device, unsigned i, unsigned id)
{
    assert(port == 0 && device == 1 && i == 0 && id < 16);
    return (keys >> id) & 1;
}
static bool environment(unsigned cmd, void *arg)
{
    assert(cmd == 10 && *(enum retro_pixel_format *)arg == RETRO_PIXEL_FORMAT_RGB565);
    return rgb;
}
static void poll_input(void) {}
static void capture(const void *p, unsigned w, unsigned h, size_t pitch)
{
    assert(p && w == 640 && h == 480 && pitch == 1280);
    assert(((const uint16_t *)p)[0] == (rgb ? 0x10a2 : 0x0842));
    frames++;
}
static void step(unsigned mask)
{
    keys = mask;
    retro_run();
}

#ifndef B10_HOST_TEST
/* Only the result and UI logic are simulated. The actual MIPS child runs
 * separately under qemu-mipsel, which need not support nested execve. */
static int status_code;
static pid_t answer;
static unsigned waits;
pid_t __wrap_waitpid(pid_t pid, int *status, int flags)
{
    ++waits;
    assert(pid == 123 && flags == WNOHANG);
    *status = status_code;
    if (answer < 0) errno = ECHILD;
    return answer;
}
static void outcome(int exit_value, enum b10_state state)
{
    b10_probe p = {.parent=4, .pid=123, .pending=true, .state=B10_WAIT};
    status_code = exit_value << 8;
    answer = 123;
    b10_poll(&p);
    assert(!p.pending && p.state == state);
}
#endif

int main(void)
{
    struct retro_game_info game = {.path="unused.nes"};
    const unsigned x = 1u << 8;
    retro_init();
    assert(!retro_load_game(&game));
    retro_set_environment(environment);
    retro_set_input_state(button);
    retro_set_input_poll(poll_input);
    retro_set_video_refresh(capture);
    assert(!retro_load_game(NULL));
    assert(retro_load_game(&game));
    step(x); step(x); step(0); step(x | 4); step(x);
    assert(frames == 5 && probe.state == B10_READY);
#ifdef B10_HOST_TEST
    pid_t other = fork();
    assert(other >= 0);
    if (!other) _exit(17);
    step(0); step(x);
    assert(probe.state == B10_WAIT && probe.pid > 0 && probe.pid != getpid());
    const struct timespec nap = {0, 5000000};
    for (int i = 0; i < 100 && probe.pending; i++) {
        nanosleep(&nap, NULL);
        step(x);
    }
    assert(probe.state == B10_PASS && probe.code == b10_expected(probe.pid));
    printf("[PASS] host parent %d child %d exit %d\n", (int)getpid(), (int)probe.pid, probe.code);
    FILE *f = fopen("build/pass.rgb565","wb");
    assert(f && fwrite(frame, sizeof frame, 1, f) == 1 && !fclose(f));
    pid_t child = probe.pid;
    retro_reset(); step(0); step(x);
    assert(probe.pid == child && !probe.pending);
    int status;
    assert(waitpid(child, &status, WNOHANG) == -1 && errno == ECHILD);
    assert(waitpid(other, &status, 0) == other && WEXITSTATUS(status) == 17);
    retro_unload_game();
    unsigned previous = frames;
    step(x);
    assert(frames == previous);
    const char *path = "build/fixture.elf";
    assert(!chmod(path, 0600));
    assert(retro_load_game(&game));
    step(0); step(x); retro_unload_game();
    assert(!probe.pending && probe.state == B10_DENIED);
    assert(!chmod(path, 0700));
    assert(signal(SIGCHLD, SIG_IGN) != SIG_ERR);
    assert(retro_load_game(&game));
    step(0); step(x);
    assert(probe.state == B10_REAPER && !probe.pid);
    assert(signal(SIGCHLD, SIG_DFL) != SIG_ERR);
    assert(!rename(path, "build/real.elf"));
    assert(retro_load_game(&game));
    step(0); step(x);
    assert(probe.state == B10_OPEN && !probe.pid);
    assert(!symlink("real.elf", path));
    assert(retro_load_game(&game));
    step(0); step(x);
    assert(probe.state == B10_OPEN && !probe.pid);
    assert(!unlink(path));
    f = fopen(path, "wb");
    assert(f && fputs("wrong", f) >= 0 && !fclose(f));
    assert(retro_load_game(&game));
    step(0); step(x);
    assert(probe.state == B10_MISMATCH && !probe.pid);
    assert(!rename("build/real.elf", path));
    assert(retro_load_game(&game));
    step(0); step(x); retro_unload_game();
    assert(!probe.pending && probe.state == B10_PASS);
#else
    /* Model a collected child followed by menu keys and both teardown calls.
     * The proprietary stock menu itself is outside this test. */
    const unsigned menu = (1u << 2) | (1u << 3);
    answer = 123;
    status_code = b10_expected(123) << 8;
    probe = (b10_probe){.parent=4, .pid=123, .pending=true, .state=B10_WAIT};
    step(0);
    assert(probe.state == B10_PASS && !probe.pending && waits == 1);
    step(menu); step(0);
    retro_unload_game();
    retro_deinit();
    assert(waits == 1 && !loaded && !probe.pending);
    retro_init();
    assert(retro_load_game(&game));
    step(menu); step(0);
    assert(probe.state == B10_READY && !probe.pid && waits == 1);
    puts("[PASS] B10 no second wait after collected child through teardown");
    outcome(b10_expected(123), B10_PASS);
    outcome(0, B10_BAD_EXIT);
    outcome(201, B10_DENIED);
    outcome(202, B10_FORMAT);
    outcome(203, B10_EXEC);
    answer = 0;
    probe = (b10_probe){.parent=4, .pid=123, .pending=true, .state=B10_WAIT};
    for (unsigned i=0; i<120; i++) step(0);
    assert(probe.state == B10_LATE && probe.pending);
    answer = 123;
    status_code = b10_expected(123) << 8;
    step(0);
    assert(probe.state == B10_TIMEOUT && !probe.pending);
    probe.pending = true;
    answer = -1;
    step(0);
    assert(probe.state == B10_LOST && !probe.pending);
    probe.pending = true;
    answer = 123;
    status_code = SIGTERM;
    step(0);
    assert(probe.state == B10_SIGNAL && !probe.pending);
#endif
    rgb = false;
    assert(retro_load_game(&game));
    retro_set_input_state(NULL);
    step(x);
    assert(probe.state == B10_READY);
    retro_deinit();
    puts("[PASS] B10 one-shot input, lifecycle and status checks");
    return 0;
}
