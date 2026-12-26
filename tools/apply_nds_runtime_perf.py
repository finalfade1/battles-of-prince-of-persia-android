#!/usr/bin/env python3
"""Apply only generic NDS runtime changes to an unpacked runner.

The edits are fail-closed: every original anchor must appear exactly once,
or every replacement must already be present. No title data or generated
banks are read or modified. Intended for the archived runner family used by
the baseline; refuses incompatible inputs.
"""
import argparse
from pathlib import Path
import os
import tempfile

CHANGES = {
    'vendor/melonds/GPU3D_Soft.cpp': [
        (r'''#include "GPU3D_Soft.h"
''', r'''#include "GPU3D_Soft.h"
#include "NdsScanlineSchedule.h"
'''),
        (r'''    int j = 0;
    for (int i = 0; i < npolys; i++)
    {
        if (polygons[i]->Degenerate) continue;
        SetupPolygon(&PolygonList[j++], polygons[i]);
    }

    RenderScanline(gpu, 0, j);

    for (s32 y = 1; y < 192; y++)
    {
        RenderScanline(gpu, y, j);
''', r'''    int j = 0;
    NdsScanlineSchedule schedule;
    bool validSchedule = npolys >= 64;
    for (int i = 0; i < npolys; i++)
    {
        if (polygons[i]->Degenerate) continue;
        SetupPolygon(&PolygonList[j], polygons[i]);
        if (validSchedule)
            validSchedule = schedule.add(static_cast<unsigned>(j),
                                         polygons[i]->YTop, polygons[i]->YBottom);
        ++j;
    }

    const bool indexed = validSchedule && schedule.prefer_indexed(j);
    const auto renderLine = [&](s32 y) {
        if (!indexed) {
            RenderScanline(gpu, y, j);
            return;
        }
        schedule.visit_line(static_cast<unsigned>(y), static_cast<unsigned>(j),
            [&](unsigned i) {
                RendererPolygon* rp = &PolygonList[i];
                if (rp->PolyData->IsShadowMask)
                    RenderShadowMaskScanline(gpu.GPU3D, rp, y);
                else
                    RenderPolygonScanline(gpu, rp, y);
            });
    };

    renderLine(0);

    for (s32 y = 1; y < 192; y++)
    {
        renderLine(y);
'''),
    ],
    'src/frontend.cpp': [
        (r'''#include "mobile_audio.h"
''', r'''#include "mobile_audio.h"
#include "mobile_perf.h"
#include "emu_profile.h"
'''),
        (r'''    bool mobile_audio_recovering = false;
''', r'''    bool mobile_audio_recovering = false;
    NdsMobileFrameWindow mobile_perf_window{};
    NdsEmuProfile mobile_perf_emu{};
    NdsGpu2dProfile mobile_perf_gpu2d{};
    nds_emu_profile(&mobile_perf_emu);
    nds_gpu2d_profile(&mobile_perf_gpu2d);
    uint64_t mobile_perf_start = SDL_GetPerformanceCounter();
'''),
        (r'''                skip_mobile_present = mobile_audio.skip_present(
                    ready, audio_started || mobile_audio_recovering);
''', r'''                // Six fast frames are required by the policy before display
                // relief is reduced. Keep the critical audio reserve intact.
                const bool core_headroom = frame_emu_ticks < frequency * 14u / 1000u;
                skip_mobile_present = mobile_audio.skip_present(
                    ready, audio_started || mobile_audio_recovering, core_headroom);
'''),
        (r'''        g_live_stats.perf_governor_transitions =
            nds_perf_governor_history_total();
        const uint64_t counter = SDL_GetPerformanceCounter();
#if defined(NDS_MOBILE_FRONTEND)
''', r'''        g_live_stats.perf_governor_transitions =
            nds_perf_governor_history_total();
        const uint64_t counter = SDL_GetPerformanceCounter();
#if defined(NDS_MOBILE_FRONTEND)
        if (bpop_mobile_active()) {
            mobile_perf_window.observe(frame_emu_ticks, frequency,
                                       skip_mobile_present, nds_gpu3d_render_polygon_count());
            const uint64_t elapsed_ticks = counter - mobile_perf_start;
            if (elapsed_ticks >= frequency) {
                NdsEmuProfile curr{};
                NdsGpu2dProfile gpu2d{};
                nds_emu_profile(&curr);
                nds_gpu2d_profile(&gpu2d);
                const auto delta = [](uint64_t a, uint64_t b) { return a >= b ? a - b : 0u; };
                const uint64_t rounds = delta(curr.rounds, mobile_perf_emu.rounds);
                const uint64_t sampled = delta(curr.sampled_rounds, mobile_perf_emu.sampled_rounds);
                const double ns_per_tick = nds_dispatch_timing_ns_per_tick();
                const uint64_t frames = mobile_perf_window.frames;
                const auto bucket = [&](NdsEmuBucket id) {
                    return nds_mobile_bucket_ms(curr.ticks[id], mobile_perf_emu.ticks[id],
                                               ns_per_tick, frames, nds_emu_bucket_is_exact(id),
                                               rounds, sampled);
                };
                const double elapsed = static_cast<double>(elapsed_ticks) / frequency;
                // A pause/surface interruption is labelled as such; do not
                // mistake its wall-time gap for a slow graphics workload.
                const unsigned gap = elapsed_ticks > frequency * 2u ? 1u : 0u;
                std::fprintf(stderr,
                    "[mobile-perf] frame=%llu span_s=%.2f gap=%u frames=%llu "
                    "fps=%.2f present_fps=%.2f emu_avg_ms=%.2f emu_peak_ms=%.2f "
                    "over_budget=%llu over_25ms=%llu polygons_avg=%.1f polygons_peak=%u "
                    "arm9_ms=%.2f arm7_ms=%.2f geom_ms=%.2f raster2d_ms=%.2f "
                    "gpu3d_boundary_ms=%.2f spu_ms=%.2f fence2d_ms=%.2f "
                    "rounds=%llu sampled=%llu queue_ms=%.1f skipped=%llu\n",
                    static_cast<unsigned long long>(shown_frames), elapsed, gap,
                    static_cast<unsigned long long>(frames),
                    frames / elapsed, (frames - mobile_perf_window.skipped) / elapsed,
                    mobile_perf_window.average_ms(frequency), mobile_perf_window.peak_ms(frequency),
                    static_cast<unsigned long long>(mobile_perf_window.slow),
                    static_cast<unsigned long long>(mobile_perf_window.severe),
                    static_cast<double>(mobile_perf_window.polygon_sum) / frames,
                    mobile_perf_window.polygon_peak,
                    bucket(NDS_EMU_EXEC_ARM9), bucket(NDS_EMU_EXEC_ARM7), bucket(NDS_EMU_GEOM),
                    bucket(NDS_EMU_RASTER2D), bucket(NDS_EMU_GPU3D_FRAME), bucket(NDS_EMU_SPU),
                    static_cast<double>(delta(gpu2d.fence_wait_ns, mobile_perf_gpu2d.fence_wait_ns)) / frames / 1e6,
                    static_cast<unsigned long long>(rounds), static_cast<unsigned long long>(sampled),
                    queued * 1000.0 / kAudioFrequency,
                    static_cast<unsigned long long>(mobile_perf_window.skipped));
                mobile_perf_emu = curr;
                mobile_perf_gpu2d = gpu2d;
                mobile_perf_window = {};
                mobile_perf_start = counter;
            }
        }
'''),
    ],
}

