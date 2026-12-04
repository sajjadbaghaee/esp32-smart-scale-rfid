#include "ScaleManager.h"

#include <Arduino.h>
#include <HX711.h>

#include "AppConfig.h"
#include "AppState.h"
#include "DiagnosticsManager.h"
#include "LedManager.h"
#include "SettingsManager.h"
#include "TelemetryService.h"
#include "MagazineManager.h"

namespace
{
HX711 scale1;
HX711 scale2;

int raw1 = 0;
int raw2 = 0;
int raw3 = 0;
int lastStableRelative = 0;
bool pendingChange = false;
uint32_t lastButtonActionMs = 0;
uint32_t lastConsoleSampleMs = 0;
bool tareButtonLatched = false;
volatile bool tareRequested = false;
volatile bool clearWeightOnRequestedTare = true;

int clampWeight(long value)
{
    if (value < settings.zeroClampG) return 0;
    if (value < 0) return 0;
    if (value > INT32_MAX) return INT32_MAX;
    return static_cast<int>(value);
}

void applyCalibration()
{
    scale1.set_scale(settings.scaleFactor1);
    scale2.set_scale(settings.scaleFactor2);
}

void persistAcceptedWeight()
{
    SettingsManager::saveUInt(Config::NvsKey::RETAINED_WEIGHT,
                              static_cast<uint32_t>(max(0, appState.scale.weightG)));
}

void handleTareButton()
{
    if (digitalRead(Config::TARE_BUTTON_PIN) != LOW) { tareButtonLatched = false; return; }
    if (tareButtonLatched) return;
    const uint32_t now = millis();
    if (now - lastButtonActionMs < 700) return;
    lastButtonActionMs = now;
    tareButtonLatched = true;

    Serial.println("Smart Scale: tare button pressed.");
    ScaleManager::tare(true);

    // Release is detected on subsequent service calls; never wait for a held button.
}
} // namespace

void ScaleManager::begin()
{
    pinMode(Config::TARE_BUTTON_PIN, INPUT_PULLUP);

    scale1.begin(Config::LOADCELL1_DOUT_PIN, Config::LOADCELL1_SCK_PIN);
    scale2.begin(Config::LOADCELL2_DOUT_PIN, Config::LOADCELL2_SCK_PIN);
    applyCalibration();

    // Preserve v6 startup semantics: each ADC is tared at boot, while the
    // accumulated inventory estimate is restored from NVS.
    if (scale1.is_ready()) scale1.tare();
    if (scale2.is_ready()) scale2.tare();

    appState.scale.loadCell1Ready = scale1.is_ready();
    appState.scale.loadCell2Ready = scale2.is_ready();
    appState.scale.healthy = appState.scale.loadCell1Ready && appState.scale.loadCell2Ready;
    DiagnosticsManager::recordScaleSample(appState.scale.healthy);
}

void ScaleManager::tare(bool clearAccumulatedWeight)
{
    appState.scale.tareInProgress = true;
    applyCalibration();
    if (scale1.is_ready()) scale1.tare();
    if (scale2.is_ready()) scale2.tare();

    raw1 = raw2 = raw3 = 0;
    lastStableRelative = 0;
    pendingChange = false;
    appState.scale.loadCell1G = 0;
    appState.scale.loadCell2G = 0;
    appState.scale.combinedRelativeG = 0;
    appState.scale.lastStableRelativeG = 0;
    appState.scale.differenceG = 0;

    if (clearAccumulatedWeight)
    {
        appState.scale.weightG = 0;
        persistAcceptedWeight();
    }

    MagazineManager::reset(appState.scale.weightG);
    ++appState.scale.tareCount;
    appState.scale.tareInProgress = false;
    LedManager::notifyTare();
    DiagnosticsManager::recordTare();
}

void ScaleManager::requestTare(bool clearAccumulatedWeight)
{
    clearWeightOnRequestedTare = clearAccumulatedWeight;
    tareRequested = true;
}

