#ifndef PF_PROCESS_H
#define PF_PROCESS_H

#include "pf_runtime.h"
#include <sys/types.h>

/* Host POSIX adapter. The caller owns all request strings and both NULL-terminated vectors. */
#define PF_PROCESS_VECTOR_MAX 64
#define PF_PROCESS_STRING_MAX 1023
#define PF_PROCESS_GRACE_MS 50
#define PF_PROCESS_REAP_MS 250
#define PF_PROCESS_START_MS 1000

typedef struct {
    const char *executable;
    const char *cwd;
    char *const *argv;
    char *const *envp;
} pf_process_request;

typedef enum {
    PF_PROCESS_NONE,
    PF_PROCESS_CHECK_EXEC,
    PF_PROCESS_CHECK_CWD,
    PF_PROCESS_SETUP,
    PF_PROCESS_CHDIR,
    PF_PROCESS_EXEC,
    PF_PROCESS_HANDSHAKE
} pf_process_stage;

typedef enum {
    PF_PROCESS_OK,
    PF_PROCESS_INVALID_REQUEST,
    PF_PROCESS_MISSING_EXECUTABLE,
    PF_PROCESS_PERMISSION_DENIED,
    PF_PROCESS_DIRECTORY_EXECUTABLE,
    PF_PROCESS_BAD_CWD,
    PF_PROCESS_BAD_FORMAT,
    PF_PROCESS_LAUNCH_ERROR
} pf_process_status;

typedef struct {
    pf_process_status launch_status;
    pf_process_stage error_stage;
    pf_process_request request;
    int exec_errno; /* errno for the recorded stage */
    int wait_status; /* waitpid encoding, -1 if unavailable */
    int cleanup_errno; /* zero after synchronous successful cleanup */
    pid_t pid; /* owned direct child, zero when released */

    /* Adapter-private. */
    int group_possible;
    pf_runtime_clock clock;
    void *clock_context;
    struct pf_process_reaper *reaper;
} pf_process;

/* Initialize fresh or idle objects. Keep the request data valid through launcher restoration. */
void pf_process_runtime_init(pf_runtime *runtime, pf_process *process,
                             const pf_process_request *request, pf_runtime_clock clock,
                             void *clock_context, uint64_t timeout_ms);

#endif
