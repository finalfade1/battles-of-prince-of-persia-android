"""Diagnostic-only edits to exact matched 040 source; never change timing policy."""
from pathlib import Path
import hashlib
D=Path(__file__).resolve().parent
def edit(root,rel,replacements):
    p=root/rel;s=p.read_text()
    for before,after in replacements:
        if s.count(before)!=1:raise ValueError(f"Unmatched trace anchor: {rel}: {before[:65]}")
        s=s.replace(before,after,1)
    p.write_text(s)
def apply(root,variant):
    (root/"src/nds042_trace.h").write_bytes((D/"trace.h").read_bytes())
    edit(root,"src/frontend.cpp",[
        ('#include "nds040_measure.h"','#include "nds040_measure.h"\n#include "nds042_trace.h"'),
        ('        const uint64_t phase0 = SDL_GetPerformanceCounter();','        nds042::begin(shown_frames+1);\n        const uint64_t phase0 = SDL_GetPerformanceCounter();'),
        ('            frame_emu_ticks = SDL_GetPerformanceCounter() - phase0;', '            frame_emu_ticks = SDL_GetPerformanceCounter() - phase0;\n            nds042::end();'),
        ('    if (ab040) ab040_measure.end(stderr, shown_frames, audio_underruns,','    nds042::dump(stderr);\n    if (ab040) ab040_measure.end(stderr, shown_frames, audio_underruns,')
    ])
    edit(root,"src/gpu2d.cpp",[
        ('#include "host_profile.h"','#include "host_profile.h"\n#include "nds042_trace.h"'),
        ('    const auto wait_start = std::chrono::steady_clock::now();\n    for (;;) {\n        uint64_t c = pool->claim.load', '    nds042::Scope attr042(nds042::TwoD);\n    const auto wait_start = std::chrono::steady_clock::now();\n    for (;;) {\n        uint64_t c = pool->claim.load'),
        ('    g_fence_wait_ns += ns_since(wait_start, std::chrono::steady_clock::now());','    g_fence_wait_ns += ns_since(wait_start, std::chrono::steady_clock::now());\n    attr042.finish();')
    ])
    edits=[
        ('#include "GPU3D_Soft.h"','#include "GPU3D_Soft.h"\n#include "nds042_trace.h"'),
        ('    if (RenderThreadRunning.load(std::memory_order_relaxed) && !gpu.GPU3D.AbortFrame)\n        Platform::Semaphore_Wait(Sema_RenderDone);','    if (RenderThreadRunning.load(std::memory_order_relaxed) && !gpu.GPU3D.AbortFrame) {\n        nds042::Scope attr042(nds042::Barrier);\n        Platform::Semaphore_Wait(Sema_RenderDone);\n    }'),
        ('        RenderThreadRendering = true;\n        if (FrameIdentical)','        RenderThreadRendering = true;\n        const bool attr042_on=nds042::enabled();\n        const auto attr042_start=attr042_on?nds042::now():nds042::Stamp{};\n        const bool attr042_identical=FrameIdentical;\n        if (FrameIdentical)'),
        ('        Platform::Semaphore_Post(Sema_RenderDone);\n\n        RenderThreadRendering = false;','        if (attr042_on) nds042::record_worker(attr042_start,nds042::now(),attr042_identical);\n        Platform::Semaphore_Post(Sema_RenderDone);\n\n        RenderThreadRendering = false;')
    ]
    if variant=="control":
        edits += [('            while (RenderedScanlines.load(std::memory_order_acquire) <= line)\n                Platform::Semaphore_Wait(Sema_ScanlineCount);','            if (RenderedScanlines.load(std::memory_order_acquire) <= line) {\n                nds042::Scope attr042(nds042::Line);\n                do { Platform::Semaphore_Wait(Sema_ScanlineCount); }\n                while (RenderedScanlines.load(std::memory_order_acquire) <= line);\n            }')]
    elif variant=="candidate":
        edit(root,"vendor/melonds/NdsScanlineFence.h",[
            ('#include <cstdint>','#include <cstdint>\n#include "nds042_trace.h"'),
            ('        if(ready_.load(std::memory_order_acquire)>=target) return;\n        std::unique_lock<std::mutex> lock(mutex_);','        if(ready_.load(std::memory_order_acquire)>=target) return;\n        nds042::Scope attr042(nds042::Line);\n        std::unique_lock<std::mutex> lock(mutex_);')
        ])
    else:raise ValueError("Not matched variant")
    edit(root,"vendor/melonds/GPU3D_Soft.cpp",edits)
