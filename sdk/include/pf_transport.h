#ifndef PF_TRANSPORT_H
#define PF_TRANSPORT_H
#include <stddef.h>
#include <stdint.h>

#define PF_TRANSPORT_SERVICE_MAX 63u
#define PF_TRANSPORT_APP_MAX 63u
#define PF_TRANSPORT_METHOD_MAX 8u
#define PF_TRANSPORT_PATH_MAX 255u
#define PF_TRANSPORT_HEADERS_MAX 8u
#define PF_TRANSPORT_HEADER_NAME_MAX 63u
#define PF_TRANSPORT_HEADER_VALUE_MAX 255u
#define PF_TRANSPORT_BODY_MAX 1024u
#define PF_TRANSPORT_CREDENTIAL_MAX 63u
#define PF_TRANSPORT_GRANTS_MAX 8u
#define PF_TRANSPORT_PAIR_CODE_MAX 16u
#define PF_TRANSPORT_RETRIES_MAX 3u
#define PF_TRANSPORT_RETRY_BASE_MS 250u
#define PF_TRANSPORT_RETRY_MAX_MS 2000u

typedef enum { PF_TRANSPORT_IDLE=0, PF_TRANSPORT_OPEN=1, PF_TRANSPORT_WAITING=2, PF_TRANSPORT_RETRY_WAIT=3, PF_TRANSPORT_TERMINAL=4 } pf_transport_state;
typedef enum { PF_TRANSPORT_RESULT_NONE=0, PF_TRANSPORT_RESULT_SUCCESS=1, PF_TRANSPORT_RESULT_OFFLINE=2, PF_TRANSPORT_RESULT_TIMEOUT=3, PF_TRANSPORT_RESULT_CANCELLED=4, PF_TRANSPORT_RESULT_TRUST_FAILED=5, PF_TRANSPORT_RESULT_AUTH_FAILED=6, PF_TRANSPORT_RESULT_FAILED=7, PF_TRANSPORT_RESULT_RETRIES_EXHAUSTED=8 } pf_transport_result;
typedef enum { PF_TRANSPORT_OK=0, PF_TRANSPORT_ERR_ARGUMENT=1, PF_TRANSPORT_ERR_BUSY=2, PF_TRANSPORT_ERR_REENTRANT=3, PF_TRANSPORT_ERR_DENIED=4, PF_TRANSPORT_ERR_ADAPTER=5 } pf_transport_status;
typedef enum { PF_TRANSPORT_POLL_PENDING=0, PF_TRANSPORT_POLL_SUCCESS=1, PF_TRANSPORT_POLL_DISCONNECTED=2, PF_TRANSPORT_POLL_TRUST_FAILED=3, PF_TRANSPORT_POLL_AUTH_FAILED=4, PF_TRANSPORT_POLL_FAILED=5 } pf_transport_poll_result;
typedef enum { PF_PAIR_UNPAIRED=0, PF_PAIR_PENDING=1, PF_PAIR_PAIRED=2, PF_PAIR_REVOKED=3 } pf_pair_state;
typedef uint64_t (*pf_transport_clock)(void *);
typedef struct { const char *name; size_t name_len; const char *value; size_t value_len; } pf_transport_header;
typedef struct { const char *service_id; size_t service_len; const char *app_id; size_t app_len; const char *method; size_t method_len; const char *path; size_t path_len; const pf_transport_header *headers; size_t header_count; const uint8_t *body; size_t body_len; const char *credential_handle; size_t credential_len; uint64_t timeout_ms; } pf_transport_request;
typedef struct { pf_transport_poll_result outcome; const uint8_t *body; size_t body_len; } pf_transport_response;

/* Callback return domains: open/submit/close accept only 0; any other int is adapter failure.
 * poll returns exactly one pf_transport_poll_result value. cancel is void. Credential
 * lookup returns 1 for an available opaque handle, 0 for absent, other values invalid. */
typedef struct { int (*open)(void *); int (*submit)(void *, const pf_transport_request *); pf_transport_poll_result (*poll)(void *, pf_transport_response *); void (*cancel)(void *); int (*close)(void *); } pf_transport_adapter;
typedef int (*pf_transport_credential_exists)(void *, const char *, size_t);
typedef struct { char app[PF_TRANSPORT_APP_MAX+1u]; char capability[64u]; uint8_t granted; } pf_transport_grant;
typedef struct { pf_transport_state state; pf_transport_result result; const pf_transport_adapter *adapter; void *adapter_context; pf_transport_clock clock; void *clock_context; pf_transport_credential_exists credential_exists; void *credential_context; pf_transport_grant grants[PF_TRANSPORT_GRANTS_MAX]; size_t grant_count; pf_pair_state pairing; char pair_code[PF_TRANSPORT_PAIR_CODE_MAX+1u]; uint64_t pair_expiry; int inbound_enabled; int in_callback; int opened; int closed; int cancel_called; unsigned attempts; uint64_t deadline; uint64_t retry_at; pf_transport_request request; } pf_transport;
void pf_transport_init(pf_transport *, const pf_transport_adapter *, void *, pf_transport_clock, void *, pf_transport_credential_exists, void *);
pf_transport_status pf_transport_grant_capability(pf_transport *, const char *, size_t, const char *, size_t, int);
pf_transport_status pf_transport_submit(pf_transport *, const pf_transport_request *, int enabled, int offline);
pf_transport_status pf_transport_poll(pf_transport *);
pf_transport_status pf_transport_cancel(pf_transport *);
pf_transport_status pf_transport_close(pf_transport *);
pf_transport_status pf_transport_pair_begin(pf_transport *, const char *, size_t, uint64_t);
pf_transport_status pf_transport_pair_confirm(pf_transport *, int);
pf_transport_status pf_transport_pair_revoke(pf_transport *);
pf_transport_status pf_transport_remote_enable(pf_transport *, int, int paired_peer_granted);
/* Replace all occurrences of secret in a complete diagnostic buffer before logging.
 * Caller assembles fragments first, so matches spanning source chunks are redacted. */
size_t pf_transport_redact(char *, size_t, const char *, size_t);
#endif
