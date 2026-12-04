#include "TaskManager.h"

#include <Arduino.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_task_wdt.h"

#include "AppConfig.h"
#include "AppState.h"
#include "DiagnosticsManager.h"
#include "LedManager.h"
#include "MqttManager.h"
#include "ScaleManager.h"
#include "SettingsManager.h"
#include "TelemetryService.h"
#include "TimeManager.h"
#include "RFIDManager.h"
#include "MagazineManager.h"

namespace
{
TaskHandle_t rfidTaskHandle = nullptr;
TaskHandle_t scaleTaskHandle = nullptr;
TaskHandle_t serviceTaskHandle = nullptr;

void checkFactoryReset()
{
    if (analogRead(Config::FACTORY_RESET_PIN) <= Config::FACTORY_RESET_THRESHOLD) return;
    delay(Config::FACTORY_RESET_CONFIRM_MS);
    if (analogRead(Config::FACTORY_RESET_PIN) <= Config::FACTORY_RESET_THRESHOLD) return;

    appState.resetInProgress = true;
    SettingsManager::factoryReset();
    Serial.println("Smart Scale factory reset completed (NVS cleared; SPIFFS web assets preserved).");
    delay(1200);
    ESP.restart();
}

void rfidTask(void *)
{
    RFIDManager::begin(); // Attach interrupts on measurement core.
    for (;;) { RFIDManager::service(); vTaskDelay(pdMS_TO_TICKS(5) ? pdMS_TO_TICKS(5) : 1); }
}

void scaleTask(void *)
{
    esp_task_wdt_add(nullptr);
    for (;;)
    {
        checkFactoryReset();
        ScaleManager::service();
        MagazineManager::service();
        esp_task_wdt_reset();
        vTaskDelay(pdMS_TO_TICKS(Config::SCALE_TASK_DELAY_MS));
    }
}

void serviceTask(void *)
{
    esp_task_wdt_add(nullptr);
    uint32_t lastAliveMs = 0;
    for (;;)
    {
        const uint32_t now = millis();
        if (appState.network.mqttConnected &&
            now - lastAliveMs >= settings.aliveIntervalSec * 1000UL)
        {
            lastAliveMs = now;
            TelemetryService::queueAlive();
        }

        TimeManager::update();
        MqttManager::service();
        LedManager::service();
        esp_task_wdt_reset();
        vTaskDelay(pdMS_TO_TICKS(Config::SERVICE_TASK_DELAY_MS));
    }
}
} // namespace

void TaskManager::begin()
{
    pinMode(Config::FACTORY_RESET_PIN, INPUT);

    const esp_err_t wdtResult = esp_task_wdt_init(Config::TASK_WATCHDOG_TIMEOUT_SEC, true);
    if (wdtResult != ESP_OK && wdtResult != ESP_ERR_INVALID_STATE)
    {
        Serial.printf("WARNING: task watchdog initialization failed: %d\n", static_cast<int>(wdtResult));
    }

    const BaseType_t rfidResult = xTaskCreatePinnedToCore(rfidTask, "RFIDTask", 4096, nullptr, Config::RFID_TASK_PRIORITY, &rfidTaskHandle, Config::SCALE_TASK_CORE);
    if (rfidResult != pdPASS) Serial.println("ERROR: RFIDTask could not be created; magazine IDs unavailable.");

    const BaseType_t scaleResult = xTaskCreatePinnedToCore(
        scaleTask, "ScaleTask", Config::TASK_STACK_SIZE, nullptr,
        Config::SCALE_TASK_PRIORITY, &scaleTaskHandle, Config::SCALE_TASK_CORE);

    const BaseType_t serviceResult = xTaskCreatePinnedToCore(
        serviceTask, "ServiceTask", Config::TASK_STACK_SIZE, nullptr,
        Config::SERVICE_TASK_PRIORITY, &serviceTaskHandle, Config::SERVICE_TASK_CORE);

    if (scaleResult != pdPASS)
    {
        scaleTaskHandle = nullptr;
        Serial.println("ERROR: ScaleTask could not be created.");
    }
    if (serviceResult != pdPASS)
    {
        serviceTaskHandle = nullptr;
        Serial.println("ERROR: ServiceTask could not be created.");
    }

    DiagnosticsManager::registerTasks(scaleTaskHandle, serviceTaskHandle);
}
