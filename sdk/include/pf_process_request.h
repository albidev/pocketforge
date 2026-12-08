#ifndef PF_PROCESS_REQUEST_H
#define PF_PROCESS_REQUEST_H

typedef struct {
    const char *executable;
    const char *cwd;
    char *const *argv;
    char *const *envp;
} pf_process_request;

#endif
