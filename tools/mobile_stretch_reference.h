#pragma once
#include <cstdint>
#include <atomic>

// The menu and the SDL callback run on different threads. Keep the option
// independent of the queue, which is reset during pauses and quick loads.
inline std::atomic<bool> bpop_classic_audio_reference{true};
#include <algorithm>

// Local waveform overlap for the Android SDL stereo callback. When the
// queue gets low, extend a block at a matching waveform rather than
// changing the sample rate. The normal path is still a straight copy.
// All reads are inside the current ring contents. No lock or allocation.
struct BpopStretchReference {
    uint32_t credit = 0;
    uint32_t process(const int16_t* ring, uint32_t capacity, uint32_t pos,
                     uint32_t count, int16_t* out, uint32_t frames) {
        // Returning zero selects the normal, unmodified stereo copy in
        // audio_callback. Natural never fabricates waveform repetitions.
        if (!bpop_classic_audio_reference.load(std::memory_order_relaxed)) {
            credit = 0;
            return 0;
        }
        if (frames < 512 || frames > 2048 || count >= 6656 || count < frames * 3 / 4) {
            credit = 0;
            return 0;
        }
        constexpr uint32_t fade = 128;
        const uint32_t max_lag = frames / 4;
        const uint32_t min_lag = std::min(80u, max_lag);
        const uint32_t loss = std::min(4608u, 6656u - count);
        credit = std::min(credit + max_lag * loss / 4608u, max_lag * 2);
        if (credit < min_lag && count >= frames) return 0;
        const uint32_t goal = std::min(max_lag, std::max(credit, min_lag));
        const uint32_t required = frames > count ? frames - count : 0;
        const uint32_t lo = std::max(required, std::max(min_lag, goal * 2 / 3));
        const uint32_t hi = std::max(lo, std::min(max_lag, goal + 48u));
        const uint32_t splice = frames / 2;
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
                    const int t = static_cast<int>(i - splice + 1);
                    value = (sample(i, side) * (128-t) + sample(i-lag, side) * t) / 128;
                }
                out[i * 2 + side] = static_cast<int16_t>(value);
            }
        }
        credit = credit > lag ? credit - lag : 0;
        return frames - lag;
    }
};