def apply_edit(text, old, new, label):
    # New text may contain old text as its prefix; check complete new first.
    if text.count(new) == 1:
        return text
    if text.count(old) != 1:
        raise ValueError(f"Incompatible runtime anchor: {label}")
    return text.replace(old, new, 1)

def write_atomic(path, data):
    fd, name = tempfile.mkstemp(prefix=path.name + ".", dir=path.parent)
    try:
        with os.fdopen(fd, "wb") as f:
            f.write(data)
        if path.exists():
            os.chmod(name, path.stat().st_mode & 0o777)
        else:
            os.chmod(name, 0o644)
        os.replace(name, path)
    finally:
        if os.path.exists(name):
            os.unlink(name)

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--runner-root", type=Path, required=True)
    parser.add_argument("--native-root", type=Path, required=True)
    args = parser.parse_args()
    staged = {}
    original = {}
    for rel, edits in CHANGES.items():
        path = args.runner_root / rel
        raw = path.read_bytes()
        text = raw.decode("utf-8")
        for i, (old, new) in enumerate(edits):
            text = apply_edit(text, old, new, f"{rel}:{i+1}")
        original[path] = raw
        staged[path] = text.encode("utf-8")
    header = args.runner_root / "vendor/melonds/NdsScanlineSchedule.h"
    source_header = (args.native_root / "NdsScanlineSchedule.h").read_bytes()
    existing = header.read_bytes() if header.exists() else None
    if existing is not None and existing != source_header:
        raise ValueError("Existing renderer schedule header differs; refusing to overwrite")
    original[header] = existing
    staged[header] = source_header
    modified = []
    try:
        for path, data in staged.items():
            if data != original[path]:
                write_atomic(path, data)
                modified.append(path)
    except Exception:
        for path in reversed(modified):
            if original[path] is None:
                path.unlink()
            else:
                write_atomic(path, original[path])
        raise
    print("Generic NDS runtime performance changes:", len(modified), "files updated")

if __name__ == "__main__":
    main()
