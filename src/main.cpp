#include <Arduino.h>

#include "AppState.h"
#include "DiagnosticsManager.h"
#include "FilesystemManager.h"
#include "LedManager.h"
#include "MqttManager.h"
#include "ScaleManager.h"
#include "MagazineManager.h"
#include "SettingsManager.h"
#include "TaskManager.h"
#include "WebManager.h"
#include "WiFiManager.h"

void setup()
{
    Serial.begin(115200);
    delay(500);

    // Smart Scale v7 follows the Smart Scale architecture: setup only
    // orchestrates modules; application behavior lives in focused managers.
    FilesystemManager::begin();
    SettingsManager::begin();
    DiagnosticsManager::begin();
    LedManager::begin();
    ScaleManager::begin();
    MqttManager::begin();
    WiFiManager::begin();
    WebManager::begin();

    if (settings.wifiSsid.length() > 0)
    {
        WiFiManager::connect();
    }

    MagazineManager::begin(appState.scale.weightG);
    TaskManager::begin();
}

void loop()
{
    delay(100);
}
