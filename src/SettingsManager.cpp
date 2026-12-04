#include "SettingsManager.h"

#include <Preferences.h>
#include <SPIFFS.h>
#include <cmath>

#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

#include "AppConfig.h"
#include "AppState.h"
#include "FilesystemManager.h"

namespace
{
Preferences preferences;
SemaphoreHandle_t settingsMutex = nullptr;
bool preferencesReady = false;

bool lockSettings()
{
    return settingsMutex != nullptr &&
           xSemaphoreTake(settingsMutex, pdMS_TO_TICKS(300)) == pdTRUE;
}

void unlockSettings()
{
    if (settingsMutex != nullptr) xSemaphoreGive(settingsMutex);
}

String readLegacyString(const char *path)
{
    if (!FilesystemManager::isReady()) return "";
    File file = SPIFFS.open(path, FILE_READ);
    if (!file || file.isDirectory()) return "";
    String value = file.readStringUntil('\n');
    file.close();
    value.trim();
    return value;
}

bool legacyFilesExist()
{
    if (!FilesystemManager::isReady()) return false;
    return SPIFFS.exists(Config::LegacyPath::SSID) ||
           SPIFFS.exists(Config::LegacyPath::PASSWORD) ||
           SPIFFS.exists(Config::LegacyPath::IP) ||
           SPIFFS.exists(Config::LegacyPath::ALIVE_INTERVAL);
}

bool putStringChecked(const char *key, const String &value)
{
    preferences.putString(key, value);
    return preferences.isKey(key) && preferences.getString(key, "") == value;
}

bool putIntChecked(const char *key, int value)
{
    preferences.putInt(key, value);
    return preferences.getInt(key, value - 1) == value;
}

bool putFloatChecked(const char *key, float value)
{
    preferences.putFloat(key, value);
    return fabsf(preferences.getFloat(key, value + 1.0f) - value) < 0.0001f;
}

bool writeAllSettingsToNvs(const AppSettings &source)
{
    bool ok = true;
    ok = putStringChecked(Config::NvsKey::WIFI_SSID, source.wifiSsid) && ok;
    ok = putStringChecked(Config::NvsKey::WIFI_PASSWORD, source.wifiPassword) && ok;
    ok = putStringChecked(Config::NvsKey::LAST_IP, source.persistedIp) && ok;
    ok = putStringChecked(Config::NvsKey::NODE_ID, source.nodeId) && ok;
    ok = putStringChecked(Config::NvsKey::MQTT_HOST, source.mqttHost) && ok;
    ok = (preferences.putUInt(Config::NvsKey::MQTT_PORT, source.mqttPort) > 0) && ok;
    ok = putStringChecked(Config::NvsKey::MQTT_PUBLISH, source.mqttPublishTopic) && ok;
    ok = putStringChecked(Config::NvsKey::MQTT_SUBSCRIBE, source.mqttSubscribeTopic) && ok;
    ok = (preferences.putUInt(Config::NvsKey::MQTT_QOS, source.mqttQos) > 0) && ok;
    ok = putStringChecked(Config::NvsKey::MQTT_USERNAME, source.mqttUsername) && ok;
    ok = putStringChecked(Config::NvsKey::MQTT_PASSWORD, source.mqttPassword) && ok;
    ok = putStringChecked(Config::NvsKey::MQTT_CLIENT_ID, source.mqttClientId) && ok;
    ok = (preferences.putUInt(Config::NvsKey::MQTT_KEEPALIVE, source.mqttKeepAliveSec) > 0) && ok;
    ok = (preferences.putBool(Config::NvsKey::MQTT_CLEAN, source.mqttCleanSession) > 0) && ok;
    ok = (preferences.putBool(Config::NvsKey::MQTT_RETAIN, source.mqttPublishRetain) > 0) && ok;
    ok = (preferences.putBool(Config::NvsKey::MQTT_TLS, source.mqttTlsEnabled) > 0) && ok;
    ok = putStringChecked(Config::NvsKey::MQTT_CA, source.mqttCaCert) && ok;
    ok = (preferences.putUInt(Config::NvsKey::ALIVE_INTERVAL, source.aliveIntervalSec) > 0) && ok;

    ok = putFloatChecked(Config::NvsKey::SCALE_FACTOR_1, source.scaleFactor1) && ok;
    ok = putFloatChecked(Config::NvsKey::SCALE_FACTOR_2, source.scaleFactor2) && ok;
    ok = putIntChecked(Config::NvsKey::CHANGE_THRESHOLD, source.weightChangeThresholdG) && ok;
    ok = putIntChecked(Config::NvsKey::PUBLISH_THRESHOLD, source.publishDifferenceThresholdG) && ok;
    ok = putIntChecked(Config::NvsKey::ACTIVITY_THRESHOLD, source.activityBlinkThresholdG) && ok;
    ok = putIntChecked(Config::NvsKey::ZERO_CLAMP, source.zeroClampG) && ok;
    ok = putIntChecked(Config::NvsKey::STABILITY_TOL, source.stabilityToleranceG) && ok;
    ok = (preferences.putUInt(Config::NvsKey::HX_SAMPLES, source.hx711Samples) > 0) && ok;

    ok = putStringChecked(Config::NvsKey::ID_WEIGHT, source.idWeight) && ok;
    ok = putStringChecked(Config::NvsKey::ID_DIFFERENCE, source.idDifference) && ok;
    ok = putStringChecked(Config::NvsKey::ID_SIGNAL, source.idSignalStrength) && ok;
    ok = putStringChecked(Config::NvsKey::ID_ALIVE, source.idAlive) && ok;
    ok = putStringChecked(Config::NvsKey::ID_PING, source.idPing) && ok;
    ok = putStringChecked(Config::NvsKey::ID_RFID, source.idRfid) && ok;
    return ok;
}

void migrateLegacyFilesIfNeeded()
{
    const uint16_t schema = preferences.getUShort(Config::NvsKey::SCHEMA, 0);
    if (schema >= Config::SETTINGS_SCHEMA_VERSION) return;

    AppSettings migrated;
    if (legacyFilesExist())
    {
        migrated.wifiSsid = readLegacyString(Config::LegacyPath::SSID);
        migrated.wifiPassword = readLegacyString(Config::LegacyPath::PASSWORD);
        if (migrated.wifiPassword == "myNull") migrated.wifiPassword = "";
        const String oldIp = readLegacyString(Config::LegacyPath::IP);
        if (oldIp.length()) migrated.persistedIp = oldIp;
        const String alive = readLegacyString(Config::LegacyPath::ALIVE_INTERVAL);
        const long parsed = alive.toInt();
        if (parsed > 0) migrated.aliveIntervalSec = static_cast<uint32_t>(parsed);
    }

    // Smart_Scale_VSC_v6 stored the accumulated weight in a second Preferences
    // namespace (my-app/NewTartiValue). Import it once so an upgrade does not
    // lose the current inventory estimate.
    Preferences legacyWeight;
    if (legacyWeight.begin(Config::LEGACY_WEIGHT_NAMESPACE, true))
    {
        const uint32_t oldWeight = legacyWeight.getUInt("NewTartiValue", 0);
        legacyWeight.end();
        preferences.putUInt(Config::NvsKey::RETAINED_WEIGHT, oldWeight);
    }

    writeAllSettingsToNvs(migrated);
    preferences.putUShort(Config::NvsKey::SCHEMA, Config::SETTINGS_SCHEMA_VERSION);
}

void loadLocked()
{
    settings.wifiSsid = preferences.getString(Config::NvsKey::WIFI_SSID, "");
    settings.wifiPassword = preferences.getString(Config::NvsKey::WIFI_PASSWORD, "");
    settings.persistedIp = preferences.getString(Config::NvsKey::LAST_IP, "NaV");

    settings.nodeId = preferences.getString(Config::NvsKey::NODE_ID, Config::DEFAULT_NODE_ID);
    settings.mqttHost = preferences.getString(Config::NvsKey::MQTT_HOST, Config::DEFAULT_MQTT_HOST);
    settings.mqttPort = static_cast<uint16_t>(preferences.getUInt(Config::NvsKey::MQTT_PORT, Config::DEFAULT_MQTT_PORT));
    settings.mqttPublishTopic = preferences.getString(Config::NvsKey::MQTT_PUBLISH, Config::DEFAULT_MQTT_PUBLISH_TOPIC);
    settings.mqttSubscribeTopic = preferences.getString(Config::NvsKey::MQTT_SUBSCRIBE, "");
    if (!settings.mqttSubscribeTopic.length()) settings.mqttSubscribeTopic = settings.nodeId + "/Command";
    const uint32_t storedQos = preferences.getUInt(Config::NvsKey::MQTT_QOS, Config::DEFAULT_MQTT_QOS);
    settings.mqttQos = static_cast<uint8_t>(storedQos > 2U ? 2U : storedQos);
    settings.mqttUsername = preferences.getString(Config::NvsKey::MQTT_USERNAME, "");
    settings.mqttPassword = preferences.getString(Config::NvsKey::MQTT_PASSWORD, "");
    settings.mqttClientId = preferences.getString(Config::NvsKey::MQTT_CLIENT_ID, "");
    settings.mqttKeepAliveSec = static_cast<uint16_t>(preferences.getUInt(Config::NvsKey::MQTT_KEEPALIVE, 60));
    if (settings.mqttKeepAliveSec < 5) settings.mqttKeepAliveSec = 60;
    settings.mqttCleanSession = preferences.getBool(Config::NvsKey::MQTT_CLEAN, true);
    settings.mqttPublishRetain = preferences.getBool(Config::NvsKey::MQTT_RETAIN, false);
    settings.mqttTlsEnabled = preferences.getBool(Config::NvsKey::MQTT_TLS, false);
    settings.mqttCaCert = preferences.getString(Config::NvsKey::MQTT_CA, "");

    settings.aliveIntervalSec = preferences.getUInt(Config::NvsKey::ALIVE_INTERVAL, Config::DEFAULT_ALIVE_INTERVAL_SEC);
    if (settings.aliveIntervalSec == 0) settings.aliveIntervalSec = Config::DEFAULT_ALIVE_INTERVAL_SEC;

    settings.scaleFactor1 = preferences.getFloat(Config::NvsKey::SCALE_FACTOR_1, Config::DEFAULT_SCALE_FACTOR_1);
    settings.scaleFactor2 = preferences.getFloat(Config::NvsKey::SCALE_FACTOR_2, Config::DEFAULT_SCALE_FACTOR_2);
    settings.weightChangeThresholdG = max(1, preferences.getInt(Config::NvsKey::CHANGE_THRESHOLD, Config::DEFAULT_WEIGHT_CHANGE_THRESHOLD_G));
    settings.publishDifferenceThresholdG = max(0, preferences.getInt(Config::NvsKey::PUBLISH_THRESHOLD, Config::DEFAULT_PUBLISH_DIFFERENCE_THRESHOLD_G));
    settings.activityBlinkThresholdG = max(0, preferences.getInt(Config::NvsKey::ACTIVITY_THRESHOLD, Config::DEFAULT_ACTIVITY_BLINK_THRESHOLD_G));
    settings.zeroClampG = max(0, preferences.getInt(Config::NvsKey::ZERO_CLAMP, Config::DEFAULT_ZERO_CLAMP_G));
    settings.stabilityToleranceG = max(0, preferences.getInt(Config::NvsKey::STABILITY_TOL, Config::DEFAULT_STABILITY_TOLERANCE_G));
    settings.hx711Samples = static_cast<uint8_t>(constrain(preferences.getUInt(Config::NvsKey::HX_SAMPLES, Config::DEFAULT_HX711_SAMPLES), 1U, 50U));

    settings.idWeight = preferences.getString(Config::NvsKey::ID_WEIGHT, Config::ID_WEIGHT);
    settings.idDifference = preferences.getString(Config::NvsKey::ID_DIFFERENCE, Config::ID_DIFFERENCE);
    settings.idSignalStrength = preferences.getString(Config::NvsKey::ID_SIGNAL, Config::ID_SIGNAL_STRENGTH);
    settings.idAlive = preferences.getString(Config::NvsKey::ID_ALIVE, Config::ID_ALIVE);
    settings.idPing = preferences.getString(Config::NvsKey::ID_PING, Config::ID_PING);
    settings.idRfid = preferences.getString(Config::NvsKey::ID_RFID, Config::ID_RFID);

    appState.scale.weightG = static_cast<int>(preferences.getUInt(Config::NvsKey::RETAINED_WEIGHT, 0));
}
} // namespace

