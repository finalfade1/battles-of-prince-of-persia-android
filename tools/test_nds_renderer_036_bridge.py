#!/usr/bin/env python3
"""Build and test the actual generic production video bridge, 026 and 036.

Extract only the explicitly enumerated generic source/test/header dependencies
from the pinned vendor archive, with no game, generated bank, firmware or APK
build. Compile both versions from scratch with no lab renderer macros.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil
import struct
import subprocess
import tarfile
import tempfile

from apply_nds_renderer_036 import EXPECTED, HEADER_HASHES, RENDERER_FILES, integrate, stage_pair

ROOT = Path(__file__).resolve().parents[1]
ARCHIVE_SHA = "fbf7add62fe37bc5041be3a0d8559f7db21a30fac099916b2c7695b98252e2ca"
PREFIX = "vendor/ndsrecomp/"
RUNNER = PREFIX+"runner/"
SOURCES = (
    "tests/video_savestate_test_stubs.cpp",
    "src/vram.cpp", "src/gpu2d.cpp", "src/gpu3d.cpp", "src/dispatch_timing.cpp",
    "src/emu_profile.cpp", "src/host_profile.cpp", "src/host_prof_ring.cpp",
    "src/host_unwind_x64.cpp", "vendor/melonds/GPU3D.cpp",
    "vendor/melonds/GPU3D_Soft.cpp", "vendor/melonds/Savestate.cpp",
)
HEADERS = (
    "src/cartridge_config.h", "src/dispatch_timing.h", "src/emu_profile.h",
    "src/gpu2d.h", "src/gpu2d_window.h", "src/gpu3d.h", "src/host_prof_ring.h",
    "src/host_profile.h", "src/host_unwind_x64.h", "src/io.h", "src/net/net_ring.h",
    "src/savestate.h", "src/scheduler.h", "src/state.h",
    # Declaration only: the original upstream test stub disables this hook.
    "src/title_patches.h", "src/vram.h",
    "vendor/melonds/FIFO.h", "vendor/melonds/GPU.h", "vendor/melonds/GPU3D.h",
    "vendor/melonds/GPU3D_Soft.h", "vendor/melonds/NDS.h",
    "vendor/melonds/NonStupidBitfield.h", "vendor/melonds/Platform.h",
    "vendor/melonds/SPI.h", "vendor/melonds/SPI_Firmware.h",
    "vendor/melonds/Savestate.h", "vendor/melonds/types.h",
)
FILES = frozenset(
    [RUNNER+name for name in SOURCES+HEADERS+("tests/video_savestate_test.cpp",)] +
    [PREFIX+"recompiler/armv4t/runtime_arm.h",
     PREFIX+"external/arm-recomp-core/common/runtime_arm_types.h"]
)

def sha(path):
    h=hashlib.sha256()
    with path.open("rb") as f:
        for chunk in iter(lambda: f.read(1<<20),b""):
            h.update(chunk)
    return h.hexdigest()

def extract(archive, dest):
    if sha(archive)!=ARCHIVE_SHA:
        raise ValueError("Unknown vendor archive sha256; use the exact validated archive")
    seen=set()
    with tarfile.open(archive, "r:xz") as t:
        for m in t:
            if m.name not in FILES:
                continue
            if not m.isfile() or m.name in seen:
                raise ValueError(f"Unexpected duplicate or non-regular archive member {m.name}")
            target=dest/m.name
            target.parent.mkdir(parents=True,exist_ok=True)
            target.write_bytes(t.extractfile(m).read())
            seen.add(m.name)
    if seen!=FILES:
        raise ValueError(f"Missing archived generic inputs: {sorted(FILES-seen)}")

def inventory(root):
    return {str(p.relative_to(root)): sha(p) for p in root.rglob("*") if p.is_file()}

def command(args, cwd, timeout=120):
    subprocess.run([str(x) for x in args],cwd=cwd,timeout=timeout,check=True)

def compile_bridge(source_root, exe, compiler):
    runner=source_root/RUNNER
    probe=ROOT/"tools/renderer036/bridge_roundtrip.cpp"
    command([compiler,"-std=c++20","-O2","-pthread","-DNDS_BUILD_VIDEO_SAVESTATE_TEST=1",
             "-I","tests","-I","src","-I","vendor/melonds","-I","../recompiler/armv4t",
             "-I","../external/arm-recomp-core/common",probe,*SOURCES,"-o",exe],runner)

def independent_state_comparison(a, b):
    # GPU3D::DoSavestate serializes FIFO arrays with sizeof(CmdFIFOEntry).
    # That union's meaningful fields are uint32 Param and uint8 Command;
    # the remaining three bytes are compiler padding. The fixture drains both
    # FIFOs, and the exact pinned archive writes their raw entries anyway.
    # Never mask data for the actual cross-version re-export checks.
    if len(a)!=len(b) or a[8:12]!=b"MELN" or b[8:12]!=b"MELN":
        raise RuntimeError("Independent state size/header differs")
    if a[24:28]!=b"GP3D" or b[24:28]!=b"GP3D":
        raise RuntimeError("Unexpected serialized GPU3D section")
    allowed=set()
    start=8+32  # test wrapper timestamp + vendored section envelope
    for n in (256,4):
        if struct.unpack_from("<I",a,start)[0] or struct.unpack_from("<I",b,start)[0]:
            raise RuntimeError("Test's command FIFO/pipe did not drain")
        entries=start+12
        allowed.update(entries+8*i+j for i in range(n) for j in (5,6,7))
        start=entries+8*n
    differences=[i for i,(x,y) in enumerate(zip(a,b)) if x!=y]
    if any(i not in allowed for i in differences):
        raise RuntimeError(f"Independent device payload differs outside FIFO padding: {differences[:32]}")
    return differences

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--archive",type=Path,required=True)
    p.add_argument("--cxx",default=os.environ.get("CXX","g++"))
    args=p.parse_args()
    archive=args.archive.resolve(strict=True)
    compiler=shutil.which(args.cxx)
    if not compiler:
        p.error("C++ compiler missing")
    version=subprocess.check_output([compiler,"--version"],text=True).splitlines()[0]
    with tempfile.TemporaryDirectory(prefix="nds036-bridge-") as d:
        root=Path(d)
        ref=root/"reference"
        candidate=root/"candidate"
        extract(archive,ref)
        pristine=inventory(ref)
        r=ref/RUNNER
        v=r/"vendor/melonds"
        if stage_pair(*((v/name).read_bytes() for name in RENDERER_FILES))!=0:
            raise ValueError("Archive is not pristine 026")
        # Check mode must refuse the baseline, never implicitly patch it.
        try:
            integrate(r,ROOT/"native",check=True)
        except ValueError as e:
            if "Not fully integrated" not in str(e):
                raise
        else:
            raise RuntimeError("Candidate check unexpectedly accepted baseline")
        if inventory(ref)!=pristine:
            raise RuntimeError("Strict check modified the baseline")
        shutil.copytree(ref,candidate)
        c=candidate/RUNNER
        result=integrate(c,ROOT/"native")
        integrate(c,ROOT/"native",check=True)
        after=inventory(candidate)
        allowed={RUNNER+"vendor/melonds/"+name for name in (*RENDERER_FILES,*HEADER_HASHES)}
        changed={name for name in pristine.keys()|after.keys() if pristine.get(name)!=after.get(name)}
        if changed!=allowed:
            raise RuntimeError("Non-renderer source changed or renderer source omitted")
        exe={}
        for tag,source in (("026",ref),("036",candidate)):
            exe[tag]=root/("bridge-"+tag)
            print(f"Compiling exact generic bridge {tag} ({version})",flush=True)
            compile_bridge(source,exe[tag],compiler)
            command([exe[tag],"upstream"],root,30)
            print(f"PASS: {tag} upstream video/save-state test",flush=True)
        if inventory(ref)!=pristine or inventory(candidate)!=after:
            raise RuntimeError("Source inventory changed during compilation")
        integrate(c,ROOT/"native",check=True)
        # Two independent captures and four self/cross imports. Each restore
        # occurs in a fresh process with the actual threaded software renderer.
        checks=[]
        for tag in ("026","036"):
            command([exe[tag],"create","-",root/(tag+".state"),root/(tag+".pixels")],root,30)
        for writer in ("026","036"):
            for reader in ("026","036"):
                key=writer+"-to-"+reader
                command([exe[reader],"restore",root/(writer+".state"),root/(key+".state"),
                         root/(key+".pixels")],root,30)
                if (root/(key+".state")).read_bytes()!=(root/(writer+".state")).read_bytes():
                    raise RuntimeError(f"GPU3D state differs after {key} import")
                if (root/(key+".pixels")).read_bytes()!=(root/(writer+".pixels")).read_bytes():
                    raise RuntimeError(f"Rendered bridge pixels differ after {key} import")
                checks.append(key)
                print(f"PASS: {key}, threaded restore reproduces exact saved device bytes and raster",flush=True)
        if (root/"026.pixels").read_bytes()!=(root/"036.pixels").read_bytes():
            raise RuntimeError("Pristine and integrated bridge raster differs")
        padding=independent_state_comparison((root/"026.state").read_bytes(),
                                             (root/"036.state").read_bytes())
        print("PASS: independent captures identical except documented raw FIFO padding, differing bytes:",padding,flush=True)
        report={"scope":"generic host video bridge; no title or device execution",
                "archive_sha256":ARCHIVE_SHA,"compiler":version,
                "generic_archive_files":len(FILES),"changed_paths":sorted(changed),
                "candidate_renderer_sha256":result["renderer_sha256"],
                "candidate_header_sha256":result["header_sha256"],
                "upstream_tests_passed":["026","036"],
                "cross_and_self_restore_passed":checks,
                "synthetic_polygons":96,"raster_words_compared_per_capture":256*192*2,
                "save_bytes_including_timestamp":(root/"026.state").stat().st_size,
                "independent_save_sha256":{tag:sha(root/(tag+".state")) for tag in exe},
                "independent_state_padding_diff_offsets":padding,
                "pixels_sha256":sha(root/"026.pixels"),
                "host_executable_sha256":{tag:sha(path) for tag,path in exe.items()},
                "production_build_or_install_verified":False}
        print(json.dumps(report,indent=2),flush=True)

if __name__=="__main__":
    main()
