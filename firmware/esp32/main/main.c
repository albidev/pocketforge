#include "protocol.h"
#include "driver/usb_serial_jtag.h"
#include "freertos/FreeRTOS.h"
#include "esp_err.h"
#include <string.h>

/* Discovery-only firmware: never reports online until a provider is wired. */
void app_main(void) {
    usb_serial_jtag_driver_config_t cfg = {
        .tx_buffer_size = 512, .rx_buffer_size = 512
    };
    ESP_ERROR_CHECK(usb_serial_jtag_driver_install(&cfg));
    pf_gateway_parser parser = {0};
    unsigned char byte;
    for (;;) {
        if (usb_serial_jtag_read_bytes(&byte, 1, pdMS_TO_TICKS(100)) != 1) continue;
        const char *reply = pf_gateway_feed(&parser, byte, false);
        if (reply) usb_serial_jtag_write_bytes(reply, strlen(reply), pdMS_TO_TICKS(100));
    }
}
