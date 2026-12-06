# Transport and trust boundary — Q16 review draft

Status: **Q16 review draft**. This is a host-testable policy/state-machine contract, not a network implementation. Gaming, the launcher, and local apps remain usable without it. The C core has no socket, DNS, HTTP, TLS, thread, or platform dependency; the injected adapter owns I/O. There are no live credentials or real network tests.

## Purpose and non-goals

Q16 specifies bounded provider-neutral requests, an injected transport seam and monotonic clock, authorization, retries, cancellation, pairing, offline outcomes, and diagnostic redaction. It does not select a provider, TLS library, network manager, credential vault, device transport, service protocol, or UI. A manifest's `network.client` declaration is not permission. Capability grant and credential availability are independently checked before any adapter call.

The slice does not implement DNS or sockets. A mock adapter is the only test server. No test or SDK path may use network access. No real credentials are provided or persisted.

## Bounded request model

`pf_transport_request` carries counted byte strings and a borrowed body/header array. Lengths exclude terminators. Every text value is non-empty, has no embedded NUL, and must be valid in the caller's representation; the adapter is responsible for protocol-specific encoding validation. All request fields and their pointed-to memory are borrowed, not copied. Keep the request and all pointed-to strings, header entries/strings, and body alive and unchanged from successful submission until the request reaches `TERMINAL` or `pf_transport_close` returns, whichever ends the active request first.

The coordinator stores the request struct by value but retains its pointers. During `pf_transport_submit`, validation reads the text bytes and header entries, grant lookup reads `app_id`, credential lookup may read the handle, and the initial adapter `submit` may read the full request. Each retry resubmits those same pointers. A normal poll uses the adapter response; a poll in `RETRY_WAIT` calls adapter `submit` again. Cancellation passes only adapter context to `cancel`; close passes only adapter context to `close`, and neither dereferences the stored request. After terminal completion, no later poll/cancel/close path dereferences request fields; close returns only after its synchronous callback. A submission resolved immediately as offline, denied, invalid, or zero-timeout does not create an accepted active request.

The request struct contains only an opaque credential handle, never secret bytes. A response body is adapter-owned and limited to 1024 bytes; Q16 exposes no response-body storage or logging API.

| Field | Maximum | N accepted | N+1 |
|---|---:|---|---|
| service ID | 63 bytes | accept | reject |
| app ID | 63 bytes | accept | reject |
| method | 8 bytes | accept | reject |
| absolute path | 255 bytes | accept; must start `/` | reject |
| header count | 8 | accept | reject |
| header name | 63 bytes | accept | reject |
| header value | 255 bytes | accept | reject |
| body | 1024 bytes | accept | reject |
| credential handle | 63 bytes | accept | reject |
| pairing code | 16 bytes | accept | reject |
| capability identifier | 63 bytes | accept | reject |
| stored app/capability grants | 8 | accept | reject new grant |

A zero-length body is valid. Header names/values, methods, service IDs and paths are passed through as supplied; no implicit canonicalization or redirect policy is defined. Length arithmetic is checked before access. The caller may pass a null pointer only for an empty body or zero headers.

## Adapter and clock interface

The adapter vtable is injected (`open`, `submit`, `poll`, `cancel`, `close`). All callbacks are synchronous and must return promptly; a callback that blocks defeats the deadline guarantee. No core-owned threads are created. `open`, `submit`, and `close` accept exactly integer 0 as success; every other `int`, including negative and extreme values, is failure. `poll` returns exactly one declared `pf_transport_poll_result`; unknown enum values fail closed. `cancel` has no return value. The injected credential-store lookup returns exactly 1 for an available opaque handle, 0 for absent, and any other integer is invalid/denied. A nonzero `close` is terminal `ERR_ADAPTER`: a primary trust/auth/timeout/cancel result is preserved, while an otherwise successful result is changed to `FAILED`. The close attempt is still recorded exactly once. The core never asks for or receives secret bytes.

