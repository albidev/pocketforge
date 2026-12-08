#include "launcher_apps.h"
#include "pf_text.h"
#include "pf_widgets.h"
#include <stdio.h>
#include <string.h>

/* PFA1 validates the state, reason and bit domain before a view is attached. */
static const char *const states[] = {
    "OK", "DISABLED", "INCOMPATIBLE", "INVALID", "ID MISMATCH", "DUPLICATE"
};
static const char *const reasons[] = {
    "MANIFEST VALID", "DISABLED BY MARKER", "INCOMPATIBLE ABI", "NEWER RUNTIME REQUIRED",
    "CANNOT READ MANIFEST", "MANIFEST TOO LARGE", "INVALID UTF-8", "DUPLICATE JSON KEY",
    "INVALID JSON", "WRONG FIELD TYPE", "REQUIRED FIELD MISSING", "UNKNOWN FIELD",
    "UNSUPPORTED MANIFEST VERSION", "INVALID APP ID", "INVALID VERSION", "LIMIT EXCEEDED",
    "UNSAFE PATH", "UNKNOWN REQUIRED CAPABILITY", "DIRECTORY AND ID DIFFER", "DUPLICATE APP ID"
};
static const char *const capabilities[] = {
    "display", "input", "audio", "storage.app_data", "storage.readonly", "power.battery",
    "power.backlight", "usb.host", "network.client"
};
static const char launch_reason[] = "APP LAUNCH NOT IMPLEMENTED";

void pf_apps_normalize(pf_launcher *s)
{
    if (s->opened == PF_SCREEN_APP_DETAILS) {
        pf_registry_entry row;
        s->app_directory[sizeof s->app_directory - 1] = 0;
        if (pf_registry_get(&s->registry, s->app_index, &row) &&
            !strcmp(row.directory, s->app_directory)) {
            return;
        }
        for (uint32_t i = 0; i < s->registry.count; ++i) {
            pf_registry_get(&s->registry, i, &row);
            if (!strcmp(row.directory, s->app_directory)) {
                s->app_index = i;
                return;
            }
        }
        s->opened = 1;
        s->app_index = 0;
    }
    if (s->app_index >= s->registry.count) {
        s->app_index = s->registry.count ? s->registry.count - 1 : 0;
    }
}

void pf_launcher_set_registry(pf_launcher *s, pf_apps_status status, const pf_registry *view)
{
    if (!s) {
        return;
    }
    if ((unsigned)status > PF_APPS_VERSION ||
        (status == PF_APPS_READY && (!view || !view->data))) {
        status = PF_APPS_INVALID;
    }
    s->apps_status = status;
    s->registry = status == PF_APPS_READY ? *view : (pf_registry){0};
    if (s->selected == PF_MODE_APPLICATIONS) {
        pf_apps_normalize(s);
    }
}

void pf_apps_input(pf_launcher *s, pf_action action)
{
    if (action == PF_BACK) {
        s->opened = s->opened == PF_SCREEN_APP_DETAILS ? 1 : 0;
        return;
    }
    if (s->opened == PF_SCREEN_APP_DETAILS || !s->registry.count) {
        return;
    }
    if (action == PF_ACCEPT) {
        pf_registry_entry row;
        pf_registry_get(&s->registry, s->app_index, &row);
        strcpy(s->app_directory, row.directory);
        s->opened = PF_SCREEN_APP_DETAILS;
    } else if (action == PF_PAGE_PREV || action == PF_LEFT ||
               action == PF_PAGE_NEXT || action == PF_RIGHT) {
        int direction = action == PF_PAGE_PREV || action == PF_LEFT ? -1 : 1;
        s->app_index = pf_list_page_move(s->app_index, s->registry.count, direction);
    } else {
        pf_list_move(&s->app_index, s->registry.count, action);
    }
}

static const char *app_title(const pf_registry_entry *row)
{
    return row->state == PF_APP_INVALID ? row->directory : row->name;
}

static void field(pf_surface *s, int y, const char *label, const char *value)
{
    pf_text_draw(s, 34, y, label, 2, PF_COLOR_MUTED);
    pf_text_draw_fit(s, 180, y, *value ? value : "UNKNOWN", 2, PF_COLOR_TEXT, 35);
}

