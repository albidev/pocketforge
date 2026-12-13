/* Q30c game session: launch validation, save preparation and lifecycle orchestration.
 * Portable C11; all I/O goes through pf_game_host (docs/contracts/GAMING_RUNTIME.md). */
#include "pf_game_session.h"
#include "pf_storage.h"
#include "pf_process.h"
#include "storage_internal.h"
#include <string.h>

void pf_game_session_init(pf_game_session *session, const pf_emu_registry *registry,
                          const pf_game_host *host, pf_runtime_clock clock,
                          void *clock_context)
{
    if (!session) {
        return;
    }
    memset(session, 0, sizeof *session);
    session->registry = registry;
    if (host) {
        session->host = *host;
    }
    session->clock = clock;
    session->clock_context = clock_context;
    session->report.save_after_status = -1;
    session->state = PF_GAME_IDLE;
}

static int host_valid(const pf_game_session *s)
{
    return s->registry && s->clock && s->host.rom && s->host.save_assess &&
           s->host.save_prepare && s->host.bind_runtime;
}

static int valid_absolute(pf_emulator_span root, size_t limit)
{
    return root.data && root.length && root.length <= limit && root.data[0] == '/' &&
           (root.length == 1 || pf_storage_valid_relative(root.data + 1, root.length - 1));
}

static void reset_report(pf_game_session *s)
{
    memset(&s->report, 0, sizeof s->report);
    s->report.save_after_status = -1;
    memset(&s->plan, 0, sizeof s->plan);
    memset(&s->request, 0, sizeof s->request);
    memset(s->envp, 0, sizeof s->envp);
    s->save_env[0] = '\0';
    s->save_path[0] = '\0';
    s->save_root[0] = '\0';
    s->save_relative = 0;
    s->save_enabled = 0;
    s->resources = 0;
}

static pf_game_status finish(pf_game_session *s, pf_game_status status)
{
    s->report.status = status;
    s->state = PF_GAME_FINISHED;
    return status;
}

static pf_game_status check_request(pf_game_session *s, const pf_game_request *r)
{
    if (!r || !r->game_id || !valid_absolute(r->rom_root, PF_EMULATOR_MAX_ROOT) ||
        !pf_storage_valid_relative(r->relative.data, r->relative.length) ||
        (r->save_mode != PF_GAME_SAVE_REQUIRED && r->save_mode != PF_GAME_SAVE_NONE) ||
        (r->save_mode == PF_GAME_SAVE_REQUIRED &&
         !valid_absolute(r->save_root, PF_SAVE_MAX_ROOT))) {
        return PF_GAME_INVALID_REQUEST;
    }
    const char *root_id = r->rom_root_id ? r->rom_root_id : "main";
    char expected[PF_GS_MAX_GAME_ID + 1u];
    if (pf_storage_game_id(root_id, r->system, r->relative.data, r->relative.length, expected,
                           sizeof expected) != PF_STORAGE_OK) {
        return PF_GAME_INVALID_REQUEST;
    }
    size_t length = 0;
    while (length <= PF_GS_MAX_GAME_ID && r->game_id[length] != '\0') {
        length++;
    }
    if (length > PF_GS_MAX_GAME_ID || strcmp(expected, r->game_id) != 0) {
        return PF_GAME_ID_MISMATCH;
    }
    memcpy(s->game_id, expected, strlen(expected) + 1u);
    memcpy(s->rom_root, r->rom_root.data, r->rom_root.length);
    s->rom_root[r->rom_root.length] = '\0';
    s->timeout_ms = r->timeout_ms ? r->timeout_ms : PF_GAME_DEFAULT_TIMEOUT_MS;
    return PF_GAME_OK;
}

static pf_game_status select_and_plan(pf_game_session *s, const pf_game_request *r)
{
    pf_emu_selection selection;
    s->report.selection = pf_emu_select(s->registry, r->system, r->relative, r->emulator_id,
                                        &selection);
    const pf_emu_record *shown = selection.record ? selection.record : selection.blocker;
    if (shown) {
        s->report.emulator_state = shown->state;
        memcpy(s->report.emulator_id, shown->id, strlen(shown->id) + 1u);
    }
    if (s->report.selection != PF_EMU_OK) {
        return s->report.selection == PF_EMU_INVALID ? PF_GAME_INVALID_REQUEST
                                                     : PF_GAME_NO_EMULATOR;
    }
    s->resources = selection.record->resources;
    const char *root = s->registry->emulator_root;
    s->report.plan = pf_emulator_build_entry(selection.record->entry,
                                             (pf_emulator_span){root, strlen(root)},
                                             r->rom_root, r->relative, &s->plan);
    if (s->report.plan != PF_EMULATOR_OK) {
        return PF_GAME_PLAN;
    }
    s->request.executable = s->plan.argv[0];
    s->request.cwd = s->plan.cwd;
    s->request.argv = s->plan.argv;
    s->request.envp = s->envp;
    return PF_GAME_OK;
}

