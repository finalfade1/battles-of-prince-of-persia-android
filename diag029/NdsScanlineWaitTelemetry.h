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

// 042 worker timing adapted to live play. Count completed intervals only.
// A job can cross frame boundaries. These totals overlap emulation time.
#include <atomic>
#include <ctime>
namespace melonDS {
inline std::atomic<uint64_t> workWall029{}, workCpu029{}, workCount029{};
struct Worker029 {
    uint64_t wall{},cpu{},jobs{};
    static Worker029 read(){
        return {workWall029.load(std::memory_order_relaxed),workCpu029.load(std::memory_order_relaxed),
                workCount029.load(std::memory_order_relaxed)};
    }
    static uint64_t cpuNow(){
        timespec t{};
        return clock_gettime(CLOCK_THREAD_CPUTIME_ID,&t)==0 ?
          uint64_t(t.tv_sec)*1000000000ull+t.tv_nsec : 0;
    }
    static uint64_t wallNow(){
        return std::chrono::duration_cast<std::chrono::nanoseconds>(
            std::chrono::steady_clock::now().time_since_epoch()).count();
    }
    static Worker029 start(){return {wallNow(),cpuNow(),0};}
    void finish() const {
        const auto stop=cpuNow();
        workWall029.fetch_add(wallNow()-wall,std::memory_order_relaxed);
        if(cpu && stop>=cpu)workCpu029.fetch_add(stop-cpu,std::memory_order_relaxed);
        workCount029.fetch_add(1,std::memory_order_relaxed);
    }
};
}
