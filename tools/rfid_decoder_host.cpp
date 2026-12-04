#include "RFIDDecoder.h"
#include <initializer_list>
#include <cassert>
uint64_t encode(uint32_t id, unsigned bits) {
    unsigned half = (bits-2)/2;
    uint32_t mask = (1UL<<half)-1;
    return (uint64_t(__builtin_popcount(id>>half)%2)<<(bits-1)) | (uint64_t(id)<<1) | (1-__builtin_popcount(id&mask)%2);
}
int main() {
    uint32_t out;
    for (uint32_t id : {0u, 0x123456u, 0x654321u, 0xFFFFFFu}) {
        auto raw=encode(id,26); assert(RFIDDecoder::decode(raw,26,out)&&out==id);
        assert(!RFIDDecoder::decode(raw^1,26,out)); assert(!RFIDDecoder::decode(raw^(1ULL<<25),26,out));
    }
    auto raw=encode(0xFFFFFFFFu,34); assert(RFIDDecoder::decode(raw,34,out)&&out==0xFFFFFFFFu);
    assert(!RFIDDecoder::decode(raw^1,34,out)); assert(!RFIDDecoder::decode(raw,65,out));
    assert(!RFIDDecoder::decode(0,0,out));
}
