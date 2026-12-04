#include "DiagnosticsManager.h"

#include <Arduino.h>
#include <SPIFFS.h>
#include <WiFi.h>
#include <esp_heap_caps.h>
#include <esp_system.h>

#include "AppConfig.h"
#include "AppState.h"
#include "CertificateManager.h"
#include "FilesystemManager.h"
#include "SettingsManager.h"
#include "TimeManager.h"
#include "VersionInfo.h"
#include "WebSecurity.h"

namespace
{
TaskHandle_t scaleTaskHandle = nullptr;
TaskHandle_t serviceTaskHandle = nullptr;

uint32_t bootCounter = 0;
uint32_t watchdogCounter = 0;
String resetText = "Unknown";

uint32_t wifiReconnectCount = 0;
uint8_t lastWifiDisconnectReason = 0;
uint32_t lastWifiDisconnectMs = 0;
uint32_t lastNtpSyncMs = 0;
uint32_t mqttConnectAttempts = 0;
uint32_t mqttReconnectCount = 0;
uint32_t lastMqttConnectMs = 0;
uint32_t lastMqttDisconnectMs = 0;
uint32_t lastMqttPublishMs = 0;
uint32_t lastMqttCommandMs = 0;
String lastMqttError;
String lastMqttTestOutcome;
String lastMqttTestMessage;
uint32_t lastMqttTestMs = 0;
uint32_t lastScaleSampleMs = 0;
uint32_t scaleFailureCount = 0;
uint32_t tareCount = 0;
uint32_t loginSuccessCount = 0;
uint32_t loginFailureCount = 0;

String jsonEscape(const String &value)
{
    String out; out.reserve(value.length() + 8);
    for (size_t i = 0; i < value.length(); ++i)
    {
        const char c = value[i];
        switch (c)
        {
        case '\\': out += "\\\\"; break;
        case '"': out += "\\\""; break;
        case '\n': out += "\\n"; break;
        case '\r': out += "\\r"; break;
        case '\t': out += "\\t"; break;
        default: if (static_cast<uint8_t>(c) >= 0x20) out += c; break;
        }
    }
    return out;
}

const char *resetReasonName(esp_reset_reason_t reason)
{
    switch (reason)
    {
    case ESP_RST_POWERON: return "Power-on reset";
    case ESP_RST_EXT: return "External reset";
    case ESP_RST_SW: return "Software restart";
    case ESP_RST_PANIC: return "Exception / panic";
    case ESP_RST_INT_WDT: return "Interrupt watchdog";
    case ESP_RST_TASK_WDT: return "Task watchdog";
    case ESP_RST_WDT: return "Other watchdog";
    case ESP_RST_DEEPSLEEP: return "Deep-sleep wake";
    case ESP_RST_BROWNOUT: return "Brownout";
    case ESP_RST_SDIO: return "SDIO reset";
    default: return "Unknown reset";
    }
}

uint32_t ageSeconds(uint32_t timestamp)
{
    if (timestamp == 0) return UINT32_MAX;
    return (millis() - timestamp) / 1000UL;
}

String ageJson(uint32_t timestamp)
{
    return timestamp == 0 ? "null" : String(ageSeconds(timestamp));
}

String boolJson(bool v) { return v ? "true" : "false"; }


} // namespace

void DiagnosticsManager::begin()
{
    const esp_reset_reason_t reason = esp_reset_reason();
    resetText = resetReasonName(reason);
    bootCounter = SettingsManager::getUInt(Config::NvsKey::BOOT_COUNT, 0) + 1;
    SettingsManager::saveUInt(Config::NvsKey::BOOT_COUNT, bootCounter);
    watchdogCounter = SettingsManager::getUInt(Config::NvsKey::WDT_COUNT, 0);
    if (reason == ESP_RST_TASK_WDT || reason == ESP_RST_INT_WDT || reason == ESP_RST_WDT)
    {
        ++watchdogCounter;
        SettingsManager::saveUInt(Config::NvsKey::WDT_COUNT, watchdogCounter);
    }
}

void DiagnosticsManager::registerTasks(TaskHandle_t scaleTask, TaskHandle_t serviceTask)
{
    scaleTaskHandle = scaleTask;
    serviceTaskHandle = serviceTask;
}

