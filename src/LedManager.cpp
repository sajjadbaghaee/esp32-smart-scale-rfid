#include "LedManager.h"

#include <Arduino.h>

#include "AppConfig.h"
#include "AppState.h"

namespace
{
enum class BlinkKind : uint8_t
{
    None,
    PublishBlue,
    ActivityGreen,
    TareRed
};

BlinkKind blinkKind = BlinkKind::None;
uint8_t blinkCyclesCompleted = 0;
bool blinkOn = false;
uint32_t lastToggleMs = 0;

void setRgb(bool red, bool green, bool blue)
{
    digitalWrite(Config::LED_RED_PIN, red ? HIGH : LOW);
    digitalWrite(Config::LED_GREEN_PIN, green ? HIGH : LOW);
    digitalWrite(Config::LED_BLUE_PIN, blue ? HIGH : LOW);
}

uint8_t targetCycles()
{
    return blinkKind == BlinkKind::TareRed ? Config::TARE_BLINK_CYCLES : Config::DATA_BLINK_CYCLES;
}

void startBlink(BlinkKind kind)
{
    // Tare indication is safety/commissioning feedback and always wins.
    if (blinkKind == BlinkKind::TareRed && kind != BlinkKind::TareRed) return;
    blinkKind = kind;
    blinkCyclesCompleted = 0;
    blinkOn = true;
    lastToggleMs = millis();
}

void renderBlink()
{
    switch (blinkKind)
    {
    case BlinkKind::PublishBlue: setRgb(false, false, blinkOn); break;
    case BlinkKind::ActivityGreen: setRgb(false, blinkOn, false); break;
    case BlinkKind::TareRed: setRgb(blinkOn, false, false); break;
    default: break;
    }
}
} // namespace

void LedManager::begin()
{
    pinMode(Config::LED_RED_PIN, OUTPUT);
    pinMode(Config::LED_GREEN_PIN, OUTPUT);
    pinMode(Config::LED_BLUE_PIN, OUTPUT);
    setRgb(false, false, false);
}

void LedManager::service()
{
    const uint32_t now = millis();
    if (blinkKind != BlinkKind::None)
    {
        if (now - lastToggleMs >= Config::LED_BLINK_INTERVAL_MS)
        {
            lastToggleMs = now;
            blinkOn = !blinkOn;
            if (!blinkOn) ++blinkCyclesCompleted;
            if (blinkCyclesCompleted >= targetCycles())
            {
                blinkKind = BlinkKind::None;
                blinkOn = false;
            }
        }
        if (blinkKind != BlinkKind::None)
        {
            renderBlink();
            return;
        }
    }

    // Normal steady status: red=no Wi-Fi, yellow=Wi-Fi/no MQTT, green=online.
    if (!appState.network.wifiConnected) setRgb(true, false, false);
    else if (!appState.network.mqttConnected) setRgb(true, true, false);
    else setRgb(false, true, false);
}

void LedManager::notifyPublished()
{
    startBlink(BlinkKind::PublishBlue);
}

void LedManager::notifyActivity()
{
    startBlink(BlinkKind::ActivityGreen);
}

void LedManager::notifyTare()
{
    startBlink(BlinkKind::TareRed);
}