bool ScaleManager::ready()
{
    return scale1.is_ready() && scale2.is_ready();
}

void ScaleManager::service()
{
    handleTareButton();
    if (tareRequested)
    {
        const bool clearWeight = clearWeightOnRequestedTare;
        tareRequested = false;
        tare(clearWeight);
        return;
    }

    const bool ready1 = scale1.is_ready();
    const bool ready2 = scale2.is_ready();
    appState.scale.loadCell1Ready = ready1;
    appState.scale.loadCell2Ready = ready2;
    appState.scale.healthy = ready1 && ready2;

    if (!ready1 || !ready2)
    {
        ++appState.scale.readFailureCount;
        DiagnosticsManager::recordScaleSample(false);
        return;
    }

    applyCalibration();
    const int reading1 = static_cast<int>(scale1.get_units(settings.hx711Samples));
    const int reading2 = static_cast<int>(scale2.get_units(settings.hx711Samples));
    int combined = reading1 + reading2;
    if (abs(combined) < 2) combined = 0;

    appState.scale.loadCell1G = reading1;
    appState.scale.loadCell2G = reading2;
    appState.scale.combinedRelativeG = combined;
    appState.scale.lastSampleMs = millis();
    DiagnosticsManager::recordScaleSample(true);

    if (abs(combined) > settings.activityBlinkThresholdG)
    {
        LedManager::notifyActivity();
    }

    raw3 = raw2;
    raw2 = raw1;
    raw1 = combined;

    const bool stable =
        abs(raw1 - raw2) <= settings.stabilityToleranceG &&
        abs(raw2 - raw3) <= settings.stabilityToleranceG;

    const uint32_t now = millis();
    if (Config::CONSOLE_WEIGHT_INTERVAL_MS != 0 &&
        now - lastConsoleSampleMs >= Config::CONSOLE_WEIGHT_INTERVAL_MS)
    {
        lastConsoleSampleMs = now;
        const auto magazine = MagazineManager::snapshot();
        const String rfid = MagazineManager::cardJson(magazine.card);
        const int estimated = clampWeight(static_cast<long>(appState.scale.weightG) + combined);
        Serial.printf("[WEIGHT] LC1_rel=%d g LC2_rel=%d g relative=%d g estimated=%d g accepted=%d g stable=%s activeRFID=%s\n",
                      reading1, reading2, combined, estimated, appState.scale.weightG,
                      stable ? "yes" : "no", rfid.c_str());
    }
    if (!stable) return;

    const int stableValue = raw1;
    appState.scale.lastStableRelativeG = stableValue;
    appState.scale.lastStableMs = millis();

    if (stableValue == lastStableRelative) return;

    const long candidateLong = static_cast<long>(appState.scale.weightG) + static_cast<long>(stableValue);
    const int candidate = clampWeight(candidateLong);
    const int difference = candidate - appState.scale.weightG;

    const bool removal = candidate == 0 && appState.scale.weightG > 0;
    if (!removal && abs(difference) < settings.weightChangeThresholdG) return;

    lastStableRelative = stableValue;
    appState.scale.weightG = candidate;
    appState.scale.differenceG = difference;
    ++appState.scale.acceptedChangeCount;
    pendingChange = true;

    // Preserve the original v6 two-threshold behavior. Only a sufficiently
    // material accepted change is published and then the relative ADCs are
    // re-tared while the accumulated value remains persisted.
    if (pendingChange && (removal || abs(appState.scale.differenceG) >= settings.publishDifferenceThresholdG))
    {
        persistAcceptedWeight();
        MagazineManager::change(candidate, difference);
        appState.scale.lastPublishMs = millis();
        pendingChange = false;

        applyCalibration();
        scale1.tare();
        scale2.tare();
        raw1 = raw2 = raw3 = 0;
        lastStableRelative = 0;
    }
}
