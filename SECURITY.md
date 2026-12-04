# Smart Scale Local Security Model

- Bootstrap administrator: the credentials configured in local `Secrets.h` for commissioning. Change immediately after provisioning.
- Changed password: versioned salted SHA-256 credential record in NVS; plaintext is not stored as the administrator credential.
- Session: random 128-bit token, RAM-only, maximum four sessions, up to 8 hours.
- Cookie: HttpOnly, SameSite=Strict.
- Five failed logins trigger a 30-second cooldown.
- State-changing browser APIs require `X-SmartScale-Request: 1`; same-origin checks are applied by `WebSecurity`.
- Wi-Fi/MQTT passwords are recoverable NVS secrets because the device must use them after reboot; normal configuration APIs do not return those passwords.
- MQTT server transport can be protected by CA-verified TLS with hostname verification.
- Local web management is HTTP and therefore belongs only on a trusted LAN/VPN.

For high-assurance production, separately evaluate ESP32 Secure Boot, flash encryption and NVS encryption as manufacturing/provisioning features.

## Public-source precautions

Use unique credentials, isolate device management on a trusted LAN/VPN, and enable MQTT TLS for production. Dashboard RFID values are authenticated in v7.2.4. Serial logs contain live measurements and RFID identifiers; do not publish production logs. OTA SHA-256 checks integrity, not publisher authenticity. This export does not add secure boot, encrypted NVS, HTTPS management or signed OTA. If real credentials were previously shared or committed, rotate them. Never publish configuration backups.
