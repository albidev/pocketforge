#include "protocol.h"
#include <assert.h>
#include <string.h>
static void check(pf_gateway_parser *p, const char *s, bool online, const char *expected) {
    while (*s) {
        const char *r = pf_gateway_feed(p, (unsigned char)*s++, online);
        if (*s) assert(r == NULL);
        else assert(r && strcmp(r, expected) == 0);
    }
}
int main(void) {
    pf_gateway_parser p = {0};
    check(&p, "HELLO 1\n", false, "OK 1\n");
    check(&p, "HELLO 2\n", false, "ERR VERSION\n");
    check(&p, "STATUS\n", false, "STATUS OFFLINE\n");
    check(&p, "STATUS\n", true, "STATUS ONLINE\n");
    check(&p, "RUN\n", false, "ERR COMMAND\n");
    for (int i=0;i<129;i++) assert(!pf_gateway_feed(&p, 'A', false));
    assert(strcmp(pf_gateway_feed(&p, '\n', false), "ERR FRAME\n")==0);
    assert(!pf_gateway_feed(&p, 0, false));
    assert(strcmp(pf_gateway_feed(&p, '\n', false), "ERR FRAME\n")==0);
    check(&p, "HELLO 1\n", false, "OK 1\n");
    return 0;
}