void DiagnosticsManager::recordWifiConnected()
{
    if (lastWifiDisconnectMs != 0) ++wifiReconnectCount;
}

void DiagnosticsManager::recordWifiDisconnected(uint8_t reason)
{
    lastWifiDisconnectReason = reason;
    lastWifiDisconnectMs = millis();
}

void DiagnosticsManager::recordMqttConnectAttempt() { ++mqttConnectAttempts; }
void DiagnosticsManager::recordMqttConnected()
{
    if (lastMqttDisconnectMs != 0) ++mqttReconnectCount;
    lastMqttConnectMs = millis();
    lastMqttError = "";
}
void DiagnosticsManager::recordMqttDisconnected() { lastMqttDisconnectMs = millis(); }
void DiagnosticsManager::recordMqttError(const String &message) { lastMqttError = message; }
void DiagnosticsManager::recordMqttPublish() { lastMqttPublishMs = millis(); }
void DiagnosticsManager::recordMqttCommand() { lastMqttCommandMs = millis(); }
void DiagnosticsManager::recordMqttTest(const String &outcome, const String &message)
{
    lastMqttTestOutcome = outcome;
    lastMqttTestMessage = message;
    lastMqttTestMs = millis();
}
void DiagnosticsManager::recordNtpSync() { lastNtpSyncMs = millis(); }
void DiagnosticsManager::recordScaleSample(bool success)
{
    if (success) lastScaleSampleMs = millis();
    else ++scaleFailureCount;
}
void DiagnosticsManager::recordTare() { ++tareCount; }
void DiagnosticsManager::recordLoginSuccess() { ++loginSuccessCount; }
void DiagnosticsManager::recordLoginFailure() { ++loginFailureCount; }
void DiagnosticsManager::recordControlledRestart() { resetText = "Controlled software restart"; }

uint32_t DiagnosticsManager::bootCount() { return bootCounter; }
uint32_t DiagnosticsManager::watchdogResetCount() { return watchdogCounter; }
String DiagnosticsManager::resetReasonText() { return resetText; }

