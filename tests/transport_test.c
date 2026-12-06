#include "pf_transport.h"
#include <limits.h>
#include <stdio.h>
#include <string.h>
#define CHECK(x)                                                                                             \
    do {                                                                                                     \
        assertions++;                                                                                        \
        if (!(x)) {                                                                                          \
            fprintf(stderr, "FAIL %s:%d %s\n", __FILE__, __LINE__, #x);                                      \
            return 1;                                                                                        \
        }                                                                                                    \
    } while (0)
static unsigned assertions, polls;
typedef struct {
    uint64_t now;
    int open_rc, submit_rc, close_rc, cred_rc, cancels, opens, submits, closes;
    uint64_t open_advance;
    uint64_t credential_advance_ms;
    uint64_t poll_advance;
    int credential_advance_on, credential_calls, credential_fail_on;
    int remove_credential_on_open;
    pf_transport_request expected;
    int check_request;
    const uint8_t *response_body;
    size_t response_body_len;
    pf_transport_poll_result outcome;
    pf_transport *t;
    int reenter, guard_bad, target;
} mock;
static int same_transport(const pf_transport *a, const pf_transport *b) {
    if (a->state != b->state || a->result != b->result || a->adapter != b->adapter ||
        a->adapter_context != b->adapter_context || a->clock != b->clock ||
        a->clock_context != b->clock_context || a->credential_exists != b->credential_exists ||
        a->credential_context != b->credential_context || a->grant_count != b->grant_count ||
        a->pairing != b->pairing || a->pair_expiry != b->pair_expiry ||
        a->inbound_enabled != b->inbound_enabled || a->in_callback != b->in_callback ||
        a->opened != b->opened || a->closed != b->closed || a->cancel_called != b->cancel_called ||
        a->attempts != b->attempts || a->deadline != b->deadline || a->retry_at != b->retry_at ||
        a->request.service_id != b->request.service_id || a->request.service_len != b->request.service_len ||
        a->request.app_id != b->request.app_id || a->request.app_len != b->request.app_len ||
        a->request.method != b->request.method || a->request.method_len != b->request.method_len ||
        a->request.path != b->request.path || a->request.path_len != b->request.path_len ||
        a->request.headers != b->request.headers || a->request.header_count != b->request.header_count ||
        a->request.body != b->request.body || a->request.body_len != b->request.body_len ||
        a->request.credential_handle != b->request.credential_handle ||
        a->request.credential_len != b->request.credential_len ||
        a->request.timeout_ms != b->request.timeout_ms || strcmp(a->pair_code, b->pair_code) != 0)
        return 0;
    for (size_t i = 0; i < a->grant_count; i++)
        if (strcmp(a->grants[i].app, b->grants[i].app) ||
            strcmp(a->grants[i].capability, b->grants[i].capability) ||
            a->grants[i].granted != b->grants[i].granted)
            return 0;
    return 1;
}
static void guard(mock *m, int kind) {
    if (!m->reenter || !m->t || m->target != kind)
        return;
    m->reenter = 0;
    pf_transport *t = m->t;
    pf_transport before = *t;
    pf_transport_status got[] = {pf_transport_submit(t, NULL, 1, 0),
                                 pf_transport_poll(t),
                                 pf_transport_cancel(t),
                                 pf_transport_close(t),
                                 pf_transport_grant_capability(t, "org.test", 8, "network.client", 14, 1),
                                 pf_transport_pair_begin(t, "code", 4, 10),
                                 pf_transport_pair_confirm(t, 1),
                                 pf_transport_pair_revoke(t),
                                 pf_transport_remote_enable(t, 1, 1)};
    for (size_t i = 0; i < sizeof got / sizeof got[0]; i++)
        if (got[i] != PF_TRANSPORT_ERR_REENTRANT)
            m->guard_bad++;
    if (!same_transport(&before, t))
        m->guard_bad++;
}
static int op(void *p) {
    mock *m = p;
    guard(m, 2);
    m->opens++;
    m->now += m->open_advance;
    if (m->remove_credential_on_open)
        m->cred_rc = 0;
    return m->open_rc;
}
static int submit_matches(const pf_transport_request *a, const pf_transport_request *b) {
    if (a->service_len != b->service_len || memcmp(a->service_id, b->service_id, a->service_len) != 0 ||
        a->app_len != b->app_len || memcmp(a->app_id, b->app_id, a->app_len) != 0 ||
        a->method_len != b->method_len || memcmp(a->method, b->method, a->method_len) != 0 ||
        a->path_len != b->path_len || memcmp(a->path, b->path, a->path_len) != 0 ||
        a->header_count != b->header_count || a->body != b->body || a->body_len != b->body_len ||
        a->credential_len != b->credential_len || a->timeout_ms != b->timeout_ms)
        return 0;
    if ((a->body_len && memcmp(a->body, b->body, a->body_len) != 0) ||
        ((a->credential_handle == NULL) != (b->credential_handle == NULL)))
        return 0;
    if (a->credential_handle && memcmp(a->credential_handle, b->credential_handle, a->credential_len) != 0)
        return 0;
    for (size_t i = 0; i < a->header_count; i++)
        if (a->headers[i].name_len != b->headers[i].name_len ||
            a->headers[i].value_len != b->headers[i].value_len ||
            memcmp(a->headers[i].name, b->headers[i].name, a->headers[i].name_len) != 0 ||
            memcmp(a->headers[i].value, b->headers[i].value, a->headers[i].value_len) != 0)
            return 0;
    return 1;
}
static int sub(void *p, const pf_transport_request *r) {
    mock *m = p;
    guard(m, 3);
    m->submits++;
    if (m->check_request && !submit_matches(r, &m->expected))
        return -99;
    return m->submit_rc;
}
static pf_transport_poll_result pol(void *p, pf_transport_response *r) {
    mock *m = p;
    guard(m, 4);
    polls++;
    m->now += m->poll_advance;
    r->outcome = m->outcome;
    r->body = m->response_body;
    r->body_len = m->response_body_len;
    return m->outcome;
}
static void can(void *p) {
    mock *m = p;
    guard(m, 5);
    m->cancels++;
}
static int clo(void *p) {
    mock *m = p;
    guard(m, 6);
    m->closes++;
    return m->close_rc;
}
static uint64_t clk(void *p) {
    mock *m = p;
    guard(m, 7);
    return m->now;
}
static int cred(void *p, const char *h, size_t n) {
    mock *m = p;
    guard(m, 1);
    m->credential_calls++;
    if (m->credential_calls == m->credential_advance_on)
        m->now += m->credential_advance_ms;
    (void)h;
    (void)n;
    return m->credential_calls == m->credential_fail_on ? 0 : m->cred_rc;
}
static const pf_transport_adapter adapter = {op, sub, pol, can, clo};
static void setup(pf_transport *t, mock *m) {
    memset(m, 0, sizeof *m);
    m->cred_rc = 1;
    m->outcome = PF_TRANSPORT_POLL_PENDING;
    m->t = t;
    pf_transport_init(t, &adapter, m, clk, m, cred, m);
}
static const char app[] = "org.example.test", svc[] = "service.synthetic", method[] = "GET",
                  path[] = "/v1/status", handle[] = "cred:test-handle";
static pf_transport_request req(void) {
    pf_transport_request r = {svc,    sizeof svc - 1,
                              app,    sizeof app - 1,
                              method, sizeof method - 1,
                              path,   sizeof path - 1,
                              NULL,   0,
                              NULL,   0,
                              handle, sizeof handle - 1,
                              1000};
    return r;
}
/* TRANSPORT.md § Capabilities, grants, pairing, and inbound access: grants default-deny and offline is terminal. */
static int scenario_policy(void) {
    pf_transport t;
    mock m;
    setup(&t, &m);
    pf_transport_request r = req();
    CHECK(pf_transport_submit(&t, &r, 1, 0) == PF_TRANSPORT_ERR_DENIED);
    CHECK(m.opens == 0);
    CHECK(pf_transport_grant_capability(&t, app, sizeof app - 1, "network.client", 14, 1) == PF_TRANSPORT_OK);
    CHECK(t.grant_count == 1);
    CHECK(pf_transport_grant_capability(&t, app, sizeof app - 1, "network.client", 14, 1) == PF_TRANSPORT_OK);
    CHECK(t.grant_count == 1);
    CHECK(pf_transport_submit(&t, &r, 0, 0) == PF_TRANSPORT_OK);
    CHECK(t.result == PF_TRANSPORT_RESULT_OFFLINE && m.opens == 0);
    CHECK(pf_transport_submit(&t, &r, 1, 1) == PF_TRANSPORT_OK && t.result == PF_TRANSPORT_RESULT_OFFLINE);
    CHECK(pf_transport_submit(&t, &r, 1, 0) == PF_TRANSPORT_OK && t.state == PF_TRANSPORT_WAITING);
    CHECK(pf_transport_cancel(&t) == PF_TRANSPORT_OK && t.result == PF_TRANSPORT_RESULT_CANCELLED &&
          m.closes == 1 && m.cancels == 1);
    CHECK(pf_transport_poll(&t) == PF_TRANSPORT_ERR_ARGUMENT && t.result == PF_TRANSPORT_RESULT_CANCELLED);
    CHECK(pf_transport_grant_capability(&t, app, sizeof app - 1, "network.client", 14, 0) == PF_TRANSPORT_OK);
    CHECK(pf_transport_submit(&t, &r, 1, 0) == PF_TRANSPORT_ERR_DENIED);
    return 0;
}
/* TRANSPORT.md § Results and retry policy: trust/auth failures terminate; success remains success. */
static int scenario_trust_auth_success(void) {
    pf_transport t;
    mock m;
    setup(&t, &m);
    pf_transport_request r = req();
    pf_transport_grant_capability(&t, app, sizeof app - 1, "network.client", 14, 1);
    m.outcome = PF_TRANSPORT_POLL_TRUST_FAILED;
    CHECK(pf_transport_submit(&t, &r, 1, 0) == PF_TRANSPORT_OK);
    CHECK(pf_transport_poll(&t) == PF_TRANSPORT_OK);
    CHECK(t.result == PF_TRANSPORT_RESULT_TRUST_FAILED && t.state == PF_TRANSPORT_TERMINAL &&
          m.submits == 1 && m.closes == 1);
    m.outcome = PF_TRANSPORT_POLL_AUTH_FAILED;
    CHECK(pf_transport_submit(&t, &r, 1, 0) == PF_TRANSPORT_OK);
    CHECK(pf_transport_poll(&t) == PF_TRANSPORT_OK && t.result == PF_TRANSPORT_RESULT_AUTH_FAILED);
    m.outcome = PF_TRANSPORT_POLL_SUCCESS;
    CHECK(pf_transport_submit(&t, &r, 1, 0) == PF_TRANSPORT_OK);
    CHECK(pf_transport_poll(&t) == PF_TRANSPORT_OK && t.result == PF_TRANSPORT_RESULT_SUCCESS);
    return 0;
}
/* TRANSPORT.md § Adapter and clock interface: deadline is checked before polling or retry submission. */
static int scenario_retry_timeout_cancel(void) {
    pf_transport t;
    mock m;
    setup(&t, &m);
    pf_transport_request r = req();
    pf_transport_grant_capability(&t, app, sizeof app - 1, "network.client", 14, 1);
    m.outcome = PF_TRANSPORT_POLL_DISCONNECTED;
    CHECK(pf_transport_submit(&t, &r, 1, 0) == PF_TRANSPORT_OK);
    CHECK(pf_transport_poll(&t) == PF_TRANSPORT_OK && t.state == PF_TRANSPORT_RETRY_WAIT && t.attempts == 1);
    m.now = 249;
    CHECK(pf_transport_poll(&t) == PF_TRANSPORT_OK && m.submits == 1);
    m.now = 250;
    CHECK(pf_transport_poll(&t) == PF_TRANSPORT_OK && m.submits == 2 && t.attempts == 2);
    CHECK(pf_transport_cancel(&t) == PF_TRANSPORT_OK && m.closes == 1);
    setup(&t, &m);
    pf_transport_grant_capability(&t, app, sizeof app - 1, "network.client", 14, 1);
    r = req();
    r.timeout_ms = 10;
    CHECK(pf_transport_submit(&t, &r, 1, 0) == PF_TRANSPORT_OK);
    m.now = 10;
    CHECK(pf_transport_poll(&t) == PF_TRANSPORT_OK && t.result == PF_TRANSPORT_RESULT_TIMEOUT);
    setup(&t, &m);
    r = req();
    r.timeout_ms = 0;
    pf_transport_grant_capability(&t, app, sizeof app - 1, "network.client", 14, 1);
    CHECK(pf_transport_submit(&t, &r, 1, 0) == PF_TRANSPORT_OK && t.result == PF_TRANSPORT_RESULT_TIMEOUT &&
          t.state == PF_TRANSPORT_TERMINAL);
    CHECK(m.opens == 0 && m.submits == 0 && m.closes == 0);
    return 0;
}
/* TRANSPORT.md § Results and retry policy: bounded backoff and cancellation close exactly once. */
static int scenario_retry_cap_and_cancel_pending(void) {
    pf_transport t;
    mock m;
    setup(&t, &m);
    pf_transport_request r = req();
    r.timeout_ms = 10000;
    pf_transport_grant_capability(&t, app, sizeof app - 1, "network.client", 14, 1);
    m.outcome = PF_TRANSPORT_POLL_DISCONNECTED;
    CHECK(pf_transport_submit(&t, &r, 1, 0) == PF_TRANSPORT_OK);
    uint64_t expected_retry_at = 0;
    for (unsigned attempt = 1; attempt <= PF_TRANSPORT_RETRIES_MAX + 1u; attempt++) {
        m.outcome = PF_TRANSPORT_POLL_DISCONNECTED;
        CHECK(pf_transport_poll(&t) == PF_TRANSPORT_OK);
        if (attempt <= PF_TRANSPORT_RETRIES_MAX) {
            CHECK(t.state == PF_TRANSPORT_RETRY_WAIT && t.attempts == attempt);
            uint64_t delay = PF_TRANSPORT_RETRY_BASE_MS << (attempt - 1u);
            expected_retry_at += delay;
            CHECK(t.retry_at == expected_retry_at);
            m.now = t.retry_at;
            CHECK(pf_transport_poll(&t) == PF_TRANSPORT_OK);
            CHECK(t.attempts == attempt + 1u && t.state == PF_TRANSPORT_WAITING);
        } else
            CHECK(t.result == PF_TRANSPORT_RESULT_RETRIES_EXHAUSTED && t.state == PF_TRANSPORT_TERMINAL);
    }
    CHECK(m.submits == PF_TRANSPORT_RETRIES_MAX + 1u && m.closes == 1);
    setup(&t, &m);
    r = req();
    pf_transport_grant_capability(&t, app, sizeof app - 1, "network.client", 14, 1);
    m.outcome = PF_TRANSPORT_POLL_DISCONNECTED;
    CHECK(pf_transport_submit(&t, &r, 1, 0) == PF_TRANSPORT_OK);
    CHECK(pf_transport_poll(&t) == PF_TRANSPORT_OK && t.state == PF_TRANSPORT_RETRY_WAIT);
    CHECK(pf_transport_cancel(&t) == PF_TRANSPORT_OK && t.result == PF_TRANSPORT_RESULT_CANCELLED &&
          m.closes == 1);
    return 0;
}
/* TRANSPORT.md § Capabilities, grants, pairing, and inbound access: pairing requires confirmation and expires. */
static int scenario_pairing(void) {
    pf_transport t;
    mock m;
    setup(&t, &m);
    CHECK(pf_transport_remote_enable(&t, 1, 1) == PF_TRANSPORT_ERR_DENIED);
    CHECK(!t.inbound_enabled);
    CHECK(pf_transport_pair_begin(&t, "123456", 6, 10) == PF_TRANSPORT_OK && t.pairing == PF_PAIR_PENDING);
    CHECK(pf_transport_remote_enable(&t, 1, 1) == PF_TRANSPORT_ERR_DENIED);
    CHECK(pf_transport_pair_confirm(&t, 1) == PF_TRANSPORT_OK && t.pairing == PF_PAIR_PAIRED);
    CHECK(pf_transport_remote_enable(&t, 1, 0) == PF_TRANSPORT_ERR_DENIED);
    CHECK(pf_transport_remote_enable(&t, 1, 1) == PF_TRANSPORT_OK && t.inbound_enabled);
    CHECK(pf_transport_pair_revoke(&t) == PF_TRANSPORT_OK && !t.inbound_enabled &&
          t.pairing == PF_PAIR_REVOKED);
    CHECK(pf_transport_pair_begin(&t, "abcdef", 6, 10) == PF_TRANSPORT_OK);
    m.now = 10;
    CHECK(pf_transport_pair_confirm(&t, 1) == PF_TRANSPORT_ERR_ARGUMENT && t.pairing == PF_PAIR_UNPAIRED);
    char code[PF_TRANSPORT_PAIR_CODE_MAX + 1];
    memset(code, 'x', sizeof code);
    CHECK(pf_transport_pair_begin(&t, code, PF_TRANSPORT_PAIR_CODE_MAX, 10) == PF_TRANSPORT_OK);
    CHECK(pf_transport_pair_begin(&t, code, PF_TRANSPORT_PAIR_CODE_MAX + 1, 10) == PF_TRANSPORT_ERR_ARGUMENT);
    setup(&t, &m);
    m.now = UINT64_MAX - 2u;
    CHECK(pf_transport_pair_begin(&t, "edge", 4, 10) == PF_TRANSPORT_OK);
    CHECK(t.pair_expiry == UINT64_MAX && pf_transport_pair_confirm(&t, 1) == PF_TRANSPORT_OK);
    return 0;
}
/* TRANSPORT.md § Bounded request model: malformed and over-limit request fields are rejected. */
static int scenario_bounds(void) {
    pf_transport t;
    mock m;
    setup(&t, &m);
    pf_transport_request r = req();
    CHECK(pf_transport_submit(&t, &r, 2, 0) == PF_TRANSPORT_ERR_ARGUMENT);
    CHECK(pf_transport_submit(&t, &r, 1, 0) == PF_TRANSPORT_ERR_DENIED);
    pf_transport_grant_capability(&t, app, sizeof app - 1, "network.client", 14, 1);
    char svcbuf[PF_TRANSPORT_SERVICE_MAX + 2];
    memset(svcbuf, 's', sizeof svcbuf);
    svcbuf[PF_TRANSPORT_SERVICE_MAX] = '\0';
    r.service_id = svcbuf;
    r.service_len = PF_TRANSPORT_SERVICE_MAX;
    CHECK(pf_transport_submit(&t, &r, 0, 0) == PF_TRANSPORT_OK);
    r.service_len = PF_TRANSPORT_SERVICE_MAX + 1;
    CHECK(pf_transport_submit(&t, &r, 0, 0) == PF_TRANSPORT_ERR_ARGUMENT);
    r = req();
    r.path_len = PF_TRANSPORT_PATH_MAX + 1;
    CHECK(pf_transport_submit(&t, &r, 0, 0) == PF_TRANSPORT_ERR_ARGUMENT);
    r = req();
    r.header_count = PF_TRANSPORT_HEADERS_MAX + 1;
    CHECK(pf_transport_submit(&t, &r, 0, 0) == PF_TRANSPORT_ERR_ARGUMENT);
    r = req();
    r.body_len = PF_TRANSPORT_BODY_MAX + 1;
    CHECK(pf_transport_submit(&t, &r, 0, 0) == PF_TRANSPORT_ERR_ARGUMENT);
    r = req();
    r.credential_len = PF_TRANSPORT_CREDENTIAL_MAX + 1;
    CHECK(pf_transport_submit(&t, &r, 0, 0) == PF_TRANSPORT_ERR_ARGUMENT);
    return 0;
}
/* TRANSPORT.md § Adapter and clock interface: callback domains fail closed and callbacks reject re-entry. */
static int scenario_callback_domains_and_reentry(void) {
    const int ints[] = {0, 1, -1, INT_MIN, INT_MAX};
    for (size_t i = 0; i < sizeof ints / sizeof ints[0]; i++) {
        pf_transport t;
        mock m;
        setup(&t, &m);
        pf_transport_request r = req();
        pf_transport_grant_capability(&t, app, sizeof app - 1, "network.client", 14, 1);
        m.open_rc = ints[i];
        pf_transport_status s = pf_transport_submit(&t, &r, 1, 0);
        CHECK((ints[i] == 0 && s == PF_TRANSPORT_OK) || (ints[i] != 0 && s == PF_TRANSPORT_ERR_ADAPTER));
        if (ints[i] == 0)
            CHECK(pf_transport_cancel(&t) == PF_TRANSPORT_OK);
    }
    for (size_t i = 0; i < sizeof ints / sizeof ints[0]; i++) {
        pf_transport t;
        mock m;
        setup(&t, &m);
        pf_transport_request r = req();
        pf_transport_grant_capability(&t, app, sizeof app - 1, "network.client", 14, 1);
        m.submit_rc = ints[i];
        pf_transport_status s = pf_transport_submit(&t, &r, 1, 0);
        CHECK((ints[i] == 0 && s == PF_TRANSPORT_OK) || (ints[i] != 0 && s == PF_TRANSPORT_ERR_ADAPTER));
        if (ints[i] == 0)
            CHECK(pf_transport_cancel(&t) == PF_TRANSPORT_OK);
    }
    const int cr[] = {0, 1, -1, 2};
    for (size_t i = 0; i < sizeof cr / sizeof cr[0]; i++) {
        pf_transport t;
        mock m;
        setup(&t, &m);
        pf_transport_request r = req();
        pf_transport_grant_capability(&t, app, sizeof app - 1, "network.client", 14, 1);
        m.cred_rc = cr[i];
        pf_transport_status s = pf_transport_submit(&t, &r, 1, 0);
        CHECK((cr[i] == 1 && s == PF_TRANSPORT_OK) || (cr[i] != 1 && s == PF_TRANSPORT_ERR_DENIED));
        if (cr[i] == 1)
            CHECK(pf_transport_cancel(&t) == PF_TRANSPORT_OK);
    }
    for (int v = 0; v <= 5; v++) {
        pf_transport t;
        mock m;
        setup(&t, &m);
        pf_transport_request r = req();
        pf_transport_grant_capability(&t, app, sizeof app - 1, "network.client", 14, 1);
        CHECK(pf_transport_submit(&t, &r, 1, 0) == PF_TRANSPORT_OK);
        m.outcome = (pf_transport_poll_result)v;
        CHECK(pf_transport_poll(&t) == PF_TRANSPORT_OK);
        if (v == PF_TRANSPORT_POLL_PENDING)
            CHECK(t.state == PF_TRANSPORT_WAITING);
        else if (v == PF_TRANSPORT_POLL_SUCCESS)
            CHECK(t.result == PF_TRANSPORT_RESULT_SUCCESS);
        else if (v == PF_TRANSPORT_POLL_TRUST_FAILED)
            CHECK(t.result == PF_TRANSPORT_RESULT_TRUST_FAILED);
        else if (v == PF_TRANSPORT_POLL_AUTH_FAILED)
            CHECK(t.result == PF_TRANSPORT_RESULT_AUTH_FAILED);
        else if (v == PF_TRANSPORT_POLL_FAILED)
            CHECK(t.result == PF_TRANSPORT_RESULT_FAILED);
        else
            CHECK(t.state == PF_TRANSPORT_RETRY_WAIT);
        if (t.state != PF_TRANSPORT_TERMINAL)
            CHECK(pf_transport_cancel(&t) == PF_TRANSPORT_OK);
    }
    pf_transport t;
    mock m;
    setup(&t, &m);
    pf_transport_request r = req();
    pf_transport_grant_capability(&t, app, sizeof app - 1, "network.client", 14, 1);
    m.reenter = 1;
    CHECK(pf_transport_submit(&t, &r, 1, 0) == PF_TRANSPORT_OK && m.guard_bad == 0);
    m.outcome = (pf_transport_poll_result)99;
    CHECK(pf_transport_poll(&t) == PF_TRANSPORT_ERR_ADAPTER && t.result == PF_TRANSPORT_RESULT_FAILED);
    CHECK(m.closes == 1);
    for (size_t i = 0; i < sizeof ints / sizeof ints[0]; i++) {
        pf_transport q;
        mock z;
        setup(&q, &z);
        pf_transport_request qr = req();
        pf_transport_grant_capability(&q, app, sizeof app - 1, "network.client", 14, 1);
        z.close_rc = ints[i];
        z.outcome = PF_TRANSPORT_POLL_SUCCESS;
        CHECK(pf_transport_submit(&q, &qr, 1, 0) == PF_TRANSPORT_OK);
        pf_transport_status cs = pf_transport_poll(&q);
        CHECK((ints[i] == 0 && cs == PF_TRANSPORT_OK && q.result == PF_TRANSPORT_RESULT_SUCCESS) ||
              (ints[i] != 0 && cs == PF_TRANSPORT_ERR_ADAPTER && q.result == PF_TRANSPORT_RESULT_FAILED));
        CHECK(z.closes == 1);
    }
    return 0;
}
/* TRANSPORT.md § Adapter and clock interface: every injected callback is a re-entrancy boundary. */
static int scenario_reentry_sites(void) {
    for (int k = 1; k <= 7; k++) {
        pf_transport t;
        mock m;
        setup(&t, &m);
        pf_transport_request r = req();
        pf_transport_grant_capability(&t, app, sizeof app - 1, "network.client", 14, 1);
        m.target = k;
        m.reenter = 1;
        CHECK(pf_transport_submit(&t, &r, 1, 0) == PF_TRANSPORT_OK);
        if (k == 4) {
            CHECK(pf_transport_poll(&t) == PF_TRANSPORT_OK);
        }
        if (k == 5 || k == 6) {
            CHECK(pf_transport_cancel(&t) == PF_TRANSPORT_OK);
        }
        CHECK(m.reenter == 0 && m.guard_bad == 0);
        if (t.state != PF_TRANSPORT_TERMINAL)
            CHECK(pf_transport_cancel(&t) == PF_TRANSPORT_OK);
    }
    return 0;
}
/* TRANSPORT.md § Bounded request model: each maximum accepted size is checked at N and N+1. */
static int scenario_bound_edges(void) {
    pf_transport t;
    mock m;
    setup(&t, &m);
    pf_transport_request r = req();
    pf_transport_header h[PF_TRANSPORT_HEADERS_MAX];
    char names[PF_TRANSPORT_HEADERS_MAX][PF_TRANSPORT_HEADER_NAME_MAX + 1],
        values[PF_TRANSPORT_HEADERS_MAX][PF_TRANSPORT_HEADER_VALUE_MAX + 1];
    char service[PF_TRANSPORT_SERVICE_MAX + 1], appbuf[PF_TRANSPORT_APP_MAX + 1],
        methodbuf[PF_TRANSPORT_METHOD_MAX + 1], pathbuf[PF_TRANSPORT_PATH_MAX + 1],
        cred_buf[PF_TRANSPORT_CREDENTIAL_MAX + 1], body[PF_TRANSPORT_BODY_MAX];
    memset(names, 'n', sizeof names);
    memset(values, 'v', sizeof values);
    memset(service, 's', sizeof service);
    memset(appbuf, 'a', sizeof appbuf);
    memset(methodbuf, 'M', sizeof methodbuf);
    memset(pathbuf, '/', sizeof pathbuf);
    memset(cred_buf, 'c', sizeof cred_buf);
    for (size_t i = 0; i < PF_TRANSPORT_HEADERS_MAX; i++) {
        h[i] = (pf_transport_header){names[i], PF_TRANSPORT_HEADER_NAME_MAX, values[i],
                                     PF_TRANSPORT_HEADER_VALUE_MAX};
    }
    pathbuf[0] = '/';
    r.service_id = service;
    r.service_len = PF_TRANSPORT_SERVICE_MAX;
    r.app_id = appbuf;
    r.app_len = PF_TRANSPORT_APP_MAX;
    r.method = methodbuf;
    r.method_len = PF_TRANSPORT_METHOD_MAX;
    r.path = pathbuf;
    r.path_len = PF_TRANSPORT_PATH_MAX;
    r.credential_handle = cred_buf;
    r.credential_len = PF_TRANSPORT_CREDENTIAL_MAX;
    r.headers = h;
    r.header_count = PF_TRANSPORT_HEADERS_MAX;
    r.body = (const uint8_t *)body;
    r.body_len = PF_TRANSPORT_BODY_MAX;
    CHECK(pf_transport_submit(&t, &r, 0, 0) == PF_TRANSPORT_OK);
    r.app_len = PF_TRANSPORT_APP_MAX + 1;
    CHECK(pf_transport_submit(&t, &r, 0, 0) == PF_TRANSPORT_ERR_ARGUMENT);
    r.app_len = PF_TRANSPORT_APP_MAX;
    r.method_len = PF_TRANSPORT_METHOD_MAX + 1;
    CHECK(pf_transport_submit(&t, &r, 0, 0) == PF_TRANSPORT_ERR_ARGUMENT);
    r.method_len = PF_TRANSPORT_METHOD_MAX;
    r.path_len = PF_TRANSPORT_PATH_MAX + 1;
    CHECK(pf_transport_submit(&t, &r, 0, 0) == PF_TRANSPORT_ERR_ARGUMENT);
    r.path_len = PF_TRANSPORT_PATH_MAX;
    r.credential_len = PF_TRANSPORT_CREDENTIAL_MAX + 1;
    CHECK(pf_transport_submit(&t, &r, 0, 0) == PF_TRANSPORT_ERR_ARGUMENT);
    r.credential_len = PF_TRANSPORT_CREDENTIAL_MAX;
    r.service_len = PF_TRANSPORT_SERVICE_MAX + 1;
    CHECK(pf_transport_submit(&t, &r, 0, 0) == PF_TRANSPORT_ERR_ARGUMENT);
    r = req();
    r.headers = h;
    r.header_count = PF_TRANSPORT_HEADERS_MAX + 1;
    CHECK(pf_transport_submit(&t, &r, 0, 0) == PF_TRANSPORT_ERR_ARGUMENT);
    r = req();
    r.body = (const uint8_t *)body;
    r.body_len = PF_TRANSPORT_BODY_MAX;
    CHECK(pf_transport_submit(&t, &r, 0, 0) == PF_TRANSPORT_OK);
    r.body_len = PF_TRANSPORT_BODY_MAX + 1;
    CHECK(pf_transport_submit(&t, &r, 0, 0) == PF_TRANSPORT_ERR_ARGUMENT);
    r = req();
    h[0].name_len = PF_TRANSPORT_HEADER_NAME_MAX;
    r.headers = h;
    r.header_count = 1;
    CHECK(pf_transport_submit(&t, &r, 0, 0) == PF_TRANSPORT_OK);
    h[0].name_len = PF_TRANSPORT_HEADER_NAME_MAX + 1;
    CHECK(pf_transport_submit(&t, &r, 0, 0) == PF_TRANSPORT_ERR_ARGUMENT);
    h[0].name_len = 1;
    h[0].value_len = PF_TRANSPORT_HEADER_VALUE_MAX;
    CHECK(pf_transport_submit(&t, &r, 0, 0) == PF_TRANSPORT_OK);
    h[0].value_len = PF_TRANSPORT_HEADER_VALUE_MAX + 1;
    CHECK(pf_transport_submit(&t, &r, 0, 0) == PF_TRANSPORT_ERR_ARGUMENT);
    r = req();
    r.headers = h;
    r.header_count = PF_TRANSPORT_HEADERS_MAX;
    for (size_t i = 0; i < PF_TRANSPORT_HEADERS_MAX; i++) {
        h[i].value_len = PF_TRANSPORT_HEADER_VALUE_MAX + 1u;
        CHECK(pf_transport_submit(&t, &r, 0, 0) == PF_TRANSPORT_ERR_ARGUMENT);
        h[i].value_len = PF_TRANSPORT_HEADER_VALUE_MAX;
    }
    return 0;
}
/* TRANSPORT.md § Capabilities, grants, pairing, and inbound access: grant storage is bounded. */
static int scenario_grant_bounds(void) {
    pf_transport t;
    mock m;
    setup(&t, &m);
    char ids[PF_TRANSPORT_GRANTS_MAX + 1][16];
    for (size_t i = 0; i < PF_TRANSPORT_GRANTS_MAX; i++) {
        int n = snprintf(ids[i], sizeof ids[i], "org.test.app%zu", i);
        CHECK(n > 0 && pf_transport_grant_capability(&t, ids[i], (size_t)n, "network.client", 14, 1) ==
                           PF_TRANSPORT_OK);
    }
    int n = snprintf(ids[PF_TRANSPORT_GRANTS_MAX], sizeof ids[0], "org.test.appX");
    CHECK(pf_transport_grant_capability(&t, ids[PF_TRANSPORT_GRANTS_MAX], (size_t)n, "network.client", 14,
                                        1) == PF_TRANSPORT_ERR_BUSY);
    char capability[PF_TRANSPORT_APP_MAX + 1];
    memset(capability, 'x', sizeof capability);
    CHECK(pf_transport_grant_capability(&t, "org.x", 5, capability, PF_TRANSPORT_APP_MAX, 0) ==
          PF_TRANSPORT_OK);
    CHECK(pf_transport_grant_capability(&t, "org.x", 5, capability, PF_TRANSPORT_APP_MAX + 1, 0) ==
          PF_TRANSPORT_ERR_ARGUMENT);
    return 0;
}
/* TRANSPORT.md § Lifecycle, cancellation, and cleanup: required state/event pairs remain reachable. */
static int scenario_matrix_random(void) {
    enum { ST_IDLE, ST_OPEN, ST_WAIT, ST_RETRY, ST_TERM };
    enum { EV_BEGIN, EV_SUBMIT, EV_PENDING, EV_DISCONNECT, EV_RETRY, EV_CANCEL, EV_SUCCESS, EV_CLOSE };
    unsigned seen[5][8] = {{0}};
    unsigned transitions = 0, cancels = 0, retries = 0;
    pf_transport t;
    mock m;
    setup(&t, &m);
    pf_transport_request r = req();
    pf_transport_grant_capability(&t, app, sizeof app - 1, "network.client", 14, 1);
    CHECK(t.state == PF_TRANSPORT_IDLE);
    CHECK(pf_transport_submit(&t, &r, 1, 0) == PF_TRANSPORT_OK);
    seen[ST_IDLE][EV_BEGIN]++;
    seen[ST_OPEN][EV_SUBMIT]++;
    transitions += 2;
    CHECK(t.state == PF_TRANSPORT_WAITING);
    m.outcome = PF_TRANSPORT_POLL_PENDING;
    CHECK(pf_transport_poll(&t) == PF_TRANSPORT_OK);
    seen[ST_WAIT][EV_PENDING]++;
    transitions++;
    m.outcome = PF_TRANSPORT_POLL_DISCONNECTED;
    CHECK(pf_transport_poll(&t) == PF_TRANSPORT_OK);
    seen[ST_WAIT][EV_DISCONNECT]++;
    transitions++;
    CHECK(t.state == PF_TRANSPORT_RETRY_WAIT);
    m.now = 250;
    CHECK(pf_transport_poll(&t) == PF_TRANSPORT_OK);
    seen[ST_RETRY][EV_RETRY]++;
    transitions++;
    retries++;
    CHECK(t.state == PF_TRANSPORT_WAITING);
    CHECK(pf_transport_cancel(&t) == PF_TRANSPORT_OK);
    seen[ST_WAIT][EV_CANCEL]++;
    transitions++;
    cancels++;
    CHECK(t.state == PF_TRANSPORT_TERMINAL);
    CHECK(pf_transport_close(&t) == PF_TRANSPORT_OK);
    CHECK(m.closes == 1);
    CHECK(pf_transport_close(&t) == PF_TRANSPORT_OK && m.closes == 1);
    seen[ST_TERM][EV_CLOSE]++;
    transitions++;
    uint32_t seed = 0x16c0ffeeu;
    for (unsigned i = 0; i < 300; i++) {
        setup(&t, &m);
        r = req();
        pf_transport_grant_capability(&t, app, sizeof app - 1, "network.client", 14, 1);
        CHECK(pf_transport_submit(&t, &r, 1, 0) == PF_TRANSPORT_OK);
        seen[ST_IDLE][EV_BEGIN]++;
        seen[ST_OPEN][EV_SUBMIT]++;
        transitions += 2;
        seed = seed * 1664525u + 1013904223u;
        switch ((seed >> 28) & 3u) {
        case 0:
            m.outcome = PF_TRANSPORT_POLL_PENDING;
            CHECK(pf_transport_poll(&t) == PF_TRANSPORT_OK);
            seen[ST_WAIT][EV_PENDING]++;
            transitions++;
            CHECK(pf_transport_cancel(&t) == PF_TRANSPORT_OK);
            seen[ST_WAIT][EV_CANCEL]++;
            transitions++;
            cancels++;
            break;
        case 1:
            m.outcome = PF_TRANSPORT_POLL_DISCONNECTED;
            CHECK(pf_transport_poll(&t) == PF_TRANSPORT_OK);
            seen[ST_WAIT][EV_DISCONNECT]++;
            transitions++;
            m.now = 250;
            CHECK(pf_transport_poll(&t) == PF_TRANSPORT_OK);
            seen[ST_RETRY][EV_RETRY]++;
            transitions++;
            retries++;
            CHECK(pf_transport_cancel(&t) == PF_TRANSPORT_OK);
            seen[ST_WAIT][EV_CANCEL]++;
            transitions++;
            cancels++;
            break;
        case 2:
            m.outcome = PF_TRANSPORT_POLL_SUCCESS;
            CHECK(pf_transport_poll(&t) == PF_TRANSPORT_OK);
            seen[ST_WAIT][EV_SUCCESS]++;
            transitions++;
            break;
        default:
            CHECK(pf_transport_cancel(&t) == PF_TRANSPORT_OK);
            seen[ST_WAIT][EV_CANCEL]++;
            transitions++;
            cancels++;
            break;
        }
        CHECK(t.state == PF_TRANSPORT_TERMINAL);
        CHECK(pf_transport_close(&t) == PF_TRANSPORT_OK);
        CHECK(m.closes == 1);
        CHECK(pf_transport_close(&t) == PF_TRANSPORT_OK && m.closes == 1);
        seen[ST_TERM][EV_CLOSE]++;
        transitions++;
    }
    const unsigned required[][2] = {{ST_IDLE, EV_BEGIN},      {ST_OPEN, EV_SUBMIT}, {ST_WAIT, EV_PENDING},
                                    {ST_WAIT, EV_DISCONNECT}, {ST_WAIT, EV_CANCEL}, {ST_WAIT, EV_SUCCESS},
                                    {ST_RETRY, EV_RETRY},     {ST_TERM, EV_CLOSE}};
    for (size_t i = 0; i < sizeof required / sizeof required[0]; i++)
        CHECK(seen[required[i][0]][required[i][1]] > 0);
    printf("transport-coverage: state/event=%zu/%zu reachable pairs; transitions=%u cancels=%u retries=%u "
           "seeded-sequences=300 states=IDLE,OPEN,WAITING,RETRY_WAIT,TERMINAL\n",
           sizeof required / sizeof required[0], sizeof required / sizeof required[0], transitions, cancels,
           retries);
    return 0;
}
/* TRANSPORT.md § Adapter and clock interface: open time counts against the request deadline. */
static int scenario_open_deadline(void) {
    pf_transport t;
    mock m;
    setup(&t, &m);
    pf_transport_request r = req();
    r.timeout_ms = 5;
    m.open_advance = 10;
    CHECK(pf_transport_grant_capability(&t, app, sizeof app - 1, "network.client", 14, 1) == PF_TRANSPORT_OK);
    CHECK(pf_transport_submit(&t, &r, 1, 0) == PF_TRANSPORT_OK);
    CHECK(t.result == PF_TRANSPORT_RESULT_TIMEOUT && m.opens == 1 && m.submits == 0 && m.closes == 1);
    CHECK(m.credential_calls == 1);
    return 0;
}
/* TRANSPORT.md § Capabilities: every submit, including retry, rechecks grants and credentials. */
static int scenario_retry_authorization(void) {
    for (int credential_removed = 0; credential_removed <= 1; credential_removed++) {
        pf_transport t;
        mock m;
        setup(&t, &m);
        pf_transport_request r = req();
        m.outcome = PF_TRANSPORT_POLL_DISCONNECTED;
        CHECK(pf_transport_grant_capability(&t, app, sizeof app - 1, "network.client", 14, 1) == PF_TRANSPORT_OK);
        CHECK(pf_transport_submit(&t, &r, 1, 0) == PF_TRANSPORT_OK);
        CHECK(pf_transport_poll(&t) == PF_TRANSPORT_OK && t.state == PF_TRANSPORT_RETRY_WAIT);
        if (credential_removed)
            m.cred_rc = 0;
        else
            CHECK(pf_transport_grant_capability(&t, app, sizeof app - 1, "network.client", 14, 0) == PF_TRANSPORT_OK);
        m.now = t.retry_at;
        CHECK(pf_transport_poll(&t) == PF_TRANSPORT_ERR_DENIED);
        CHECK(t.result == PF_TRANSPORT_RESULT_AUTH_FAILED && m.submits == 1 && m.closes == 1);
    }
    pf_transport t;
    mock m;
    setup(&t, &m);
    pf_transport_request r = req();
    m.remove_credential_on_open = 1;
    m.close_rc = -1;
    CHECK(pf_transport_grant_capability(&t, app, sizeof app - 1, "network.client", 14, 1) == PF_TRANSPORT_OK);
    CHECK(pf_transport_submit(&t, &r, 1, 0) == PF_TRANSPORT_ERR_ADAPTER);
    CHECK(t.result == PF_TRANSPORT_RESULT_AUTH_FAILED && m.submits == 0 && m.closes == 1);
    return 0;
}
/* TRANSPORT.md § Adapter and clock interface: timeout starts before credential lookup callbacks. */
static int scenario_credential_lookup_deadline(void) {
    pf_transport t;
    mock m;
    setup(&t, &m);
    pf_transport_request r = req();
    r.timeout_ms = 5;
    m.credential_advance_on = 1;
    m.credential_advance_ms = 10;
    CHECK(pf_transport_grant_capability(&t, app, sizeof app - 1, "network.client", 14, 1) == PF_TRANSPORT_OK);
    CHECK(pf_transport_submit(&t, &r, 1, 0) == PF_TRANSPORT_OK);
    CHECK(t.result == PF_TRANSPORT_RESULT_TIMEOUT && t.deadline == 5);
    CHECK(m.opens == 0 && m.submits == 0 && m.closes == 0);
    return 0;
}
/* TRANSPORT.md § Adapter and clock interface: initial and retry auth callbacks cannot overrun submit deadlines. */
static int scenario_authorization_callback_deadlines(void) {
    pf_transport t;
    mock m;
    setup(&t, &m);
    pf_transport_request r = req();
    r.timeout_ms = 5;
    m.credential_advance_on = 2;
    m.credential_advance_ms = 5;
    CHECK(pf_transport_grant_capability(&t, app, sizeof app - 1, "network.client", 14, 1) == PF_TRANSPORT_OK);
    CHECK(pf_transport_submit(&t, &r, 1, 0) == PF_TRANSPORT_OK);
    CHECK(t.result == PF_TRANSPORT_RESULT_TIMEOUT && m.submits == 0 && m.closes == 1);
    setup(&t, &m);
    r = req();
    r.timeout_ms = 1000;
    m.outcome = PF_TRANSPORT_POLL_DISCONNECTED;
    CHECK(pf_transport_grant_capability(&t, app, sizeof app - 1, "network.client", 14, 1) == PF_TRANSPORT_OK);
    CHECK(pf_transport_submit(&t, &r, 1, 0) == PF_TRANSPORT_OK);
    CHECK(pf_transport_poll(&t) == PF_TRANSPORT_OK && t.state == PF_TRANSPORT_RETRY_WAIT);
    m.now = t.retry_at;
    m.credential_advance_on = 3;
    m.credential_advance_ms = 750;
    CHECK(pf_transport_poll(&t) == PF_TRANSPORT_OK);
    CHECK(t.result == PF_TRANSPORT_RESULT_TIMEOUT && m.submits == 1 && m.closes == 1);
    return 0;
}
/* TRANSPORT.md § Retry policy: delay begins when the disconnect callback returns. */
static int scenario_backoff_after_poll(void) {
    pf_transport t;
    mock m;
    setup(&t, &m);
    pf_transport_request r = req();
    r.timeout_ms = 1000;
    m.outcome = PF_TRANSPORT_POLL_DISCONNECTED;
    m.poll_advance = 5;
    CHECK(pf_transport_grant_capability(&t, app, sizeof app - 1, "network.client", 14, 1) == PF_TRANSPORT_OK);
    CHECK(pf_transport_submit(&t, &r, 1, 0) == PF_TRANSPORT_OK);
    CHECK(pf_transport_poll(&t) == PF_TRANSPORT_OK);
    CHECK(m.now == 5 && t.retry_at == 255);
    m.now = 254;
    CHECK(pf_transport_poll(&t) == PF_TRANSPORT_OK && m.submits == 1);
    m.now = 255;
    CHECK(pf_transport_poll(&t) == PF_TRANSPORT_OK && m.submits == 2);
    CHECK(pf_transport_cancel(&t) == PF_TRANSPORT_OK);
    return 0;
}
/* TRANSPORT.md § Adapter and clock interface: saturated request and retry deadlines do not wrap. */
static int scenario_deadline_overflow(void) {
    pf_transport t;
    mock m;
    setup(&t, &m);
    pf_transport_request r = req();
    r.timeout_ms = UINT64_MAX;
    m.now = UINT64_MAX - 2u;
    m.outcome = PF_TRANSPORT_POLL_DISCONNECTED;
    CHECK(pf_transport_grant_capability(&t, app, sizeof app - 1, "network.client", 14, 1) == PF_TRANSPORT_OK);
    CHECK(pf_transport_submit(&t, &r, 1, 0) == PF_TRANSPORT_OK);
    CHECK(t.deadline == UINT64_MAX && t.state == PF_TRANSPORT_WAITING);
    CHECK(pf_transport_poll(&t) == PF_TRANSPORT_OK && t.retry_at == UINT64_MAX);
    m.now = UINT64_MAX;
    CHECK(pf_transport_poll(&t) == PF_TRANSPORT_OK && t.result == PF_TRANSPORT_RESULT_TIMEOUT);
    CHECK(m.submits == 1 && m.closes == 1);
    return 0;
}
/* TRANSPORT.md § Bounded request model: N+1 valid bytes and embedded NUL are distinct cases. */
static int scenario_adversarial_bounds(void) {
    pf_transport t;
    mock m;
    setup(&t, &m);
    pf_transport_request r = req();
    char app_n_plus_one[PF_TRANSPORT_APP_MAX + 1u];
    memset(app_n_plus_one, 'a', sizeof app_n_plus_one);
    r.app_id = app_n_plus_one;
    r.app_len = sizeof app_n_plus_one;
    CHECK(pf_transport_submit(&t, &r, 0, 0) == PF_TRANSPORT_ERR_ARGUMENT);
    char embedded[] = {'o', 'r', 'g', '\0', 'x'};
    r = req();
    r.app_id = embedded;
    r.app_len = sizeof embedded;
    CHECK(pf_transport_submit(&t, &r, 0, 0) == PF_TRANSPORT_ERR_ARGUMENT);
    r = req();
    r.body = NULL;
    r.body_len = 1;
    CHECK(pf_transport_submit(&t, &r, 0, 0) == PF_TRANSPORT_ERR_ARGUMENT);
    setup(&t, &m);
    r = req();
    CHECK(pf_transport_grant_capability(&t, app, sizeof app - 1, "network.client", 14, 1) == PF_TRANSPORT_OK);
    CHECK(pf_transport_submit(&t, &r, 1, 0) == PF_TRANSPORT_OK);
    static const uint8_t accepted[PF_TRANSPORT_BODY_MAX] = {0};
    m.response_body = accepted;
    m.response_body_len = sizeof accepted;
    m.outcome = PF_TRANSPORT_POLL_SUCCESS;
    CHECK(pf_transport_poll(&t) == PF_TRANSPORT_OK && t.result == PF_TRANSPORT_RESULT_SUCCESS);
    setup(&t, &m);
    r = req();
    CHECK(pf_transport_grant_capability(&t, app, sizeof app - 1, "network.client", 14, 1) == PF_TRANSPORT_OK);
    CHECK(pf_transport_submit(&t, &r, 1, 0) == PF_TRANSPORT_OK);
    static const uint8_t oversized[PF_TRANSPORT_BODY_MAX + 1u] = {0};
    m.response_body = oversized;
    m.response_body_len = sizeof oversized;
    m.outcome = PF_TRANSPORT_POLL_SUCCESS;
    CHECK(pf_transport_poll(&t) == PF_TRANSPORT_ERR_ADAPTER);
    CHECK(t.result == PF_TRANSPORT_RESULT_FAILED && m.closes == 1);
    setup(&t, &m);
    r = req();
    CHECK(pf_transport_grant_capability(&t, app, sizeof app - 1, "network.client", 14, 1) == PF_TRANSPORT_OK);
    CHECK(pf_transport_submit(&t, &r, 1, 0) == PF_TRANSPORT_OK);
    m.response_body = NULL;
    m.response_body_len = 1;
    CHECK(pf_transport_poll(&t) == PF_TRANSPORT_ERR_ADAPTER);
    CHECK(t.result == PF_TRANSPORT_RESULT_FAILED && m.closes == 1);
    return 0;
}
/* TRANSPORT.md § Cleanup: close failures surface on every terminal poll outcome. */
static int scenario_close_failure_paths(void) {
    const pf_transport_poll_result outcomes[] = {PF_TRANSPORT_POLL_FAILED, PF_TRANSPORT_POLL_DISCONNECTED};
    for (size_t i = 0; i < sizeof outcomes / sizeof outcomes[0]; i++) {
        pf_transport t;
        mock m;
        setup(&t, &m);
        pf_transport_request r = req();
        r.timeout_ms = 10000;
        CHECK(pf_transport_grant_capability(&t, app, sizeof app - 1, "network.client", 14, 1) == PF_TRANSPORT_OK);
        CHECK(pf_transport_submit(&t, &r, 1, 0) == PF_TRANSPORT_OK);
        m.close_rc = -1;
        m.outcome = outcomes[i];
        if (i == 1) {
            for (unsigned attempt = 0; attempt < PF_TRANSPORT_RETRIES_MAX; attempt++) {
                CHECK(pf_transport_poll(&t) == PF_TRANSPORT_OK);
                m.now = t.retry_at;
                CHECK(pf_transport_poll(&t) == PF_TRANSPORT_OK);
            }
        }
        CHECK(pf_transport_poll(&t) == PF_TRANSPORT_ERR_ADAPTER);
        CHECK(m.closes == 1 && (t.result == PF_TRANSPORT_RESULT_FAILED ||
                                t.result == PF_TRANSPORT_RESULT_RETRIES_EXHAUSTED));
    }
    return 0;
}
/* TRANSPORT.md § Cleanup: every terminal result reports a failing close. */
static int scenario_close_failure_matrix(void) {
    const pf_transport_poll_result outcomes[] = {PF_TRANSPORT_POLL_SUCCESS, PF_TRANSPORT_POLL_TRUST_FAILED,
                                                  PF_TRANSPORT_POLL_AUTH_FAILED, PF_TRANSPORT_POLL_FAILED};
    const pf_transport_result results[] = {PF_TRANSPORT_RESULT_FAILED, PF_TRANSPORT_RESULT_TRUST_FAILED,
                                            PF_TRANSPORT_RESULT_AUTH_FAILED, PF_TRANSPORT_RESULT_FAILED};
    for (size_t i = 0; i < sizeof outcomes / sizeof outcomes[0]; i++) {
        pf_transport t;
        mock m;
        setup(&t, &m);
        pf_transport_request r = req();
        CHECK(pf_transport_grant_capability(&t, app, sizeof app - 1, "network.client", 14, 1) == PF_TRANSPORT_OK);
        CHECK(pf_transport_submit(&t, &r, 1, 0) == PF_TRANSPORT_OK);
        m.close_rc = -1;
        m.outcome = outcomes[i];
        CHECK(pf_transport_poll(&t) == PF_TRANSPORT_ERR_ADAPTER);
        CHECK(t.result == results[i] && m.closes == 1);
    }
    pf_transport t;
    mock m;
    setup(&t, &m);
    pf_transport_request r = req();
    CHECK(pf_transport_grant_capability(&t, app, sizeof app - 1, "network.client", 14, 1) == PF_TRANSPORT_OK);
    CHECK(pf_transport_submit(&t, &r, 1, 0) == PF_TRANSPORT_OK);
    m.close_rc = -1;
    CHECK(pf_transport_cancel(&t) == PF_TRANSPORT_ERR_ADAPTER);
    CHECK(t.result == PF_TRANSPORT_RESULT_CANCELLED && m.closes == 1);
    setup(&t, &m);
    r = req();
    CHECK(pf_transport_grant_capability(&t, app, sizeof app - 1, "network.client", 14, 1) == PF_TRANSPORT_OK);
    CHECK(pf_transport_submit(&t, &r, 1, 0) == PF_TRANSPORT_OK);
    m.close_rc = -1;
    m.now = t.deadline;
    CHECK(pf_transport_poll(&t) == PF_TRANSPORT_ERR_ADAPTER);
    CHECK(t.result == PF_TRANSPORT_RESULT_TIMEOUT && m.closes == 1);
    setup(&t, &m);
    r = req();
    CHECK(pf_transport_grant_capability(&t, app, sizeof app - 1, "network.client", 14, 1) == PF_TRANSPORT_OK);
    m.submit_rc = -1;
    m.close_rc = -1;
    CHECK(pf_transport_submit(&t, &r, 1, 0) == PF_TRANSPORT_ERR_ADAPTER);
    CHECK(t.result == PF_TRANSPORT_RESULT_FAILED && m.closes == 1);
    return 0;
}
/* TRANSPORT.md § Retry policy: each submit receives the same byte-exact request. */
static int scenario_retry_request_fidelity(void) {
    pf_transport t;
    mock m;
    setup(&t, &m);
    pf_transport_request r = req();
    const uint8_t body[] = {0x10, 0x20, 0x30};
    const pf_transport_header headers[] = {{"x-test", 6, "value", 5}};
    r.body = body;
    r.body_len = sizeof body;
    r.headers = headers;
    r.header_count = 1;
    m.expected = r;
    m.check_request = 1;
    CHECK(pf_transport_grant_capability(&t, app, sizeof app - 1, "network.client", 14, 1) == PF_TRANSPORT_OK);
    m.outcome = PF_TRANSPORT_POLL_DISCONNECTED;
    CHECK(pf_transport_submit(&t, &r, 1, 0) == PF_TRANSPORT_OK);
    CHECK(pf_transport_poll(&t) == PF_TRANSPORT_OK && t.state == PF_TRANSPORT_RETRY_WAIT);
    m.now = t.retry_at;
    CHECK(pf_transport_poll(&t) == PF_TRANSPORT_OK && m.submits == 2);
    CHECK(pf_transport_cancel(&t) == PF_TRANSPORT_OK);
    return 0;
}
/* TRANSPORT.md § Capabilities: application and capability keys match exactly. */
static int scenario_grant_prefixes(void) {
    pf_transport t;
    mock m;
    setup(&t, &m);
    pf_transport_request r = req();
    CHECK(pf_transport_grant_capability(&t, "org.example.test.extra", 22, "network.client", 14, 1) == PF_TRANSPORT_OK);
    CHECK(pf_transport_grant_capability(&t, app, sizeof app - 1, "network.client.extra", 20, 1) == PF_TRANSPORT_OK);
    CHECK(pf_transport_grant_capability(&t, app, sizeof app - 1, "network.clienx", 14, 1) == PF_TRANSPORT_OK);
    CHECK(pf_transport_submit(&t, &r, 1, 0) == PF_TRANSPORT_ERR_DENIED);
    CHECK(m.opens == 0 && m.submits == 0);
    return 0;
}
/* TRANSPORT.md § Credential and diagnostic handling: redaction masks only non-overlapping matched spans. */
static int scenario_redaction_edges(void) {
    char short_buf[] = "abc SAFE";
    CHECK(pf_transport_redact(short_buf, sizeof short_buf - 1u, "abc", 3) == 1);
    CHECK(strcmp(short_buf, "*** SAFE") == 0);
    char end[] = "SAFEabc";
    CHECK(pf_transport_redact(end, sizeof end - 1u, "abc", 3) == 1 && strcmp(end, "SAFE***") == 0);
    char adjacent[] = "abcabc";
    CHECK(pf_transport_redact(adjacent, sizeof adjacent - 1u, "abc", 3) == 2 && strcmp(adjacent, "******") == 0);
    char overlap[] = "ababa";
    CHECK(pf_transport_redact(overlap, sizeof overlap - 1u, "aba", 3) == 1 && strcmp(overlap, "***ba") == 0);
    char alias_a[] = "SECRET SECRET";
    CHECK(pf_transport_redact(alias_a, sizeof alias_a - 1u, alias_a, 6) == 2);
    CHECK(strcmp(alias_a, "****** ******") == 0);
    char alias_b[] = "xSECRET SECRET";
    CHECK(pf_transport_redact(alias_b, sizeof alias_b - 1u, alias_b + 1, 6) == 2);
    CHECK(strcmp(alias_b, "x****** ******") == 0);
    char unterminated[] = {'a', 'b', 'c', 'x'};
    CHECK(pf_transport_redact(unterminated, sizeof unterminated, "abc", 3) == 1);
    CHECK(memcmp(unterminated, "***x", sizeof unterminated) == 0);
    CHECK(pf_transport_redact(unterminated, sizeof unterminated, "", 0) == 0);
    CHECK(pf_transport_redact(unterminated, sizeof unterminated, "longer", 6) == 0);
    char max_secret[PF_TRANSPORT_CREDENTIAL_MAX];
    memset(max_secret, 's', sizeof max_secret);
    CHECK(pf_transport_redact(max_secret, sizeof max_secret, max_secret, sizeof max_secret) == 1);
    for (size_t i = 0; i < sizeof max_secret; i++)
        CHECK(max_secret[i] == '*');
    char oversized_secret[PF_TRANSPORT_CREDENTIAL_MAX + 1u];
    memset(oversized_secret, 'x', sizeof oversized_secret);
    CHECK(pf_transport_redact(oversized_secret, sizeof oversized_secret, oversized_secret,
                              sizeof oversized_secret) == 0);
    for (size_t i = 0; i < sizeof oversized_secret; i++)
        CHECK(oversized_secret[i] == 'x');
    return 0;
}
/* TRANSPORT.md § Authorization precedence: denial observed by each lookup beats deadline equality. */
static int scenario_denial_precedes_expiry(void) {
    pf_transport t;
    mock m;
    pf_transport_request r;
    for (int close_fails = 0; close_fails <= 1; close_fails++) {
        setup(&t, &m);
        r = req();
        r.timeout_ms = 5;
        m.credential_fail_on = 1;
        m.credential_advance_on = 1;
        m.credential_advance_ms = 5;
        m.close_rc = close_fails ? -1 : 0;
        CHECK(pf_transport_grant_capability(&t, app, sizeof app - 1, "network.client", 14, 1) == PF_TRANSPORT_OK);
        CHECK(pf_transport_submit(&t, &r, 1, 0) == PF_TRANSPORT_ERR_DENIED);
        CHECK(t.result == PF_TRANSPORT_RESULT_AUTH_FAILED && m.opens == 0 && m.submits == 0 && m.closes == 0);
    }
    for (int close_fails = 0; close_fails <= 1; close_fails++) {
        setup(&t, &m);
        r = req();
        r.timeout_ms = 5;
        m.credential_fail_on = 2;
        m.credential_advance_on = 2;
        m.credential_advance_ms = 5;
        m.close_rc = close_fails ? -1 : 0;
        CHECK(pf_transport_grant_capability(&t, app, sizeof app - 1, "network.client", 14, 1) == PF_TRANSPORT_OK);
        CHECK(pf_transport_submit(&t, &r, 1, 0) ==
              (close_fails ? PF_TRANSPORT_ERR_ADAPTER : PF_TRANSPORT_ERR_DENIED));
        CHECK(t.result == PF_TRANSPORT_RESULT_AUTH_FAILED && m.submits == 0 && m.closes == 1);
    }
    for (int close_fails = 0; close_fails <= 1; close_fails++) {
        setup(&t, &m);
        r = req();
        r.timeout_ms = 1000;
        m.outcome = PF_TRANSPORT_POLL_DISCONNECTED;
        CHECK(pf_transport_grant_capability(&t, app, sizeof app - 1, "network.client", 14, 1) == PF_TRANSPORT_OK);
        CHECK(pf_transport_submit(&t, &r, 1, 0) == PF_TRANSPORT_OK);
        CHECK(pf_transport_poll(&t) == PF_TRANSPORT_OK && t.state == PF_TRANSPORT_RETRY_WAIT);
        m.now = t.retry_at;
        m.credential_fail_on = 3;
        m.credential_advance_on = 3;
        m.credential_advance_ms = t.deadline - m.now;
        m.close_rc = close_fails ? -1 : 0;
        CHECK(pf_transport_poll(&t) ==
              (close_fails ? PF_TRANSPORT_ERR_ADAPTER : PF_TRANSPORT_ERR_DENIED));
        CHECK(t.result == PF_TRANSPORT_RESULT_AUTH_FAILED && m.submits == 1 && m.closes == 1);
    }
    return 0;
}
static int rejected_submit_unchanged(pf_transport *t, const pf_transport_request *r, int enabled, int offline,
                                     pf_transport_status expected) {
    unsigned char before[sizeof *t];
    memcpy(before, t, sizeof *t);
    CHECK(pf_transport_submit(t, r, enabled, offline) == expected);
    CHECK(memcmp(before, t, sizeof *t) == 0);
    return 0;
}
/* TRANSPORT.md § Submit arguments: every rejected submission leaves terminal state byte-for-byte unchanged. */
static int scenario_rejected_submit_unchanged(void) {
    pf_transport t;
    mock m;
    setup(&t, &m);
    pf_transport_init(&t, &adapter, &m, clk, &m, NULL, NULL);
    pf_transport_request r = req();
    r.credential_handle = NULL;
    r.credential_len = 0;
    CHECK(pf_transport_grant_capability(&t, app, sizeof app - 1, "network.client", 14, 1) == PF_TRANSPORT_OK);
    CHECK(pf_transport_submit(&t, &r, 1, 0) == PF_TRANSPORT_OK);
    m.outcome = PF_TRANSPORT_POLL_SUCCESS;
    CHECK(pf_transport_poll(&t) == PF_TRANSPORT_OK && t.result == PF_TRANSPORT_RESULT_SUCCESS);
    r = req();
    if (rejected_submit_unchanged(&t, &r, 1, 0, PF_TRANSPORT_ERR_ARGUMENT))
        return 1;
    if (rejected_submit_unchanged(&t, NULL, 1, 0, PF_TRANSPORT_ERR_ARGUMENT))
        return 1;
    r = req();
    if (rejected_submit_unchanged(&t, &r, 2, 0, PF_TRANSPORT_ERR_ARGUMENT))
        return 1;
    if (rejected_submit_unchanged(&t, &r, 1, 2, PF_TRANSPORT_ERR_ARGUMENT))
        return 1;
    r = req();
    r.service_len = 0;
    if (rejected_submit_unchanged(&t, &r, 1, 0, PF_TRANSPORT_ERR_ARGUMENT))
        return 1;
    r = req();
    r.body = NULL;
    r.body_len = 1;
    if (rejected_submit_unchanged(&t, &r, 1, 0, PF_TRANSPORT_ERR_ARGUMENT))
        return 1;
    r = req();
    char malformed[] = {'a', '\0', 'b'};
    r.app_id = malformed;
    r.app_len = sizeof malformed;
    if (rejected_submit_unchanged(&t, &r, 1, 0, PF_TRANSPORT_ERR_ARGUMENT))
        return 1;
    r = req();
    r.method_len = 0;
    if (rejected_submit_unchanged(&t, &r, 1, 0, PF_TRANSPORT_ERR_ARGUMENT))
        return 1;
    r = req();
    r.path = "relative";
    r.path_len = 8;
    if (rejected_submit_unchanged(&t, &r, 1, 0, PF_TRANSPORT_ERR_ARGUMENT))
        return 1;
    r = req();
    pf_transport_header headers[PF_TRANSPORT_HEADERS_MAX];
    for (size_t i = 0; i < PF_TRANSPORT_HEADERS_MAX; i++)
        headers[i] = (pf_transport_header){"name", 4, "value", 5};
    r.headers = headers;
    r.header_count = PF_TRANSPORT_HEADERS_MAX + 1u;
    if (rejected_submit_unchanged(&t, &r, 1, 0, PF_TRANSPORT_ERR_ARGUMENT))
        return 1;
    r = req();
    r.body_len = PF_TRANSPORT_BODY_MAX + 1u;
    if (rejected_submit_unchanged(&t, &r, 1, 0, PF_TRANSPORT_ERR_ARGUMENT))
        return 1;
    r = req();
    r.body = NULL;
    r.body_len = 1;
    if (rejected_submit_unchanged(&t, &r, 1, 0, PF_TRANSPORT_ERR_ARGUMENT))
        return 1;
    r = req();
    r.headers = NULL;
    r.header_count = 1;
    if (rejected_submit_unchanged(&t, &r, 1, 0, PF_TRANSPORT_ERR_ARGUMENT))
        return 1;
    r.headers = headers;
    headers[0].name_len = 0;
    if (rejected_submit_unchanged(&t, &r, 1, 0, PF_TRANSPORT_ERR_ARGUMENT))
        return 1;
    headers[0] = (pf_transport_header){"name", 4, "value", 0};
    if (rejected_submit_unchanged(&t, &r, 1, 0, PF_TRANSPORT_ERR_ARGUMENT))
        return 1;
    r = req();
    char long_handle[PF_TRANSPORT_CREDENTIAL_MAX + 1u];
    memset(long_handle, 'h', sizeof long_handle);
    r.credential_handle = long_handle;
    r.credential_len = sizeof long_handle;
    if (rejected_submit_unchanged(&t, &r, 1, 0, PF_TRANSPORT_ERR_ARGUMENT))
        return 1;
    r = req();
    r.credential_handle = NULL;
    r.credential_len = 1;
    if (rejected_submit_unchanged(&t, &r, 1, 0, PF_TRANSPORT_ERR_ARGUMENT))
        return 1;
    return 0;
}
/* TRANSPORT.md § Retry policy: trust/auth outcomes remain terminal after a disconnect retry. */
static int scenario_trust_auth_after_retry(void) {
    const pf_transport_poll_result outcomes[] = {PF_TRANSPORT_POLL_TRUST_FAILED, PF_TRANSPORT_POLL_AUTH_FAILED};
    const pf_transport_result results[] = {PF_TRANSPORT_RESULT_TRUST_FAILED, PF_TRANSPORT_RESULT_AUTH_FAILED};
    for (size_t i = 0; i < sizeof outcomes / sizeof outcomes[0]; i++) {
        pf_transport t;
        mock m;
        setup(&t, &m);
        pf_transport_request r = req();
        CHECK(pf_transport_grant_capability(&t, app, sizeof app - 1, "network.client", 14, 1) == PF_TRANSPORT_OK);
        CHECK(pf_transport_submit(&t, &r, 1, 0) == PF_TRANSPORT_OK);
        m.outcome = PF_TRANSPORT_POLL_DISCONNECTED;
        CHECK(pf_transport_poll(&t) == PF_TRANSPORT_OK && t.state == PF_TRANSPORT_RETRY_WAIT);
        m.now = t.retry_at;
        CHECK(pf_transport_poll(&t) == PF_TRANSPORT_OK && t.attempts == 2);
        m.outcome = outcomes[i];
        CHECK(pf_transport_poll(&t) == PF_TRANSPORT_OK);
        CHECK(t.result == results[i] && t.state == PF_TRANSPORT_TERMINAL);
        CHECK(m.submits == 2 && m.closes == 1);
    }
    return 0;
}
/* TRANSPORT.md § Pairing: explicit rejection revokes and never enables inbound access. */
static int scenario_pairing_rejection(void) {
    pf_transport t;
    mock m;
    setup(&t, &m);
    CHECK(pf_transport_pair_begin(&t, "nope", 4, 100) == PF_TRANSPORT_OK);
    CHECK(pf_transport_pair_confirm(&t, 0) == PF_TRANSPORT_OK && t.pairing == PF_PAIR_REVOKED);
    CHECK(pf_transport_remote_enable(&t, 1, 1) == PF_TRANSPORT_ERR_DENIED && !t.inbound_enabled);
    CHECK(pf_transport_pair_confirm(&t, 1) == PF_TRANSPORT_ERR_ARGUMENT);
    return 0;
}
/* TRANSPORT.md § Cleanup: explicit close reports close callback failure exactly once. */
static int scenario_explicit_close_failure(void) {
    pf_transport t;
    mock m;
    setup(&t, &m);
    pf_transport_request r = req();
    CHECK(pf_transport_grant_capability(&t, app, sizeof app - 1, "network.client", 14, 1) == PF_TRANSPORT_OK);
    CHECK(pf_transport_submit(&t, &r, 1, 0) == PF_TRANSPORT_OK);
    m.close_rc = -1;
    CHECK(pf_transport_close(&t) == PF_TRANSPORT_ERR_ADAPTER);
    CHECK(t.result == PF_TRANSPORT_RESULT_CANCELLED && t.state == PF_TRANSPORT_TERMINAL && m.closes == 1);
    CHECK(pf_transport_close(&t) == PF_TRANSPORT_OK && m.closes == 1);
    return 0;
}
/* TRANSPORT.md § Credential and diagnostic handling: complete diagnostic buffers redact every secret match. */
static int scenario_redaction(void) {
    char b[64] = "prefixPF-TEST-SECRETsuffix";
    const char *s = "PF-TEST-SECRET";
    CHECK(pf_transport_redact(b, strlen(b), s, strlen(s)) == 1);
    CHECK(strstr(b, s) == NULL);
    char split[32] = "PF-TEST-";
    strcat(split, "SECRET");
    CHECK(pf_transport_redact(split, strlen(split), s, strlen(s)) == 1);
    CHECK(strstr(split, s) == NULL);
    char trunc[] = "PF-TEST-SECRET";
    CHECK(pf_transport_redact(trunc, strlen(trunc), s, strlen(s)) == 1);
    CHECK(strncmp(trunc, "**************", 14) == 0);
    CHECK(strstr(trunc, s) == NULL);
    return 0;
}
int main(int argc, char **argv) {
    (void)argv;
    if (argc > 2)
        return 2;
    int (*tests[])(void) = {scenario_policy,
                            scenario_trust_auth_success,
                            scenario_retry_timeout_cancel,
                            scenario_retry_cap_and_cancel_pending,
                            scenario_pairing,
                            scenario_bounds,
                            scenario_callback_domains_and_reentry,
                            scenario_reentry_sites,
                            scenario_bound_edges,
                            scenario_grant_bounds,
                            scenario_matrix_random,
                            scenario_open_deadline,
                            scenario_retry_authorization,
                            scenario_credential_lookup_deadline,
                            scenario_authorization_callback_deadlines,
                            scenario_backoff_after_poll,
                            scenario_deadline_overflow,
                            scenario_adversarial_bounds,
                            scenario_close_failure_paths,
                            scenario_close_failure_matrix,
                            scenario_retry_request_fidelity,
                            scenario_grant_prefixes,
                            scenario_redaction_edges,
                            scenario_denial_precedes_expiry,
                            scenario_rejected_submit_unchanged,
                            scenario_trust_auth_after_retry,
                            scenario_pairing_rejection,
                            scenario_explicit_close_failure,
                            scenario_redaction};
    const char *names[] = {"policy",
                           "trust/auth/success",
                           "retry/timeout/cancel",
                           "retry cap and retry-wait cancel",
                           "pairing",
                           "bounds",
                           "callback domains/reentry",
                           "reentry per callback",
                           "bound N/N+1",
                           "grant table bounds",
                           "state matrix/random",
                           "deadline after open",
                           "retry authorization revalidation",
                           "deadline before first credential lookup",
                           "initial/retry authorization callback deadlines",
                           "backoff after disconnect callback",
                           "deadline saturation",
                           "adversarial request bounds",
                           "close failure terminal paths",
                           "close failure result matrix",
                           "retry request fidelity",
                           "exact grant prefixes",
                           "redaction boundaries",
                           "denial beats simultaneous expiry",
                           "rejected submit preserves coordinator bytes",
                           "trust/auth failure after retry",
                           "explicit pairing rejection",
                           "explicit close failure",
                           "redaction"};
    for (size_t i = 0; i < sizeof tests / sizeof tests[0]; i++)
        if (tests[i]()) {
            fprintf(stderr, "scenario %s failed\n", names[i]);
            return 1;
        }
    printf("transport-test: 0 failures, %u assertions, %zu scenarios\n", assertions,
           sizeof tests / sizeof tests[0]);
    return 0;
}
