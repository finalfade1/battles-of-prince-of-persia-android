#!/usr/bin/env python3
"""Generic 030: exact opaque untextured Z-buffer interior raster path.

Apply after 027/028/029. The normal path remains for every other case.
"""
import argparse
from pathlib import Path
from apply_nds_runtime_perf import apply_edit, write_atomic

OLD = '''    if (wireframe && !edge) x = std::max(x, xlimit);
    else
    for (; x < xlimit; x++)
    {
        u32 pixeladdr = FirstPixelOffset + (y*ScanlineWidth) + x;
        u32 dstattr = AttrBuffer[pixeladdr];
'''
NEW = '''    if (wireframe && !edge) x = std::max(x, xlimit);
    else if (!edge && !polygon->WBuffer && !polygon->IsShadow && !usesTexture &&
             ((polygon->Attr >> 4) & 3) != 2 && polyalpha == 31 &&
             gpu.GPU3D.RenderAlphaRef < 31)
    {
        // Untextured opaque interior: no toon/highlight, stencil, alpha blend,
        // alpha rejection or edge AA update is possible for this span.
        // Keep original depth test and hidden-layer behavior, including when
        // a prior polygon left an antialiased top pixel.  Preserve u8 narrowing
        // exactly as at the original RenderPixel call boundary.
        for (; x < xlimit; x++)
        {
            u32 pixeladdr = FirstPixelOffset + (y*ScanlineWidth) + x;
            const s32 z = zspan.At(x);
            const u32 dstattr = AttrBuffer[pixeladdr];
            if (!Test(DepthBuffer[pixeladdr], z, dstattr))
            {
                if (!(dstattr & 0xF) || pixeladdr >= BufferSize) continue;
                pixeladdr += BufferSize;
                if (!Test(DepthBuffer[pixeladdr], z, AttrBuffer[pixeladdr])) continue;
            }
            interpX.SetX(x);
            const u32 r = static_cast<u8>(static_cast<u32>(interpX.Interpolate(rl, rr)) >> 3);
            const u32 g = static_cast<u8>(static_cast<u32>(interpX.Interpolate(gl, gr)) >> 3);
            const u32 b = static_cast<u8>(static_cast<u32>(interpX.Interpolate(bl, br)) >> 3);
            DepthBuffer[pixeladdr] = z;
            ColorBuffer[pixeladdr] = r | (g << 8) | (b << 16) | (31u << 24);
            AttrBuffer[pixeladdr] = polyattr;
        }
    }
    else
    for (; x < xlimit; x++)
    {
        u32 pixeladdr = FirstPixelOffset + (y*ScanlineWidth) + x;
        u32 dstattr = AttrBuffer[pixeladdr];
'''

def transform_cpp(text):
    # Fail closed if the previous exact depth/texture/synchronization edits are absent.
    if 'ScanlineFence.Publish(192);' not in text or 'zspan.At(x)' not in text or 'const bool usesTexture' not in text:
        raise ValueError('Apply generic candidates 027, 028 and 029 before 030')
    # Restrict to the normal rasterizer, not the shadow mask or final pass.
    a=text.index('void SoftRenderer::RenderPolygonScanlineImpl(')
    b=text.index('void SoftRenderer::RenderScanline(',a)
    return text[:a]+apply_edit(text[a:b],OLD,NEW,'opaque interior specialization')+text[b:]

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--runner-root',type=Path,required=True)
    root=p.parse_args().runner_root/'vendor/melonds/GPU3D_Soft.cpp'
    original=root.read_bytes(); updated=transform_cpp(original.decode()).encode()
    if original!=updated: write_atomic(root,updated)
    print('Generic opaque candidate 030:',int(original!=updated),'files updated')
if __name__=='__main__': main()
