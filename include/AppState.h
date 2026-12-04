#pragma once

#include <Arduino.h>
#include "AppConfig.h"

struct AppSettings
{
    String wifiSsid;
    String wifiPassword;
    String persistedIp = "NaV";

    String nodeId = Config::DEFAULT_NODE_ID;
    String mqttHost = Config::DEFAULT_MQTT_HOST;
    uint16_t mqttPort = Config::DEFAULT_MQTT_PORT;
    String mqttPublishTopic = Config::DEFAULT_MQTT_PUBLISH_TOPIC;
    String mqttSubscribeTopic = Config::DEFAULT_MQTT_SUBSCRIBE_TOPIC;
    uint8_t mqttQos = Config::DEFAULT_MQTT_QOS;
    String mqttUsername;
    String mqttPassword;
    String mqttClientId;
    uint16_t mqttKeepAliveSec = 60;
    bool mqttCleanSession = true;
    bool mqttPublishRetain = false;
    bool mqttTlsEnabled = false;
    String mqttCaCert;

    uint32_t aliveIntervalSec = Config::DEFAULT_ALIVE_INTERVAL_SEC;

    float scaleFactor1 = Config::DEFAULT_SCALE_FACTOR_1;
    float scaleFactor2 = Config::DEFAULT_SCALE_FACTOR_2;
    int weightChangeThresholdG = Config::DEFAULT_WEIGHT_CHANGE_THRESHOLD_G;
    int publishDifferenceThresholdG = Config::DEFAULT_PUBLISH_DIFFERENCE_THRESHOLD_G;
    int activityBlinkThresholdG = Config::DEFAULT_ACTIVITY_BLINK_THRESHOLD_G;
    int zeroClampG = Config::DEFAULT_ZERO_CLAMP_G;
    int stabilityToleranceG = Config::DEFAULT_STABILITY_TOLERANCE_G;
    uint8_t hx711Samples = Config::DEFAULT_HX711_SAMPLES;

    String idWeight = Config::ID_WEIGHT;
    String idDifference = Config::ID_DIFFERENCE;
    String idSignalStrength = Config::ID_SIGNAL_STRENGTH;
    String idAlive = Config::ID_ALIVE;
    String idPing = Config::ID_PING;
    String idRfid = Config::ID_RFID;
};

struct ScaleState
{
    int weightG = 0;                 // Persisted accumulated/current stock weight.
    int differenceG = 0;             // Last accepted change from previous weight.
    int loadCell1G = 0;              // Most recent HX711 relative reading.
    int loadCell2G = 0;
    int combinedRelativeG = 0;
    int lastStableRelativeG = 0;

    bool loadCell1Ready = false;
    bool loadCell2Ready = false;
    bool healthy = false;
    bool tareInProgress = false;

    uint32_t lastSampleMs = 0;
    uint32_t lastStableMs = 0;
    uint32_t lastPublishMs = 0;
    uint32_t tareCount = 0;
    uint32_t acceptedChangeCount = 0;
    uint32_t readFailureCount = 0;
};

struct NetworkState
{
    bool wifiConnected = false;
    bool mqttConnected = false;
    String ip = "NaV";
    String mac = "NaV";
    String domain = "NaV";
    String localAddress = "NaV";
};

struct AppState
{
    ScaleState scale;
    NetworkState network;
    bool resetInProgress = false;
};

extern AppSettings settings;
extern AppState appState;
