"""Generic renderer-only sync transform from the validated 030 lineage."""
from .common import apply_edit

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
