#include "pf_transport.h"
#include <string.h>

static int valid_text(const char *s, size_t n, size_t max) {
    if (!s || n == 0u || n > max)
        return 0;
    for (size_t i = 0; i < n; i++)
        if (s[i] == '\0')
            return 0;
    return 1;
}
static int adapter_valid(const pf_transport *t) {
    return t->adapter && t->adapter->open && t->adapter->submit && t->adapter->poll && t->adapter->cancel &&
           t->adapter->close;
}
static int granted(const pf_transport *t, const char *app, size_t an, const char *cap, size_t cn) {
    for (size_t i = 0; i < t->grant_count; i++)
        if (t->grants[i].granted && strlen(t->grants[i].app) == an &&
            memcmp(t->grants[i].app, app, an) == 0 && strlen(t->grants[i].capability) == cn &&
            memcmp(t->grants[i].capability, cap, cn) == 0)
            return 1;
    return 0;
}
static uint64_t clock_now(pf_transport *t) {
    t->in_callback = 1;
    uint64_t v = t->clock(t->clock_context);
    t->in_callback = 0;
    return v;
}
static int call_open(pf_transport *t) {
    t->in_callback = 1;
    int v = t->adapter->open(t->adapter_context);
    t->in_callback = 0;
    return v;
}
static int call_submit(pf_transport *t) {
    t->in_callback = 1;
    int v = t->adapter->submit(t->adapter_context, &t->request);
    t->in_callback = 0;
    return v;
}
static int submit_authorized(pf_transport *t) {
    const pf_transport_request *r = &t->request;
    if (!granted(t, r->app_id, r->app_len, "network.client", 14u))
        return 0;
    if (!r->credential_handle)
        return 1;
    t->in_callback = 1;
    int exists = t->credential_exists(t->credential_context, r->credential_handle, r->credential_len);
    t->in_callback = 0;
    return exists == 1;
}
static pf_transport_poll_result call_poll(pf_transport *t, pf_transport_response *r) {
    t->in_callback = 1;
    pf_transport_poll_result v = t->adapter->poll(t->adapter_context, r);
    t->in_callback = 0;
    return v;
}
static int call_close(pf_transport *t) {
    t->in_callback = 1;
    int v = t->adapter->close(t->adapter_context);
    t->in_callback = 0;
    return v;
}
static int terminate(pf_transport *t, pf_transport_result result) {
    int close_failed = 0;
    t->state = PF_TRANSPORT_TERMINAL;
    t->result = result;
    if (t->opened && !t->closed) {
        t->closed = 1;
        if (call_close(t) != 0)
            close_failed = 1;
    }
    if (close_failed && result == PF_TRANSPORT_RESULT_SUCCESS)
        t->result = PF_TRANSPORT_RESULT_FAILED;
    return close_failed;
}
static pf_transport_status reject_reentry(pf_transport *t) {
    return t->in_callback ? PF_TRANSPORT_ERR_REENTRANT : PF_TRANSPORT_OK;
}
void pf_transport_init(pf_transport *t, const pf_transport_adapter *a, void *ac, pf_transport_clock clock,
                       void *cc, pf_transport_credential_exists exists, void *ec) {
    if (!t)
        return;
    memset(t, 0, sizeof *t);
    t->adapter = a;
    t->adapter_context = ac;
    t->clock = clock;
    t->clock_context = cc;
    t->credential_exists = exists;
    t->credential_context = ec;
    t->state = PF_TRANSPORT_IDLE;
    t->pairing = PF_PAIR_UNPAIRED;
}
pf_transport_status pf_transport_grant_capability(pf_transport *t, const char *app, size_t an,
                                                  const char *cap, size_t cn, int allow) {
    if (!t)
        return PF_TRANSPORT_ERR_ARGUMENT;
    if (reject_reentry(t) != PF_TRANSPORT_OK)
        return PF_TRANSPORT_ERR_REENTRANT;
    if (!valid_text(app, an, PF_TRANSPORT_APP_MAX) || !valid_text(cap, cn, 63u) || (allow != 0 && allow != 1))
        return PF_TRANSPORT_ERR_ARGUMENT;
    size_t i = 0;
    while (i < t->grant_count &&
           !(strlen(t->grants[i].app) == an && memcmp(t->grants[i].app, app, an) == 0 &&
             strlen(t->grants[i].capability) == cn && memcmp(t->grants[i].capability, cap, cn) == 0))
        i++;
    if (i == t->grant_count) {
        if (!allow)
            return PF_TRANSPORT_OK;
        if (i >= PF_TRANSPORT_GRANTS_MAX)
            return PF_TRANSPORT_ERR_BUSY;
        t->grant_count++;
        memcpy(t->grants[i].app, app, an);
        memcpy(t->grants[i].capability, cap, cn);
    }
    t->grants[i].granted = (uint8_t)allow;
    return PF_TRANSPORT_OK;
}
static int valid_request(const pf_transport_request *r) {
    if (!r || !valid_text(r->service_id, r->service_len, PF_TRANSPORT_SERVICE_MAX) ||
        !valid_text(r->app_id, r->app_len, PF_TRANSPORT_APP_MAX) ||
        !valid_text(r->method, r->method_len, PF_TRANSPORT_METHOD_MAX) ||
        !valid_text(r->path, r->path_len, PF_TRANSPORT_PATH_MAX) || r->path[0] != '/' ||
        r->header_count > PF_TRANSPORT_HEADERS_MAX || r->body_len > PF_TRANSPORT_BODY_MAX ||
        (r->body_len && !r->body) || (r->header_count && !r->headers))
        return 0;
    for (size_t i = 0; i < r->header_count; i++)
        if (!valid_text(r->headers[i].name, r->headers[i].name_len, PF_TRANSPORT_HEADER_NAME_MAX) ||
            !valid_text(r->headers[i].value, r->headers[i].value_len, PF_TRANSPORT_HEADER_VALUE_MAX))
            return 0;
    if (r->credential_handle &&
        !valid_text(r->credential_handle, r->credential_len, PF_TRANSPORT_CREDENTIAL_MAX))
        return 0;
    if (!r->credential_handle && r->credential_len != 0u)
        return 0;
    return 1;
}
pf_transport_status pf_transport_submit(pf_transport *t, const pf_transport_request *r, int enabled,
                                        int offline) {
    if (!t)
        return PF_TRANSPORT_ERR_ARGUMENT;
    if (reject_reentry(t) != PF_TRANSPORT_OK)
        return PF_TRANSPORT_ERR_REENTRANT;
    if (t->state != PF_TRANSPORT_IDLE && t->state != PF_TRANSPORT_TERMINAL)
        return PF_TRANSPORT_ERR_BUSY;
    if (!valid_request(r) || (enabled != 0 && enabled != 1) || (offline != 0 && offline != 1))
        return PF_TRANSPORT_ERR_ARGUMENT;
    int active = enabled && !offline && adapter_valid(t) && t->clock;
    if (active && r->credential_handle && !t->credential_exists)
        return PF_TRANSPORT_ERR_ARGUMENT;
    t->request = *r;
    t->result = PF_TRANSPORT_RESULT_NONE;
    t->attempts = 0;
    t->opened = 0;
    t->closed = 0;
    t->cancel_called = 0;
    t->deadline = 0;
    t->retry_at = 0;
    if (!active) {
        t->state = PF_TRANSPORT_TERMINAL;
        t->result = PF_TRANSPORT_RESULT_OFFLINE;
        return PF_TRANSPORT_OK;
    }
    uint64_t now = clock_now(t);
    t->deadline = UINT64_MAX - now < r->timeout_ms ? UINT64_MAX : now + r->timeout_ms;
    if (now >= t->deadline) {
        t->state = PF_TRANSPORT_TERMINAL;
        t->result = PF_TRANSPORT_RESULT_TIMEOUT;
        return PF_TRANSPORT_OK;
    }
    if (!granted(t, r->app_id, r->app_len, "network.client", 14u)) {
        t->state = PF_TRANSPORT_TERMINAL;
        t->result = PF_TRANSPORT_RESULT_AUTH_FAILED;
        return PF_TRANSPORT_ERR_DENIED;
    }
    if (r->credential_handle) {
        t->in_callback = 1;
        int exists = t->credential_exists(t->credential_context, r->credential_handle, r->credential_len);
        t->in_callback = 0;
        now = clock_now(t);
        if (exists != 1) {
            t->state = PF_TRANSPORT_TERMINAL;
            t->result = PF_TRANSPORT_RESULT_AUTH_FAILED;
            return PF_TRANSPORT_ERR_DENIED;
        }
        if (now >= t->deadline) {
            t->state = PF_TRANSPORT_TERMINAL;
            t->result = PF_TRANSPORT_RESULT_TIMEOUT;
            return PF_TRANSPORT_OK;
        }
    }
    t->state = PF_TRANSPORT_OPEN;
    if (call_open(t) != 0) {
        terminate(t, PF_TRANSPORT_RESULT_FAILED);
        return PF_TRANSPORT_ERR_ADAPTER;
    }
    t->opened = 1;
    if (clock_now(t) >= t->deadline)
        return terminate(t, PF_TRANSPORT_RESULT_TIMEOUT) ? PF_TRANSPORT_ERR_ADAPTER : PF_TRANSPORT_OK;
    t->attempts = 1;
    int authorized = submit_authorized(t);
    uint64_t after_authorization = clock_now(t);
    if (!authorized)
        return terminate(t, PF_TRANSPORT_RESULT_AUTH_FAILED) ? PF_TRANSPORT_ERR_ADAPTER
                                                              : PF_TRANSPORT_ERR_DENIED;
    if (after_authorization >= t->deadline)
        return terminate(t, PF_TRANSPORT_RESULT_TIMEOUT) ? PF_TRANSPORT_ERR_ADAPTER : PF_TRANSPORT_OK;
    if (call_submit(t) != 0) {
        terminate(t, PF_TRANSPORT_RESULT_FAILED);
        return PF_TRANSPORT_ERR_ADAPTER;
    }
    t->state = PF_TRANSPORT_WAITING;
    return PF_TRANSPORT_OK;
}
pf_transport_status pf_transport_poll(pf_transport *t) {
    if (!t)
        return PF_TRANSPORT_ERR_ARGUMENT;
    if (reject_reentry(t) != PF_TRANSPORT_OK)
        return PF_TRANSPORT_ERR_REENTRANT;
    if (t->state != PF_TRANSPORT_WAITING && t->state != PF_TRANSPORT_RETRY_WAIT)
        return PF_TRANSPORT_ERR_ARGUMENT;
    uint64_t now = clock_now(t);
    if (now >= t->deadline) {
        return terminate(t, PF_TRANSPORT_RESULT_TIMEOUT) ? PF_TRANSPORT_ERR_ADAPTER : PF_TRANSPORT_OK;
    }
    if (t->state == PF_TRANSPORT_RETRY_WAIT) {
        if (now < t->retry_at)
            return PF_TRANSPORT_OK;
        int authorized = submit_authorized(t);
        now = clock_now(t);
        if (!authorized)
            return terminate(t, PF_TRANSPORT_RESULT_AUTH_FAILED) ? PF_TRANSPORT_ERR_ADAPTER
                                                                  : PF_TRANSPORT_ERR_DENIED;
        if (now >= t->deadline)
            return terminate(t, PF_TRANSPORT_RESULT_TIMEOUT) ? PF_TRANSPORT_ERR_ADAPTER : PF_TRANSPORT_OK;
        if (call_submit(t) != 0) {
            terminate(t, PF_TRANSPORT_RESULT_FAILED);
            return PF_TRANSPORT_ERR_ADAPTER;
        }
        t->attempts++;
        t->state = PF_TRANSPORT_WAITING;
        return PF_TRANSPORT_OK;
    }
    pf_transport_response response;
    response.outcome = PF_TRANSPORT_POLL_FAILED;
    response.body = NULL;
    response.body_len = 0;
    pf_transport_poll_result got = call_poll(t, &response);
    if (got < PF_TRANSPORT_POLL_PENDING || got > PF_TRANSPORT_POLL_FAILED) {
        terminate(t, PF_TRANSPORT_RESULT_FAILED);
        return PF_TRANSPORT_ERR_ADAPTER;
    }
    if (response.body_len > PF_TRANSPORT_BODY_MAX || (response.body_len && !response.body)) {
        terminate(t, PF_TRANSPORT_RESULT_FAILED);
        return PF_TRANSPORT_ERR_ADAPTER;
    }
    if (got == PF_TRANSPORT_POLL_PENDING)
        return PF_TRANSPORT_OK;
    if (got == PF_TRANSPORT_POLL_SUCCESS) {
        return terminate(t, PF_TRANSPORT_RESULT_SUCCESS) ? PF_TRANSPORT_ERR_ADAPTER : PF_TRANSPORT_OK;
    }
    if (got == PF_TRANSPORT_POLL_TRUST_FAILED) {
        return terminate(t, PF_TRANSPORT_RESULT_TRUST_FAILED) ? PF_TRANSPORT_ERR_ADAPTER : PF_TRANSPORT_OK;
    }
    if (got == PF_TRANSPORT_POLL_AUTH_FAILED) {
        return terminate(t, PF_TRANSPORT_RESULT_AUTH_FAILED) ? PF_TRANSPORT_ERR_ADAPTER : PF_TRANSPORT_OK;
    }
    if (got == PF_TRANSPORT_POLL_DISCONNECTED && t->attempts <= PF_TRANSPORT_RETRIES_MAX) {
        now = clock_now(t);
        if (now >= t->deadline)
            return terminate(t, PF_TRANSPORT_RESULT_TIMEOUT) ? PF_TRANSPORT_ERR_ADAPTER : PF_TRANSPORT_OK;
        uint64_t delay = PF_TRANSPORT_RETRY_BASE_MS;
        for (unsigned i = 1; i < t->attempts && delay < PF_TRANSPORT_RETRY_MAX_MS; i++)
            delay = delay > PF_TRANSPORT_RETRY_MAX_MS / 2u ? PF_TRANSPORT_RETRY_MAX_MS : delay * 2u;
        if (delay > PF_TRANSPORT_RETRY_MAX_MS)
            delay = PF_TRANSPORT_RETRY_MAX_MS;
        t->retry_at = UINT64_MAX - now < delay ? UINT64_MAX : now + delay;
        t->state = PF_TRANSPORT_RETRY_WAIT;
        return PF_TRANSPORT_OK;
    }
    return terminate(t, got == PF_TRANSPORT_POLL_DISCONNECTED ? PF_TRANSPORT_RESULT_RETRIES_EXHAUSTED
                                                               : PF_TRANSPORT_RESULT_FAILED)
               ? PF_TRANSPORT_ERR_ADAPTER
               : PF_TRANSPORT_OK;
}
pf_transport_status pf_transport_cancel(pf_transport *t) {
    if (!t)
        return PF_TRANSPORT_ERR_ARGUMENT;
    if (reject_reentry(t) != PF_TRANSPORT_OK)
        return PF_TRANSPORT_ERR_REENTRANT;
    if (t->state == PF_TRANSPORT_IDLE || t->state == PF_TRANSPORT_TERMINAL)
        return PF_TRANSPORT_ERR_ARGUMENT;
    if (t->opened && !t->cancel_called) {
        t->cancel_called = 1;
        t->in_callback = 1;
        t->adapter->cancel(t->adapter_context);
        t->in_callback = 0;
    }
    return terminate(t, PF_TRANSPORT_RESULT_CANCELLED) ? PF_TRANSPORT_ERR_ADAPTER : PF_TRANSPORT_OK;
}
pf_transport_status pf_transport_close(pf_transport *t) {
    if (!t)
        return PF_TRANSPORT_ERR_ARGUMENT;
    if (reject_reentry(t) != PF_TRANSPORT_OK)
        return PF_TRANSPORT_ERR_REENTRANT;
    if (t->state == PF_TRANSPORT_IDLE)
        return PF_TRANSPORT_ERR_ARGUMENT;
    int close_failed = 0;
    if (t->opened && !t->closed) {
        t->closed = 1;
        if (call_close(t) != 0)
            close_failed = 1;
    }
    if (t->state != PF_TRANSPORT_TERMINAL)
        terminate(t, PF_TRANSPORT_RESULT_CANCELLED);
    return close_failed ? PF_TRANSPORT_ERR_ADAPTER : PF_TRANSPORT_OK;
}
pf_transport_status pf_transport_pair_begin(pf_transport *t, const char *code, size_t n, uint64_t ttl) {
    if (!t)
        return PF_TRANSPORT_ERR_ARGUMENT;
    if (reject_reentry(t) != PF_TRANSPORT_OK)
        return PF_TRANSPORT_ERR_REENTRANT;
    if (!valid_text(code, n, PF_TRANSPORT_PAIR_CODE_MAX) || ttl == 0u || !t->clock)
        return PF_TRANSPORT_ERR_ARGUMENT;
    uint64_t now = clock_now(t);
    memcpy(t->pair_code, code, n);
    t->pair_code[n] = '\0';
    t->pair_expiry = UINT64_MAX - now < ttl ? UINT64_MAX : now + ttl;
    t->pairing = PF_PAIR_PENDING;
    t->inbound_enabled = 0;
    return PF_TRANSPORT_OK;
}
pf_transport_status pf_transport_pair_confirm(pf_transport *t, int accept) {
    if (!t)
        return PF_TRANSPORT_ERR_ARGUMENT;
    if (reject_reentry(t) != PF_TRANSPORT_OK)
        return PF_TRANSPORT_ERR_REENTRANT;
    if (accept != 0 && accept != 1)
        return PF_TRANSPORT_ERR_ARGUMENT;
    if (t->pairing != PF_PAIR_PENDING)
        return PF_TRANSPORT_ERR_ARGUMENT;
    if (clock_now(t) >= t->pair_expiry) {
        t->pairing = PF_PAIR_UNPAIRED;
        t->pair_code[0] = '\0';
        return PF_TRANSPORT_ERR_ARGUMENT;
    }
    t->pairing = accept ? PF_PAIR_PAIRED : PF_PAIR_REVOKED;
    t->pair_code[0] = '\0';
    return PF_TRANSPORT_OK;
}
pf_transport_status pf_transport_pair_revoke(pf_transport *t) {
    if (!t)
        return PF_TRANSPORT_ERR_ARGUMENT;
    if (reject_reentry(t) != PF_TRANSPORT_OK)
        return PF_TRANSPORT_ERR_REENTRANT;
    t->pairing = PF_PAIR_REVOKED;
    t->inbound_enabled = 0;
    t->pair_code[0] = '\0';
    return PF_TRANSPORT_OK;
}
pf_transport_status pf_transport_remote_enable(pf_transport *t, int enable, int peer_granted) {
    if (!t)
        return PF_TRANSPORT_ERR_ARGUMENT;
    if (reject_reentry(t) != PF_TRANSPORT_OK)
        return PF_TRANSPORT_ERR_REENTRANT;
    if ((enable != 0 && enable != 1) || (peer_granted != 0 && peer_granted != 1))
        return PF_TRANSPORT_ERR_ARGUMENT;
    if (enable && (t->pairing != PF_PAIR_PAIRED || !peer_granted))
        return PF_TRANSPORT_ERR_DENIED;
    t->inbound_enabled = enable;
    return PF_TRANSPORT_OK;
}
size_t pf_transport_redact(char *buf, size_t len, const char *secret, size_t n) {
    if (!buf || !secret || !n || n > len || n > PF_TRANSPORT_CREDENTIAL_MAX)
        return 0;
    char secret_copy[PF_TRANSPORT_CREDENTIAL_MAX];
    memcpy(secret_copy, secret, n);
    size_t replacements = 0;
    for (size_t i = 0; i + n <= len;) {
        if (memcmp(buf + i, secret_copy, n) == 0) {
            memset(buf + i, '*', n);
            replacements++;
            i += n;
        } else
            i++;
    }
    return replacements;
}