static pf_game_status validate_plan(pf_game_session *s, const pf_game_request *r)
{
    size_t argc = 0;
    while (argc < PF_PROCESS_VECTOR_MAX && s->plan.argv[argc]) {
        if (strlen(s->plan.argv[argc]) > PF_PROCESS_STRING_MAX) {
            s->report.plan = PF_EMULATOR_LIMIT;
            return PF_GAME_PLAN;
        }
        argc++;
    }
    if (argc != s->plan.argc || argc > PF_EMULATOR_MAX_ARGC ||
        argc > PF_PROCESS_VECTOR_MAX) {
        s->report.plan = PF_EMULATOR_LIMIT;
        return PF_GAME_PLAN;
    }
    if (strlen(s->plan.cwd) > PF_PROCESS_STRING_MAX || strlen("LANG=C") > PF_PROCESS_STRING_MAX) {
        s->report.plan = PF_EMULATOR_LIMIT;
        return PF_GAME_PLAN;
    }
    if (r->save_mode == PF_GAME_SAVE_REQUIRED) {
        s->report.save = pf_save_path(r->save_root.data, r->save_root.length, r->rom_root_id,
                                      r->system, r->relative.data, r->relative.length,
                                      s->save_path, sizeof s->save_path, &s->save_relative);
        if (s->report.save != PF_SAVE_OK) {
            return PF_GAME_OK;
        }
        size_t save_env_length = sizeof PF_GAME_SAVE_ENV - 1u + strlen(s->save_path);
        if (save_env_length > PF_PROCESS_STRING_MAX) {
            s->report.plan = PF_EMULATOR_LIMIT;
            return PF_GAME_PLAN;
        }
    }
    s->report.plan = PF_EMULATOR_OK;
    return PF_GAME_OK;
}

static pf_game_status prepare_saves(pf_game_session *s, const pf_game_request *r)
{
    memcpy(s->lang_env, "LANG=C", sizeof "LANG=C");
    s->envp[0] = s->lang_env;
    if (r->save_mode == PF_GAME_SAVE_NONE) {
        return PF_GAME_OK;
    }
    if (s->report.save != PF_SAVE_OK) {
        return PF_GAME_SAVE;
    }
    memcpy(s->save_root, r->save_root.data, r->save_root.length);
    s->save_root[r->save_root.length] = '\0';
    const char *relative = s->save_path + s->save_relative;
    s->in_host = 1;
    s->report.save = s->host.save_assess(s->host.context, s->save_root, relative,
                                         &s->report.save_before, &s->report.inventory_before);
    if (s->report.save == PF_SAVE_OK) {
        s->report.save = s->host.save_prepare(s->host.context, s->save_root, relative,
                                              &s->report.save_directories_created);
    }
    s->in_host = 0;
    if (s->report.save != PF_SAVE_OK) {
        return PF_GAME_SAVE;
    }
    size_t prefix = sizeof PF_GAME_SAVE_ENV - 1u;
    memcpy(s->save_env, PF_GAME_SAVE_ENV, prefix);
    memcpy(s->save_env + prefix, s->save_path, strlen(s->save_path) + 1u);
    s->envp[1] = s->save_env;
    s->save_enabled = 1;
    return PF_GAME_OK;
}

pf_game_status pf_game_prepare(pf_game_session *s, const pf_game_request *r)
{
    if (!s) {
        return PF_GAME_INVALID_REQUEST;
    }
    if (s->in_host || s->runtime.in_callback) {
        return PF_GAME_REENTRANT;
    }
    if (s->state != PF_GAME_IDLE && s->state != PF_GAME_FINISHED) {
        return PF_GAME_BUSY;
    }
    reset_report(s);
    if (!host_valid(s)) {
        return finish(s, PF_GAME_INVALID_REQUEST);
    }
    pf_game_status status = check_request(s, r);
    if (status == PF_GAME_OK) {
        status = select_and_plan(s, r);
    }
    if (status == PF_GAME_OK) {
        status = validate_plan(s, r);
    }
    if (status == PF_GAME_OK) {
        s->in_host = 1;
        s->report.rom = s->host.rom(s->host.context, s->rom_root, r->relative);
        s->in_host = 0;
        if (s->report.rom != PF_EMU_PROBE_REGULAR) {
            status = PF_GAME_ROM_MISSING;
        }
    }
    if (status == PF_GAME_OK) {
        status = prepare_saves(s, r);
    }
    if (status != PF_GAME_OK) {
        return finish(s, status);
    }
    s->state = PF_GAME_READY;
    return PF_GAME_OK;
}

