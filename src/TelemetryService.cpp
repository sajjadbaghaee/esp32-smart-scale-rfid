#include "TelemetryService.h"

#include <Arduino.h>
#include <WiFi.h>

#include "AppState.h"
#include "MqttManager.h"
#include "MagazineManager.h"

namespace
{
String jsonEscape(const String &input)
{
    String output; output.reserve(input.length() + 8);
    for (size_t i = 0; i < input.length(); ++i)
    {
        const char c = input[i];
        switch (c)
        {
        case '\\': output += "\\\\"; break;
        case '"': output += "\\\""; break;
        case '\n': output += "\\n"; break;
        case '\r': output += "\\r"; break;
        case '\t': output += "\\t"; break;
        default: if (static_cast<uint8_t>(c) >= 0x20) output += c; break;
        }
    }
    return output;
}

void appendRecord(String &json, bool &first, const char *sensorType, const String &sensorId, const String &value)
{
    if (!first) json += ',';
    first = false;
    json += "{\"nodeId\":\"";
    json += jsonEscape(settings.nodeId);
    json += "\",\"sensorType\":\"";
    json += sensorType;
    json += "\",\"sensorId\":\"";
    json += jsonEscape(sensorId);
    json += "\",\"value\":\"";
    json += jsonEscape(value);
    json += "\"}";
}

int signalQualityPercent()
{
    if (!appState.network.wifiConnected) return 0;
    int quality = (100 + WiFi.RSSI()) * 2;
    return constrain(quality, 0, 100);
}

String weightPayload(bool includePing, MagazineLogic::Event event)
{
    String payload;
    payload.reserve(1024);
    const String rfid = MagazineManager::cardJson(event.card);
    payload = "{\"dataType\":\"SensorData\",\"data\":[";
    bool first = true;
    if (includePing) appendRecord(payload, first, "Ping", settings.idPing, "On");
    appendRecord(payload, first, "Weight", settings.idWeight, String(max(0, event.weight)));
    appendRecord(payload, first, "Difference", settings.idDifference, String(event.difference));
    appendRecord(payload, first, "SignalStrength", settings.idSignalStrength, String(signalQualityPercent()));
    appendRecord(payload, first, "Message", settings.idRfid, rfid);
    payload += "]}";
    return payload;
}

void appendQuotedValue(String &payload, bool &first, const String &value)
{
    if (!first) payload += ',';
    first = false;
    payload += '"'; payload += jsonEscape(value); payload += '"';
}
} // namespace

void TelemetryService::queuePing()
{
    MqttManager::enqueue(weightPayload(true, MagazineManager::snapshot()));
}

void TelemetryService::queueAlive()
{
    String payload;
    payload.reserve(512);
    const String rfid = MagazineManager::cardJson(MagazineManager::snapshot().card);
    payload = "{\"dataType\":\"SensorData\",\"data\":[";
    bool first = true;
    appendRecord(payload, first, "Message", settings.idAlive, "I am Alive");
    appendRecord(payload, first, "Message", settings.idRfid, rfid);
    payload += "]}";
    MqttManager::enqueue(payload);
}

void TelemetryService::queueWeightEvent(MagazineLogic::Event event)
{
    const String rfid = MagazineManager::cardJson(event.card);
    Serial.printf("[EVENT] weight=%d g difference=%+d g RFID=%s\n", event.weight, event.difference, rfid.c_str());
    MqttManager::enqueue(weightPayload(false, event));
}

void TelemetryService::queueConfiguration()
{
    String payload;
    payload.reserve(690);
    payload = "{\"dataType\":\"Configuration\",\"data\":[{\"nodeId\":\"";
    payload += jsonEscape(settings.nodeId);
    payload += "\",\"value\":[";
    bool first = true;
    appendQuotedValue(payload, first, "IamA" + String(settings.aliveIntervalSec));
    appendQuotedValue(payload, first, "Sca1" + String(settings.scaleFactor1, 3));
    appendQuotedValue(payload, first, "Sca2" + String(settings.scaleFactor2, 3));
    appendQuotedValue(payload, first, "WThr" + String(settings.weightChangeThresholdG));
    appendQuotedValue(payload, first, "PThr" + String(settings.publishDifferenceThresholdG));
    payload += "]}]}";
    MqttManager::enqueue(payload);
}
