#ifndef PF_R2_USB_DISCOVERY_H
#define PF_R2_USB_DISCOVERY_H
#include "pf_connected.h"
/* Local metadata only. Never opens a serial node or sends USB traffic. */
pf_usb_snapshot pf_usb_discover(const char *sys_usb, const char *dev,
                                const char *sys_drivers, const char *sys_modules);
#endif
