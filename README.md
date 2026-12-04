# ESP32 Smart Scale RFID

Modular ESP32 firmware for a dual-load-cell weighing platform with Wiegand RFID magazine identification, MQTT telemetry and a local web dashboard. Based on firmware **v7.2.4**; public-source packaging removes real deployment settings.

## Features

- Two HX711 channels combined into one weighing platform, calibration, stability filtering and tare.
- Wiegand-26/34 RFID decoding with parity checks, noise filtering and bounded frame buffering.
- Magazine identity state machine: bind fresh RFID at placement, retain it during PCB weight changes and transmit it with removal events.
- FreeRTOS: RFID and scale tasks on core 1; MQTT and system service task on core 0.
- MQTT QoS, optional CA-verified TLS, bounded offline queue, serial diagnostics and persistent NVS settings.
- Local web dashboard, authenticated RFID cards, configuration, diagnostics and firmware/filesystem OTA.

## Hardware

DOIT ESP32 DEVKIT V1, two HX711 modules, suitable load cells, Wiegand RFID reader (e.g. 7941D), tare/reset inputs and RGB LED. See [hardware and wiring](docs/HARDWARE_AND_RFID.md). RFID inputs must be 3.3 V safe. The two load cells measure **one** platform, not independent magazines. Example calibration factors must be replaced with measured calibration values.

## Quick start

1. Install VS Code and PlatformIO (or the PlatformIO CLI).
2. Open the directory containing `platformio.ini`.
3. Copy `include/Secrets.example.h` to `include/Secrets.h`. Set unique administrator credentials; never deploy the example password. The local file is ignored by Git.
4. Configure your broker, node ID, MQTT topics, sensor IDs and calibration using the authenticated Configuration page. The default host `broker.example.invalid` intentionally cannot resolve. Enable TLS and provision your CA before using an untrusted network.
5. Build and upload firmware and web assets. For a legacy v6 upgrade, read the migration section in [deployment](docs/DEPLOYMENT.md) first.

```sh
pio run
pio run -t upload
pio run -t uploadfs
pio device monitor
```

Serial monitor: 115200 baud. Dashboard RFID cards require administrator sign-in in this release. Start commissioning with an empty platform. Do not expose the local HTTP administration interface to the public Internet.

## MQTT example

All identifiers and RFID values below are synthetic. RFID is a dedicated `Message` sensor, not a new sensor type. Each record follows the original four-field format.

```json
{
  "dataType": "SensorData",
  "data": [
    {"nodeId":"EXAMPLE-SCALE-01","sensorType":"Weight","sensorId":"example-weight-sensor-id","value":"0"},
    {"nodeId":"EXAMPLE-SCALE-01","sensorType":"Difference","sensorId":"example-difference-sensor-id","value":"-5000"},
    {"nodeId":"EXAMPLE-SCALE-01","sensorType":"SignalStrength","sensorId":"example-signal-strength-sensor-id","value":"95"},
    {"nodeId":"EXAMPLE-SCALE-01","sensorType":"Message","sensorId":"example-rfid-sensor-id","value":"1193046"}
  ]
}
```

This example represents removal of a magazine: the previous RFID remains attached to the event. Unknown RFID is the string `"null"`. Check these conventions with your backend.

## Repository layout

```text
include/    Firmware interfaces, configuration and secrets template
src/        Firmware modules
data/      SPIFFS web dashboard assets
tools/     Source checks and host regression tests
docs/      Hardware, architecture, deployment and validation
.github/    CI workflow
```

## Documentation

- [Hardware and RFID wiring](docs/HARDWARE_AND_RFID.md)
- [Architecture and magazine state machine](docs/ARCHITECTURE.md)
- [Deployment, MQTT/TLS, migration and OTA](docs/DEPLOYMENT.md)
- [Validation and commissioning](docs/VALIDATION.md)
- [Security](SECURITY.md)
- [Change history](CHANGELOG.md)
- [Third-party dependency inventory](THIRD_PARTY_LICENSES.md)

## Verification

```sh
python tools/validate_project.py
python tools/check_inline_js.py
python tools/check_public_export.py
pio run
pio run -t buildfs
```

Node.js is required for JavaScript checks. The CI workflow additionally compiles and runs the RFID decoder and magazine logic host tests with C++11. CI uses example credentials only. Host tests and static checks do not establish device timing, accuracy, firmware compilation or server compatibility. The identification window must be tuned on the actual hardware; fully remove each magazine and wait for stable zero before placing another. The existing MQTT queue is bounded and volatile.

## Publication and licensing

No new license has been assigned. Confirm ownership and permission to distribute the firmware, and review exact resolved third-party versions and license obligations before publishing. Do not upload production configuration backups, keys, credentials, captured RFID values or firmware binaries built with real secrets.
