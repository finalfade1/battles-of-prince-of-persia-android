"""Generic 027 scanline schedule and exact-edit helpers. Recovered from candidate 033. No frontend edits."""
import os, tempfile

SCHEDULE_EDITS = [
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
    ]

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