bool SettingsManager::begin()
{
    if (settingsMutex == nullptr) settingsMutex = xSemaphoreCreateMutex();
    if (settingsMutex == nullptr) return false;
    preferencesReady = preferences.begin(Config::NVS_NAMESPACE, false);
    if (!preferencesReady) return false;
    migrateLegacyFilesIfNeeded();
    load();
    return true;
}

void SettingsManager::load()
{
    if (!preferencesReady || !lockSettings()) return;
    loadLocked();
    unlockSettings();
}

bool SettingsManager::saveAll(const AppSettings &source, bool applyRuntime)
{
    if (!preferencesReady || !lockSettings()) return false;
    const bool ok = writeAllSettingsToNvs(source);
    if (ok && applyRuntime) settings = source;
    unlockSettings();
    return ok;
}

bool SettingsManager::saveString(const char *key, const String &value)
{
    if (!preferencesReady || !lockSettings()) return false;
    const bool ok = putStringChecked(key, value);
    unlockSettings();
    return ok;
}

String SettingsManager::getString(const char *key, const String &defaultValue)
{
    if (!preferencesReady || !lockSettings()) return defaultValue;
    const String value = preferences.getString(key, defaultValue);
    unlockSettings();
    return value;
}

void SettingsManager::savePositiveUInt(const char *key, const String &value, uint32_t &target)
{
    const long parsed = value.toInt();
    if (parsed <= 0) return;
    if (saveUInt(key, static_cast<uint32_t>(parsed))) target = static_cast<uint32_t>(parsed);
}

