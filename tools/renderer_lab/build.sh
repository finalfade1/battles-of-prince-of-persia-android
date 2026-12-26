#!/usr/bin/env bash
# Build two copies of the generic rasterizer (no guest/title source or data).
set -euo pipefail
if [[ $# != 3 || ( $3 != host && $3 != android ) ]]; then
  echo "Usage: $0 UNPACKED_RUNNER BUILD_DIR host|android" >&2; exit 2
fi
runner=$(realpath "$1")
mkdir -p "$2"
out=$(realpath "$2")
mode=$3
lab=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$lab/../.." && pwd)
vendor="$runner/vendor/melonds"
mkdir -p "$out/reference" "$out/candidate" "$out/obj"
python3 - "$vendor" "$out" "$root" <<'PY'
import pathlib, re, sys
v, out, root = map(pathlib.Path,sys.argv[1:])
sys.path.insert(0,str(root/'tools'))
from apply_nds_runtime_perf import CHANGES, apply_edit
from apply_nds_raster_perf import transform_cpp as raster_cpp, transform_header as raster_header
from apply_nds_sync_perf import transform_cpp as sync_cpp, transform_header as sync_header
from apply_nds_opaque_perf import transform_cpp as opaque_cpp
from apply_nds_texture_perf import transform_cpp as texture_cpp, transform_header as texture_header
original=(v/'GPU3D_Soft.cpp').read_text()
header=(v/'GPU3D_Soft.h').read_text()
if '#include "NdsScanlineSchedule.h"' in original:
    raise SystemExit("Reference is already optimized; use pristine vendor source.")
# Candidate 030 control; 031 adds only scanline-local decoded texel reuse.
for i,(old,new) in enumerate(CHANGES['vendor/melonds/GPU3D_Soft.cpp']):
    original=apply_edit(original,old,new,f'renderer:{i+1}')
original=raster_cpp(original)
header=sync_header(raster_header(header))
original=opaque_cpp(sync_cpp(original))
# Test-only accessors and timing fields; do not ship these in the production patch.
def lab_header(data, candidate):
    anchor="    void StopRenderThread();\n"
    if data.count(anchor)!=1: raise ValueError("lab accessor anchor")
    common="""    const u32* LabLine(int line, unsigned layer, unsigned channel) const
    {
        const u32* buf=channel==0?ColorBuffer:(channel==1?AttrBuffer:DepthBuffer);
        return buf+FirstPixelOffset+line*ScanlineWidth+layer*BufferSize;
    }
    void LabInitStencil() { for(auto& byte: StencilBuffer) byte=0; }
    uint64_t LabWakeCount() { return WAKE_IMPL; }
    uint64_t LabWorkerCpuNs() const { return lab_worker_cpu_ns; }
    uint64_t lab_worker_cpu_ns=0;
"""
    common=common.replace("WAKE_IMPL","ScanlineFence.LabWakeCount()")
    common += """    void LabShadeSequence(const GPU& gpu, const Polygon& p, const s16* st, const u32* rgb, unsigned count, u32* output) const
    {
        CACHE_DECL
        for(unsigned i=0;i<count;++i)
            output[i]=RenderPixel(gpu,&p,rgb[i]&0xFF,(rgb[i]>>8)&0xFF,(rgb[i]>>16)&0xFF,st[2*i],st[2*i+1]CACHE_ARG);
    }
""".replace("CACHE_DECL","ScanlineTexel texel;" if candidate else "").replace("CACHE_ARG",",texel" if candidate else "")
    data=data.replace('#include "Platform.h"','#include "Platform.h"\n#include <time.h>\n#include <cstdint>\nnamespace melonDS::Platform { uint64_t LabPostCount(Semaphore*); }',1)
    return data.replace(anchor,anchor+common,1)
def lab_cpp(data):
    # Native render-worker CPU time, only a pair of clock reads per frame.
    first="        RenderThreadRendering = true;\n"
    last="        Platform::Semaphore_Post(Sema_RenderDone);\n\n        RenderThreadRendering = false;"
    if data.count(first)!=1 or data.count(last)!=1: raise ValueError("lab CPU clock anchors")
    data=data.replace(first,first+"        timespec lab_start{}, lab_end{}; clock_gettime(CLOCK_THREAD_CPUTIME_ID, &lab_start);\n",1)
    data=data.replace(last,"        clock_gettime(CLOCK_THREAD_CPUTIME_ID, &lab_end);\n        lab_worker_cpu_ns = uint64_t(lab_end.tv_sec-lab_start.tv_sec)*1000000000ull + int64_t(lab_end.tv_nsec-lab_start.tv_nsec);\n"+last,1)
    return data
# Rename the original class and exported helpers to avoid ODR conflicts.
for name, data in [('h',lab_header(header,False)),('cpp',lab_cpp(original))]:
    data=re.sub(r'\bSoftRenderer\b','ReferenceSoftRenderer',data)
    data=data.replace('"GPU3D_Soft.h"','"ReferenceSoftRenderer.h"')
    data=re.sub(r'\bDepthTest_([A-Za-z_]+)\b',r'ReferenceDepthTest_\1',data)
    (out/'reference'/('ReferenceSoftRenderer.'+name)).write_text(data)
candidate=lab_cpp(texture_cpp(original))
(out/'candidate'/'GPU3D_Soft.cpp').write_text(candidate)
(out/'candidate'/'GPU3D_Soft.h').write_text(lab_header(texture_header(header),True))
PY
incs=(-I"$out/candidate" -I"$out/reference" -I"$vendor" -I"$root/native" -I"$lab")
flags=(-DNDS_SCANLINE_FENCE_LAB=1 -std=c++17 -O2 -g -ffunction-sections -fdata-sections -fvisibility=hidden -fPIC -pthread)
link=(-Wl,--gc-sections -pthread)
if [[ ${SANITIZE:-0} == 1 ]]; then
  flags+=(-fsanitize=address,undefined -fno-omit-frame-pointer)
  link+=(-fsanitize=address,undefined)
fi
if [[ $mode == android ]]; then
  : "${ANDROID_NDK_HOME:?Set ANDROID_NDK_HOME}"
  cxx="$ANDROID_NDK_HOME/toolchains/llvm/prebuilt/linux-x86_64/bin/aarch64-linux-android28-clang++"
  main="$lab/jni.cpp"
  link+=(-shared -static-libstdc++ -Wl,--no-undefined -Wl,-z,max-page-size=16384)
  dest="$out/libndslab.so"
else
  cxx=${CXX:-g++}
  main="$lab/main.cpp"
  dest="$out/renderer-lab"
fi
cp "$vendor/GPU3D.cpp" "$out/candidate/GPU3D.cpp"
files=("$out/reference/ReferenceSoftRenderer.cpp" "$out/candidate/GPU3D_Soft.cpp" "$out/candidate/GPU3D.cpp" "$lab/platform.cpp" "$lab/lab.cpp" "$main")
objs=()
for idx in "${!files[@]}"; do
  obj="$out/obj/$idx.o"
  "$cxx" "${flags[@]}" "${incs[@]}" -c "${files[$idx]}" -o "$obj"
  objs+=("$obj")
done
"$cxx" "${objs[@]}" "${link[@]}" -o "$dest"
echo "Built $dest"
