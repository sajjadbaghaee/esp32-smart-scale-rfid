# Smart Scale v7.2.4 Validation Checklist

## Static checks to run before release

- Static source assertions and C++11 host regression tests.
- Inline JavaScript syntax check with Node.js.
- ESP32 NVS key names verified at <=15 characters.
- No AsyncElegantOTA / AsyncMqttClient references in the v7 implementation.
- No external CDN dependencies in runtime web pages.
- Dashboard/configuration/diagnostics routes use Smart Scale CSRF header name.

## Required local PlatformIO gate

Run on the development PC:

```powershell
& "$env:USERPROFILE\.platformio\penv\Scripts\platformio.exe" run
& "$env:USERPROFILE\.platformio\penv\Scripts\platformio.exe" run -t buildfs
```

Then test on target hardware:

- both HX711 channels ready;
- retained weight migrated correctly;
- physical and browser tare clear weight and re-tare both channels;
- RGB steady/blink behavior;
- Wi-Fi outage/recovery;
- MQTT outage/recovery and QoS2 telemetry;
- optional TLS with correct CA/hostname;
- Configuration save/restart and backup/import;
- Diagnostics values and stale/failure behavior;
- firmware and SPIFFS OTA while preserving NVS;
- factory reset returns provisioning AP while keeping web assets.
