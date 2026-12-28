#!/usr/bin/env python3
"""Build the pinned generic NDS 036 software-renderer Android component.

Only generic source files and dependencies are extracted from the known
framework archive. This produces a developer static library and its
corresponding source, never a game APK, cartridge, generated bank or guest
runtime. The static archive is not a drop-in shared library.
"""
import argparse
from pathlib import Path
import hashlib
import json
import os
import shutil
import subprocess
import tarfile
import tempfile

from apply_nds_renderer_036 import integrate, stage_pair, RENDERER_FILES, HEADER_HASHES

PROJECT = Path(__file__).resolve().parents[1]
ARCHIVE_SHA = "fbf7add62fe37bc5041be3a0d8559f7db21a30fac099916b2c7695b98252e2ca"
PREFIX = "vendor/ndsrecomp/"
RUNNER = PREFIX+"runner/"
# Rebuild the actual software-renderer implementation and the two generic
# translation units that construct/use its private C++ type. The serialization
# implementation remains unchanged and is compiled as a separate object.
SOURCES = (
    "vendor/melonds/GPU3D_Soft.cpp",
    "vendor/melonds/GPU3D.cpp",
    "vendor/melonds/Savestate.cpp",
    "src/gpu3d.cpp",
)
HEADERS = (
    "src/cartridge_config.h", "src/dispatch_timing.h", "src/emu_profile.h",
    "src/gpu2d.h", "src/gpu2d_window.h", "src/gpu3d.h", "src/host_prof_ring.h",
    "src/host_profile.h", "src/host_unwind_x64.h", "src/io.h", "src/net/net_ring.h",
    "src/savestate.h", "src/scheduler.h", "src/state.h", "src/vram.h",
    "vendor/melonds/FIFO.h", "vendor/melonds/GPU.h", "vendor/melonds/GPU3D.h",
    "vendor/melonds/GPU3D_Soft.h", "vendor/melonds/NDS.h",
    "vendor/melonds/NonStupidBitfield.h", "vendor/melonds/Platform.h",
    "vendor/melonds/SPI.h", "vendor/melonds/SPI_Firmware.h",
    "vendor/melonds/Savestate.h", "vendor/melonds/types.h",
)
FILES = frozenset(
    [RUNNER+f for f in SOURCES+HEADERS] +
    [PREFIX+f for f in ("recompiler/armv4t/runtime_arm.h",
      "external/arm-recomp-core/common/runtime_arm_types.h", "LICENSE",
      "LICENSE-GPL", "LICENSE-MIT", "THIRD_PARTY_ATTRIBUTION.md")]
)
README = """# Generic NDS renderer 036 — Android ARM64 static component

This package contains four relocatable NDK object files, their static archive,
and the matching generic open-source source tree and license notices.
It has no game cartridge, generated guest banks, firmware dump, title code,
audio, APK, signing data or launcher.

Target: arm64-v8a, Android API 28, NDK r27b, C++20, optimized PIC,
without the OpenGL compute renderer and without lab/test instrumentation.
The final application must supply the remaining generic runtime and Android
dependencies and link its own libc++ consistently. This is not an installed
application update; it is **not** a shared library and cannot replace or be
injected into an APK's libmain.so. The software renderer's private header
layout changed, so the recommended integration for a maintainer is to
recompile the complete generic runtime from the matching source tree,
rather than mixing new objects with stale ones. Never link both old and
new definitions of the same renderer/bridge objects.

The package is pinned to the exact 026 vendor archive and validated 036
source/header hashes. The previous 036 host parity, actual bridge, and
bidirectional graphics-state results remain independent of this compile.
This build proves native ARM64 compilation and a relocatable link only;
it does not establish device timings, final shared-object alignment,
whole-runtime ABI/signing compatibility, APK installation, or game saves.

See BUILD-REPORT.json, SHA256SUMS.txt and the source license files.
"""

def sha(path):
    h=hashlib.sha256()
    with path.open("rb") as f:
        for b in iter(lambda:f.read(1<<20),b""):
            h.update(b)
    return h.hexdigest()

def inventory(root):
    return {str(f.relative_to(root)):sha(f) for f in sorted(root.rglob("*")) if f.is_file()}

def extract(archive, dest):
    if sha(archive)!=ARCHIVE_SHA:
        raise ValueError("Unrecognized source archive")
    seen=set()
    with tarfile.open(archive,"r:xz") as t:
        for m in t:
            if m.name not in FILES: continue
            if not m.isfile() or m.name in seen:
                raise ValueError(f"Unsafe or duplicate archive member: {m.name}")
            dst=dest/m.name
            dst.parent.mkdir(parents=True,exist_ok=True)
            dst.write_bytes(t.extractfile(m).read())
            seen.add(m.name)
    if seen!=FILES:
        raise ValueError(f"Missing source files: {sorted(FILES-seen)}")

def run(args, cwd=None):
    return subprocess.check_output([str(x) for x in args], cwd=cwd, text=True, stderr=subprocess.STDOUT, timeout=180)

