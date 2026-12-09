# Gateway configuration manager
Experimental. Configuration changes over physically attached USB are staged and applied only after explicit save and reboot. USB access is privileged; no remote provisioning listener. Active VPN identity is not erased by Wi-Fi changes. Current implementation stores one Wi-Fi network and one IPv4 endpoint in unencrypted NVS; do not use production secrets until storage and local authorization are reviewed.

## Next milestones
1. Test staging, cancel, save, reboot and endpoint removal; no implicit changes to live connections.
2. Add bounded Wi-Fi scan and multiple saved networks, explicit selection and retry/backoff. Never return passwords.
3. Add service profile schema: stable ID, display name, TLS hostname, Tailnet IPv4, port, base path, credential reference. Separate route address from TLS hostname. No plaintext token in profile. Validate before saving; no arbitrary remote commands.
4. Integrate Settings UI with shared widgets and masked input; no network calls on render thread. Preserve gaming and offline operation.
5. Review flash/NVS encryption and recovery before enabling production credentials; no irreversible eFuse changes without explicit approval.
6. Only then implement authenticated Hermes adapter against actual deployment contract.

Current USB configuration is a lab feature, not secure production provisioning. Physical access is the only authorization currently implemented. Multiple profiles, scan, encryption and Settings UI remain pending.
