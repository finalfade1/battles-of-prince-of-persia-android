#!/usr/bin/env python3
"""Optional 034 owner-thread attribution after generic 032 frontend and 029 fence."""
import argparse
from pathlib import Path
from apply_nds_runtime_perf import apply_edit, write_atomic

FRONT = [
('''#include "mobile_recovery_trace.h"
''','''#include "mobile_recovery_trace.h"
#include "mobile_attribution.h"
'''),
('''    const bool recovery_trace_enabled = std::getenv("NDS_PROFILE_RECOVERY") != nullptr;
''','''    const bool attribution_enabled = std::getenv("NDS_PROFILE_ATTRIB") != nullptr;
    const bool recovery_trace_enabled = attribution_enabled || std::getenv("NDS_PROFILE_RECOVERY") != nullptr;
    NdsCoreAttributionWindow attribution_window{};
    melonDS::NdsScanlineWaitEnable(attribution_enabled);
    const auto attribution_snapshot = []() {
        NdsCoreAttributionSnapshot s{};
        s.cpu_valid = nds_attrib_thread_cpu(s.cpu_ns);
        nds_emu_profile(&s.emu);
        s.fence2d_ns = nds_gpu2d_fence_wait_snapshot_ns();
        s.fence3d = melonDS::NdsScanlineWaitSnapshot();
        return s;
    };
'''),
('''        const uint64_t phase0 = SDL_GetPerformanceCounter();
''','''#if defined(NDS_MOBILE_FRONTEND)
        NdsCoreAttributionSnapshot attribution_before{};
        const bool attribution_active = attribution_enabled && bpop_mobile_active();
        if (attribution_active) attribution_before = attribution_snapshot();
#endif
        const uint64_t phase0 = SDL_GetPerformanceCounter();
'''),
('''        }
#if defined(NDS_HAVE_COMPUTE_RENDERER)
        if (nds_gpu3d_compute_runtime_failed()) {''','''        }
#if defined(NDS_MOBILE_FRONTEND)
        if (attribution_active)
            attribution_window.observe(attribution_before, attribution_snapshot(),
                                       frame_emu_ticks, frequency);
#endif
#if defined(NDS_HAVE_COMPUTE_RENDERER)
        if (nds_gpu3d_compute_runtime_failed()) {'''),
('''                recovery_trace.clear();
                recovery_trace_start = counter;
''','''                recovery_trace.clear();
                if (attribution_enabled) {
                    attribution_window.write(stderr, shown_frames, frequency,
                                             nds_dispatch_timing_ns_per_tick());
                    attribution_window.clear();
                }
                recovery_trace_start = counter;
'''),
]
FENCE = [
('''#include <cstdint>
''','''#include <cstdint>
#include "NdsScanlineWaitTelemetry.h"
'''),
('''        if(ready_.load(std::memory_order_acquire)>=target) return;
        std::unique_lock<std::mutex> lock(mutex_);
''','''        if(ready_.load(std::memory_order_acquire)>=target) return;
        NdsScanlineWaitScope attribution_wait;
        std::unique_lock<std::mutex> lock(mutex_);
'''),
('''    uint64_t LabWakeCount() { std::lock_guard<std::mutex> lock(mutex_); return wake_count_; }
''','''    uint64_t LabWakeCount() { std::lock_guard<std::mutex> lock(mutex_); return wake_count_; }
    unsigned LabPendingCount() { std::lock_guard<std::mutex> lock(mutex_); return total_; }
'''),
]
GPU_H = [('''void nds_gpu2d_profile(NdsGpu2dProfile* out);
''','''// Owner-thread snapshot only: unlike full profile(), does not drain jobs.
uint64_t nds_gpu2d_fence_wait_snapshot_ns();
void nds_gpu2d_profile(NdsGpu2dProfile* out);
''')]
GPU_CPP = [('''void nds_gpu2d_profile(NdsGpu2dProfile* out) {
''','''uint64_t nds_gpu2d_fence_wait_snapshot_ns() { return g_fence_wait_ns; }

void nds_gpu2d_profile(NdsGpu2dProfile* out) {
''')]
def transform(text, edits):
    for i,(a,b) in enumerate(edits):text=apply_edit(text,a,b,f"attribution:{i+1}")
    return text
def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--runner-root",type=Path,required=True)
    p.add_argument("--native-root",type=Path,required=True)
    a=p.parse_args();r=a.runner_root;root=r/'src';vendor=r/'vendor/melonds'
    files={root/'frontend.cpp':FRONT,root/'gpu2d.cpp':GPU_CPP,root/'gpu2d.h':GPU_H,
           vendor/'NdsScanlineFence.h':FENCE}
    before={p:p.read_bytes() for p in files}
    after={p:transform(before[p].decode(),edits).encode() for p,edits in files.items()}
    for dst in (root/'mobile_attribution.h',vendor/'NdsScanlineWaitTelemetry.h'):
        before[dst]=dst.read_bytes() if dst.exists() else None
        after[dst]=(a.native_root/dst.name).read_bytes()
        if before[dst] is not None and before[dst]!=after[dst]:raise ValueError(f"Existing header differs: {dst.name}")
    written=[]
    try:
        for p,data in after.items():
            if before[p]!=data:write_atomic(p,data);written.append(p)
    except Exception:
        for p in reversed(written):
            if before[p] is None:p.unlink()
            else:write_atomic(p,before[p])
        raise
    print("Generic runtime attribution 034:",len(written),"files updated")
if __name__=="__main__":main()