void SettingsManager::saveFloat(const char *key, const String &value, float &target)
{
    const float parsed = value.toFloat();
    if (!isfinite(parsed) || !preferencesReady || !lockSettings()) return;
    const bool ok = putFloatChecked(key, parsed);
    if (ok) target = parsed;
    unlockSettings();
}

void SettingsManager::saveNonNegativeFloat(const char *key, const String &value, float &target)
{
    const float parsed = max(0.0f, value.toFloat());
    if (!isfinite(parsed) || !preferencesReady || !lockSettings()) return;
    const bool ok = putFloatChecked(key, parsed);
    if (ok) target = parsed;
    unlockSettings();
}

void SettingsManager::saveInt(const char *key, const String &value, int &target)
{
    const int parsed = value.toInt();
    if (!preferencesReady || !lockSettings()) return;
    const bool ok = putIntChecked(key, parsed);
    if (ok) target = parsed;
    unlockSettings();
}

bool SettingsManager::saveUInt(const char *key, uint32_t value)
{
    if (!preferencesReady || !lockSettings()) return false;
    const bool ok = preferences.putUInt(key, value) > 0 || preferences.getUInt(key, value + 1) == value;
    unlockSettings();
    return ok;
}

uint32_t SettingsManager::getUInt(const char *key, uint32_t defaultValue)
{
    if (!preferencesReady || !lockSettings()) return defaultValue;
    const uint32_t value = preferences.getUInt(key, defaultValue);
    unlockSettings();
    return value;
}

void SettingsManager::factoryReset()
{
    if (!preferencesReady || !lockSettings()) return;
    preferences.clear();
    preferences.putUShort(Config::NvsKey::SCHEMA, Config::SETTINGS_SCHEMA_VERSION);
    unlockSettings();

    // Do not allow the legacy v6 files to be imported again after reset.
    if (FilesystemManager::isReady())
    {
        const char *legacy[] = {Config::LegacyPath::SSID, Config::LegacyPath::PASSWORD, Config::LegacyPath::IP, Config::LegacyPath::ALIVE_INTERVAL};
        for (const char *path : legacy) if (SPIFFS.exists(path)) SPIFFS.remove(path);
    }

    // A factory reset is intended to return the Smart Scale to a clean
    // commissioning state, including its accumulated weight baseline.
    Preferences legacyWeight;
    if (legacyWeight.begin(Config::LEGACY_WEIGHT_NAMESPACE, false))
    {
        legacyWeight.clear();
        legacyWeight.end();
    }

    settings = AppSettings();
    appState.scale = ScaleState();
}
