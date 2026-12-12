#ifndef PF_R2_USB_DISCOVERY_H
#define PF_R2_USB_DISCOVERY_H
#include "pf_connected.h"
/* Metadata-only discovery. The separate explicit probe reads a cached device
 * descriptor from the matching local USB character node, never writes. */
#include <stddef.h>
pf_usb_snapshot pf_usb_discover(const char *sys_usb, const char *dev,
                                const char *sys_drivers, const char *sys_modules);
pf_usb_snapshot pf_usb_probe(const char *sys_usb, const char *dev,
                              const char *sys_drivers, const char *sys_modules);
/* Explicit fixed, read-only standard USB descriptor request; no payload API. */
pf_usb_snapshot pf_usb_live_descriptor(const char *sys_usb, const char *dev,
                                       const char *sys_drivers, const char *sys_modules);
/* Fixed visual lab diagnostic only; no caller-supplied payload. */
pf_usb_snapshot pf_usb_led_test(const char *sys_usb, const char *dev,
                               const char *sys_drivers, const char *sys_modules);
/* One fixed local board status read, no network traffic or configuration. */
pf_usb_snapshot pf_usb_net_status(const char *sys_usb, const char *dev,
                                 const char *sys_drivers, const char *sys_modules);
pf_usb_snapshot pf_usb_wifi_detail(const char *sys_usb, const char *dev,
                                  const char *sys_drivers, const char *sys_modules);
int pf_wifi_detail_parse(const unsigned char *data,size_t n,pf_net_report *net,pf_wifi_detail *detail);
int pf_net_report_parse(const unsigned char *data,size_t n,pf_net_report *report);
/* Fixed local status receive only: at most four chunks, 64 bytes total,
 * first read 400 ms and continuation reads 50 ms each. No send or retry. */
typedef int (*pf_status_reply_read)(void *,unsigned char *,size_t,unsigned);
pf_net_result pf_status_reply_collect(pf_status_reply_read,void *,int wifi_detail,
                                      pf_net_report *,pf_wifi_detail *);
/* Classification only; no payload logging or change to I/O policy. */
pf_led_detail pf_usb_led_preflight_detail(int result,int error);
int pf_usb_led_ack_matches(const unsigned char *data,size_t n);
/* Fixed LED lab policy. Nonempty input never authorizes a send in the
 * same explicit action, nor counts as a fresh acknowledgement. */
int pf_usb_led_recheck_zero(pf_led_detail detail,unsigned reads);
pf_led_detail pf_usb_led_residual_detail(const unsigned char *data,size_t n);
#define PF_LED_PREFLIGHT_MAX_READS 5u
typedef enum {
    PF_LED_PREFLIGHT_STOP, PF_LED_PREFLIGHT_READ,
    PF_LED_PREFLIGHT_SEND, PF_LED_PREFLIGHT_PREPARED
} pf_led_preflight_action;
pf_led_preflight_action pf_usb_led_preflight_action(pf_led_detail detail,unsigned reads,int saw_data);
/* Continuous status-only drain budget; LED and bounded builds unchanged.
 * A quiet preflight after residual bytes still returns PREPARED, never SEND. */
#define PF_STATUS_CONTINUOUS_DRAIN_READS 12u
pf_led_preflight_action pf_status_continuous_preflight_action(pf_led_detail,unsigned,int);
int pf_usb_header_matches(const unsigned char expected[18],const unsigned char *actual,size_t n);
#endif
