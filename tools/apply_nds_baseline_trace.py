#!/usr/bin/env python3
"""Generic diagnostic-only 035: instrument unoptimized mobile NDS runner."""
import argparse
import os
import tempfile
from pathlib import Path

def edit(text, old, new, label):
    if text.count(new)==1: return text
    if text.count(old)!=1: raise ValueError(f"Incompatible baseline anchor: {label}")
    return text.replace(old,new,1)

def atomic(path,data):
    fd,tmp=tempfile.mkstemp(prefix=path.name+".",dir=path.parent)
    try:
        with os.fdopen(fd,"wb") as f: f.write(data)
        os.chmod(tmp,path.stat().st_mode&0o777 if path.exists() else 0o644)
        os.replace(tmp,path)
    finally:
        if os.path.exists(tmp): os.unlink(tmp)

FRONT=[
('''#include "mobile_audio.h"
''','''#include "mobile_audio.h"
#include "dispatch_timing.h"
#include "mobile_attribution.h"
#include "mobile_baseline_trace.h"
'''),
('''    uint64_t mobile_audio_log_start = SDL_GetPerformanceCounter();
''','''    const bool baseline_trace_enabled = nds_baseline_trace_enabled() && bpop_mobile_active();
    NdsBaselineTrace baseline_trace{};
    NdsCoreAttributionWindow baseline_attribution{};
    melonDS::NdsScanlineWaitEnable(baseline_trace_enabled);
    const auto baseline_snapshot = []() {
        NdsCoreAttributionSnapshot s{};
        s.cpu_valid = nds_attrib_thread_cpu(s.cpu_ns);
        nds_emu_profile(&s.emu);
        s.fence2d_ns = nds_gpu2d_fence_wait_snapshot_ns();
        s.fence3d = melonDS::NdsScanlineWaitSnapshot();
        return s;
    };
    if (baseline_trace_enabled) {
        baseline_trace.begin(SDL_GetPerformanceCounter(),
                             audio_queue.underruns.load(std::memory_order_relaxed),
                             audio_queue.extended_frames.load(std::memory_order_relaxed));
        std::fprintf(stderr, "[mobile-attrib-session] diagnostic=035 variant=baseline rate=%u frequency=%llu\\n",
                     unsigned(kAudioFrequency), static_cast<unsigned long long>(frequency));
    }
    uint64_t mobile_audio_log_start = SDL_GetPerformanceCounter();
'''),
('''                    mobile_audio_recovering = false;
                    mobile_was_paused = true;
''','''                    if (baseline_trace_enabled)
                        baseline_trace.finish_refill(stderr, SDL_GetPerformanceCounter(), shown_frames, frequency, 0, false, "menu_pause");
                    mobile_audio_recovering = false;
                    mobile_was_paused = true;
'''),
('''        if (current_audio_epoch != audio_presentation_epoch) {
''','''        if (current_audio_epoch != audio_presentation_epoch) {
#if defined(NDS_MOBILE_FRONTEND)
            if (baseline_trace_enabled)
                baseline_trace.finish_refill(stderr, SDL_GetPerformanceCounter(), shown_frames, frequency, 0, false, "state_epoch");
#endif
'''),
('''        if (turbo_want != turbo_active) {
''','''        if (turbo_want != turbo_active) {
#if defined(NDS_MOBILE_FRONTEND)
            if (baseline_trace_enabled)
                baseline_trace.finish_refill(stderr, SDL_GetPerformanceCounter(), shown_frames, frequency, 0, false, "turbo_transition");
#endif
'''),
('''        const uint64_t phase0 = SDL_GetPerformanceCounter();
''','''#if defined(NDS_MOBILE_FRONTEND)
        NdsCoreAttributionSnapshot baseline_before{};
        uint64_t baseline_prefeed_ticks = 0;
        if (baseline_trace_enabled) baseline_before = baseline_snapshot();
#endif
        const uint64_t phase0 = SDL_GetPerformanceCounter();
'''),
('''        }
#if defined(NDS_HAVE_COMPUTE_RENDERER)
        if (nds_gpu3d_compute_runtime_failed())''','''        }
#if defined(NDS_MOBILE_FRONTEND)
        if (baseline_trace_enabled)
            baseline_attribution.observe(baseline_before, baseline_snapshot(), frame_emu_ticks, frequency);
#endif
#if defined(NDS_HAVE_COMPUTE_RENDERER)
        if (nds_gpu3d_compute_runtime_failed())'''),
('''                const uint32_t ready = drain_audio(audio, audio_queue, false,
                                                   audio_pace_floor, audio_queue_error);
''','''                const uint64_t baseline_feed_start = baseline_trace_enabled ? SDL_GetPerformanceCounter() : 0;
                const uint32_t ready = drain_audio(audio, audio_queue, false,
                                                   audio_pace_floor, audio_queue_error);
                if (baseline_trace_enabled) baseline_prefeed_ticks = SDL_GetPerformanceCounter() - baseline_feed_start;
'''),
('''                    audio_pace_floor = audio_start_threshold;
                    std::fprintf(stderr, "[mobile-audio] refill: queued=%u target=%u restart=%u\\n",
''','''                    audio_pace_floor = audio_start_threshold;
                    if (baseline_trace_enabled)
                        baseline_trace.refill(stderr, SDL_GetPerformanceCounter(), shown_frames + 1,
                                              frequency, ready, audio_start_threshold);
                    std::fprintf(stderr, "[mobile-audio] refill: queued=%u target=%u restart=%u\\n",
'''),
('''        phase_present_ticks += SDL_GetPerformanceCounter() - phase1;
''','''        const uint64_t baseline_present_ticks = SDL_GetPerformanceCounter() - phase1;
        phase_present_ticks += baseline_present_ticks;
'''),
('''            if (bpop_mobile_active()) mobile_audio_recovering = false;
''','''            if (baseline_trace_enabled && mobile_audio_recovering)
                baseline_trace.finish_refill(stderr, SDL_GetPerformanceCounter(), shown_frames + 1,
                                             frequency, queued, true);
            if (bpop_mobile_active()) mobile_audio_recovering = false;
'''),
('''        if (bpop_mobile_active() && counter - mobile_audio_log_start >= frequency * 5u) {
''','''        if (baseline_trace_enabled) {
            if (baseline_trace.refill_started && !mobile_audio_recovering)
                baseline_trace.finish_refill(stderr, counter, shown_frames, frequency, queued, false);
            if (baseline_trace.observe(counter, frequency, frame_emu_ticks, baseline_present_ticks,
                                       frame_drain_ticks, baseline_prefeed_ticks, skip_mobile_present,
                                       audio_started, mobile_audio_recovering, static_cast<bool>(audio),
                                       queued, mobile_audio.steady_frames(),
                                       audio_queue.callback_frames.load(std::memory_order_relaxed),
                                       current_underruns,
                                       audio_queue.extended_frames.load(std::memory_order_relaxed))) {
                baseline_trace.write(stderr, counter, shown_frames, frequency, kAudioFrequency);
                baseline_attribution.write(stderr, shown_frames, frequency, nds_dispatch_timing_ns_per_tick());
                baseline_attribution.clear();
                baseline_trace.clear(counter);
            }
        }
        if (bpop_mobile_active() && counter - mobile_audio_log_start >= frequency * 5u) {
'''),
('''    if (audio) pause_audio(audio, true);
''','''#if defined(NDS_MOBILE_FRONTEND)
    if (baseline_trace_enabled) {
        const auto trace_end = SDL_GetPerformanceCounter();
        baseline_trace.finish_refill(stderr, trace_end, shown_frames, frequency, 0, false, "shutdown");
        std::fprintf(stderr, "[mobile-attrib-session] diagnostic=035 end_frame=%llu unflushed_frames=%u\\n",
                     static_cast<unsigned long long>(shown_frames), baseline_trace.size);
        melonDS::NdsScanlineWaitEnable(false);
    }
#endif
    if (audio) pause_audio(audio, true);
'''),

]
GPU_H=[('void nds_gpu2d_profile(NdsGpu2dProfile* out);','// Owner-thread snapshot; never drains pending jobs.\nuint64_t nds_gpu2d_fence_wait_snapshot_ns();\nvoid nds_gpu2d_profile(NdsGpu2dProfile* out);')]
GPU_CPP=[('void nds_gpu2d_profile(NdsGpu2dProfile* out) {','uint64_t nds_gpu2d_fence_wait_snapshot_ns() { return g_fence_wait_ns; }\n\nvoid nds_gpu2d_profile(NdsGpu2dProfile* out) {')]
SOFT=[
('''namespace melonDS
''','''#include "NdsScanlineWaitTelemetry.h"

namespace melonDS
'''),
('''            while (RenderedScanlines.load(std::memory_order_acquire) <= line)
                Platform::Semaphore_Wait(Sema_ScanlineCount);
''','''            if (nds_scanline_wait_enabled && RenderedScanlines.load(std::memory_order_acquire) <= line) {
                NdsScanlineWaitScope attribution_wait;
                while (RenderedScanlines.load(std::memory_order_acquire) <= line)
                    Platform::Semaphore_Wait(Sema_ScanlineCount);
            } else {
                while (RenderedScanlines.load(std::memory_order_acquire) <= line)
                    Platform::Semaphore_Wait(Sema_ScanlineCount);
            }
'''),
('''    if (RenderThreadRunning.load(std::memory_order_relaxed) && !gpu.GPU3D.AbortFrame)
        Platform::Semaphore_Wait(Sema_RenderDone);
''','''    if (RenderThreadRunning.load(std::memory_order_relaxed) && !gpu.GPU3D.AbortFrame) {
        NdsScanlineWaitScope attribution_done(true);
        Platform::Semaphore_Wait(Sema_RenderDone);
    }
''')]
def apply(root,native,enable_by_default=False):
    src=root/"src";vendor=root/"vendor/melonds"
    edits={src/"frontend.cpp":FRONT,src/"gpu2d.cpp":GPU_CPP,src/"gpu2d.h":GPU_H,vendor/"GPU3D_Soft.cpp":SOFT}
    old={p:p.read_bytes() for p in edits};new={}
    markers={"frontend.cpp":"mobile_baseline_trace.h","gpu2d.cpp":"nds_gpu2d_fence_wait_snapshot_ns",
             "gpu2d.h":"nds_gpu2d_fence_wait_snapshot_ns","GPU3D_Soft.cpp":"NdsScanlineWaitTelemetry.h"}
    for path,changes in edits.items():
        s=old[path].decode()
        # Most replacements retain a substring of the old anchor. If a file has
        # already been instrumented, require ALL complete replacements rather
        # than inserting duplicate hooks into a modified/partial patch.
        if markers[path.name] in s:
            if any(s.count(b)!=1 for _,b in changes):
                raise ValueError(f"Partially applied or incompatible 035 file: {path.name}")
        else:
            for i,(a,b) in enumerate(changes): s=edit(s,a,b,f"{path.name}:{i+1}")
        new[path]=s.encode()
    for p in [src/"mobile_attribution.h",src/"mobile_baseline_trace.h",vendor/"NdsScanlineWaitTelemetry.h"]:
        old[p]=p.read_bytes() if p.exists() else None;new[p]=(native/p.name).read_bytes()
        if p.name=="mobile_baseline_trace.h" and enable_by_default:
            # Keep the default off unless explicitly generating a diagnostic-only
            # device build. Existing macro/environment overrides still win.
            new[p]=b"#ifndef NDS_BASELINE_ATTRIB_DEFAULT\n#define NDS_BASELINE_ATTRIB_DEFAULT 1\n#endif\n"+new[p]
        if old[p] is not None and old[p]!=new[p]: raise ValueError(f"Conflicting header: {p}")
    written=[]
    try:
        for p,v in new.items():
            if old[p]!=v: atomic(p,v);written.append(p)
    except Exception:
        for p in reversed(written):
            if old[p] is None:p.unlink()
            else:atomic(p,old[p])
        raise
    print(f"Generic baseline attribution 035: {len(written)} files updated")
if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--runner-root",type=Path,required=True);p.add_argument("--native-root",type=Path,required=True)
    p.add_argument("--enable-by-default",action="store_true",help="Explicit diagnostic-only build; default is opt-in environment variable.")
    a=p.parse_args();apply(a.runner_root,a.native_root,a.enable_by_default)
