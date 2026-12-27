"""Generic renderer-only raster transform from the validated 030 lineage."""
from .common import apply_edit

ZSPAN_OLD = """        constexpr s32 InterpolateZ(s32 z0, s32 z1, bool wbuffer) const
"""

ZSPAN_NEW = """        // Precompute the exact X-direction Z interpolation coefficient.
        // Valid DS depths and raster positions fit comfortably in s64.
        struct ZSpan
        {
            s32 base;
            s32 origin;
            s64 stride;
            constexpr s32 At(s32 px) const
            {
                return base + ((stride * (static_cast<s64>(px) - origin)) >> 13);
            }
        };

        constexpr ZSpan PrepareZSpan(s32 z0, s32 z1) const
        {
            static_assert(dir == 0, "prepared span is for X interpolation");
            if (xdiff == 0 || z0 == z1) return {z0, x0, 0};
            if (z0 < z1)
                return {z0, x0, static_cast<s64>((z1-z0) >> 9) * xrecip_z};
            return {z1, x1, -static_cast<s64>((z0-z1) >> 9) * xrecip_z};
        }

        constexpr s32 InterpolateZ(s32 z0, s32 z1, bool wbuffer) const
"""

DECL_OLD = """    void RenderShadowMaskScanline(const GPU3D& gpu3d, RendererPolygon* rp, s32 y);
    void RenderPolygonScanline(const GPU& gpu, RendererPolygon* rp, s32 y);"""

DECL_NEW = """    template <bool (*Test)(s32,s32,u32)>
    void RenderShadowMaskScanlineImpl(const GPU3D& gpu3d, RendererPolygon* rp, s32 y);
    template <bool (*Test)(s32,s32,u32)>
    void RenderPolygonScanlineImpl(const GPU& gpu, RendererPolygon* rp, s32 y);
    void RenderShadowMaskScanline(const GPU3D& gpu3d, RendererPolygon* rp, s32 y);
    void RenderPolygonScanline(const GPU& gpu, RendererPolygon* rp, s32 y);"""

def transform_header(text):
    text=apply_edit(text, ZSPAN_OLD, ZSPAN_NEW, "prepared exact Z coefficient")
    return apply_edit(text, DECL_OLD, DECL_NEW, "depth dispatch declarations")

OLD_SET = """        interpX.SetX(x);

        s32 z = interpX.InterpolateZ(zl, zr, polygon->WBuffer);"""

NEW_SET = """        s32 z;
        if (polygon->WBuffer)
        {
            interpX.SetX(x);
            z = interpX.InterpolateZ(zl, zr, true);
        }
        else
            z = zspan.At(x);"""

OLD_SHADE = """        u32 vr = interpX.Interpolate(rl, rr);
        u32 vg = interpX.Interpolate(gl, gr);
        u32 vb = interpX.Interpolate(bl, br);

        s16 s = interpX.Interpolate(sl, sr);
        s16 t = interpX.Interpolate(tl, tr);"""

NEW_SHADE = """        // W-buffer depth already needed the factor. In Z-buffer mode
        // calculate it only for a fragment which passed depth.
        if (!polygon->WBuffer) interpX.SetX(x);

        u32 vr = interpX.Interpolate(rl, rr);
        u32 vg = interpX.Interpolate(gl, gr);
        u32 vb = interpX.Interpolate(bl, br);

        s16 s = usesTexture ? interpX.Interpolate(sl, sr) : 0;
        s16 t = usesTexture ? interpX.Interpolate(tl, tr) : 0;"""

OLD_TEX = """    s32 sl = interp_start->Interpolate(vlcur->TexCoords[0], vlnext->TexCoords[0]);
    s32 tl = interp_start->Interpolate(vlcur->TexCoords[1], vlnext->TexCoords[1]);

    s32 rr = interp_end->Interpolate(vrcur->FinalColor[0], vrnext->FinalColor[0]);
    s32 gr = interp_end->Interpolate(vrcur->FinalColor[1], vrnext->FinalColor[1]);
    s32 br = interp_end->Interpolate(vrcur->FinalColor[2], vrnext->FinalColor[2]);

    s32 sr = interp_end->Interpolate(vrcur->TexCoords[0], vrnext->TexCoords[0]);
    s32 tr = interp_end->Interpolate(vrcur->TexCoords[1], vrnext->TexCoords[1]);"""

