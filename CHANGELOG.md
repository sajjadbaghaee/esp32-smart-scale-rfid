# Smart Scale Changelog

## v7.2.4 — Backend sensor type and dashboard

- RFID sensor records use Message, matching server registration. Default node and command topic use deployment-specific settings (replaced by examples in this public export); saved settings remain authoritative.
- Authenticated dashboard shows active magazine RFID, magazine state, and last valid RFID scan. Upload firmware and SPIFFS assets together.


## v7.2.3 — MQTT payload correction

- Remove extra `rfid` properties from sensor records and configuration responses. Keep one dedicated RFID sensor record in each weight, ping and alive payload, using the immutable magazine event or snapshot.
- Preserve sensor IDs, magazine logic, task scheduling and console logs.

## v7.2.2 — Serial monitoring

- Log valid RFID reads, periodic relative and estimated weight, accepted magazine events, MQTT outbox payloads and broker acknowledgements.
- Periodic weight logging defaults to 1 second; configure in AppConfig.h.
- MQTT acknowledgements apply to QoS 1/2, not server storage.

## v7.2.1 — Dedicated RFID sensor

- RFID default ID, persistent settings, web configuration and dedicated measurement record in weight, ping and alive messages. Configuration responses retain their existing schema. Unknown RFID is encoded as the string `null` in the sensor value and JSON null in the association field. Backend compatibility requires verification.

## v7.2.0 — Magazine-aware RFID and dual-core scheduling

- Dedicated RFIDTask on core 1, with scale/decision processing on core 1 and network service on core 0.
- Magazine state machine binds a fresh validated ID to stable placement; removal uses the locked ID before clearing.
- Buffered placement events, explicit unknown RFID on timeout, conflict diagnostics and coherent telemetry snapshots.
- Authenticated `/api/magazine` state endpoint and host state-machine tests.
- Retains legacy tare/retained-weight model; empty-platform commissioning and hardware timing validation required.

## v7.1.1 — RFID telemetry

- Add latest validated RFID to every application telemetry record, including configuration responses.
- Snapshot once per payload; preserve queued card attribution; use null before first scan.
- Backend acceptance and physical integration require verification.

## v7.1.0 — RFID integration

- Added interrupt-driven Wiegand-26/34 RFID manager, bounded frame queue, parity and duplicate checks, authenticated status API and host decoder tests.
- Preserved existing scale behavior, MQTT schema, NVS and SPIFFS assets.
- Static checks and host decoder tests passed; ESP32 compilation and hardware verification pending.

## v7.0.1 — compile fix

- Added the missing `AppState.h` include to `src/main.cpp` so the global `settings` instance is declared before `setup()` checks the saved Wi-Fi SSID.
- No runtime behavior, NVS schema, web UI, MQTT protocol, sensor logic or storage layout changed.
- SPIFFS assets are unchanged from v7.0.0; only `firmware.bin` needs to be rebuilt for this correction.

## v7.0.0 — professional architecture migration

- Refactored monolithic Smart_Scale_VSC_v6 into focused managers/services with minimal `main.cpp`.
- Preserved dual-HX711 pins, calibration defaults, stable-change logic, tare behavior, RGB LED pins and backend IDs.
- Migrated persistent settings from SPIFFS text files to NVS, including legacy accumulated-weight migration.
- Replaced AsyncElegantOTA with verified `Update`-based firmware/SPIFFS OTA.
- Replaced AsyncMqttClient with ESP-IDF ESP-MQTT and added configurable MQTT credentials/TLS/CA verification.
- Added v7.3.2-style resource-safe MQTT commissioning test.
- Added administrator sessions, password change/logout, rate limiting and state-change protection.
- Added robust Wi-Fi reconnect and asynchronous strongest-first scan/provisioning UI.
- Added Dashboard, browser-session plots, protected Configuration, Diagnostics and System pages.
- Added scale-health, boot/reset/watchdog, memory, Wi-Fi/time, MQTT/TLS, CA and OTA diagnostics.
- Added task watchdog and non-blocking RGB LED state manager.
- Added protected browser tare/reset request executed by ScaleTask.