def prepare(archive, out):
    src=out/"source"
    extract(archive,src)
    pristine=inventory(src)
    runner=src/RUNNER
    vend=runner/"vendor/melonds"
    if stage_pair(*((vend/n).read_bytes() for n in RENDERER_FILES))!=0:
        raise RuntimeError("Input is not pristine 026")
    result=integrate(runner,PROJECT/"native")
    integrate(runner,PROJECT/"native",check=True)
    after=inventory(src)
    actual={k for k in pristine.keys()|after.keys() if pristine.get(k)!=after.get(k)}
    required={RUNNER+"vendor/melonds/"+n for n in (*RENDERER_FILES,*HEADER_HASHES)}
    if actual!=required:
        raise RuntimeError("Unexpected source changes")
    return runner,after,result

def build(ndk, runner, out, source_inventory, result):
    if (ndk/"source.properties").is_file():
        ndk_info=(ndk/"source.properties").read_text()
    else:
        raise RuntimeError("Invalid NDK")
    if "Pkg.Revision = 27.1.12297006" not in ndk_info:
        raise RuntimeError("Use the pinned NDK r27b (27.1.12297006)")
    b=ndk/"toolchains/llvm/prebuilt/linux-x86_64/bin"
    cxx=b/"aarch64-linux-android28-clang++"
    ar,nm,readelf,ld=(b/x for x in ("llvm-ar","llvm-nm","llvm-readelf","ld.lld"))
    for path in (cxx,ar,nm,readelf,ld):
        if not path.is_file(): raise RuntimeError(f"Missing tool {path.name}")
    flags=["-std=c++20","-O3","-DNDEBUG","-fPIC","-ffunction-sections",
           "-fdata-sections","-fvisibility=hidden","-pthread",
           "-I","src","-I","vendor/melonds","-I","../recompiler/armv4t",
           "-I","../external/arm-recomp-core/common"]
    output=out/"arm64-v8a"
    output.mkdir()
    objs=[]
    for source in SOURCES:
        dst=output/(Path(source).stem+".o")
        print(f"Compiling {source}",flush=True)
        run([cxx,*flags,"-c",source,"-o",dst],runner)
        header=run([readelf,"-h",dst])
        if "AArch64" not in header or "REL (Relocatable file)" not in header:
            raise RuntimeError(f"Wrong object target: {dst}")
        objs.append(dst)
    archive=output/"libnds_renderer036.a"
    run([ar,"rcsD",archive,*objs])
    members=run([ar,"t",archive]).splitlines()
    if members != [o.name for o in objs]:
        raise RuntimeError("Unexpected library members")
    with tempfile.TemporaryDirectory(prefix="nds036-link-") as d:
        linked=Path(d)/"combined.o"
        # Relocatable link checks duplicate/incompatible object definitions
        # without pretending remaining runtime dependencies have been linked.
        run([ld,"-r","-o",linked,*objs])
        symbols=run([nm,"-C","--defined-only",linked])
        undefined=run([nm,"-C","--undefined-only",linked])
        for needed in ("melonDS::SoftRenderer::RenderFrame(",
                       "melonDS::GPU3D::VCount215(",
                       "nds_gpu3d_vcount215()"):
            if needed not in symbols:
                raise RuntimeError(f"Missing compiled definition: {needed}")
        if "melonDS::SoftRenderer::" in undefined or "NdsScanlineFence::" in undefined:
            raise RuntimeError("New renderer references unresolved by generic component")
        if "LabLine(" in symbols or "LabWakeCount(" in symbols or "LabWorkerCpuNs(" in symbols:
            raise RuntimeError("Unexpected test-only symbols")
    integrate(runner,PROJECT/"native",check=True)
    if inventory(out/"source")!=source_inventory:
        raise RuntimeError("Compilation changed staged source")
    report={
        "scope":"generic Android software renderer static component; no game APK",
        "version":"036","renderer_revision":"030","ndk_revision":"27.1.12297006",
        "api":28,"abi":"arm64-v8a","compiler":run([cxx,"--version"]).splitlines()[0],
        "compiler_flags":flags,
        "archive_source_sha256":ARCHIVE_SHA,
        "renderer_sha256":result["renderer_sha256"],"header_sha256":result["header_sha256"],
        "source_inventory":source_inventory,
        "compiled_translation_units":list(SOURCES),"static_archive_members":members,
        "objects":inventory(output),
        "elf_machine":"AArch64","elf_type":"relocatable","generic_partial_link":"passed",
        "remaining_external_dependencies":len(undefined.splitlines()),
        "full_runtime_linked":False,"apk_created":False,"device_execution":False
    }
    (out/"BUILD-REPORT.json").write_text(json.dumps(report,indent=2)+"\n")
    (out/"README.md").write_text(README)
    (out/"SHA256SUMS.txt").write_text("".join(f"{digest}  {name}\n" for name,digest in inventory(out).items()))
    print(json.dumps({k:v for k,v in report.items() if k!="source_inventory"},indent=2))

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--archive",type=Path,required=True)
    p.add_argument("--out",type=Path,required=True)
    p.add_argument("--ndk",type=Path)
    p.add_argument("--prepare-only",action="store_true")
    args=p.parse_args()
    archive=args.archive.resolve(strict=True)
    out=args.out.resolve()
    if out.exists():
        raise ValueError("Output must be a fresh path")
    if not args.prepare_only and args.ndk is None:
        p.error("--ndk required to compile Android objects")
    out.mkdir(parents=True)
    runner,inventory_after,result=prepare(archive,out)
    if args.prepare_only:
        print("PASS: exact prepared source; no Android binaries built",len(inventory_after))
        return
    build(args.ndk.resolve(strict=True),runner,out,inventory_after,result)

if __name__=="__main__":
    main()
