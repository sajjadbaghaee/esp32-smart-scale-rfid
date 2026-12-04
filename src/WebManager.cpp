#include "RFIDManager.h"
#include "MagazineManager.h"
#include "WebManager.h"

#include <Arduino.h>
#include <ESPAsyncWebServer.h>
#include <SPIFFS.h>
#include <WiFi.h>
#include <cstdlib>
#include <cmath>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "AdminLoginPage.h"
#include "AppConfig.h"
#include "AppState.h"
#include "CertificateManager.h"
#include "DiagnosticsManager.h"
#include "FilesystemManager.h"
#include "MqttManager.h"
#include "OtaManager.h"
#include "ScaleManager.h"
#include "SettingsManager.h"
#include "SharedUiCss.h"
#include "WebSecurity.h"
#include "WifiSettingsPage.h"
#include "WiFiManager.h"
#include "VersionInfo.h"

namespace
{
AsyncWebServer server(80);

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

void addSecurityHeaders(AsyncWebServerResponse *response)
{
    if (!response) return;
    response->addHeader("X-Content-Type-Options", "nosniff");
    response->addHeader("X-Frame-Options", "DENY");
    response->addHeader("Referrer-Policy", "no-referrer");
    response->addHeader("Cross-Origin-Resource-Policy", "same-origin");
    response->addHeader("Content-Security-Policy",
        "default-src 'self' data:; style-src 'self' 'unsafe-inline'; script-src 'self' 'unsafe-inline'; connect-src 'self'; img-src 'self' data:; object-src 'none'; base-uri 'none'; frame-ancestors 'none'; form-action 'self'");
}

void addNoStoreHeaders(AsyncWebServerResponse *response)
{
    response->addHeader("Cache-Control", "no-store, no-cache, must-revalidate, max-age=0");
    response->addHeader("Pragma", "no-cache");
    addSecurityHeaders(response);
}

void addAssetCacheHeaders(AsyncWebServerResponse *response)
{
    response->addHeader("Cache-Control", "public, max-age=31536000, immutable");
    addSecurityHeaders(response);
}

void sendJson(AsyncWebServerRequest *request, int code, const String &body)
{
    AsyncWebServerResponse *response = request->beginResponse(code, "application/json", body);
    addNoStoreHeaders(response);
    request->send(response);
}

String postValue(AsyncWebServerRequest *request, const char *name)
{
    if (!request || !request->hasParam(name, true)) return "";
    const AsyncWebParameter *p = request->getParam(name, true);
    return p ? p->value() : String("");
}

bool parseUnsigned(AsyncWebServerRequest *request, const char *name, uint32_t minValue, uint32_t maxValue, uint32_t &out, String &error)
{
    String text = postValue(request, name); text.trim();
    char *end = nullptr;
    const unsigned long value = strtoul(text.c_str(), &end, 10);
    if (!text.length() || end == text.c_str() || *end != '\0' || value < minValue || value > maxValue)
    {
        error = String(name) + " is outside the allowed range.";
        return false;
    }
    out = static_cast<uint32_t>(value);
    return true;
}

bool parseInt(AsyncWebServerRequest *request, const char *name, long minValue, long maxValue, int &out, String &error)
{
    String text = postValue(request, name); text.trim();
    char *end = nullptr;
    const long value = strtol(text.c_str(), &end, 10);
    if (!text.length() || end == text.c_str() || *end != '\0' || value < minValue || value > maxValue)
    {
        error = String(name) + " is outside the allowed range.";
        return false;
    }
    out = static_cast<int>(value);
    return true;
}

bool parseFloat(AsyncWebServerRequest *request, const char *name, float minValue, float maxValue, float &out, String &error)
{
    String text = postValue(request, name); text.trim();
    char *end = nullptr;
    const float value = strtof(text.c_str(), &end);
    if (!text.length() || end == text.c_str() || *end != '\0' || !std::isfinite(value) || value < minValue || value > maxValue)
    {
        error = String(name) + " is outside the allowed range.";
        return false;
    }
    out = value;
    return true;
}

bool requiredText(AsyncWebServerRequest *request, const char *name, size_t maxLen, String &out, String &error)
{
    out = postValue(request, name); out.trim();
    if (!out.length()) { error = String(name) + " is required."; return false; }
    if (out.length() > maxLen) { error = String(name) + " is too long."; return false; }
    return true;
}

bool validateMqttTopic(const String &topic, bool publishTopic, String &error)
{
    if (!topic.length() || topic.length() > 128)
    {
        error = "MQTT topic must contain 1-128 characters.";
        return false;
    }
    if (publishTopic && (topic.indexOf('#') >= 0 || topic.indexOf('+') >= 0))
    {
        error = "Publish topic cannot contain MQTT wildcards.";
        return false;
    }
    return true;
}

void scheduleRestart()
{
    xTaskCreate([](void *)
    {
        DiagnosticsManager::recordControlledRestart();
        vTaskDelay(pdMS_TO_TICKS(2200));
        ESP.restart();
        vTaskDelete(nullptr);
    }, "SettingsRestart", 2048, nullptr, 1, nullptr);
}

String measurementsJson()
{
    const int rssi = appState.network.wifiConnected ? WiFi.RSSI() : -127;
    const int quality = appState.network.wifiConnected ? constrain((100 + rssi) * 2, 0, 100) : 0;
    const bool scaleFresh = appState.scale.lastSampleMs != 0 &&
                            (millis() - appState.scale.lastSampleMs) <= Config::SCALE_STALE_AFTER_MS;
    const bool scaleHealthy = appState.scale.healthy && scaleFresh;
    String json; json.reserve(520);
    json = "{\"uptimeMs\":" + String(millis());
    json += ",\"weight\":" + String(appState.scale.weightG);
    json += ",\"difference\":" + String(appState.scale.differenceG);
    json += ",\"loadCell1\":" + String(appState.scale.loadCell1G);
    json += ",\"loadCell2\":" + String(appState.scale.loadCell2G);
    json += ",\"relative\":" + String(appState.scale.combinedRelativeG);
    json += ",\"rssi\":" + String(rssi);
    json += ",\"signalQuality\":" + String(quality);
    json += ",\"scaleHealthy\":" + String(scaleHealthy ? "true" : "false");
    json += ",\"wifiConnected\":" + String(appState.network.wifiConnected ? "true" : "false");
    json += ",\"mqttConnected\":" + String(appState.network.mqttConnected ? "true" : "false");
    json += ",\"nodeId\":\"" + jsonEscape(settings.nodeId) + "\"}";
    return json;
}

String wifiStatusJson()
{
    String connectedSsid = WiFi.status() == WL_CONNECTED ? WiFi.SSID() : "";
    String json; json.reserve(320);
    json = "{\"mode\":\"" + jsonEscape(WiFiManager::modeLabel()) + "\"";
    json += ",\"connectedSsid\":\"" + jsonEscape(connectedSsid) + "\"";
    json += ",\"savedSsid\":\"" + jsonEscape(settings.wifiSsid) + "\"";
    json += ",\"ip\":\"" + jsonEscape(WiFiManager::activeIpAddress()) + "\"";
    json += ",\"persistedIp\":\"" + jsonEscape(settings.persistedIp) + "\"";
    json += ",\"apMode\":" + String(WiFiManager::isAccessPointMode() ? "true" : "false") + "}";
    return json;
}

String configurationJson()
{
    String json; json.reserve(2700);
    json = "{\"nodeId\":\"" + jsonEscape(settings.nodeId) + "\"";
    json += ",\"aliveIntervalSec\":" + String(settings.aliveIntervalSec);
    json += ",\"mqttHost\":\"" + jsonEscape(settings.mqttHost) + "\"";
    json += ",\"mqttPort\":" + String(settings.mqttPort);
    json += ",\"mqttPublishTopic\":\"" + jsonEscape(settings.mqttPublishTopic) + "\"";
    json += ",\"mqttSubscribeTopic\":\"" + jsonEscape(settings.mqttSubscribeTopic) + "\"";
    json += ",\"mqttQos\":" + String(settings.mqttQos);
    json += ",\"mqttUsername\":\"" + jsonEscape(settings.mqttUsername) + "\"";
    json += ",\"mqttPasswordStored\":" + String(settings.mqttPassword.length() ? "true" : "false");
    json += ",\"mqttClientId\":\"" + jsonEscape(settings.mqttClientId) + "\"";
    json += ",\"mqttKeepAliveSec\":" + String(settings.mqttKeepAliveSec);
    json += ",\"mqttCleanSession\":" + String(settings.mqttCleanSession ? "true" : "false");
    json += ",\"mqttPublishRetain\":" + String(settings.mqttPublishRetain ? "true" : "false");
    json += ",\"mqttTlsEnabled\":" + String(settings.mqttTlsEnabled ? "true" : "false");
    json += ",\"mqttCaStored\":" + String(settings.mqttCaCert.length() ? "true" : "false");
    json += ",\"mqttCaLength\":" + String(settings.mqttCaCert.length());
    json += ",\"scaleFactor1\":" + String(settings.scaleFactor1, 4);
    json += ",\"scaleFactor2\":" + String(settings.scaleFactor2, 4);
    json += ",\"weightChangeThresholdG\":" + String(settings.weightChangeThresholdG);
    json += ",\"publishDifferenceThresholdG\":" + String(settings.publishDifferenceThresholdG);
    json += ",\"activityBlinkThresholdG\":" + String(settings.activityBlinkThresholdG);
    json += ",\"zeroClampG\":" + String(settings.zeroClampG);
    json += ",\"stabilityToleranceG\":" + String(settings.stabilityToleranceG);
    json += ",\"hx711Samples\":" + String(settings.hx711Samples);
    json += ",\"idWeight\":\"" + jsonEscape(settings.idWeight) + "\"";
    json += ",\"idDifference\":\"" + jsonEscape(settings.idDifference) + "\"";
    json += ",\"idSignalStrength\":\"" + jsonEscape(settings.idSignalStrength) + "\"";
    json += ",\"idAlive\":\"" + jsonEscape(settings.idAlive) + "\"";
    json += ",\"idPing\":\"" + jsonEscape(settings.idPing) + "\"";
    json += ",\"idRfid\":\"" + jsonEscape(settings.idRfid) + "\"}";
    return json;
}

bool buildConfigurationCandidate(AsyncWebServerRequest *request, AppSettings &candidate, String &error)
{
    candidate = settings;
    if (!requiredText(request, "nodeId", 48, candidate.nodeId, error)) return false;
    if (!requiredText(request, "mqttHost", 128, candidate.mqttHost, error)) return false;
    if (!requiredText(request, "mqttPublishTopic", 128, candidate.mqttPublishTopic, error)) return false;

    String subscribe = postValue(request, "mqttSubscribeTopic"); subscribe.trim();
    candidate.mqttSubscribeTopic = subscribe.length() ? subscribe : candidate.nodeId + "/Command";
    if (!validateMqttTopic(candidate.mqttPublishTopic, true, error) || !validateMqttTopic(candidate.mqttSubscribeTopic, false, error)) return false;

    uint32_t u = 0;
    if (!parseUnsigned(request, "mqttPort", 1, 65535, u, error)) return false; candidate.mqttPort = static_cast<uint16_t>(u);
    if (!parseUnsigned(request, "mqttQos", 0, 2, u, error)) return false; candidate.mqttQos = static_cast<uint8_t>(u);
    if (!parseUnsigned(request, "mqttKeepAliveSec", 5, 3600, u, error)) return false; candidate.mqttKeepAliveSec = static_cast<uint16_t>(u);
    if (!parseUnsigned(request, "aliveIntervalSec", 1, 86400, candidate.aliveIntervalSec, error)) return false;

    candidate.mqttUsername = postValue(request, "mqttUsername"); candidate.mqttUsername.trim();
    if (candidate.mqttUsername.length() > 128) { error = "MQTT username is too long."; return false; }
    const bool clearMqttCredentials = postValue(request, "clearMqttCredentials") == "1";
    String mqttPassword = postValue(request, "mqttPassword");
    if (clearMqttCredentials) { candidate.mqttUsername = ""; candidate.mqttPassword = ""; }
    else if (mqttPassword.length()) candidate.mqttPassword = mqttPassword;

    candidate.mqttClientId = postValue(request, "mqttClientId"); candidate.mqttClientId.trim();
    if (candidate.mqttClientId.length() > 128) { error = "MQTT client ID is too long."; return false; }
    candidate.mqttCleanSession = postValue(request, "mqttCleanSession") == "1";
    candidate.mqttPublishRetain = postValue(request, "mqttPublishRetain") == "1";
    candidate.mqttTlsEnabled = postValue(request, "mqttTlsEnabled") == "1";

    const bool clearCa = postValue(request, "clearMqttCaCert") == "1";
    String submittedCa = postValue(request, "mqttCaCert");
    if (submittedCa.length() > Config::MQTT_CA_CERT_MAX_LENGTH + 256) { error = "The submitted MQTT CA certificate is too large."; return false; }
    if (clearCa) candidate.mqttCaCert = "";
    else if (submittedCa.length())
    {
        submittedCa = CertificateManager::normalizePem(submittedCa);
        if (!CertificateManager::validatePem(submittedCa, error)) return false;
        candidate.mqttCaCert = submittedCa;
    }
    if (candidate.mqttTlsEnabled && !CertificateManager::validatePem(candidate.mqttCaCert, error)) return false;

    if (!parseFloat(request, "scaleFactor1", -100000.0f, 100000.0f, candidate.scaleFactor1, error) || fabsf(candidate.scaleFactor1) < 0.0001f)
    { if (!error.length()) error = "Scale factor 1 cannot be zero."; return false; }
    if (!parseFloat(request, "scaleFactor2", -100000.0f, 100000.0f, candidate.scaleFactor2, error) || fabsf(candidate.scaleFactor2) < 0.0001f)
    { if (!error.length()) error = "Scale factor 2 cannot be zero."; return false; }
    if (!parseInt(request, "weightChangeThresholdG", 1, 1000000, candidate.weightChangeThresholdG, error)) return false;
    if (!parseInt(request, "publishDifferenceThresholdG", 0, 1000000, candidate.publishDifferenceThresholdG, error)) return false;
    if (candidate.publishDifferenceThresholdG > candidate.weightChangeThresholdG)
    {
        error = "Publish difference threshold cannot exceed the accepted-change threshold.";
        return false;
    }
    if (!parseInt(request, "activityBlinkThresholdG", 0, 1000000, candidate.activityBlinkThresholdG, error)) return false;
    if (!parseInt(request, "zeroClampG", 0, 1000000, candidate.zeroClampG, error)) return false;
    if (!parseInt(request, "stabilityToleranceG", 0, 10000, candidate.stabilityToleranceG, error)) return false;
    if (!parseUnsigned(request, "hx711Samples", 1, 50, u, error)) return false; candidate.hx711Samples = static_cast<uint8_t>(u);

    struct Binding { const char *name; String *target; } ids[] = {
        {"idWeight", &candidate.idWeight}, {"idDifference", &candidate.idDifference},
        {"idSignalStrength", &candidate.idSignalStrength}, {"idAlive", &candidate.idAlive},
        {"idPing", &candidate.idPing}, {"idRfid", &candidate.idRfid}
    };
    for (Binding &b : ids) if (!requiredText(request, b.name, 80, *b.target, error)) return false;
    return true;
}

String configurationExportJson()
{
    String json; json.reserve(5200);
    json = "{\"schema\":1,\"firmwareVersion\":\"" + String(VersionInfo::FIRMWARE_VERSION) + "\"";
    json += ",\"nodeId\":\"" + jsonEscape(settings.nodeId) + "\"";
    json += ",\"aliveIntervalSec\":" + String(settings.aliveIntervalSec);
    json += ",\"mqttHost\":\"" + jsonEscape(settings.mqttHost) + "\",\"mqttPort\":" + String(settings.mqttPort);
    json += ",\"mqttPublishTopic\":\"" + jsonEscape(settings.mqttPublishTopic) + "\",\"mqttSubscribeTopic\":\"" + jsonEscape(settings.mqttSubscribeTopic) + "\",\"mqttQos\":" + String(settings.mqttQos);
    json += ",\"mqttUsername\":\"" + jsonEscape(settings.mqttUsername) + "\",\"mqttClientId\":\"" + jsonEscape(settings.mqttClientId) + "\",\"mqttKeepAliveSec\":" + String(settings.mqttKeepAliveSec);
    json += ",\"mqttCleanSession\":" + String(settings.mqttCleanSession ? "true" : "false") + ",\"mqttPublishRetain\":" + String(settings.mqttPublishRetain ? "true" : "false") + ",\"mqttTlsEnabled\":" + String(settings.mqttTlsEnabled ? "true" : "false");
    json += ",\"mqttCaCert\":\"" + jsonEscape(settings.mqttCaCert) + "\"";
    json += ",\"scale\":{\"factor1\":" + String(settings.scaleFactor1, 4) + ",\"factor2\":" + String(settings.scaleFactor2, 4) + ",\"changeThresholdG\":" + String(settings.weightChangeThresholdG) + ",\"publishThresholdG\":" + String(settings.publishDifferenceThresholdG) + ",\"activityThresholdG\":" + String(settings.activityBlinkThresholdG) + ",\"zeroClampG\":" + String(settings.zeroClampG) + ",\"stabilityToleranceG\":" + String(settings.stabilityToleranceG) + ",\"samples\":" + String(settings.hx711Samples) + "}";
    json += ",\"sensorIds\":{\"weight\":\"" + jsonEscape(settings.idWeight) + "\",\"difference\":\"" + jsonEscape(settings.idDifference) + "\",\"signalStrength\":\"" + jsonEscape(settings.idSignalStrength) + "\",\"alive\":\"" + jsonEscape(settings.idAlive) + "\",\"ping\":\"" + jsonEscape(settings.idPing) + "\",\"rfid\":\"" + jsonEscape(settings.idRfid) + "\"}}";
    return json;
}

bool saveWifiSettings(AsyncWebServerRequest *request, String &message)
{
    String ssid = postValue(request, "ssid"); ssid.trim();
    if (!ssid.length() || ssid.length() > 32) { message = "Select a valid Wi-Fi network name."; return false; }
    String password = postValue(request, "pass");
    if (!password.length() && ssid == settings.wifiSsid && settings.wifiPassword.length()) password = settings.wifiPassword;
    String ip = postValue(request, "ip"); ip.trim(); if (!ip.length()) ip = "NaV";

    if (!SettingsManager::saveString(Config::NvsKey::WIFI_SSID, ssid) ||
        !SettingsManager::saveString(Config::NvsKey::WIFI_PASSWORD, password) ||
        !SettingsManager::saveString(Config::NvsKey::LAST_IP, ip))
    { message = "Wi-Fi settings could not be written to NVS."; return false; }

    settings.wifiSsid = ssid; settings.wifiPassword = password; settings.persistedIp = ip;
    message = "Wi-Fi settings saved. Device is restarting…";
    return true;
}

void sendRecovery(AsyncWebServerRequest *request)
{
    static const char PAGE[] PROGMEM = R"HTML(<!doctype html><html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><title>Recovery | Smart Scale</title><link rel="stylesheet" href="/ui.css?v=7.0.0"></head><body class="app-page"><header class="topbar"><div class="topbar-inner"><a class="brand" href="/"><span class="brand-mark">S</span><span class="brand-copy"><strong>Smart Scale</strong><small>Smart Scale</small></span></a></div></header><main class="page-shell"><section class="page-heading"><div><p class="eyebrow">Device recovery</p><h1>Web filesystem unavailable</h1><p class="page-subtitle">The firmware is running, but SPIFFS could not be mounted. Use the protected System page to restore spiffs.bin.</p></div></section><div class="form-actions"><a class="primary-button" href="/system">Open System</a><a class="secondary-button" href="/wifi">Wi-Fi settings</a></div></main></body></html>)HTML";
    AsyncWebServerResponse *response = request->beginResponse(503, "text/html", PAGE); addNoStoreHeaders(response); request->send(response);
}

void registerAdminRoutes()
{
    server.on("/api/admin/session", HTTP_GET, [](AsyncWebServerRequest *request)
    {
        String body = "{\"authenticated\":" + String(WebSecurity::isAdminAuthenticated(request) ? "true" : "false") + ",\"username\":\"" + String(WebSecurity::adminUsername()) + "\",\"runtimePassword\":" + String(WebSecurity::hasRuntimePassword() ? "true" : "false") + "}";
        sendJson(request, 200, body);
    });
    server.on("/api/admin/login", HTTP_POST, [](AsyncWebServerRequest *request)
    {
        String token, message; const bool ok = WebSecurity::login(postValue(request,"username"), postValue(request,"password"), token, message);
        String body = "{\"ok\":" + String(ok ? "true" : "false") + ",\"message\":\"" + jsonEscape(message) + "\"}";
        AsyncWebServerResponse *response = request->beginResponse(ok ? 200 : 401, "application/json", body); addNoStoreHeaders(response); if (ok) WebSecurity::addSessionCookie(response, token); request->send(response);
    });
    server.on("/api/admin/logout", HTTP_POST, [](AsyncWebServerRequest *request)
    {
        if (!WebSecurity::requireAdmin(request) || !WebSecurity::requireStateChange(request)) return;
        AsyncWebServerResponse *response = request->beginResponse(200,"application/json","{\"ok\":true,\"message\":\"Signed out.\"}"); addNoStoreHeaders(response); WebSecurity::logout(request,response); request->send(response);
    });
    server.on("/api/admin/password", HTTP_POST, [](AsyncWebServerRequest *request)
    {
        if (!WebSecurity::requireAdmin(request) || !WebSecurity::requireStateChange(request)) return;
        String message; const bool ok = WebSecurity::changeAdminPassword(postValue(request,"currentPassword"),postValue(request,"newPassword"),postValue(request,"confirmPassword"),message);
        String body = "{\"ok\":" + String(ok ? "true" : "false") + ",\"message\":\"" + jsonEscape(message) + "\"}";
        AsyncWebServerResponse *response = request->beginResponse(ok?200:400,"application/json",body); addNoStoreHeaders(response); if(ok) WebSecurity::logout(request,response); request->send(response);
    });
    server.on("/api/scale/tare", HTTP_POST, [](AsyncWebServerRequest *request)
    {
        if (!WebSecurity::requireAdmin(request) || !WebSecurity::requireStateChange(request)) return;
        ScaleManager::requestTare(true);
        sendJson(request, 202, "{\"ok\":true,\"message\":\"Tare requested. The platform and accumulated weight will be reset to zero.\"}");
    });

    server.on("/login", HTTP_GET, [](AsyncWebServerRequest *request)
    {
        AsyncWebServerResponse *response = request->beginResponse(200,"text/html",AdminUi::LOGIN_PAGE); addNoStoreHeaders(response); request->send(response);
    });
}

void registerConfigRoutes()
{
    server.on("/api/config", HTTP_GET, [](AsyncWebServerRequest *request){ if(!WebSecurity::requireAdmin(request))return; sendJson(request,200,configurationJson()); });
    server.on("/api/config/mqtt-ca", HTTP_GET, [](AsyncWebServerRequest *request){ if(!WebSecurity::requireAdmin(request))return; AsyncWebServerResponse *response=request->beginResponse(200,"text/plain; charset=utf-8",settings.mqttCaCert); addNoStoreHeaders(response); request->send(response); });
    server.on("/api/config/certificate", HTTP_GET, [](AsyncWebServerRequest *request){ if(!WebSecurity::requireAdmin(request))return; sendJson(request,200,CertificateManager::infoJson(settings.mqttCaCert)); });
    server.on("/api/config/export", HTTP_GET, [](AsyncWebServerRequest *request)
    {
        if(!WebSecurity::requireAdmin(request))return;
        AsyncWebServerResponse *response=request->beginResponse(200,"application/json",configurationExportJson()); addNoStoreHeaders(response); response->addHeader("Content-Disposition","attachment; filename=smart-scale-configuration.json"); request->send(response);
    });
    server.on("/api/config/test-mqtt", HTTP_POST, [](AsyncWebServerRequest *request)
    {
        if(!WebSecurity::requireAdmin(request)||!WebSecurity::requireStateChange(request))return;
        AppSettings candidate; String error; if(!buildConfigurationCandidate(request,candidate,error)){sendJson(request,400,"{\"ok\":false,\"message\":\""+jsonEscape(error)+"\"}");return;} sendJson(request,200,MqttManager::testConnection(candidate));
    });
    server.on("/api/config/save", HTTP_POST, [](AsyncWebServerRequest *request)
    {
        if(!WebSecurity::requireAdmin(request)||!WebSecurity::requireStateChange(request))return;
        AppSettings candidate; String error; if(!buildConfigurationCandidate(request,candidate,error)){sendJson(request,400,"{\"ok\":false,\"message\":\""+jsonEscape(error)+"\"}");return;}
        if(!SettingsManager::saveAll(candidate,false)){sendJson(request,500,"{\"ok\":false,\"message\":\"Configuration could not be written to NVS.\"}");return;}
        sendJson(request,200,"{\"ok\":true,\"message\":\"Configuration saved. Device is restarting.\"}"); scheduleRestart();
    });

    auto page=[](AsyncWebServerRequest *request)
    {
        if(!WebSecurity::requireAdminPage(request,"/configuration"))return;
        if(!FilesystemManager::isReady()){sendRecovery(request);return;}
        AsyncWebServerResponse *response=request->beginResponse(SPIFFS,"/configuration.html","text/html"); addNoStoreHeaders(response); request->send(response);
    };
    server.on("/configuration",HTTP_GET,page); server.on("/configuration.html",HTTP_GET,page);
}

void registerWifiRoutes()
{
    server.on("/api/wifi/status",HTTP_GET,[](AsyncWebServerRequest *request){if(!WebSecurity::requireAdminUnlessProvisioning(request))return;sendJson(request,200,wifiStatusJson());});
    server.on("/api/wifi/scan",HTTP_POST,[](AsyncWebServerRequest *request){if(!WebSecurity::requireAdminUnlessProvisioning(request)||!WebSecurity::requireStateChange(request))return;WiFiManager::requestNetworkScan();sendJson(request,202,"{\"ok\":true}");});
    server.on("/api/wifi/networks",HTTP_GET,[](AsyncWebServerRequest *request){if(!WebSecurity::requireAdminUnlessProvisioning(request))return;sendJson(request,200,WiFiManager::networkScanJson());});
    server.on("/wifi/save",HTTP_POST,[](AsyncWebServerRequest *request)
    {
        if(!WebSecurity::requireAdminUnlessProvisioning(request)||!WebSecurity::requireStateChange(request))return;String message;bool ok=saveWifiSettings(request,message);sendJson(request,ok?200:400,"{\"ok\":"+String(ok?"true":"false")+",\"message\":\""+jsonEscape(message)+"\"}");if(ok)scheduleRestart();
    });
    server.on("/setssid",HTTP_POST,[](AsyncWebServerRequest *request)
    {
        if(!WebSecurity::requireAdminUnlessProvisioning(request))return;if(!WebSecurity::isProvisioningMode()&&!WebSecurity::requireStateChange(request))return;String message;bool ok=saveWifiSettings(request,message);AsyncWebServerResponse *response=request->beginResponse(ok?200:400,"text/plain",message);addNoStoreHeaders(response);request->send(response);if(ok)scheduleRestart();
    });
    server.on("/wifimanager.html",HTTP_GET,[](AsyncWebServerRequest *request){if(!WebSecurity::requireAdminPageUnlessProvisioning(request,"/wifi"))return;request->redirect("/wifi");});
    server.on("/system/wifi",HTTP_GET,[](AsyncWebServerRequest *request){if(!WebSecurity::requireAdminPageUnlessProvisioning(request,"/wifi"))return;request->redirect("/wifi");});
    server.on("/wifi",HTTP_GET,[](AsyncWebServerRequest *request)
    {
        if(!WebSecurity::requireAdminPageUnlessProvisioning(request,"/wifi"))return;AsyncWebServerResponse *response=request->beginResponse(200,"text/html",WifiUi::WIFI_PAGE);addNoStoreHeaders(response);request->send(response);
    });
}

void registerDiagnosticsRoutes()
{
    server.on("/api/magazine", HTTP_GET, [](AsyncWebServerRequest *request) {
        if (!WebSecurity::requireAdmin(request)) return;
        sendJson(request, 200, MagazineManager::statusJson());
    });
    server.on("/api/rfid", HTTP_GET, [](AsyncWebServerRequest *request) {
        if (!WebSecurity::requireAdmin(request)) return;
        sendJson(request, 200, RFIDManager::statusJson());
    });
    server.on("/api/diagnostics",HTTP_GET,[](AsyncWebServerRequest *request){if(!WebSecurity::requireAdmin(request))return;sendJson(request,200,DiagnosticsManager::json());});
    auto page=[](AsyncWebServerRequest *request)
    {
        if(!WebSecurity::requireAdminPage(request,"/diagnostics"))return;if(!FilesystemManager::isReady()){sendRecovery(request);return;}AsyncWebServerResponse *response=request->beginResponse(SPIFFS,"/diagnostics.html","text/html");addNoStoreHeaders(response);request->send(response);
    };
    server.on("/diagnostics",HTTP_GET,page);server.on("/diagnostics.html",HTTP_GET,page);
}

void registerStaticRoutes()
{
    server.on("/ui.css",HTTP_GET,[](AsyncWebServerRequest *request){AsyncWebServerResponse *response=request->beginResponse(200,"text/css",SharedUi::COMMON_CSS);addAssetCacheHeaders(response);request->send(response);});
    server.on("/style.css",HTTP_GET,[](AsyncWebServerRequest *request){if(!FilesystemManager::isReady()){request->send(503,"text/css","");return;}AsyncWebServerResponse *response=request->beginResponse(SPIFFS,"/style.css","text/css");addAssetCacheHeaders(response);request->send(response);});
    server.on("/api/measurements",HTTP_GET,[](AsyncWebServerRequest *request){sendJson(request,200,measurementsJson());});
}

void startNormalUi()
{
    server.on("/",HTTP_GET,[](AsyncWebServerRequest *request){if(!FilesystemManager::isReady()){sendRecovery(request);return;}AsyncWebServerResponse *response=request->beginResponse(SPIFFS,"/index.html","text/html");addNoStoreHeaders(response);request->send(response);});
    server.on("/measurements.html",HTTP_GET,[](AsyncWebServerRequest *request){if(!FilesystemManager::isReady()){sendRecovery(request);return;}AsyncWebServerResponse *response=request->beginResponse(SPIFFS,"/measurements.html","text/html");addNoStoreHeaders(response);request->send(response);});
    if(FilesystemManager::isReady())server.serveStatic("/",SPIFFS,"/").setCacheControl("no-store, no-cache, must-revalidate, max-age=0");
}
} // namespace

void WebManager::begin()
{
    registerStaticRoutes();
    registerAdminRoutes();
    registerConfigRoutes();
    registerWifiRoutes();
    registerDiagnosticsRoutes();
    OtaManager::begin(server);

    if (settings.wifiSsid.length() == 0)
    {
        WiFiManager::startConfigurationAccessPoint();
        WiFiManager::requestNetworkScan();
        server.on("/",HTTP_GET,[](AsyncWebServerRequest *request){if(!WebSecurity::requireAdminPageUnlessProvisioning(request,"/wifi"))return;AsyncWebServerResponse *response=request->beginResponse(200,"text/html",WifiUi::WIFI_PAGE);addNoStoreHeaders(response);request->send(response);});
    }
    else
    {
        startNormalUi();
    }

    server.begin();
    Serial.println("Smart Scale web server started: /, /wifi, /configuration, /diagnostics, /system");
}
