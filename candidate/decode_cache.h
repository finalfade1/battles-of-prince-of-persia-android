#pragma once
#include "arm_decode.h"
#include "thumb_decode.h"

namespace ff048 {
// Pure memoization. Never skips the bus fetch, provenance, accounting or execution.
// Return by value: a reentrant bus callback can evict a slot during step().
struct DecodeCache {
    struct Slot {
        armv4t::Instr decoded;
        bool valid;
    };
    Slot slots[1024]{};
    unsigned misses{}, bypass{};
    armv4t::Instr get(uint32_t address, uint32_t raw, bool thumb) {
        // Avoid persistent replacement costs on one-pass or conflicting streams.
        if (bypass) {
            --bypass;
            return thumb ? armv4t::ThumbDecoder::decode(static_cast<uint16_t>(raw), address)
                         : armv4t::ArmDecoder::decode(raw, address);
        }
        auto& slot = slots[((address >> (thumb ? 1 : 2)) ^ (address >> 12)) & 1023u];
        auto& d = slot.decoded;
        if (!slot.valid || d.pc != address || d.raw != raw || d.thumb != thumb) {
            d = thumb ? armv4t::ThumbDecoder::decode(static_cast<uint16_t>(raw), address)
                      : armv4t::ArmDecoder::decode(raw, address);
            slot.valid = true;
            if (++misses == 2048) {
                misses = 0;
                bypass = 16384;
            }
        } else {
            misses = 0;
        }
        return d;
    }
};
}
