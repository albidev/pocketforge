#ifndef PF_GATEWAY_PROTOCOL_H
#define PF_GATEWAY_PROTOCOL_H
#include <stddef.h>
#include <stdbool.h>
typedef struct {
    char line[129];
    size_t len;
    bool discard;
} pf_gateway_parser;
/* Zero-initialize parser. Returned reply is static; NULL means incomplete. */
const char *pf_gateway_feed(pf_gateway_parser *p, unsigned char byte, bool online);
#endif
