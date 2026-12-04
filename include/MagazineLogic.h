#pragma once
#include <stdint.h>

// Hardware-independent state machine; all times are monotonic milliseconds.
namespace MagazineLogic {
struct Card { bool valid = false; uint32_t id = 0; uint16_t bits = 0; };
inline bool same(Card a, Card b) { return a.valid && b.valid && a.id == b.id && a.bits == b.bits; }
struct Scan { Card card; uint32_t sequence = 0; uint32_t seen = 0; uint32_t differentSequence = 0; uint32_t differentSeen = 0; };
struct Event { int weight; int difference; Card card; };
enum class State { Empty, Identifying, Occupied, Unidentified };
class Engine {
public:
    static constexpr unsigned Capacity = 16;
    Engine(uint32_t pre, uint32_t wait): preMs(pre), waitMs(wait) {}
    State state = State::Empty;
    Card active;
    uint32_t conflicts = 0, timeouts = 0;
    int weight = 0, difference = 0;
    void begin(int retained, uint32_t now, Scan scan) {
        weight = retained; difference = 0; active = Card{}; count = 0;
        cutoff = scan.sequence; observed = cutoff; started = now;
        state = retained > 0 ? State::Identifying : State::Empty;
    }
    template<class Emit> void tick(uint32_t now, Scan scan, Emit emit) {
        if (state == State::Empty) return;
        const bool fresh = scan.card.valid && scan.sequence != cutoff && uint32_t(now - scan.seen) <= preMs;
        const bool ambiguous = scan.differentSequence != 0 && uint32_t(scan.differentSequence - cutoff) != 0 && uint32_t(scan.differentSequence - cutoff) < 0x80000000UL &&
            uint32_t(now - scan.differentSeen) <= preMs && uint32_t(scan.sequence - scan.differentSequence) < 0x80000000UL;
        if (state == State::Identifying || state == State::Unidentified) {
            if (fresh && !ambiguous) {
                active = scan.card; state = State::Occupied; observed = scan.sequence; flush(active, emit);
            } else if (state == State::Identifying && uint32_t(now - started) >= waitMs) {
                ++timeouts; state = State::Unidentified; flush(Card{}, emit);
            }
        } else if (scan.sequence != observed) {
            if (scan.card.valid && !same(active, scan.card)) ++conflicts;
            observed = scan.sequence;
        }
    }
    template<class Emit> void change(int next, int delta, uint32_t now, Scan scan, Emit emit) {
        weight = next; difference = delta;
        if (next == 0) {
            // Never adopt a new tag during removal. Pending unknown events stay unknown.
            flush(active, emit); emit(Event{next, delta, active});
            active = Card{}; state = State::Empty; cutoff = scan.sequence; observed = cutoff;
            return;
        }
        if (state == State::Empty) { state = State::Identifying; started = now; }
        if (state == State::Identifying) {
            if (count == Capacity) { ++timeouts; state = State::Unidentified; flush(Card{}, emit); }
            else { pending[count++] = Event{next, delta, Card{}}; tick(now, scan, emit); return; }
        }
        tick(now, scan, emit); emit(Event{next, delta, active});
    }
    template<class Emit> void reset(int retained, uint32_t now, Scan scan, Emit emit) {
        flush(active, emit); begin(retained, now, scan);
    }
private:
    uint32_t preMs, waitMs, cutoff = 0, observed = 0, started = 0;
    Event pending[Capacity]{}; unsigned count = 0;
    template<class Emit> void flush(Card card, Emit emit) {
        for (unsigned i = 0; i < count; ++i) { pending[i].card = card; emit(pending[i]); }
        count = 0;
    }
};
}
