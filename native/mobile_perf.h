#pragma once
#include <algorithm>
#include <cstdint>

// Frame-level observations reuse the frontend's existing clock reads.
// There is no allocation, file IO, timer call, or guest-state mutation here.
struct NdsMobileFrameWindow {
    uint64_t frames = 0, skipped = 0, slow = 0, severe = 0;
    uint64_t emu_ticks = 0, peak_emu_ticks = 0, polygon_sum = 0;
    uint32_t polygon_peak = 0;

    void observe(uint64_t ticks, uint64_t frequency, bool omitted,
                 uint32_t polygons) noexcept {
        ++frames;
        skipped += omitted ? 1 : 0;
        emu_ticks += ticks;
        peak_emu_ticks = std::max(peak_emu_ticks, ticks);
        slow += ticks > frequency / 60 ? 1 : 0;
        severe += ticks > frequency / 40 ? 1 : 0;
        polygon_sum += polygons;
        polygon_peak = std::max(polygon_peak, polygons);
    }
    double average_ms(uint64_t frequency) const noexcept {
        return frames && frequency
            ? static_cast<double>(emu_ticks) * 1000.0 / frequency / frames
            : 0.0;
    }
    double peak_ms(uint64_t frequency) const noexcept {
        return frequency ? static_cast<double>(peak_emu_ticks) * 1000.0 / frequency : 0.0;
    }
};

// Cumulative sampled-profile counters must be differenced before scaling.
// A reset or disabled sampling returns zero rather than inventing a cost.
inline double nds_mobile_bucket_ms(uint64_t current, uint64_t previous,
                                   double ns_per_tick, uint64_t frames,
                                   bool exact, uint64_t rounds,
                                   uint64_t sampled) noexcept {
    if (current < previous || !frames || ns_per_tick <= 0.0 ||
        (!exact && (!sampled || sampled > rounds))) return 0.0;
    const double scale = exact ? 1.0 : static_cast<double>(rounds) / sampled;
    return static_cast<double>(current - previous) * ns_per_tick * scale
           / 1e6 / frames;
}
