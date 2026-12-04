#include "MagazineLogic.h"
#include <cassert>
#include <vector>
#include <cstdio>
using namespace MagazineLogic;
Card card(uint32_t id, uint16_t bits=26) { Card c; c.valid=true; c.id=id; c.bits=bits; return c; }
Scan scan(uint32_t id, uint32_t seq, uint32_t seen) { Scan s; s.card=card(id); s.sequence=seq; s.seen=seen; return s; }
int main() {
    const uint32_t A=1193046, B=6636321;
    std::vector<Event> events;
    auto emit=[&](Event e){events.push_back(e);};
    Engine m(10000,3000); Scan none;
    m.begin(0,0,none);
    m.change(5000,5000,1000,none,emit); assert(events.empty() && m.state==State::Identifying);
    m.tick(1100,scan(A,1,1050),emit); assert(events.size()==1 && events.back().card.id==A && m.state==State::Occupied);
    m.change(4750,-250,1200,scan(B,2,1150),emit); assert(events.back().card.id==A && m.conflicts==1);
    m.change(0,-4750,1300,scan(B,2,1150),emit); assert(events.back().card.id==A && m.state==State::Empty && !m.active.valid);
    m.change(3500,3500,1400,scan(B,2,1150),emit); assert(m.state==State::Identifying && events.size()==3);
    m.tick(1500,scan(B,3,1490),emit); assert(events.size()==4 && events.back().card.id==B);
    m.change(0,-3500,1600,scan(B,3,1490),emit); assert(events.back().card.id==B);
    // A new card can be observed before the stable placement measurement.
    m.change(6000,6000,2000,scan(A,4,1900),emit); assert(events.back().card.id==A);
    m.change(0,-6000,2100,scan(A,4,1900),emit);
    // No scan: no inherited ID. Preserve event values/order after timeout.
    auto n=events.size(); m.change(4000,4000,2200,scan(A,4,1900),emit);
    m.change(3750,-250,2300,scan(A,4,1900),emit); assert(events.size()==n);
    m.tick(5200,scan(A,4,1900),emit); assert(events.size()==n+2 && events[n].weight==4000 && events[n+1].weight==3750 && !events[n].card.valid && !events[n+1].card.valid);
    assert(m.state==State::Unidentified);
    m.tick(5300,scan(B,5,5290),emit); assert(m.active.id==B && events.size()==n+2);
    m.change(0,-3750,5400,scan(B,5,5290),emit); assert(events.back().card.id==B);
    // Remove before identification: both events unknown, never bind removal scan.
    n=events.size(); m.change(1000,1000,5500,scan(B,5,5290),emit); m.change(0,-1000,5600,scan(A,6,5590),emit);
    assert(events.size()==n+2 && !events[n].card.valid && !events[n+1].card.valid);
    // Two different cards observed within one candidate window are ambiguous.
    Scan both=scan(B,8,6000); both.differentSequence=7; both.differentSeen=5900;
    m.change(1000,1000,6100,both,emit); assert(m.state==State::Identifying);
    m.tick(9100,both,emit); assert(m.state==State::Unidentified && !events.back().card.valid);
    // Restart with retained weight requires a new scan.
    m.begin(5000,10000,both); m.tick(10100,both,emit); assert(!m.active.valid);
    m.tick(10200,scan(A,9,10199),emit); assert(m.active.id==A);
    // RFID zero is valid, not a missing value. Timer arithmetic survives wrap.
    m.begin(0,0xfffffff0u,none); m.change(1000,1000,10,scan(0,1,0xfffffff8u),emit); assert(m.active.valid && m.active.id==0);
    // Buffer overflow flushes unidentified records rather than silently overwriting them.
    m.begin(0,0,none); n=events.size();
    for(unsigned i=0;i<Engine::Capacity+1;i++) m.change(1000+i,1,i,none,emit);
    assert(events.size()==n+Engine::Capacity+1 && m.state==State::Unidentified);
    for(size_t i=n;i<events.size();i++) assert(!events[i].card.valid);
    std::puts("Magazine state-machine scenarios passed.");
}
