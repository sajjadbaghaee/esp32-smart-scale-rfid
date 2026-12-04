# Smart Scale v7 Architecture

## Startup

`main.cpp` initializes `FilesystemManager`, `SettingsManager`, `DiagnosticsManager`, `LedManager`, `ScaleManager`, `MqttManager`, `WiFiManager`, `WebManager` and finally `TaskManager`. With saved Wi-Fi credentials the station connection is started; otherwise `WebManager` exposes the firmware-resident provisioning experience.

## Runtime modules

- **ScaleManager** — two HX711 channels, calibration factors, stability detection, accepted-weight changes, persistent accumulated weight and tare handling.
- **MagazineManager** — owns magazine state on ScaleTask; associates immutable weight/difference events with a validated card and publishes synchronized snapshots for other tasks.
- **RFIDManager** — ISR frame capture and independent validation on RFIDTask; duplicate scans update observation evidence.
- **TelemetryService** — v6-compatible Weight/Difference/SignalStrength/Alive/Ping payloads plus configuration response.
- **MqttManager** — ESP-MQTT transport, QoS 2, queueing, commands, reconnect, optional TLS/CA/hostname verification and commissioning test.
- **WiFiManager** — STA/AP+STA, periodic recovery, asynchronous network scan, mDNS and time/MQTT recovery hooks.
- **SettingsManager** — NVS schema and v6 migration from SPIFFS/legacy Preferences.
- **WebSecurity** — RAM sessions, salted SHA-256 administrator record, cooldown, CSRF/origin checks.
- **WebManager** — REST-style APIs and Dashboard/Measurements/Configuration/Diagnostics routing.
- **OtaManager** — separate firmware/filesystem update targets with browser + ESP32 SHA-256 verification.
- **DiagnosticsManager** — persistent and live observability.
- **LedManager** — non-blocking status/feedback LED state machine.
- **TaskManager** — RFIDTask (priority 4) and ScaleTask (priority 3) on core 1; ServiceTask (priority 2) on core 0. The scale and service tasks remain enrolled in the task watchdog. ESP-IDF Wi-Fi/MQTT and async web tasks retain their framework-managed affinity.

## Data flow

HX711 channels → ScaleManager → MagazineManager (RFID evidence + weight) → TelemetryService → MqttManager → backend.

Configuration form → validated WebManager candidate → SettingsManager/NVS → controlled restart → modules consume the new settings.

## Storage boundary

- **Firmware:** runtime logic plus recovery-critical Login/Wi-Fi/System pages.
- **NVS:** Wi-Fi, MQTT/TLS, node identity, scale parameters, retained weight, backend IDs, changed admin credential and diagnostic/OTA metadata.
- **SPIFFS:** Dashboard, Measurements, Configuration, Diagnostics and shared CSS only.

This split allows `spiffs.bin` to be replaced without erasing operational settings.

---

# Smart Scale v7.2.4 — magazine-aware RFID

## Operation
The two HX711 channels are combined into **one weighing platform**, with one RFID reader. This firmware does not identify two independent magazines simultaneously. Existing calibrated weight calculation and sensor IDs are preserved. Place only one magazine on the platform, remove it fully and allow a stable empty reading before placing another. Keep neighboring tags outside the reader's field. A Wiegand reader supplies scan observations, not a reliable removal signal.

| State | Behavior |
|---|---|
| Empty | No bound card; telemetry RFID null. |
| Identifying | Positive accepted weight triggers identification; fresh valid scan required. Up to 16 weight events are buffered while waiting. |
| Occupied | Lock RFID across PCB changes. A different scan increments conflict diagnostics but does not overwrite the ID. |
| Unidentified | After timeout or buffer saturation, send pending records with null; a later eligible valid scan may bind the magazine for future events only. |
| Removal | On stable accepted zero weight, publish final weight/difference with bound RFID (or null if unknown), then clear it and invalidate previously observed scans. |

RFID IDs are unsigned decimal strings in one dedicated RFID sensor record; zero is a valid ID. Weight/difference/RSSI and RFID records in one MQTT payload belong to the same immutable event. Ping and alive use a coherent current magazine snapshot; configuration responses retain the original schema without RFID. After removal, ping reports empty weight and zero difference, not the prior removal difference. MQTT payloads already queued are never relabeled. There is no standalone scan message. The existing MQTT queue is bounded and volatile (100 messages, oldest discarded at capacity; mutex failure can also drop messages). No guarantee of lossless delivery or persistence across reboot is introduced.

