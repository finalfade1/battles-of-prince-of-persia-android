#pragma once
#include <cstdint>
#include <algorithm>

// Local waveform overlap for the Android SDL stereo callback. When the
// queue gets low, extend a block at a matching waveform rather than
// changing the sample rate. The normal path is still a straight copy.
// All reads are inside the current ring contents. No lock or allocation.
struct BpopStretch {
    int32_t credit = 0;
    uint32_t process(const int16_t* ring, uint32_t capacity, uint32_t pos,
                     uint32_t count, int16_t* out, uint32_t frames) {
        // Begin protecting the reserve before a sustained slowdown can
        // drain it. Leave one pull of headroom below the pacing ceiling.
        constexpr uint32_t onset = 7168;
        if (frames < 512 || frames > 2048 || count >= onset ||
            count < frames / 2 + frames / 32) {
            credit = 0;
            return 0;
        }
        const uint32_t splice = frames / 2;
        // One emulated frame (~547 samples) can rescue a 1024-frame pull.
        // Shorten the crossfade only when the available input demands it.
        const uint32_t fade = std::min(128u, count - splice);
        const uint32_t required = frames > count ? frames - count : 0;
        const uint32_t max_lag = std::max(required, frames * 3 / 8);
        constexpr uint32_t min_lag = 80;
        // At 1024 per pull: 12.5% at 5632 queued, 25% at 4096.
        // Carry both under- and over-shoot from the waveform match.
        const int32_t wanted = std::min(frames * 3 / 8, (onset - count) * frames / 12288u);
        credit = std::min(credit + wanted, static_cast<int32_t>(frames / 2));
        if (credit < static_cast<int32_t>(min_lag) && !required) return 0;
        const uint32_t goal = std::clamp(credit, int32_t(min_lag), int32_t(max_lag));
        const uint32_t lo = std::max({required, min_lag, goal - 64u});
        const uint32_t hi = std::max(lo, std::min(max_lag, goal + 64u));
        auto sample = [&](uint32_t i, unsigned side) -> int {
            return ring[((pos + i) % capacity) * 2 + side];
        };
        uint64_t best = UINT64_MAX;
        uint32_t lag = lo;
        for (uint32_t n = lo; n <= hi; ++n) {
            uint64_t error = 0;
            for (uint32_t k = 0; k < fade; k += 4) {
                for (unsigned side = 0; side < 2; ++side) {
                    const int64_t d = sample(splice+k, side) - sample(splice+k-n, side);
                    error += static_cast<uint64_t>(d*d);
                }
            }
            if (error < best || (error == best && n <= goal)) {
                best = error;
                lag = n;
            }
        }
        for (uint32_t i = 0; i < frames; ++i) {
            for (unsigned side = 0; side < 2; ++side) {
                int value;
                if (i < splice) value = sample(i, side);
                else if (i >= splice + fade) value = sample(i-lag, side);
                else {
                    const int length = static_cast<int>(fade);
                    const int t = static_cast<int>(i - splice + 1);
                    value = (sample(i, side) * (length-t) + sample(i-lag, side) * t) / length;
                }
                out[i * 2 + side] = static_cast<int16_t>(value);
            }
        }
        credit = std::max(-64, credit - static_cast<int32_t>(lag));
        return frames - lag;
    }
};
