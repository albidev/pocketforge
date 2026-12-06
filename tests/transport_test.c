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
    return m->open_rc;
}
static int sub(void *p, const pf_transport_request *r) {
    mock *m = p;
    (void)r;
    guard(m, 3);
    m->submits++;
    return m->submit_rc;
}
static pf_transport_poll_result pol(void *p, pf_transport_response *r) {
    mock *m = p;
    guard(m, 4);
    polls++;
    r->outcome = m->outcome;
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
    (void)h;
    (void)n;
    return m->cred_rc;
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
    memset(service, 's', PF_TRANSPORT_SERVICE_MAX);
    memset(appbuf, 'a', PF_TRANSPORT_APP_MAX);
    memset(methodbuf, 'M', PF_TRANSPORT_METHOD_MAX);
    memset(pathbuf, '/', PF_TRANSPORT_PATH_MAX);
    memset(cred_buf, 'c', PF_TRANSPORT_CREDENTIAL_MAX);
    for (size_t i = 0; i < PF_TRANSPORT_HEADERS_MAX; i++) {
        names[i][PF_TRANSPORT_HEADER_NAME_MAX] = '\0';
        values[i][PF_TRANSPORT_HEADER_VALUE_MAX] = '\0';
        h[i] = (pf_transport_header){names[i], PF_TRANSPORT_HEADER_NAME_MAX, values[i],
                                     PF_TRANSPORT_HEADER_VALUE_MAX};
    }
    service[PF_TRANSPORT_SERVICE_MAX] = '\0';
    appbuf[PF_TRANSPORT_APP_MAX] = '\0';
    methodbuf[PF_TRANSPORT_METHOD_MAX] = '\0';
    pathbuf[0] = '/';
    pathbuf[PF_TRANSPORT_PATH_MAX] = '\0';
    cred_buf[PF_TRANSPORT_CREDENTIAL_MAX] = '\0';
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
    CHECK(strncmp(trunc, "[REDA", 5) == 0);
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
                           "redaction"};
    for (size_t i = 0; i < sizeof tests / sizeof tests[0]; i++)
        if (tests[i]()) {
            fprintf(stderr, "scenario %s failed\n", names[i]);
            return 1;
        }
    printf("transport-test: 0 failures, %u assertions, 12 scenarios\n", assertions);
    return 0;
}
