#include "MagazineManager.h"
#include "AppConfig.h"
#include "RFIDManager.h"
#include "TelemetryService.h"
#include "freertos/FreeRTOS.h"
namespace {
MagazineLogic::Engine engine(Config::MAGAZINE_SCAN_WINDOW_MS, Config::MAGAZINE_IDENTIFY_TIMEOUT_MS);
portMUX_TYPE mutex = portMUX_INITIALIZER_UNLOCKED;
MagazineLogic::Event published{};
MagazineLogic::State state = MagazineLogic::State::Empty;
uint32_t conflicts = 0, timeouts = 0;
void emit(MagazineLogic::Event event) { TelemetryService::queueWeightEvent(event); }
void updateSnapshot() {
    portENTER_CRITICAL(&mutex);
    published = {engine.weight, engine.state == MagazineLogic::State::Empty ? 0 : engine.difference, engine.active};
    state = engine.state; conflicts = engine.conflicts; timeouts = engine.timeouts;
    portEXIT_CRITICAL(&mutex);
}
}
void MagazineManager::begin(int retainedWeight) { engine.begin(retainedWeight, millis(), RFIDManager::snapshot()); updateSnapshot(); }
void MagazineManager::service() { engine.tick(millis(), RFIDManager::snapshot(), emit); updateSnapshot(); }
void MagazineManager::change(int weight, int difference) { engine.change(weight, difference, millis(), RFIDManager::snapshot(), emit); updateSnapshot(); }
void MagazineManager::reset(int retainedWeight) { engine.reset(retainedWeight, millis(), RFIDManager::snapshot(), emit); updateSnapshot(); }
MagazineLogic::Event MagazineManager::snapshot() { portENTER_CRITICAL(&mutex); auto value = published; portEXIT_CRITICAL(&mutex); return value; }
String MagazineManager::cardJson(MagazineLogic::Card card) { return card.valid ? String((unsigned long)card.id) : String("null"); }
String MagazineManager::statusJson() {
    portENTER_CRITICAL(&mutex); auto event = published; auto s = state; auto c = conflicts; auto t = timeouts; portEXIT_CRITICAL(&mutex);
    const char *names[] = {"empty", "identifying", "occupied", "unidentified"};
    return String("{\"state\":\"") + names[static_cast<unsigned>(s)] + "\",\"rfid\":" + cardJson(event.card) + ",\"weightG\":" + String(event.weight) + ",\"conflicts\":" + String(c) + ",\"timeouts\":" + String(t) + "}";
}
