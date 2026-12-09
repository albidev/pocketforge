#include "protocol.h"
#include <string.h>
const char *pf_gateway_feed(pf_gateway_parser *p, unsigned char byte, bool online) {
    if (byte != '\n') {
        if (byte < 32 || byte > 126 || p->len >= 128) p->discard = true;
        if (!p->discard) p->line[p->len++] = (char)byte;
        return NULL;
    }
    const char *reply = "ERR COMMAND\n";
    if (p->discard) reply = "ERR FRAME\n";
    else {
        p->line[p->len] = '\0';
        if (strcmp(p->line, "HELLO 1") == 0) reply = "OK 1\n";
        else if (strncmp(p->line, "HELLO ", 6) == 0) reply = "ERR VERSION\n";
        else if (strcmp(p->line, "STATUS") == 0)
            reply = online ? "STATUS ONLINE\n" : "STATUS OFFLINE\n";
    }
    p->len = 0;
    p->discard = false;
    return reply;
}
