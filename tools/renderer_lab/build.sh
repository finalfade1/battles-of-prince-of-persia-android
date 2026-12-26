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
from apply_nds_raster_perf import transform_cpp, transform_header
original=(v/'GPU3D_Soft.cpp').read_text()
header=(v/'GPU3D_Soft.h').read_text()
if '#include "NdsScanlineSchedule.h"' in original:
    raise SystemExit("Reference is already optimized; use pristine vendor source.")
# Candidate 027 is the control; 028 adds only lazy raster work.
for i,(old,new) in enumerate(CHANGES['vendor/melonds/GPU3D_Soft.cpp']):
    original=apply_edit(original,old,new,f'renderer:{i+1}')
# Test-only accessors: no changes to the production class layout.
def lab_header(data, prepared):
    anchor="    void StopRenderThread();\n"
    if data.count(anchor)!=1: raise ValueError("lab accessor anchor")
    common="""    const u32* LabLine(int line, unsigned layer, unsigned channel) const
    {
        const u32* buf=channel==0?ColorBuffer:(channel==1?AttrBuffer:DepthBuffer);
        return buf+FirstPixelOffset+line*ScanlineWidth+layer*BufferSize;
    }
    static s32 LabZ(s32 x0,s32 x1,s32 z0,s32 z1,s32 x)
    {
        Interpolator<0> interp(x0,x1,0x1000,0x1080);
"""
    body="        return interp.PrepareZSpan(z0,z1).At(x);\n" if prepared else "        interp.SetX(x); return interp.InterpolateZ(z0,z1,false);\n"
    return data.replace(anchor,anchor+common+body+"    }\n",1)
# Rename the original class and exported helpers to avoid ODR conflicts.
for name, data in [('h',lab_header(header,False)),('cpp',original)]:
    data=re.sub(r'\bSoftRenderer\b','ReferenceSoftRenderer',data)
    data=data.replace('"GPU3D_Soft.h"','"ReferenceSoftRenderer.h"')
    data=re.sub(r'\bDepthTest_([A-Za-z_]+)\b',r'ReferenceDepthTest_\1',data)
    (out/'reference'/('ReferenceSoftRenderer.'+name)).write_text(data)
candidate=transform_cpp(original)
(out/'candidate'/'GPU3D_Soft.cpp').write_text(candidate)
(out/'candidate'/'GPU3D_Soft.h').write_text(lab_header(transform_header(header),True))
PY
incs=(-I"$out/candidate" -I"$out/reference" -I"$vendor" -I"$root/native" -I"$lab")
flags=(-std=c++17 -O2 -g -ffunction-sections -fdata-sections -fvisibility=hidden -fPIC -pthread)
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
