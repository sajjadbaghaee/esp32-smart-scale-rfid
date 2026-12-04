#pragma once
#include <stdint.h>

namespace RFIDDecoder {
inline bool decode(uint64_t raw, uint16_t bits, uint32_t &id) {
    if (bits != 26 && bits != 34) return false;
    const uint8_t half = (bits - 2) / 2;
    const uint32_t mask = (1UL << half) - 1;
    const uint32_t payload = static_cast<uint32_t>(raw >> 1);
    const uint32_t upper = (payload >> half) & mask;
    const uint32_t lower = payload & mask;
    if ((__builtin_popcount(upper) + ((raw >> (bits - 1)) & 1)) % 2 != 0 ||
        (__builtin_popcount(lower) + (raw & 1)) % 2 != 1) return false;
    id = bits == 26 ? payload & 0xFFFFFFUL : payload;
    return true;
}
}
