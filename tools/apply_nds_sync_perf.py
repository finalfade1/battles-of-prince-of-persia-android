#!/usr/bin/env python3
"""Generic 029: demand-driven, exact scanline readiness notifications."""
import argparse
from pathlib import Path
from apply_nds_runtime_perf import apply_edit, write_atomic

HEADER_EDITS = [
('''#include "Platform.h"
''','''#include "Platform.h"
#include "NdsScanlineFence.h"
'''),
('''    // Number of top-to-bottom scanlines complete in the current threaded
    // frame. This remains line-specific when 2D skips unused 3D scanlines.
    std::atomic_int RenderedScanlines {192};''',
'''    // Publish finalized scanlines; wake only a consumer whose requested
    // scanline is ready. Host-only state, outside guest serialization.
    NdsScanlineFence ScanlineFence;'''),
('''    // Used to allow the main thread to read some scanlines
    // before (the 3D portion of) the entire frame is rasterized.
    Platform::Semaphore* Sema_ScanlineCount;
''','''    // Scanline readiness is handled by ScanlineFence.
'''),
]
CPP_EDITS = [
('''        // "This is the signal you'll send every time you finish drawing a line."
        // "I might need some of your scanlines before you finish the whole buffer,"
        // "so let me know as soon as you're done with each one."
        Platform::Semaphore_Reset(Sema_ScanlineCount);
''','''        // Scanline readiness is reset when the next frame is enabled.
'''),
('''        RenderedScanlines.store(0, std::memory_order_release);
        Platform::Semaphore_Reset(Sema_ScanlineCount);''','''        ScanlineFence.Reset();'''),
('''    Sema_ScanlineCount = Platform::Semaphore_Create();
''','''    // ScanlineFence owns its own readiness state.
'''),
('''    Platform::Semaphore_Free(Sema_ScanlineCount);
''','''    // ScanlineFence is destroyed after joining the worker.
'''),
('''            // Notify the main thread that we're done with a scanline.
            RenderedScanlines.store(y, std::memory_order_release);
            Platform::Semaphore_Post(Sema_ScanlineCount);''',
'''            // Row y-1 is finalized, so y rows are ready.
            ScanlineFence.Publish(y);'''),
('''        // If this renderer is threaded, notify the main thread that we're done with the frame.
        RenderedScanlines.store(192, std::memory_order_release);
        Platform::Semaphore_Post(Sema_ScanlineCount);''',
'''        // Last row's final pass is complete.
        ScanlineFence.Publish(192);'''),
('''            RenderedScanlines.store(192, std::memory_order_release);
            Platform::Semaphore_Post(Sema_ScanlineCount, 192);''',
'''            ScanlineFence.Publish(192);'''),
('''            // Earlier 3D scanlines may be unused by the 2D renderer. Check
            // actual progress so a stale token cannot release a later row.
            while (RenderedScanlines.load(std::memory_order_acquire) <= line)
                Platform::Semaphore_Wait(Sema_ScanlineCount);''',
'''            // Wait for this specific finalized row, not accumulated tokens.
            ScanlineFence.Wait(line+1);'''),
]

def transform_header(text):
    for i,(old,new) in enumerate(HEADER_EDITS):
        text=apply_edit(text,old,new,f"sync header:{i+1}")
    return text

def transform_cpp(text):
    for i,(old,new) in enumerate(CPP_EDITS):
        text=apply_edit(text,old,new,f"sync cpp:{i+1}")
    return text

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--runner-root",type=Path,required=True)
    p.add_argument("--native-root",type=Path,required=True)
    args=p.parse_args()
    root=args.runner_root/"vendor/melonds"
    paths={root/"GPU3D_Soft.h":transform_header,root/"GPU3D_Soft.cpp":transform_cpp}
    original={p:p.read_bytes() for p in paths}
    changes={p:fn(original[p].decode()).encode() for p,fn in paths.items()}
    h=root/"NdsScanlineFence.h"; payload=(args.native_root/h.name).read_bytes()
    original[h]=h.read_bytes() if h.exists() else None
    if original[h] is not None and original[h]!=payload:
        raise ValueError("Existing fence header differs")
    changes[h]=payload
    written=[]
    try:
        for p,data in changes.items():
            if data!=original[p]: write_atomic(p,data);written.append(p)
    except Exception:
        for p in reversed(written):
            if original[p] is None: p.unlink()
            else: write_atomic(p,original[p])
        raise
    print("Generic synchronization candidate 029:",len(written),"files updated")
if __name__=="__main__":main()
