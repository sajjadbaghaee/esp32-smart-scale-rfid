# Smart Scale v7 Hardware Map

## Load cells / HX711

Two independent HX711 channels are summed to obtain platform-relative load before each accepted event is re-tared.

| Channel | DOUT | SCK | Default scale factor |
|---|---:|---:|---:|
| Load cell 1 | GPIO39 | GPIO27 | 45.2 |
| Load cell 2 | GPIO13 | GPIO26 | 45.2 |

`ScaleManager` averages the configured number of HX711 samples (`10` by default) on each channel. Three consecutive combined readings must be within the configured stability tolerance (`3 g` by default). A stable change of at least `30 g` is accepted. If its signed difference is at least the publish threshold (`5 g` by default), the accumulated weight is persisted and Weight/Difference/SignalStrength telemetry is queued, then both channels are tared again.

## Tare button

- GPIO15, active LOW with `INPUT_PULLUP`.
- Tare resets both HX711 offsets **and** the persisted accumulated weight to 0 g, matching Smart_Scale_VSC_v6.
- The authenticated Dashboard exposes a service button that queues the same operation inside ScaleTask rather than taring from the web callback.

## Factory reset input

- GPIO36 analog input.
- Reading >500 continuously for two seconds triggers factory reset.
- Clears Smart Scale NVS, old v6 SPIFFS setting files and legacy `my-app/NewTartiValue` state.
- Firmware and SPIFFS UI remain installed; the device returns to provisioning mode.

## RGB status LED

| Pin | Color | Meaning |
|---|---|---|
| GPIO33 | Red | No Wi-Fi; also tare blink |
| GPIO25 | Green | Wi-Fi + MQTT connected; activity blink |
| GPIO14 | Blue | MQTT publish feedback blink |

Yellow (red+green) means Wi-Fi is connected but MQTT is disconnected. The blink state machine is non-blocking.

## RFID reader (7941D)
GPIO16 = D0; GPIO17 = D1. Active-low Wiegand inputs, 3.3 V safe only.
See the RFID wiring section below.

---

# RFID integration – firmware 7.2.4

RFIDTask services RFID approximately every 5 ms (subject to RTOS tick resolution) on core 1, independently of scale sampling and network service. Interrupts collect frames under an ESP32 spinlock; an eight-frame bounded queue separates reception from decoding. Invalid frames, filtered pulses and overflow are counted rather than logged repeatedly. Duplicate filtering uses the last valid observed card and a sliding 2500 ms gap. The 900 us minimum spacing and 30 ms frame timeout match the supplied sketch; verify these against the actual reader waveform (faster Wiegand devices may require a lower spacing).

## Wiring
Use GPIO16 (D0), GPIO17 (D1), and common GND. Verify the reader's power requirements and output topology before connection. Never apply 5 V to ESP32 GPIO. For confirmed open-drain outputs without internal 5 V pull-ups, use external 3.3 V pull-ups; otherwise use an appropriate level shifter. Use a stable reader supply. GPIO16/17 must be available on the actual board (some PSRAM variants reserve them).

## Outputs
Serial monitor 115200: valid, nonduplicate cards with padded HEX, DEC and parity. Authenticated GET `/api/rfid` provides the latest card and boot-session counters; lastSeenMs is uptime in milliseconds, not wall-clock time. `hasCard` indicates a card has been read since boot, not physical presence. No raw ID is stored in NVS. Weight, ping and alive SensorData payloads each contain one dedicated RFID record with a decimal string value (or `"null"` when unidentified). Configuration responses use the original schema without RFID. Only the magazine state machine binds an RFID to outgoing telemetry; raw scans are diagnostic evidence. Duplicate scans still refresh observation evidence. See [magazine management](ARCHITECTURE.md). Queued messages retain their original RFID. RFID records use sensorType `Message` to match the server registration; backend acceptance of unknown values still requires verification. No standalone MQTT message is triggered by a scan.

## Verification
Run `python tools/validate_project.py`, then `pio run`. Host decoder test: `g++ -std=c++11 -Iinclude tools/rfid_decoder_host.cpp -o /tmp/rfid_test && /tmp/rfid_test`. Hardware: test idle without card, scan known cards, hold/re-scan, alternate cards, check counters, and verify weight, tare, MQTT and OTA behavior. Firmware compilation and physical testing are not certified by host tests.
