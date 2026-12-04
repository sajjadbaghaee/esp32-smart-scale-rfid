#include "RFIDManager.h"
#include "RFIDDecoder.h"
#include "AppConfig.h"
#include "freertos/FreeRTOS.h"

namespace {
struct Frame { uint64_t raw; uint16_t bits; uint32_t endUs; };
portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;
Frame active{};
constexpr uint8_t CAPACITY = 8;
Frame pending[CAPACITY]{};
uint8_t head = 0, tail = 0, count = 0;
uint32_t lastPulse = 0, filtered = 0, dropped = 0;
uint32_t accepted = 0, invalid = 0, duplicates = 0;
uint32_t lastID = 0, lastSeen = 0;
uint16_t lastBits = 0;
bool hasCard = false;
MagazineLogic::Scan scan;

// Called only with mux held; no allocations, logging or network calls.
void IRAM_ATTR finishFrame() {
    if (!active.bits) return;
    if (count == CAPACITY) ++dropped;
    else {
        pending[head].raw = active.raw;
        pending[head].bits = active.bits;
        pending[head].endUs = lastPulse;
        head = (head + 1) % CAPACITY;
        ++count;
    }
    active.raw = 0;
    active.bits = 0;
}
void IRAM_ATTR receiveBit(uint8_t bit) {
    portENTER_CRITICAL_ISR(&mux);
    const uint32_t now = micros();
    const uint32_t elapsed = now - lastPulse;
    if (active.bits && elapsed >= Config::RFID_FRAME_TIMEOUT_US) finishFrame();
    if (active.bits && elapsed < Config::RFID_MIN_PULSE_SPACING_US) ++filtered;
    else {
        if (active.bits < 64) active.raw = (active.raw << 1) | bit;
        // 65 is a saturated invalid-frame sentinel; never wrap on noise.
        if (active.bits < 65) ++active.bits;
        lastPulse = now;
    }
    portEXIT_CRITICAL_ISR(&mux);
}
void IRAM_ATTR readD0() { receiveBit(0); }
void IRAM_ATTR readD1() { receiveBit(1); }
}

void RFIDManager::begin() {
    pinMode(Config::RFID_D0_PIN, INPUT_PULLUP);
    pinMode(Config::RFID_D1_PIN, INPUT_PULLUP);
    attachInterrupt(digitalPinToInterrupt(Config::RFID_D0_PIN), readD0, FALLING);
    attachInterrupt(digitalPinToInterrupt(Config::RFID_D1_PIN), readD1, FALLING);
    Serial.println("RFID ready (Wiegand-26/34)");
}

void RFIDManager::service() {
    // Bound the amount of work per iteration even during sustained noise.
    for (uint8_t i = 0; i < CAPACITY; ++i) {
        Frame frame{};
        portENTER_CRITICAL(&mux);
        if (active.bits && uint32_t(micros() - lastPulse) >= Config::RFID_FRAME_TIMEOUT_US) finishFrame();
        if (count) {
            frame = pending[tail];
            tail = (tail + 1) % CAPACITY;
            --count;
        }
        portEXIT_CRITICAL(&mux);
        if (!frame.bits) break;
        uint32_t id = 0;
        const bool valid = RFIDDecoder::decode(frame.raw, frame.bits, id);
        const uint32_t now = millis();
        bool emit = false;
        portENTER_CRITICAL(&mux);
        if (!valid) ++invalid;
        else {
            emit = !hasCard || id != lastID || frame.bits != lastBits ||
                   uint32_t(now - lastSeen) > Config::RFID_SAME_CARD_GAP_MS;
            lastSeen = now;
            MagazineLogic::Card current; current.valid = true; current.id = id; current.bits = frame.bits;
            if (scan.card.valid && !MagazineLogic::same(scan.card, current)) {
                scan.differentSequence = scan.sequence; scan.differentSeen = scan.seen;
            }
            scan.card = current;
            if (++scan.sequence == 0) ++scan.sequence;
            scan.seen = now - uint32_t(micros() - frame.endUs) / 1000;
            if (emit) { hasCard = true; lastID = id; lastBits = frame.bits; ++accepted; }
            else ++duplicates;
        }
        portEXIT_CRITICAL(&mux);
        if (emit) Serial.printf("[RFID] Wiegand-%u HEX=%0*lX DEC=%lu Parity=OK\n",
            unsigned(frame.bits), frame.bits == 26 ? 6 : 8,
            static_cast<unsigned long>(id), static_cast<unsigned long>(id));
    }
}

String RFIDManager::statusJson() {
    uint32_t a, b, c, d, e, id, seen; uint16_t bits; bool present;
    portENTER_CRITICAL(&mux);
    a = accepted; b = invalid; c = duplicates; d = filtered; e = dropped;
    id = lastID; bits = lastBits; seen = lastSeen; present = hasCard;
    portEXIT_CRITICAL(&mux);
    char buf[320];
    snprintf(buf, sizeof(buf), "{\"hasCard\":%s,\"cardId\":%lu,\"bits\":%u,\"lastSeenMs\":%lu,\"accepted\":%lu,\"invalid\":%lu,\"duplicates\":%lu,\"filteredPulses\":%lu,\"droppedFrames\":%lu}",
        present ? "true" : "false", (unsigned long)id, unsigned(bits), (unsigned long)seen,
        (unsigned long)a, (unsigned long)b, (unsigned long)c, (unsigned long)d, (unsigned long)e);
    return String(buf);
}

MagazineLogic::Scan RFIDManager::snapshot() { portENTER_CRITICAL(&mux); auto value = scan; portEXIT_CRITICAL(&mux); return value; }