NEW_TEX = """    const bool usesTexture = (gpu.GPU3D.RenderDispCnt & 1) && ((polygon->TexParam >> 26) & 7);
    s32 sl = usesTexture ? interp_start->Interpolate(vlcur->TexCoords[0], vlnext->TexCoords[0]) : 0;
    s32 tl = usesTexture ? interp_start->Interpolate(vlcur->TexCoords[1], vlnext->TexCoords[1]) : 0;

    s32 rr = interp_end->Interpolate(vrcur->FinalColor[0], vrnext->FinalColor[0]);
    s32 gr = interp_end->Interpolate(vrcur->FinalColor[1], vrnext->FinalColor[1]);
    s32 br = interp_end->Interpolate(vrcur->FinalColor[2], vrnext->FinalColor[2]);

    s32 sr = usesTexture ? interp_end->Interpolate(vrcur->TexCoords[0], vrnext->TexCoords[0]) : 0;
    s32 tr = usesTexture ? interp_end->Interpolate(vrcur->TexCoords[1], vrnext->TexCoords[1]) : 0;"""

def edit_n(text, old, new, n, label):
    if text.count(new) == n and text.count(old) == 0:
        return text
    if text.count(old) != n or text.count(new):
        raise ValueError(f"Incompatible raster anchor: {label}")
    return text.replace(old, new)

SPAN_OLD = """    Interpolator<0> interpX(xstart, xend+1, wl, wr);
"""

SPAN_NEW = """    Interpolator<0> interpX(xstart, xend+1, wl, wr);
    const auto zspan = polygon->WBuffer ? Interpolator<0>::ZSpan{0, 0, 0} : interpX.PrepareZSpan(zl, zr);
"""

DEPTH_OLD = """    bool (*fnDepthTest)(s32 dstz, s32 z, u32 dstattr);
    if (polygon->Attr & (1<<14))
        fnDepthTest = polygon->WBuffer ? DepthTest_Equal_W : DepthTest_Equal_Z;
    else if (polygon->FacingView)
        fnDepthTest = DepthTest_LessThan_FrontFacing;
    else
        fnDepthTest = DepthTest_LessThan;
"""

def specialize(text,name,argument,argument_type):
    signature=f"void SoftRenderer::{name}({argument_type}& {argument}, RendererPolygon* rp, s32 y)"
    impl=f"template <bool (*Test)(s32,s32,u32)>\nvoid SoftRenderer::{name}Impl({argument_type}& {argument}, RendererPolygon* rp, s32 y)"
    if impl in text:
        return text
    if text.count(signature)!=1 or text.count(DEPTH_OLD)!=1 or text.count("fnDepthTest(")!=6:
        raise ValueError("Incompatible depth specialization: "+name)
    wrapper=signature+"""
{
    const auto* polygon = rp->PolyData;
    if (polygon->Attr & (1<<14))
    {
        if (polygon->WBuffer)
            """+name+"Impl<DepthTest_Equal_W>("+argument+""", rp, y);
        else
            """+name+"Impl<DepthTest_Equal_Z>("+argument+""", rp, y);
    }
    else if (polygon->FacingView)
        """+name+"Impl<DepthTest_LessThan_FrontFacing>("+argument+""", rp, y);
    else
        """+name+"Impl<DepthTest_LessThan>("+argument+""", rp, y);
}

"""+impl
    return text.replace(signature,wrapper,1).replace(DEPTH_OLD,"",1).replace("fnDepthTest(","Test(")

def transform_cpp(text):
    # Three loops each in shadow-mask and ordinary rasterization.
    # Restrict the transformation to the exact two functions.
    a=text.index("void SoftRenderer::RenderShadowMaskScanline(")
    b=text.index("void SoftRenderer::RenderPolygonScanline(",a)
    c=text.index("void SoftRenderer::RenderScanline(",b)
    mask=edit_n(text[a:b], OLD_SET, NEW_SET, 3, "shadow depth position")
    poly=edit_n(text[b:c], OLD_SET, NEW_SET, 3, "polygon depth position")
    poly=edit_n(poly, OLD_SHADE, NEW_SHADE, 3, "visible fragment interpolation")
    poly=apply_edit(poly, OLD_TEX, NEW_TEX, "texture interpolation gate")
    mask=apply_edit(mask,SPAN_OLD,SPAN_NEW,"shadow prepared Z span")
    poly=apply_edit(poly,SPAN_OLD,SPAN_NEW,"polygon prepared Z span")
    mask=specialize(mask,"RenderShadowMaskScanline","gpu3d","const GPU3D")
    poly=specialize(poly,"RenderPolygonScanline","gpu","const GPU")
    return text[:a]+mask+poly+text[c:]
