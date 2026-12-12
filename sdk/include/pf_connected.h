#ifndef PF_CONNECTED_H
#define PF_CONNECTED_H
#include <stdint.h>
#include "pf_graphics.h"
#include "pf_input.h"
#include "pf_keyboard.h"
typedef enum { PF_CONN_UNKNOWN, PF_CONN_DOWN, PF_CONN_UP } pf_conn_state;
typedef struct { pf_conn_state gateway, tailnet, endpoint, service; } pf_connected;
#define PF_CONNECTED_AP_MAX 12u
typedef struct { char ssid[33]; int rssi; unsigned auth; } pf_connected_ap;
typedef enum { PF_USB_UNTESTED, PF_USB_PRESENT, PF_USB_ABSENT, PF_USB_UNKNOWN, PF_USB_UNAVAILABLE } pf_usb_state;
typedef enum {
    PF_LED_DETAIL_NONE, PF_LED_DETAIL_PREFLIGHT_EMPTY,
    PF_LED_DETAIL_PREFLIGHT_ZERO, PF_LED_DETAIL_PREFLIGHT_DATA,
    PF_LED_DETAIL_PREFLIGHT_ERROR, PF_LED_DETAIL_SEND_ERROR,
    PF_LED_DETAIL_SEND_SHORT, PF_LED_DETAIL_PREFLIGHT_PRIOR_ACK,
    PF_LED_DETAIL_PREPARED, PF_LED_DETAIL_PREP_LIMIT
} pf_led_detail;
typedef enum {
    PF_NET_NOT_TESTED, PF_NET_UNAVAILABLE, PF_NET_PREPARED,
    PF_NET_PREP_LIMIT, PF_NET_IO_ERROR, PF_NET_INVALID_REPLY,
    PF_NET_CLEANUP_UNKNOWN, PF_NET_VALID, PF_NET_UNSUPPORTED,
    PF_NET_PREP_RETRY_LIMIT
} pf_net_result;
typedef struct { pf_conn_state associated, ip, tailnet; } pf_net_report;
typedef struct { uint32_t ip, gateway, mask, dns; unsigned rssi,auth; } pf_wifi_detail;
typedef struct {
    pf_usb_state inventory, candidate, cdc_binding, acm_path;
    pf_usb_state cdc_interface, cdc_driver, cdc_module;
    pf_usb_state usbfs_root, usbfs_address, usbfs_path, usbfs_read, usbfs_write, usbfs_descriptor;
    pf_usb_state usbfs_node_match, usbfs_open, usbfs_header_match, usbfs_closed;
    pf_usb_state usbfs_live_descriptor;
    pf_usb_state led_interface, led_claim, led_request, led_ack, led_release;
    pf_led_detail led_detail;
    pf_net_result net_result;
    pf_net_report net;
    pf_wifi_detail wifi_detail;
} pf_usb_snapshot;
/* Optional presentation state. Zero keeps the existing manual-only UI.
 * Set by a verified foreground status adapter, never by the renderer. */
typedef enum {
    PF_STATUS_UI_MANUAL, PF_STATUS_UI_WAITING, PF_STATUS_UI_REFRESHING,
    PF_STATUS_UI_LIVE, PF_STATUS_UI_STALE, PF_STATUS_UI_PAUSED,
    PF_STATUS_UI_MANUAL_READING, PF_STATUS_UI_MANUAL_DRAINING, PF_STATUS_UI_MANUAL_FAILED,
    PF_STATUS_UI_SESSION_ENDED
} pf_status_ui_phase;
typedef struct {
    pf_status_ui_phase phase;
    unsigned sample_age_s;
} pf_status_ui;
typedef struct {
    unsigned page, focus;
    unsigned wifi_count, wifi_focus;
    int wifi_ready, wifi_busy, wifi_scan_requested, wifi_selected;
    pf_connected_ap aps[PF_CONNECTED_AP_MAX];
    pf_keyboard password;
    char selected_ssid[33];
    unsigned wifi_editor;
    unsigned service_count, service_focus, service_mode, service_field;
    pf_keyboard service_keyboard;
    int service_valid, service_request, service_result;
    int service_health; /* 0 unknown; 1..7 TLS reachability result */
    char service_ids[8][24], service_names[8][40];
    struct {char id[24],name[40],host[128],ip[16],path[128],credential_ref[48]; unsigned port;} service_edit;
    char pairing_url[256];
    int pairing_request, pairing_result;
    unsigned profile_count, profile_focus;
    int profile_active, profile_valid, profile_request, profile_result, profile_confirm;
    char profile_ssids[8][33];
    int wifi_net_valid, wifi_associated, wifi_ip_ready, wifi_tailnet;
    int wifi_reboot_requested;
    int wifi_reboot_result; /* 0 pending, 1 acknowledged, -1 refused, -2 unknown */
    int wifi_save_requested;
    int wifi_save_result; /* 0 pending, 1 saved, -1 rejected, -2 unknown */
    /* Optional local-discovery adapter. Zero preserves existing desktop behavior. */
    int usb_discovery_only, usb_refresh_requested;
    unsigned usb_detail_page;
    pf_usb_snapshot usb;
    pf_status_ui status_ui;
    unsigned status_session_mode; /* 0 disabled, 1 can start, 2 active */
} pf_connected_menu;
void pf_connected_menu_input(pf_connected_menu *menu, pf_action action);
void pf_connected_menu_draw(pf_surface *surface, const pf_connected_menu *menu, const pf_connected *state);
void pf_connected_draw(pf_surface *surface, const pf_connected *state);
#endif
