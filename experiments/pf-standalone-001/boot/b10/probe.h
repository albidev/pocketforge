#ifndef PF_B10_PROBE_H
#define PF_B10_PROBE_H
#include <stdbool.h>
#include <sys/types.h>

enum b10_state {
    B10_READY, B10_OPEN, B10_MISMATCH, B10_REAPER, B10_FORK, B10_WAIT,
    B10_LATE, B10_DENIED, B10_FORMAT, B10_EXEC, B10_LOST, B10_SIGNAL,
    B10_BAD_EXIT, B10_PASS, B10_TIMEOUT, B10_SIMULATED,
#ifdef B10_R3
    B10_FILE_OK, B10_READ_ERROR, B10_CLOSE_ERROR
#endif
};
typedef struct {
    enum b10_state state;
#ifdef B10_R3
    enum b10_state result;
#endif
    pid_t pid, parent;
    unsigned polls;
    int code, error;
    bool pending;
#if defined(B10_R2) || defined(B10_R3)
    unsigned runs;
#endif
} b10_probe;

void b10_reset(b10_probe *probe);
void b10_start(b10_probe *probe);
void b10_poll(b10_probe *probe);
void b10_finish(b10_probe *probe);
const char *b10_label(enum b10_state state);
static inline int b10_expected(pid_t pid) { return 32 + ((unsigned)pid & 63u); }

#endif
