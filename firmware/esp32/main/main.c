#include "protocol.h"
#include "driver/usb_serial_jtag.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_wifi.h"
#include "esp_event.h"
#include "esp_netif.h"
#include "nvs_flash.h"
#include "microlink.h"
#include <stdatomic.h>
#include <string.h>
#include "lwip/inet.h"

static atomic_bool wifi_ready;
static microlink_t *ml;

static void wifi_event(void *arg, esp_event_base_t base, int32_t id, void *data) {
    (void)arg; (void)data;
    if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED)
        atomic_store(&wifi_ready, false);
    if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP)
        atomic_store(&wifi_ready, true);
}

static esp_err_t network_init(void) {
    esp_err_t e;
    if ((e = nvs_flash_init()) != ESP_OK) return e;
    if ((e = esp_netif_init()) != ESP_OK) return e;
    if ((e = esp_event_loop_create_default()) != ESP_OK) return e;
    if (!esp_netif_create_default_wifi_sta()) return ESP_FAIL;
    wifi_init_config_t init = WIFI_INIT_CONFIG_DEFAULT();
    if ((e = esp_wifi_init(&init)) != ESP_OK) return e;
    if ((e = esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, wifi_event, NULL)) != ESP_OK) return e;
    if ((e = esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, wifi_event, NULL)) != ESP_OK) return e;
    wifi_config_t cfg = { .sta = { .threshold.authmode = WIFI_AUTH_WPA2_PSK } };
    if (strlen(CONFIG_ML_WIFI_SSID) == 0 || strlen(CONFIG_ML_WIFI_SSID) > sizeof(cfg.sta.ssid) ||
        strlen(CONFIG_ML_WIFI_PASSWORD) < 8 || strlen(CONFIG_ML_WIFI_PASSWORD) >= sizeof(cfg.sta.password)) return ESP_ERR_INVALID_ARG;
    memcpy(cfg.sta.ssid, CONFIG_ML_WIFI_SSID, strlen(CONFIG_ML_WIFI_SSID));
    memcpy(cfg.sta.password, CONFIG_ML_WIFI_PASSWORD, strlen(CONFIG_ML_WIFI_PASSWORD));
    if ((e = esp_wifi_set_storage(WIFI_STORAGE_RAM)) != ESP_OK) return e;
    if ((e = esp_wifi_set_mode(WIFI_MODE_STA)) != ESP_OK) return e;
    if ((e = esp_wifi_set_config(WIFI_IF_STA, &cfg)) != ESP_OK) return e;
    return esp_wifi_start();
}

/* A fixed destination only. TCP handshake is not application authentication. */
static const char *probe(bool online) {
    if (!online) return "ERR OFFLINE\n";
    struct in_addr addr;
    if (inet_pton(AF_INET, CONFIG_PF_PROBE_IP, &addr) != 1 ||
        (ntohl(addr.s_addr) & 0xffc00000u) != 0x64400000u)
        return "ERR PROBE_DISABLED\n";
    uint32_t ip = microlink_parse_ip(CONFIG_PF_PROBE_IP);
    microlink_tcp_socket_t *sock = microlink_tcp_connect(ml, ip, CONFIG_PF_PROBE_PORT, 2000);
    if (!sock) return "ERR UNREACHABLE\n";
    microlink_tcp_close(sock);
    return "PROBE TCP_OK\n";
}

void app_main(void) {
    usb_serial_jtag_driver_config_t cfg = { .tx_buffer_size = 512, .rx_buffer_size = 512 };
    ESP_ERROR_CHECK(usb_serial_jtag_driver_install(&cfg));
    pf_gateway_parser parser = {0};
    bool enabled = strlen(CONFIG_ML_WIFI_SSID) > 0 && network_init() == ESP_OK;
    TickType_t last = xTaskGetTickCount() - pdMS_TO_TICKS(10000);
    bool attempted = false;
    for (;;) {
        TickType_t now = xTaskGetTickCount();
        if (enabled && !atomic_load(&wifi_ready) && now - last >= pdMS_TO_TICKS(10000)) {
            last = now;
            esp_wifi_connect();
        }
        if (enabled && atomic_load(&wifi_ready) && !attempted) {
            attempted = true;
            microlink_config_t mc = { .auth_key = "", .device_name = "pocketforge-gateway" };
            ml = microlink_init(&mc);
            if (ml && microlink_start(ml) != ESP_OK) ml = NULL;
        }
        unsigned char byte;
        if (usb_serial_jtag_read_bytes(&byte, 1, pdMS_TO_TICKS(100)) != 1) continue;
        bool online = ml && atomic_load(&wifi_ready) && microlink_is_connected(ml);
        /* AUTH is a local, explicit request; never print the login URL automatically. */
        bool auth = byte == '\n' && !parser.discard && parser.len == 4 &&
                    memcmp(parser.line, "AUTH", 4) == 0;
        bool do_probe = byte == '\n' && !parser.discard && parser.len == 5 &&
                        memcmp(parser.line, "PROBE", 5) == 0;
        const char *reply = pf_gateway_feed(&parser, byte, online);
        if (do_probe) reply = probe(online);
        char url[MICROLINK_AUTH_URL_MAX] = {0};
        char auth_reply[MICROLINK_AUTH_URL_MAX + 6];
        if (auth) {
            reply = "ERR AUTH_UNAVAILABLE\n";
            if (ml && microlink_get_state(ml) == ML_STATE_NEEDS_LOGIN &&
                microlink_get_auth_url(ml, url, sizeof(url)) == ESP_OK &&
                memchr(url, 0, sizeof(url)) && strncmp(url, "https://", 8) == 0 &&
                strpbrk(url, "\r\n") == NULL) {
                size_t n = strlen(url);
                memcpy(auth_reply, "AUTH ", 5);
                memcpy(auth_reply + 5, url, n);
                auth_reply[5+n] = '\n';
                auth_reply[6+n] = 0;
                reply = auth_reply;
            }
        }
        if (reply) usb_serial_jtag_write_bytes(reply, strlen(reply), pdMS_TO_TICKS(100));
    }
}
