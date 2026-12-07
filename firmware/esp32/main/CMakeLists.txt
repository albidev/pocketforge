idf_component_register(SRCS "main.c" "../gateway/protocol.c" "../gateway/wifi_profiles.c" INCLUDE_DIRS "../gateway" REQUIRES driver esp_wifi esp_event esp_netif nvs_flash microlink)