static void draw_details(pf_surface *s, const pf_registry_entry *row)
{
    pf_text_draw_fit(s, PF_MARGIN, PF_LIST_TITLE_Y, app_title(row), 3, PF_COLOR_APPLICATIONS, 32);
    field(s, 114, "ID", row->id);
    field(s, 142, "VERSION", row->version);
    field(s, 170, "ENTRYPOINT", row->entrypoint);
    field(s, 198, "STATE", states[row->state]);
    pf_text_draw(s, 34, 225, reasons[row->reason], 2, PF_COLOR_MUTED);
    pf_text_draw(s, 34, 257, "REQUIRED CAPABILITIES", 2, PF_COLOR_MUTED);
    unsigned slot = 0;
    for (unsigned bit = 0; bit < sizeof capabilities / sizeof *capabilities; ++bit) {
        if (row->required & (1u << bit)) {
            int x = PF_MARGIN + (int)(slot % 3) * 200;
            int y = 281 + (int)(slot / 3) * 26;
            pf_text_draw(s, x, y, capabilities[bit], 2, PF_COLOR_TEXT);
            ++slot;
        }
    }
    if (!slot) {
        const char *text = row->state == PF_APP_INVALID ? "UNKNOWN" : "NONE";
        pf_text_draw(s, PF_MARGIN, 281, text, 2, PF_COLOR_TEXT);
    }
    int y = pf_list_row(s, 6, 1);
    pf_text_draw(s, 34, y + 10, "LAUNCH", 2, PF_COLOR_MUTED);
    pf_text_draw_right(s, 604, y + 14, launch_reason, 1, PF_COLOR_MUTED);
    pf_footer(s, "LAUNCH", 0, PF_COLOR_APPLICATIONS, launch_reason);
}

void pf_apps_draw(pf_surface *s, const pf_launcher *st)
{
    pf_registry_entry row;
    if (st->opened == PF_SCREEN_APP_DETAILS) {
        pf_registry_get(&st->registry, st->app_index, &row);
        draw_details(s, &row);
        return;
    }
    pf_text_draw(s, PF_MARGIN, PF_LIST_TITLE_Y, "APPLICATIONS", 3, PF_COLOR_APPLICATIONS);
    if (st->apps_status != PF_APPS_READY) {
        const char *message = st->apps_status == PF_APPS_VERSION ? "UNSUPPORTED APP INDEX VERSION" :
            st->apps_status == PF_APPS_UNAVAILABLE ? "APP INDEX UNAVAILABLE" : "INVALID APP INDEX";
        pf_text_draw(s, 34, 144, message, 2, PF_COLOR_TEXT);
        pf_footer(s, "DETAILS", 0, PF_COLOR_APPLICATIONS, message);
        return;
    }
    uint32_t count = st->registry.count;
    char total[24];
    snprintf(total, sizeof total, "%lu APPS", (unsigned long)count);
    pf_text_draw_right(s, 604, 88, total, 2, PF_COLOR_MUTED);
    uint32_t start = pf_list_page_start(st->app_index);
    for (uint32_t i = start; i < count && i - start < PF_LIST_PAGE_ROWS; ++i) {
        pf_registry_get(&st->registry, i, &row);
        int focused = i == st->app_index;
        int y = pf_list_row(s, i - start, focused);
        if (focused) {
            pf_rect(s, 26, y + 6, 3, PF_LIST_ROW_H - 12, PF_COLOR_APPLICATIONS);
        }
        pf_text_draw_fit(s, 34, y + 10, app_title(&row), 2, PF_COLOR_TEXT, 34);
        pf_text_draw_right(s, 604, y + 10, states[row.state], 2, PF_COLOR_MUTED);
    }
    if (!count) {
        pf_text_draw(s, 34, 144, "NO APPLICATIONS", 2, PF_COLOR_TEXT);
    }
    pf_list_hint_text(s, st->app_index, count, NULL, count ? "L1 R1 PAGE  B BACK" : "B BACK");
    pf_list_indicator_accent(s, st->app_index, count, PF_COLOR_APPLICATIONS);
    pf_footer(s, "DETAILS", count != 0, PF_COLOR_APPLICATIONS, count ? NULL : "NO APPLICATIONS");
}