## Core allocation
Core 1: RFIDTask priority 4, attaches GPIO interrupts and decodes frames; ScaleTask priority 3 owns weight and magazine decisions. Core 0: ServiceTask priority 2 handles MQTT service, time, LED and alive telemetry. Network and web library task affinity is framework managed; Arduino loop is idle. RFIDTask yields between service iterations. Existing HX711 sampling/tare, factory reset and flash operations can block ScaleTask; no hard real-time deadline is claimed. Cross-task scan and telemetry snapshots use short spinlock-protected copies. Network send uses the existing mutex-protected MQTT queue.

## Initial tuning constants (AppConfig.h)
- GPIO16 D0 / GPIO17 D1; 30 ms frame gap; 900 us minimum pulse spacing; 2500 ms duplicate serial-log gap.
- MAGAZINE_SCAN_WINDOW_MS = 10000: accepts a scan no older than 10 s and observed after the last stable removal/reset. This accommodates the existing averaged HX711 acquisition and stability filter. Tune to actual measured placement-to-stable latency; a longer window increases wrong-tag risk.
- MAGAZINE_IDENTIFY_TIMEOUT_MS = 3000: nominal wait from accepted placement. Checked only when ScaleTask runs; blocking ADC/NVS operations can increase elapsed delay. Multiple distinct recently observed tags after the cutoff block initial association until ambiguity ages out. A later conflicting tag cannot replace an already bound ID. A single wrong tag cannot be distinguished by software; restrict the RF field physically. Duplicate valid observations are not suppressed for identity evidence.
- Occupancy uses existing zero clamp (default 10 g) and accepted change threshold (default 30 g); stable removal to zero bypasses change/publish thresholds. Ensure the lightest empty magazine is well above both thresholds. No separate calibrated presence sensor is assumed.

## Important limitations
The original software tares at startup and restores accumulated weight from NVS. A fresh scan is required after reboot when retained weight is positive. If a magazine changed while power was off, the weight may no longer correspond to the real platform load. Commission with an empty platform and reset/tare the accumulated weight; do not change magazines while powered off. Manual tare/reset is an administrative baseline reset, not a removal event: use only on an empty platform. Pending unknown events are flushed on reset. An identification window is evidence correlation, not proof of physical identity; a departing tag that remains in the field, neighboring tag, rapid exchange without stable zero, or missed scan can produce an unknown or wrong association. Confirm whether the 7941D continuously repeats a stationary tag or sends only once. Test placement timing before production. Both cores do not increase ADC accuracy. Existing HX711 relative re-tare behavior is retained and needs physical testing during movement.

## Commissioning checklist
1. Verify electrical levels and stable supply before connecting RFID. Confirm D0/D1 idle and both ADCs operational. Begin with empty platform and reset retained weight.
2. Scan/put magazine A on platform; check serial logs, authenticated `/api/rfid` (raw evidence) and `/api/magazine` (bound state, RFID, weightG, conflicts, timeouts). Capture actual MQTT records.
3. Remove PCBs; check that A remains bound. Present a different tag without removing A; verify A is unchanged and conflict count increases.
4. Remove A completely; wait for stable zero. Verify removal difference carries A; subsequent alive/ping reports null. Place B; verify B is bound only from a new scan. Repeat with A immediately after B.
5. Shield a tag or disconnect D0/D1; verify unknown placement emits null, no prior ID is reused. Test multiple nearby tags, rapid swaps, repeated scans, missed scans and a tag lingering near the reader.
6. Disconnect Wi-Fi, repeat placement and removal, reconnect and inspect original queued IDs. Test queue saturation separately. Test restart with retained weight, and verify empty-platform tare behavior.
7. Measure task timing, stack headroom, watchdog resets, MQTT stability, HX711 accuracy and RFID latency under concurrent load. Adjust timing only from measured results.

## Validation
Host tests (C++11) exercise placement, pre-placement scan, PCB changes, conflict, removal, fresh scan after removal, timeout, late recovery, unknown removal, ambiguous scans, restart, timestamp wrap and bounded buffer. Run `g++ -std=c++11 -Wall -Wextra -Werror -Iinclude tools/magazine_logic_host.cpp -o magazine_test` and execute the result. Also run `python tools/validate_project.py`, `python tools/check_inline_js.py`, `pio run`, and `pio run -t buildfs`. Firmware compilation and hardware commissioning are separate acceptance gates.