The injected clock is monotonic milliseconds; wall clock is not consulted. The request's nonzero timeout starts at submission with a clock read before any callback, including credential lookup, and has a saturating `uint64_t` deadline. After every callback that precedes a submit (initial credential lookup, open, and per-submit authorization/credential recheck), the coordinator reads the clock again. A denial returned by an authorization/credential check is handled before interpreting that following clock sample: it yields `AUTH_FAILED`, even if the sample is at or beyond the deadline. If authorization succeeds, an expired sample yields `TIMEOUT` and closes once rather than submitting. The post-open check also prevents work after an open that consumed the remaining budget. Deadline is checked before every poll and retry eligibility check. At or after the deadline, no further submit/poll occurs. A zero timeout means deadline is immediate at submission: it returns `TIMEOUT` without opening the adapter or sending a request (there is no unbounded request mode).

Operation precedence is explicit: (1) argument, state, and re-entrancy rejections happen before coordinator mutation; (2) an authorization denial observed during a grant/credential check takes precedence over expiry in the immediately following clock sample and produces `AUTH_FAILED`; (3) otherwise, an expired deadline produces `TIMEOUT`; (4) adapter operation errors produce `ERR_ADAPTER`. A close failure always returns `ERR_ADAPTER` while retaining the primary terminal result, except that a failed close after `SUCCESS` changes that result to `FAILED`.

Every callback is a re-entrancy boundary. Calls to public transport operations made from any adapter, credential-store, or clock callback return `ERR_REENTRANT` before mutation. The caller serializes access; this is not a thread-safe API. `init` is construction and must not be called on a live coordinator.

## Lifecycle, cancellation, and cleanup

States are explicit: `IDLE`, `OPEN`, `WAITING`, `RETRY_WAIT`, `TERMINAL`. One request occupies a coordinator at a time; terminal state may be reused by a later submission. A disabled client, explicit offline indication, absent/invalid adapter, or absent clock resolves immediately to `OFFLINE` without calling or waiting on an adapter. Gaming and launcher code must not depend on transport availability.

A successful open is paired with exactly one close attempt on every terminal path, regardless of submit, poll, timeout, trust, auth, cancellation, or disconnect outcome. Cancellation is idempotent in effect and accepted from each non-terminal state; the first cancellation calls adapter cancel at most once if open succeeded, closes once, and sets `CANCELLED`. Calls after terminal/idle do not invoke callbacks. Synchronous `open` and `submit` are a single call, so external callers can cancel between them only if a future asynchronous adapter API introduces such a yield point. A failed close always returns `ERR_ADAPTER` while preserving the primary terminal result; only a close failure after primary success changes the result to `FAILED`.

## Results and retry policy

| Adapter poll outcome | Core result | Retry |
|---|---|---|
| `PENDING` | remain waiting | no |
| `SUCCESS` | `SUCCESS` | no |
| `DISCONNECTED` | retry wait or `RETRIES_EXHAUSTED` | yes, at most 3 retries (4 total submits) |
| `TRUST_FAILED` | `TRUST_FAILED` | never |
| `AUTH_FAILED` | `AUTH_FAILED` | never |
| `FAILED` | `FAILED` | never |
| unknown value / invalid response bound | `FAILED` + adapter error | never |

A trust/certificate validation failure is terminal and non-retryable. It must never be downgraded to plaintext, treated as a successful response, or retried. The core trusts the adapter's outcome; the mock tests force `TRUST_FAILED` and require that the core not report success. The adapter owns TLS and certificate validation.

Retry is deterministic, no jitter: after the disconnect poll callback returns, the coordinator samples the clock and schedules delays of 250, 500, and 1000 ms, capped at 2000 ms. Thus callback time does not consume the promised backoff. `retry_at` addition saturates at `UINT64_MAX`. No submit occurs before its `retry_at`. A retry also must fit before the request deadline. Auth, trust, generic failures, timeout, cancellation, and invalid callback values are not retryable. The request's bytes and opaque handle remain unchanged over retries.

## Credential and diagnostic handling

A credential handle is an opaque reference only. The injected store may answer availability but never provides secret bytes to the coordinator. Secret bytes must never be copied into request/result structs, callback error strings, diagnostics, logs, packages, or tests. Error/result values are enums, not provider error text. The adapter and caller must redact any diagnostic buffer before emission.

