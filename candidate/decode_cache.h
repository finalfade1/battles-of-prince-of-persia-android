#pragma once
#include "arm_decode.h"
#include "thumb_decode.h"

namespace ff048 {
// Aligned ARM and Thumb addresses leave distinct nonzero mode tags.
// Keep hot validation keys separate from decoded operands.
struct DecodeCache {
    uint64_t keys[2048]{};
    armv4t::Instr data[2048]{};
    unsigned misses{}, bypass{};
    static armv4t::Instr decode(uint32_t address,uint32_t raw,bool thumb) {
        return thumb ? armv4t::ThumbDecoder::decode(static_cast<uint16_t>(raw),address)
                     : armv4t::ArmDecoder::decode(raw,address);
    }
    armv4t::Instr get(uint32_t address,uint32_t raw,bool thumb) {
        if (bypass) {
            --bypass;
            return decode(address,raw,thumb);
        }
        const unsigned index = address >> (thumb ? 1 : 2);
        const unsigned slot = (index ^ (address >> 12)) & 2047u;
        const uint64_t key = (uint64_t(raw) << 32) | address | (thumb ? 1u : 2u);
        auto& d = data[slot];
        if (keys[slot] != key) {
            d = decode(address,raw,thumb);
            keys[slot] = key;
            if (++misses == 4096) {
                misses = 0;
                bypass = 16384;
            }
        } else {
            misses = 0;
        }
        return d; // Reentrant bus callbacks can replace this line during step.
    }
};
}
