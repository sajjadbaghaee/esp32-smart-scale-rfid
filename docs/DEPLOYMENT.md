# Smart Scale MQTT / TLS

Production MQTT uses ESP-IDF ESP-MQTT. The example broker is intentionally non-resolving. Configure your broker, topics and TLS settings in Configuration.

When **Secure MQTT** is enabled:

1. `mqtts://` is used.
2. A PEM CA certificate must be stored in NVS.
3. System SNTP time must be valid before connecting.
4. ESP-TLS validates the CA chain and broker hostname/SAN; common-name checking is not disabled.
5. Optional MQTT username/password authentication is applied on top of TLS.

For a certificate issued to a DNS name, configure that DNS name rather than the raw IP unless the certificate SAN also contains the IP address.

## Commissioning test

If form settings equal the active production settings, the test reuses the already-connected production MQTT session and observed SUBACK. No second TLS client is allocated.

For unsaved settings, DNS/TCP/time/CA prechecks run first. An independent MQTT/TLS test is started only if heap/largest-block margin is safe. Resource-constrained tests return `PARTIAL / NOT RUN` instead of falsely declaring a healthy transport broken.

---

# Smart Scale Storage and OTA

## NVS

Namespace: `smartscale`, schema v1. Stores Wi-Fi, MQTT/TLS, alive interval, scale factors/thresholds, accumulated weight, backend IDs, changed admin credential, boot/WDT counters and OTA audit metadata.

## v6 migration

On first v7 boot with no v7 schema:

- `/ssid.txt`, `/pass.txt`, `/ip.txt` and `/send_IamAlive_interval.txt` are read from SPIFFS when present.
- `my-app/NewTartiValue` is imported from the v6 Preferences namespace.
- Values are written to v7 NVS and the schema marker prevents re-import.

## SPIFFS

Web assets only: Dashboard, Measurements, Configuration, Diagnostics, style and compatibility redirect.

## OTA

`OtaManager` provides separate application and filesystem endpoints. The browser supplies SHA-256, the ESP32 independently calculates SHA-256 and update finalization requires a match. Firmware/filesystem image sanity checks reduce wrong-target uploads. NVS is not erased by normal OTA.

---

# Migration: Smart_Scale_VSC_v6 → Smart Scale v7.0.0

1. Keep a backup of the working v6 firmware and record the current accumulated weight.
2. Build v7 `firmware.bin` and `spiffs.bin`.
3. **Initial upgrade order matters:** install `firmware.bin` first while the old v6 SPIFFS is still present, then boot v7 once. That first boot imports the v6 SPIFFS Wi-Fi/alive settings and legacy `my-app/NewTartiValue` into NVS.
4. Only after confirming the first v7 boot/migration, upload `spiffs.bin`. Uploading the v7 filesystem first would erase the old SPIFFS text files before they can be migrated.
5. Sign in with the credentials configured in local `Secrets.h` and change the administrator password.
6. Verify node ID, backend IDs, MQTT host/port/topic and scale factors before changing anything.
7. Confirm Dashboard weight is consistent with the v6 retained weight and both HX711 channels report Ready in Diagnostics.
8. Verify Wi-Fi recovery, MQTT connectivity and Weight/Difference/SignalStrength telemetry.
9. If enabling MQTT TLS, provision a CA PEM, use a hostname matching the broker certificate and run the commissioning test.
10. After v7 is validated, future `spiffs.bin` updates do not overwrite NVS settings.

A factory reset intentionally deletes the migrated retained weight and operational configuration.