String DiagnosticsManager::json()
{
    const uint32_t freeHeap = heap_caps_get_free_size(MALLOC_CAP_8BIT);
    const uint32_t minHeap = heap_caps_get_minimum_free_size(MALLOC_CAP_8BIT);
    const uint32_t largestBlock = heap_caps_get_largest_free_block(MALLOC_CAP_8BIT);
    const size_t fsTotal = FilesystemManager::isReady() ? SPIFFS.totalBytes() : 0;
    const size_t fsUsed = FilesystemManager::isReady() ? SPIFFS.usedBytes() : 0;
    const UBaseType_t scaleStack = scaleTaskHandle ? uxTaskGetStackHighWaterMark(scaleTaskHandle) : 0;
    const UBaseType_t serviceStack = serviceTaskHandle ? uxTaskGetStackHighWaterMark(serviceTaskHandle) : 0;

    const CertificateInfo certInfo = CertificateManager::inspect(settings.mqttCaCert);
    const bool certValid = certInfo.present && certInfo.validPem && !certInfo.expired && !certInfo.notYetValid;
    const bool scaleFresh = lastScaleSampleMs != 0 && (millis() - lastScaleSampleMs) <= Config::SCALE_STALE_AFTER_MS;
    const bool scaleHealthy = appState.scale.healthy && scaleFresh;

    String json;
    json.reserve(3500);
    json = "{";
    json += "\"firmware\":{\"name\":\"" + String(VersionInfo::FIRMWARE_NAME) + "\",\"version\":\"" + String(VersionInfo::FIRMWARE_VERSION) + "\",\"buildDate\":\"" __DATE__ "\",\"buildTime\":\"" __TIME__ "\",\"buildId\":\"" + String(VersionInfo::BUILD_ID) + "\",\"board\":\"" + String(VersionInfo::BOARD_NAME) + "\",\"uptimeSec\":" + String(millis()/1000UL) + ",\"bootCount\":" + String(bootCounter) + ",\"resetReason\":\"" + jsonEscape(resetText) + "\",\"watchdogResets\":" + String(watchdogCounter) + "},";
    json += "\"memory\":{\"freeHeapBytes\":" + String(freeHeap) + ",\"minimumFreeHeapBytes\":" + String(minHeap) + ",\"largestFreeBlockBytes\":" + String(largestBlock) + ",\"spiffsMounted\":" + boolJson(FilesystemManager::isReady()) + ",\"spiffsUsedBytes\":" + String(fsUsed) + ",\"spiffsTotalBytes\":" + String(fsTotal) + ",\"scaleTaskStackWords\":" + String(scaleStack) + ",\"serviceTaskStackWords\":" + String(serviceStack) + "},";
    json += "\"wifi\":{\"connected\":" + boolJson(appState.network.wifiConnected) + ",\"rssi\":" + String(appState.network.wifiConnected ? WiFi.RSSI() : -127) + ",\"reconnects\":" + String(wifiReconnectCount) + ",\"lastDisconnectReason\":" + String(lastWifiDisconnectReason) + ",\"lastDisconnectAgeSec\":" + ageJson(lastWifiDisconnectMs) + ",\"timeSynchronized\":" + boolJson(TimeManager::systemTimeValid()) + ",\"lastNtpAgeSec\":" + ageJson(lastNtpSyncMs) + "},";
    json += "\"mqtt\":{\"broker\":\"" + jsonEscape(settings.mqttHost) + ":" + String(settings.mqttPort) + "\",\"connected\":" + boolJson(appState.network.mqttConnected) + ",\"tls\":" + boolJson(settings.mqttTlsEnabled) + ",\"connectAttempts\":" + String(mqttConnectAttempts) + ",\"reconnects\":" + String(mqttReconnectCount) + ",\"lastPublishAgeSec\":" + ageJson(lastMqttPublishMs) + ",\"lastCommandAgeSec\":" + ageJson(lastMqttCommandMs) + ",\"lastError\":\"" + jsonEscape(lastMqttError) + "\",\"lastTestOutcome\":\"" + jsonEscape(lastMqttTestOutcome) + "\",\"lastTestMessage\":\"" + jsonEscape(lastMqttTestMessage) + "\",\"lastTestAgeSec\":" + ageJson(lastMqttTestMs) + "},";
    json += "\"certificate\":{\"configured\":" + boolJson(settings.mqttCaCert.length() > 0) + ",\"valid\":" + boolJson(certValid) + ",\"subject\":\"" + jsonEscape(certInfo.subject) + "\",\"issuer\":\"" + jsonEscape(certInfo.issuer) + "\",\"validUntil\":\"" + jsonEscape(certInfo.validTo) + "\",\"fingerprint\":\"" + jsonEscape(certInfo.sha256Fingerprint) + "\",\"error\":\"" + jsonEscape(certInfo.error) + "\"},";
    json += "\"scale\":{\"healthy\":" + boolJson(scaleHealthy) + ",\"loadCell1Ready\":" + boolJson(appState.scale.loadCell1Ready) + ",\"loadCell2Ready\":" + boolJson(appState.scale.loadCell2Ready) + ",\"weightG\":" + String(appState.scale.weightG) + ",\"differenceG\":" + String(appState.scale.differenceG) + ",\"loadCell1G\":" + String(appState.scale.loadCell1G) + ",\"loadCell2G\":" + String(appState.scale.loadCell2G) + ",\"combinedRelativeG\":" + String(appState.scale.combinedRelativeG) + ",\"lastSampleAgeSec\":" + ageJson(lastScaleSampleMs) + ",\"failureCount\":" + String(scaleFailureCount) + ",\"tareCount\":" + String(tareCount) + ",\"acceptedChanges\":" + String(appState.scale.acceptedChangeCount) + "},";
    json += "\"security\":{\"activeSessions\":" + String(WebSecurity::activeSessionCount()) + ",\"loginSuccesses\":" + String(loginSuccessCount) + ",\"loginFailures\":" + String(loginFailureCount) + "},";
    json += "\"ota\":{\"lastResult\":\"" + jsonEscape(SettingsManager::getString(Config::NvsKey::OTA_RESULT, "never")) + "\",\"lastTarget\":\"" + jsonEscape(SettingsManager::getString(Config::NvsKey::OTA_TARGET, "")) + "\",\"lastSha256\":\"" + jsonEscape(SettingsManager::getString(Config::NvsKey::OTA_SHA256, "")) + "\"}";
    json += "}";
    return json;
}
