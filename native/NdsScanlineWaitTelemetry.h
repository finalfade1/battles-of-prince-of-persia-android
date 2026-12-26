#pragma once
#include <chrono>
#include <cstdint>

namespace melonDS {
// Caller-thread-only, opt-in telemetry. No shared atomic or cross-thread
// aggregation, no wait timing on the already-ready fast path.
struct NdsScanlineWaitCounters { uint64_t paths=0, elapsed_ns=0; };
inline thread_local bool nds_scanline_wait_enabled=false;
inline thread_local NdsScanlineWaitCounters nds_scanline_wait_counters{};
inline void NdsScanlineWaitEnable(bool enabled) noexcept { nds_scanline_wait_enabled=enabled; }
inline NdsScanlineWaitCounters NdsScanlineWaitSnapshot() noexcept {return nds_scanline_wait_counters;}
class NdsScanlineWaitScope {
    using Clock=std::chrono::steady_clock;
    bool enabled_;
    Clock::time_point start_;
public:
    NdsScanlineWaitScope() noexcept : enabled_(nds_scanline_wait_enabled),
        start_(enabled_?Clock::now():Clock::time_point{}) {}
    ~NdsScanlineWaitScope() noexcept {
        if(enabled_){
            ++nds_scanline_wait_counters.paths;
            nds_scanline_wait_counters.elapsed_ns+=static_cast<uint64_t>(
                std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now()-start_).count());
        }
    }
    NdsScanlineWaitScope(const NdsScanlineWaitScope&)=delete;
    NdsScanlineWaitScope& operator=(const NdsScanlineWaitScope&)=delete;
};
}
