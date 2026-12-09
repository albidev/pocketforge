# Gateway discovery scaffold

Host test (from this directory):

    cc -std=c11 -Wall -Wextra -Werror protocol.c test_protocol.c -o /tmp/pf-gateway-test
    /tmp/pf-gateway-test

See ../../../docs/contracts/ESP32_GATEWAY.md. No ESP-IDF integration, VPN provider or USB driver yet. Do not flash this scaffold.
