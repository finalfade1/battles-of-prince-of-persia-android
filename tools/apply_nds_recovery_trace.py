#!/usr/bin/env python3
"""Opt-in recovery window instrumentation after generic 027 frontend edit."""
import argparse
from pathlib import Path
from apply_nds_runtime_perf import apply_edit, write_atomic
EDITS=[
('''#include "mobile_perf.h"
''','''#include "mobile_perf.h"
#include "mobile_recovery_trace.h"
'''),
('''    NdsMobileFrameWindow mobile_perf_window{};
''','''    NdsMobileFrameWindow mobile_perf_window{};
    const bool recovery_trace_enabled = std::getenv("NDS_PROFILE_RECOVERY") != nullptr;
    NdsRecoveryTrace recovery_trace{};
    uint64_t recovery_trace_prev = SDL_GetPerformanceCounter();
    uint64_t recovery_trace_start = recovery_trace_prev;
'''),
('''        bool skip_mobile_present = false;
#if defined(NDS_MOBILE_FRONTEND)
''','''        bool skip_mobile_present = false;
#if defined(NDS_MOBILE_FRONTEND)
        uint32_t recovery_queue_before = 0;
        bool recovery_refill = false;
        bool recovery_paused = false;
        bool recovery_restarted = false;
'''),
('''                mobile_audio.set_quantum(audio_queue.callback_frames.load(std::memory_order_relaxed));
''','''                recovery_queue_before = ready;
                mobile_audio.set_quantum(audio_queue.callback_frames.load(std::memory_order_relaxed));
'''),
('''                    mobile_audio_recovering = true;
                    audio_start_threshold = mobile_audio.restart_frames();''','''                    mobile_audio_recovering = true;
                    recovery_refill = true;
                    audio_start_threshold = mobile_audio.restart_frames();'''),
('''        const uint64_t phase1 = SDL_GetPerformanceCounter();
''','''#if defined(NDS_MOBILE_FRONTEND)
        recovery_paused = mobile_audio_recovering;
#endif
        const uint64_t phase1 = SDL_GetPerformanceCounter();
'''),
('''        phase_present_ticks += SDL_GetPerformanceCounter() - phase1;
''','''        const uint64_t frame_present_ticks = SDL_GetPerformanceCounter() - phase1;
        phase_present_ticks += frame_present_ticks;
'''),
('''            if (bpop_mobile_active()) mobile_audio_recovering = false;
#endif
        }

        const uint64_t current_underruns''','''            if (bpop_mobile_active()) {
                recovery_restarted = mobile_audio_recovering;
                mobile_audio_recovering = false;
            }
#endif
        }

        const uint64_t current_underruns'''),
('''        if (bpop_mobile_active()) {
            mobile_perf_window.observe(frame_emu_ticks, frequency,''','''        if (bpop_mobile_active() && recovery_trace_enabled) {
            NdsRecoverySample sample{};
            sample.interval = counter - recovery_trace_prev;
            sample.work = counter - phase0;
            sample.core = frame_emu_ticks;
            sample.pre_present = phase1 - phase0 - frame_emu_ticks;
            sample.present = frame_present_ticks;
            sample.drain = frame_drain_ticks;
            sample.queue_before = recovery_queue_before;
            sample.queue_after = queued;
            sample.underruns = governor_sample.underruns_delta;
            sample.skipped = skip_mobile_present;
            sample.playing = audio_started;
            sample.recovering = recovery_paused;
            sample.refill = recovery_refill;
            sample.restarted = recovery_restarted;
            sample.audio_valid = static_cast<bool>(audio) && !turbo_active;
            recovery_trace.add(sample);
            recovery_trace_prev = counter;
            if (counter - recovery_trace_start >= frequency || recovery_trace.full()) {
                recovery_trace.write(stderr, frequency, kAudioFrequency, shown_frames,
                                     counter - recovery_trace_start);
                recovery_trace.clear();
                recovery_trace_start = counter;
            }
        }
        if (bpop_mobile_active()) {
            mobile_perf_window.observe(frame_emu_ticks, frequency,''')
]
def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--runner-root',type=Path,required=True);p.add_argument('--native-root',type=Path,required=True);args=p.parse_args()
    path=args.runner_root/'src/frontend.cpp'; header=path.parent/'mobile_recovery_trace.h'
    old=path.read_bytes(); text=old.decode()
    for i,(a,b) in enumerate(EDITS):text=apply_edit(text,a,b,f'recovery:{i+1}')
    h=(args.native_root/header.name).read_bytes(); prior=header.read_bytes() if header.exists() else None
    if prior is not None and prior!=h:raise ValueError('Existing recovery trace header differs')
    written=[]
    try:
        if text.encode()!=old:write_atomic(path,text.encode());written.append((path,old))
        if prior!=h:write_atomic(header,h);written.append((header,prior))
    except Exception:
        for p,v in reversed(written):
            if v is None:p.unlink()
            else:write_atomic(p,v)
        raise
    print('Generic runtime recovery trace 032:',len(written),'files updated')
if __name__=='__main__':main()
