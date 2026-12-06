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

typedef enum {
    PF_TRANSPORT_IDLE = 0,
    PF_TRANSPORT_OPEN = 1,
    PF_TRANSPORT_WAITING = 2,
    PF_TRANSPORT_RETRY_WAIT = 3,
    PF_TRANSPORT_TERMINAL = 4
} pf_transport_state;

typedef enum {
    PF_TRANSPORT_RESULT_NONE = 0,
    PF_TRANSPORT_RESULT_SUCCESS = 1,
    PF_TRANSPORT_RESULT_OFFLINE = 2,
    PF_TRANSPORT_RESULT_TIMEOUT = 3,
    PF_TRANSPORT_RESULT_CANCELLED = 4,
    PF_TRANSPORT_RESULT_TRUST_FAILED = 5,
    PF_TRANSPORT_RESULT_AUTH_FAILED = 6,
    PF_TRANSPORT_RESULT_FAILED = 7,
    PF_TRANSPORT_RESULT_RETRIES_EXHAUSTED = 8
} pf_transport_result;

typedef enum {
    PF_TRANSPORT_OK = 0,
    PF_TRANSPORT_ERR_ARGUMENT = 1,
    PF_TRANSPORT_ERR_BUSY = 2,
    PF_TRANSPORT_ERR_REENTRANT = 3,
    PF_TRANSPORT_ERR_DENIED = 4,
    PF_TRANSPORT_ERR_ADAPTER = 5
} pf_transport_status;

typedef enum {
    PF_TRANSPORT_POLL_PENDING = 0,
    PF_TRANSPORT_POLL_SUCCESS = 1,
    PF_TRANSPORT_POLL_DISCONNECTED = 2,
    PF_TRANSPORT_POLL_TRUST_FAILED = 3,
    PF_TRANSPORT_POLL_AUTH_FAILED = 4,
    PF_TRANSPORT_POLL_FAILED = 5
} pf_transport_poll_result;

typedef enum {
    PF_PAIR_UNPAIRED = 0,
    PF_PAIR_PENDING = 1,
    PF_PAIR_PAIRED = 2,
    PF_PAIR_REVOKED = 3
} pf_pair_state;

typedef uint64_t (*pf_transport_clock)(void *context);

typedef struct {
    const char *name;
    size_t name_len;
    const char *value;
    size_t value_len;
} pf_transport_header;

/* All pointers in a request are borrowed, not copied. Keep the request and all
 * pointed-to strings, headers, and body alive and unchanged from successful
 * submit until the request reaches TERMINAL or pf_transport_close() returns.
 * Retries resubmit the same bytes and recheck authorization/credential presence. */
typedef struct {
    const char *service_id;
    size_t service_len;
    const char *app_id;
    size_t app_len;
    const char *method;
    size_t method_len;
    const char *path;
    size_t path_len;
    const pf_transport_header *headers;
    size_t header_count;
    const uint8_t *body;
    size_t body_len;
    const char *credential_handle;
    size_t credential_len;
    uint64_t timeout_ms;
} pf_transport_request;

typedef struct {
    pf_transport_poll_result outcome;
    const uint8_t *body;
    size_t body_len;
} pf_transport_response;

/* open/submit/close accept only 0; poll returns a declared result; cancel is
 * void. All callbacks are synchronous and must not retain request pointers. */
typedef struct {
    int (*open)(void *context);
    int (*submit)(void *context, const pf_transport_request *request);
    pf_transport_poll_result (*poll)(void *context,
                                     pf_transport_response *response);
    void (*cancel)(void *context);
    int (*close)(void *context);
} pf_transport_adapter;

typedef int (*pf_transport_credential_exists)(void *context,
                                               const char *handle,
                                               size_t handle_len);

typedef struct {
    char app[PF_TRANSPORT_APP_MAX + 1u];
    char capability[64u];
    uint8_t granted;
} pf_transport_grant;

