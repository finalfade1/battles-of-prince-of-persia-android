#pragma once
#include <chrono>
#include <cstdint>

namespace melonDS {
// Caller-thread-only, opt-in telemetry. No shared atomic or cross-thread
// aggregation, no wait timing on the already-ready fast path.
struct NdsScanlineWaitCounters { uint64_t paths=0, elapsed_ns=0, done_paths=0, done_ns=0; };
inline thread_local bool nds_scanline_wait_enabled=false;
inline thread_local NdsScanlineWaitCounters nds_scanline_wait_counters{};
inline void NdsScanlineWaitEnable(bool enabled) noexcept { nds_scanline_wait_enabled=enabled; }
inline NdsScanlineWaitCounters NdsScanlineWaitSnapshot() noexcept {return nds_scanline_wait_counters;}
class NdsScanlineWaitScope {
    using Clock=std::chrono::steady_clock;
    bool enabled_;
    bool render_done_;
    Clock::time_point start_;
public:
    explicit NdsScanlineWaitScope(bool render_done=false) noexcept : enabled_(nds_scanline_wait_enabled),
        render_done_(render_done),
        start_(enabled_?Clock::now():Clock::time_point{}) {}
    ~NdsScanlineWaitScope() noexcept {
        if(enabled_){
            const auto elapsed=static_cast<uint64_t>(
                std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now()-start_).count());
            if(render_done_){++nds_scanline_wait_counters.done_paths;nds_scanline_wait_counters.done_ns+=elapsed;}
            else {++nds_scanline_wait_counters.paths;nds_scanline_wait_counters.elapsed_ns+=elapsed;}
        }
    }
    NdsScanlineWaitScope(const NdsScanlineWaitScope&)=delete;
    NdsScanlineWaitScope& operator=(const NdsScanlineWaitScope&)=delete;
};
}
