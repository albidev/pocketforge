#ifndef PF_REGISTRY_H
#define PF_REGISTRY_H

#include <stddef.h>
#include <stdint.h>

#define PF_REGISTRY_MAX_APPS 128u
#define PF_REGISTRY_RECORD_SIZE 840u
#define PF_REGISTRY_MAX_BYTES (8u + PF_REGISTRY_MAX_APPS * PF_REGISTRY_RECORD_SIZE)

typedef enum {
    PF_REGISTRY_OK, PF_REGISTRY_INVALID, PF_REGISTRY_VERSION
} pf_registry_status;

enum pf_app_state {
    PF_APP_OK, PF_APP_DISABLED, PF_APP_INCOMPATIBLE, PF_APP_INVALID, PF_APP_ID_MISMATCH,
    PF_APP_DUPLICATE
};

enum pf_app_reason {
    PF_REASON_NONE, PF_REASON_MARKER, PF_REASON_ABI_INCOMPATIBLE, PF_REASON_RUNTIME_INCOMPATIBLE,
    PF_REASON_FILE_READ, PF_REASON_FILE_TOO_LARGE, PF_REASON_JSON_UTF8_INVALID,
    PF_REASON_JSON_DUPLICATE_KEY, PF_REASON_JSON_INVALID, PF_REASON_TYPE_INVALID,
    PF_REASON_FIELD_MISSING, PF_REASON_FIELD_UNKNOWN, PF_REASON_FORMAT_VERSION_UNSUPPORTED,
    PF_REASON_APP_ID_INVALID, PF_REASON_VERSION_INVALID, PF_REASON_LIMIT_EXCEEDED,
    PF_REASON_PATH_UNSAFE, PF_REASON_CAPABILITY_UNKNOWN_REQUIRED, PF_REASON_ID_MISMATCH,
    PF_REASON_DUPLICATE
};

enum pf_app_required {
    PF_CAP_DISPLAY = 1u, PF_CAP_INPUT = 2u, PF_CAP_AUDIO = 4u, PF_CAP_STORAGE_APP_DATA = 8u,
    PF_CAP_STORAGE_READONLY = 16u, PF_CAP_POWER_BATTERY = 32u, PF_CAP_POWER_BACKLIGHT = 64u,
    PF_CAP_USB_HOST = 128u, PF_CAP_NETWORK_CLIENT = 256u
};

typedef struct {
    const unsigned char *data;
    uint32_t count;
} pf_registry;

typedef struct {
    const char *directory;
    const char *id;
    const char *name;
    const char *version;
    const char *entrypoint;
    uint8_t state;
    uint8_t reason;
    uint16_t required;
} pf_registry_entry;

/* Open borrows length readable bytes. Keep them immutable and alive while using the view
 * or its entries. Failure clears the view. See docs/contracts/APP_REGISTRY.md. */
pf_registry_status pf_registry_open(pf_registry *view, const void *data, size_t length);
/* An opened view supports constant-time lookup. Returns 1 on success, 0 on invalid arguments. */
int pf_registry_get(const pf_registry *view, uint32_t index, pf_registry_entry *entry);

#endif
