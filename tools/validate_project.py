from pathlib import Path
import re, sys
root=Path(__file__).resolve().parents[1]
def text(rel): return (root/rel).read_text(errors='replace')
def fail(msg): print('FAIL:',msg); sys.exit(1)

def need(rel, needles):
    s=text(rel)
    for n in needles:
        if n not in s: fail(f'{rel}: missing {n!r}')

need('include/VersionInfo.h',['7.2.4','Smart Scale'])
need('include/AppConfig.h',['EXAMPLE-SCALE-01','LOADCELL1_DOUT_PIN = 39','LOADCELL1_SCK_PIN = 27','LOADCELL2_DOUT_PIN = 13','LOADCELL2_SCK_PIN = 26','TARE_BUTTON_PIN = 15','FACTORY_RESET_PIN = 36','LED_RED_PIN = 33','LED_GREEN_PIN = 25','LED_BLUE_PIN = 14','example-weight-sensor-id'])
need('src/main.cpp',['ScaleManager::begin()','MqttManager::begin()','WebManager::begin()','TaskManager::begin()'])
need('src/SettingsManager.cpp',['my-app','NewTartiValue','RETAINED_WEIGHT','migrateLegacyFilesIfNeeded'])
need('src/ScaleManager.cpp',['HX711','MagazineManager::change','requestTare','stabilityToleranceG'])
need('src/MqttManager.cpp',['mqtt_client.h','mqtts://','skip_cert_common_name_check = false','testConnection','mqttSubscriptionAcknowledged','MQTT_TEST_MIN_FREE_HEAP_BYTES'])
need('src/WebSecurity.cpp',['SSSESSION','X-SmartScale-Request','SMART_SCALE_ADMIN_PASSWORD'])
need('src/OtaManager.cpp',['X-Image-SHA256','OTA_TARGET','Update.begin'])
need('src/WiFiManager.cpp',['WIFI_AP_STA','requestNetworkScan','WIFI_RECONNECT_INTERVAL_MS','WiFi.reconnect'])
need('src/DiagnosticsManager.cpp',['scaleTaskStackWords','certificate','watchdogResets','lastTestOutcome'])
need('data/index.html',['Current weight','Tare &amp; reset weight','/api/scale/tare'])
need('data/measurements.html',['Load cell 1','signalQuality','5 seconds'])
need('data/configuration.html',['Secure MQTT','scaleFactor1','mqtt-test-button','Configuration backup'])
need('data/diagnostics.html',['Scale health','MQTT CA certificate','/api/diagnostics'])

# Old v6 dependencies must not be active in code/build configuration.
active='\n'.join(text(p) for p in ['platformio.ini','src/main.cpp','src/WebManager.cpp','src/MqttManager.cpp'])
for old in ['AsyncElegantOTA.h','AsyncMqttClient.h']:
    if old in active: fail('old dependency still active: '+old)

# NVS key strings are limited to 15 characters by ESP32 Preferences/NVS.
s=text('include/AppConfig.h')
block=s.split('namespace NvsKey')[1].split('} // namespace NvsKey')[0]
for name,val in re.findall(r'constexpr char\s+(\w+)\[\]\s*=\s*"([^"]+)"',block):
    if len(val)>15: fail(f'NVS key {name}={val!r} exceeds 15 chars')

# No external CDN dependency: recovery/admin UI must work offline on the device LAN.
for p in list((root/'data').glob('*.html'))+[root/'src/AdminLoginPage.h',root/'src/WifiSettingsPage.h',root/'src/SystemUpdatePage.h']:
    s=p.read_text(errors='replace')
    if 'https://' in s or 'http://use.' in s: fail(f'external web dependency in {p.relative_to(root)}')

# Safety: publish threshold must be validated not to exceed change threshold.
need('src/WebManager.cpp',['Publish difference threshold cannot exceed the accepted-change threshold.'])

need('src/TaskManager.cpp',['RFIDTask','RFIDManager::begin()','MagazineManager::service()','SCALE_TASK_PRIORITY','SERVICE_TASK_PRIORITY'])
need('src/MagazineManager.cpp',['engine.change','engine.tick','queueWeightEvent(event)'])
need('src/TelemetryService.cpp',['MagazineManager::snapshot()','event.card','event.weight','event.difference'])
need('src/WebManager.cpp',['/api/magazine'])

# Keep SensorData records on the original four-field wire schema.
telemetry = text('src/TelemetryService.cpp')
if r'\"rfid\"' in telemetry: fail('unexpected RFID property in telemetry JSON')
if telemetry.count('appendRecord(payload, first, "Message", settings.idRfid, rfid);') != 2:
    fail('expected one dedicated RFID record in weight/ping and alive builders')
need('include/AppConfig.h', ['example-rfid-sensor-id'])
need('data/index.html',['active-rfid','last-rfid','magazine-state','/api/magazine','/api/rfid'])
print('Smart Scale v7.2 static validation passed.')