static pf_game_status outcome(const pf_runtime *runtime, pf_runtime_status status)
{
    switch (runtime->last_result) {
    case PF_RUNTIME_RESULT_EXITED:
        return status == PF_RUNTIME_OK ? PF_GAME_EXITED : PF_GAME_FAILED;
    case PF_RUNTIME_RESULT_FAILED:
        return runtime->adapter_started ? PF_GAME_FAILED : PF_GAME_LAUNCH;
    case PF_RUNTIME_RESULT_CRASHED:
        return PF_GAME_CRASHED;
    case PF_RUNTIME_RESULT_TIMEOUT:
        return PF_GAME_TIMEOUT;
    case PF_RUNTIME_RESULT_CANCELLED:
        return PF_GAME_CANCELLED;
    case PF_RUNTIME_RESULT_RELEASE_FAILED:
        return PF_GAME_RELEASE_FAILED;
    default:
        return PF_GAME_LAUNCH;
    }
}

/* Called once the coordinator is IDLE with the launcher restored. */
static pf_game_status complete(pf_game_session *s, pf_runtime_status status)
{
    s->report.runtime_status = status;
    s->report.runtime_result = s->runtime.last_result;
    if (s->save_enabled) {
        s->in_host = 1;
        pf_save_status after = s->host.save_assess(s->host.context, s->save_root,
                                                   s->save_path + s->save_relative,
                                                   &s->report.save_after,
                                                   &s->report.inventory_after);
        s->in_host = 0;
        s->report.save_after_status = (int)after;
        const pf_save_inventory *before = &s->report.inventory_before;
        const pf_save_inventory *now = &s->report.inventory_after;
        s->report.save_shrunk = after != PF_SAVE_OK || now->files < before->files ||
                                now->bytes < before->bytes;
    }
    return finish(s, outcome(&s->runtime, status));
}

static int coordinator_done(const pf_runtime *runtime)
{
    return runtime->state == PF_RUNTIME_IDLE && runtime->launcher_restored;
}

pf_game_status pf_game_start(pf_game_session *s)
{
    if (!s) {
        return PF_GAME_INVALID_REQUEST;
    }
    if (s->in_host || s->runtime.in_callback) {
        return PF_GAME_REENTRANT;
    }
    if (s->state != PF_GAME_READY) {
        return PF_GAME_BUSY;
    }
    s->in_host = 1;
    s->host.bind_runtime(s->host.context, &s->runtime, &s->request, s->clock,
                         s->clock_context, s->timeout_ms);
    s->in_host = 0;
    pf_runtime_status status = pf_runtime_launch(&s->runtime, s->resources);
    s->state = PF_GAME_RUNNING;
    if (status != PF_RUNTIME_OK) {
        s->report.runtime_status = status;
        s->report.runtime_result = PF_RUNTIME_RESULT_NONE;
        return finish(s, PF_GAME_LAUNCH);
    }
    status = pf_runtime_step(&s->runtime);
    if (coordinator_done(&s->runtime)) {
        return complete(s, status);
    }
    return PF_GAME_OK;
}

pf_game_status pf_game_step(pf_game_session *s)
{
    if (!s) {
        return PF_GAME_INVALID_REQUEST;
    }
    if (s->in_host || s->runtime.in_callback) {
        return PF_GAME_REENTRANT;
    }
    if (s->state != PF_GAME_RUNNING) {
        return s->state == PF_GAME_FINISHED ? s->report.status : PF_GAME_BUSY;
    }
    pf_runtime_status status = pf_runtime_step(&s->runtime);
    if (coordinator_done(&s->runtime)) {
        return complete(s, status);
    }
    return PF_GAME_OK;
}

pf_game_status pf_game_cancel(pf_game_session *s)
{
    if (!s) {
        return PF_GAME_INVALID_REQUEST;
    }
    if (s->in_host || s->runtime.in_callback) {
        return PF_GAME_REENTRANT;
    }
    if (s->state == PF_GAME_READY) {
        s->report.runtime_result = PF_RUNTIME_RESULT_CANCELLED;
        s->report.runtime_status = PF_RUNTIME_ERR_CANCELLED;
        return finish(s, PF_GAME_CANCELLED);
    }
    if (s->state != PF_GAME_RUNNING) {
        return PF_GAME_BUSY;
    }
    return complete(s, pf_runtime_cancel(&s->runtime));
}

const char *pf_game_status_name(pf_game_status status)
{
    static const char *const names[PF_GAME_STATUS_COUNT] = {
        "OK", "INVALID_REQUEST", "ID_MISMATCH", "NO_EMULATOR", "PLAN", "ROM_MISSING", "SAVE",
        "BUSY", "REENTRANT", "LAUNCH", "EXITED", "FAILED", "CRASHED", "TIMEOUT", "CANCELLED",
        "RELEASE_FAILED"
    };
    return (unsigned)status < PF_GAME_STATUS_COUNT ? names[status] : "INVALID";
}

const char *pf_game_state_name(pf_game_state state)
{
    static const char *const names[] = {"IDLE", "READY", "RUNNING", "FINISHED"};
    return (unsigned)state < 4u ? names[state] : "INVALID";
}
