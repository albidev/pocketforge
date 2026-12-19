#ifndef PF_R5_TRACE_H
#define PF_R5_TRACE_H
#include <stddef.h>
#include <sys/socket.h>
#include <sys/un.h>

enum r5_event {
    INIT_ENTER = 1, INIT_END, LOAD_ENTER, LOAD_OK, FIRST_RUN_ENTER, FIRST_RUN_END,
    MENU_KEY, UNLOAD_ENTER, UNLOAD_END, DEINIT_ENTER, DEINIT_END, LOAD_FAILED
};
#ifdef R5_FIXTURE
#define R5_NAME "\0pocketforge.b10.r5.fixture"
#else
#define R5_NAME "\0pocketforge.b10.r5"
#endif
static const struct sockaddr_un channel = {.sun_family=AF_UNIX, .sun_path=R5_NAME};
#define R5_LEN (offsetof(struct sockaddr_un, sun_path) + sizeof(R5_NAME) - 1)
typedef struct { unsigned char seq, event; } r5_packet;
_Static_assert(sizeof(r5_packet) == 2, "unexpected IPC layout");
#endif
