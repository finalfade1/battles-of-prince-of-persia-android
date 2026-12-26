#!/usr/bin/env bash
# Only generic software renderer + original synthetic fixtures. No title source.
set -euo pipefail
v=$(realpath "$1/vendor/melonds")
p=$(realpath "$2/vendor/melonds")
mkdir -p "$3"
out=$(realpath "$3")
lab=$(cd "$(dirname "$0")" && pwd)
mkdir -p "$out"/{reference,candidate,obj}
python3 - "$v" "$p" "$out" <<'PY'
import pathlib,re,sys
v,p,out=map(pathlib.Path,sys.argv[1:])
header=(v/'GPU3D_Soft.h').read_text()
anchor="    void StopRenderThread();\n"
assert header.count(anchor)==1
header=header.replace(anchor,anchor+"""    const u32* LabLine(int line, unsigned layer, unsigned channel) const {
        const u32* buf=channel==0?ColorBuffer:(channel==1?AttrBuffer:DepthBuffer);
        return buf+FirstPixelOffset+line*ScanlineWidth+layer*BufferSize;
    }
    void LabInitStencil() { for(auto& byte: StencilBuffer) byte=0; }
""")
for name, data in [('h',header),('cpp',(v/'GPU3D_Soft.cpp').read_text())]:
    data=re.sub(r'\bSoftRenderer\b','ReferenceSoftRenderer',data)
    data=data.replace('"GPU3D_Soft.h"','"ReferenceSoftRenderer.h"')
    data=re.sub(r'\bDepthTest_([A-Za-z_]+)\b',r'ReferenceDepthTest_\1',data)
    (out/'reference'/('ReferenceSoftRenderer.'+name)).write_text(data)
(out/'candidate'/'GPU3D_Soft.h').write_text(header)
(out/'candidate'/'GPU3D_Soft.cpp').write_bytes((p/'GPU3D_Soft.cpp').read_bytes())
(out/'candidate'/'GPU3D.cpp').write_bytes((v/'GPU3D.cpp').read_bytes())
PY
flags=(-std=c++17 -O2 -ffunction-sections -fdata-sections -fvisibility=hidden -pthread)
incs=(-I"$out/candidate" -I"$out/reference" -I"$v" -I"$p")
files=("$out/reference/ReferenceSoftRenderer.cpp" "$out/candidate/GPU3D_Soft.cpp" "$out/candidate/GPU3D.cpp" "$lab/platform.cpp" "$lab/baseline_lab.cpp")
objs=()
for i in "${!files[@]}"; do
  obj="$out/obj/$i.o"
  "${CXX:-g++}" "${flags[@]}" "${incs[@]}" -c "${files[i]}" -o "$obj"
  objs+=("$obj")
done
"${CXX:-g++}" "${objs[@]}" -Wl,--gc-sections -pthread -o "$out/baseline-lab"
