idf_component_register(SRCS "main.c" "service_tls.c" "service_health.c" "service_trust.c" "tls_transport.c" "vault_dispatch.c" "provision_crypto.c" "provision_keys.c" "provision_aead.c" "../gateway/provision_auth.c" "../gateway/provision_frame.c" "vault_nvs.c" "../gateway/vault.c" "../gateway/vault_session.c" "../gateway/protocol.c" "../gateway/wifi_profiles.c" "../gateway/service_profiles.c" INCLUDE_DIRS "../gateway" REQUIRES esp_partition bootloader_support esp_timer mbedtls esp_hw_support driver esp_wifi esp_event esp_netif nvs_flash microlink)

if(PF_PROTECTED_CI)
  target_compile_definitions(${COMPONENT_LIB} PRIVATE PF_VAULT_PROVISIONED_BUILD=1)
endif()

# Opt-in board-specific diagnostic, excluded from default and protected builds.
if(PF_XIAO_LED_LAB)
  if(PF_PROTECTED_CI)
    message(FATAL_ERROR "LED lab is development-only")
  endif()
  target_compile_definitions(${COMPONENT_LIB} PRIVATE PF_XIAO_LED_LAB=1)
endif()