`pf_transport_redact` is a bounded in-place utility. It accepts a secret of 1 through `PF_TRANSPORT_CREDENTIAL_MAX` bytes, preserves the diagnostic buffer length, and masks each matched byte with `*`. Matches are found left-to-right and are non-overlapping: after masking a match, scanning resumes after that span. It returns the number of replacements; an empty or oversized secret returns 0. Buffer and secret may alias; the secret bytes are snapshotted before mutation. The caller must assemble diagnostic fragments before redaction so a secret split across source chunks is not missed. Truncated output is derived only after redaction; never redact a truncated view of a larger unredacted buffer. Q16 tests use only a clearly synthetic `PF-TEST-SECRET`; the test program must not print it.

## Capabilities, grants, pairing, and inbound access

`network.client` means permission to request outbound network access. Before every adapter `submit`—the initial request and each retry—the coordinator requires an explicit grant keyed by the exact `(app ID, capability)` byte strings and a fresh successful credential-availability check when a handle is present. If either check fails between attempts, the request terminates as `AUTH_FAILED`, closes once, and `pf_transport_poll` returns `ERR_DENIED` (or `ERR_ADAPTER` if close itself fails). Grants default-deny and are explicit/revocable. Manifest declarations do not create grants. Unknown capability names do not authorize any operation.

Pairing states are `UNPAIRED`, `PENDING(code, expiry)`, `PAIRED`, and `REVOKED`. `pair_begin` creates a pending code with an expiry from the injected monotonic clock; it never pairs automatically. Only an explicit user-confirmation input can accept; rejection revokes. Expired confirmation fails closed. Revocation disables inbound access. Pairing is a policy model only; code display, code entropy, peer identity/key exchange, persistence, and authenticated channel binding remain open.

Remote/inbound access (including Developer shell or remote agents) is disabled by default. Enabling requires paired state, an explicit enable request, and an independently granted peer policy. Developer and Connected consumers must share this policy; Q16 has no remote listener or shell. A successful model-level enable is not an exposed service.

## Status/error table

| Code | Meaning |
|---|---|
| `OK` | Operation accepted; inspect result/state for completion |
| `ERR_ARGUMENT` | Null, malformed, out-of-bound, invalid state/value |
| `ERR_BUSY` | Active request or grant table full |
| `ERR_REENTRANT` | Call made from an injected callback; state unchanged |
| `ERR_DENIED` | Capability, credential availability, retry authorization revocation, pairing, or inbound policy denied |
| `ERR_ADAPTER` | Invalid adapter callback return or adapter operation failure |

Terminal results: `SUCCESS`, `OFFLINE`, `TIMEOUT`, `CANCELLED`, `TRUST_FAILED`, `AUTH_FAILED`, `FAILED`, and `RETRIES_EXHAUSTED`. Result codes carry no secret/provider strings.

## Pre-1.0 ABI and evidence

Enum values are explicit and must not be reused, but the exposed struct and vtable layout is not ABI-stable before 1.0. A stable release may opaque-wrap/version these types. Host tests and QEMU tests establish state-machine behavior only; neither proves physical device support.

## Explicitly undecided / open

- TLS library, root-store provisioning, hostname policy, certificate rotation/pinning, and concrete adapter implementation.
- Credential storage location and encryption. `STORAGE.md` defines no credential root; this contract adds an injected opaque-handle interface only and deliberately does not amend that storage contract.
- Real network manager and connection state (C03), provider/service API, redirect policy, DNS, and real HTTPS (C04).
- Physical device transports and capability discovery (C01/C02). HC1600 Wi-Fi, Bluetooth, and Ethernet remain **unverified**; USB is host mode in static findings; no SSH server was identified. No device connectivity is claimed.
- Pair code generation/display, peer identity, key exchange, persistent pairing, and inbound listener security.
- Foreground/suspend policy and polling pause behavior (Q18), UI, and runtime integration.
- Whether callback duration can be bounded on the eventual platform. The clock cannot preempt synchronous adapter code.

The W08 and C04 parents remain open. No UI, launcher, real network, credential provisioning, firmware, device, NOR, or physical validation is part of Q16.