typedef struct {
    /* Private coordinator state; public only for caller-owned allocation. */
    pf_transport_state state;
    pf_transport_result result;
    const pf_transport_adapter *adapter;
    void *adapter_context;
    pf_transport_clock clock;
    void *clock_context;
    pf_transport_credential_exists credential_exists;
    void *credential_context;
    pf_transport_grant grants[PF_TRANSPORT_GRANTS_MAX];
    size_t grant_count;
    pf_pair_state pairing;
    char pair_code[PF_TRANSPORT_PAIR_CODE_MAX + 1u];
    uint64_t pair_expiry;
    int inbound_enabled;
    int in_callback;
    int opened;
    int closed;
    int cancel_called;
    unsigned attempts;
    uint64_t deadline;
    uint64_t retry_at;
    pf_transport_request request;
} pf_transport;

/* Preconditions: transport may be null; callbacks may be null. Initializes a
 * caller-owned coordinator; no status is returned and no memory is owned. */
void pf_transport_init(pf_transport *transport,
                       const pf_transport_adapter *adapter,
                       void *adapter_context,
                       pf_transport_clock clock,
                       void *clock_context,
                       pf_transport_credential_exists credential_exists,
                       void *credential_context);

/* Preconditions: transport is initialized and app/capability are bounded text.
 * Returns OK, ERR_ARGUMENT, ERR_BUSY, or ERR_REENTRANT; no memory is retained. */
pf_transport_status pf_transport_grant_capability(pf_transport *transport,
                                                   const char *app,
                                                   size_t app_len,
                                                   const char *capability,
                                                   size_t capability_len,
                                                   int allow);

/* Preconditions: transport is initialized and request fields are valid bounded
 * data; enabled/offline are booleans. Returns OK, ERR_ARGUMENT, ERR_BUSY,
 * ERR_REENTRANT, ERR_DENIED, or ERR_ADAPTER. Rejected calls do not mutate the
 * coordinator. Request memory is borrowed through TERMINAL or close return only
 * when submission is accepted asynchronously. */
pf_transport_status pf_transport_submit(pf_transport *transport,
                                        const pf_transport_request *request,
                                        int enabled,
                                        int offline);

/* Preconditions: transport is initialized and a request is waiting. Returns OK,
 * ERR_ARGUMENT, ERR_REENTRANT, ERR_DENIED (retry authorization was revoked),
 * or ERR_ADAPTER. Does not take ownership of data. */
pf_transport_status pf_transport_poll(pf_transport *transport);

/* Preconditions: transport is initialized and non-terminal. Returns OK,
 * ERR_ARGUMENT, ERR_REENTRANT, or ERR_ADAPTER; request memory remains borrowed
 * only until this call returns if cancellation makes the request terminal. */
pf_transport_status pf_transport_cancel(pf_transport *transport);

/* Preconditions: transport is initialized and not idle. Returns OK,
 * ERR_ARGUMENT, ERR_REENTRANT, or ERR_ADAPTER. After return, no request memory
 * is dereferenced by this coordinator. */
pf_transport_status pf_transport_close(pf_transport *transport);

/* Preconditions: transport is initialized, code is bounded text and ttl_ms is
 * nonzero. Returns OK, ERR_ARGUMENT, or ERR_REENTRANT; code is copied. */
pf_transport_status pf_transport_pair_begin(pf_transport *transport,
                                             const char *code,
                                             size_t code_len,
                                             uint64_t ttl_ms);

/* Preconditions: transport is initialized and pairing is pending; accept is a
 * boolean. Returns OK, ERR_ARGUMENT, or ERR_REENTRANT; no caller memory retained. */
pf_transport_status pf_transport_pair_confirm(pf_transport *transport,
                                               int accept);

/* Preconditions: transport is initialized. Returns OK or ERR_REENTRANT; no
 * caller memory is retained. */
pf_transport_status pf_transport_pair_revoke(pf_transport *transport);

/* Preconditions: transport is initialized and both flags are booleans. Returns
 * OK, ERR_ARGUMENT, ERR_DENIED, or ERR_REENTRANT; no memory retained. */
pf_transport_status pf_transport_remote_enable(pf_transport *transport,
                                               int enable,
                                               int paired_peer_granted);

/* Preconditions: buffer is writable for len bytes; secret is readable for
 * secret_len bytes, which must be 1..PF_TRANSPORT_CREDENTIAL_MAX. Inputs may
 * alias. Replaces left-to-right, non-overlapping matches by '*' within each
 * matched span; returns the replacement count. Empty/oversized secrets return 0. */
size_t pf_transport_redact(char *buffer,
                           size_t len,
                           const char *secret,
                           size_t secret_len);

#endif
