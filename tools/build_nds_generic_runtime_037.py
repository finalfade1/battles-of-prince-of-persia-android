#!/usr/bin/env python3
"""Link the generic, cartridge-independent NDS Android runtime with 036.

No title code/data, original title launcher, game content, retail BIOS,
or generated title banks are copied or compiled. The generic SDL2 library
and the openly licensed FreeBIOS replacement are the only runtime dependencies
beyond the archived generic framework. This is a developer native runtime,
not an APK or the original title-specific build.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path, PurePosixPath
import re
import shutil
import subprocess
import tarfile
import tempfile

from apply_nds_renderer_036 import integrate, stage_pair, RENDERER_FILES, HEADER_HASHES
ROOT=Path(__file__).resolve().parents[1]
ARCHIVE_SHA="fbf7add62fe37bc5041be3a0d8559f7db21a30fac099916b2c7695b98252e2ca"
NDK_VERSION="27.1.12297006"
OLD_ANDROID='''if(ANDROID)
    if(NOT NDS_MOBILE_ROOT)
        message(FATAL_ERROR "Android game builds require NDS_MOBILE_ROOT")
    endif()
    set_property(SOURCE src/main.cpp APPEND PROPERTY COMPILE_DEFINITIONS main=nds_game_main)
    target_sources(nds_runner PRIVATE "${NDS_MOBILE_ROOT}/android_entry.cpp")
    set_target_properties(nds_runner PROPERTIES OUTPUT_NAME main)
    target_link_options(nds_runner PRIVATE "-Wl,-z,max-page-size=16384")
    target_link_libraries(nds_runner PRIVATE log android)
endif()'''
GENERIC_ANDROID='''if(NOT ANDROID)
    message(FATAL_ERROR "This staged generic target is Android-only")
endif()
if(NDS_MOBILE_ROOT OR NDS_TITLE_BANK_DIR OR NDS_TITLE_BANK_DIRS
   OR NDS_TITLE_ROM_SHA1 OR NDS_TITLE_ROM_SHA1S OR NDS_SM64DS_BANK_DIR
   OR NDS_TITLE_VERSION OR NOT NDS_FREEBIOS_ONLY OR NOT NDS_BOOTSTRAP_FIRMWARE
   OR NDS_ENABLE_COMPUTE_RENDERER OR NDS_ENABLE_PCAP_BACKEND
   OR NOT NDS_SDL_BACKEND STREQUAL "SDL2"
   OR NOT NDS_MPH_MATH_IMPLEMENTATION STREQUAL "LLE"
   OR NOT NDS_MKDS_IMPLEMENTATION STREQUAL "LLE")
    message(FATAL_ERROR "Generic Android runtime refuses title/mobile/proprietary inputs or optional HLE")
endif()
set(NDS_BUILD_VARIANT "generic037")
set_property(SOURCE src/main.cpp APPEND PROPERTY COMPILE_DEFINITIONS main=nds_generic_main)
target_sources(nds_runner PRIVATE src/generic_android_entry_037.cpp)
set_target_properties(nds_runner PROPERTIES OUTPUT_NAME nds_generic037)
target_link_options(nds_runner PRIVATE "-Wl,-z,max-page-size=16384" "-Wl,--no-undefined")
target_link_libraries(nds_runner PRIVATE log android)
'''
ENTRY='''// Generic SDL2 entry point. A developer-owned launcher supplies argv.
extern int nds_generic_main(int argc, char** argv);
extern "C" __attribute__((visibility("default")))
int SDL_main(int argc, char** argv) { return nds_generic_main(argc, argv); }
extern "C" __attribute__((visibility("default")))
const char* nds_generic_runtime_renderer_revision() { return "036-renderer-030"; }
'''
# No title-specific behavior: the generic public hook contract is inert.
STUB='''// Generic no-op implementation; never changes guest-specific state.
#include "title_patches.h"
void nds_title_patches_set_sm64ds_adaptive(bool) {}
void nds_title_patches_set_mph_mouse_aim(bool) {}
void nds_title_patches_set_mph_adventure_wide(bool, uint16_t) {}
void nds_title_patches_set_mph_adaptive(bool) {}
bool nds_title_patches_apply_mph_mouse_delta(int32_t,int32_t) { return false; }
bool nds_title_patches_mph_local_morph_ball() { return false; }
bool nds_title_patches_mph_should_release_touch_for_morph_boost(bool) { return false; }
bool nds_title_patches_request_mph_weapon(uint8_t) { return false; }
bool nds_title_patches_mph_adaptive_centered_native() { return false; }
NdsTitlePatchDebugState nds_title_patches_debug_state() { return {}; }
void nds_title_patches_start_frame() {}
'''
DOC='''# Generic Android NDS runtime — 037

This is a linked ARM64 native SDL2 runtime library for developer integration.
It contains no game, title data or title-specific Android launcher. It uses
the exact optimized 036 software renderer, generic device/CPU/scheduler/SPU,
a staged 037 SDL2 audio/pacing frontend, and the freely licensed FreeBIOS.
No title-specific guest banks, optional game-specific HLE, retail BIOS, or
title presentation patches are compiled. The existing hook API is inert.

This package includes libnds_generic037.so, libSDL2.so, source dependencies,
license notices, the build report and checksums. It is **not an APK**, not
a replacement for another app's libmain.so, and not binary/save compatible
by assertion with a title-specific build. It needs a generic Android
frontend/launcher and independently supplied authorized content. Its CPU
dispatch differs from any title-specific compiled runtime; do not use its
performance as a controlled end-to-end A/B against a title-compiled build.

NDK r27b, ARM64, API 28, software renderer, SDL2, 16 KiB LOAD alignment.
The native link has no unresolved final link dependencies. Android system
libraries and SDL2 remain normal dynamic dependencies. No physical Android
launch, guest execution, audio playback, signing or installed-state check
is claimed. The distinct generic037 build identity avoids misleading
comparison with existing title saves.
'''

def sha(p):
    h=hashlib.sha256()
    with p.open("rb") as f:
        for data in iter(lambda:f.read(1<<20),b""):h.update(data)
    return h.hexdigest()

def inventory(path):
    return {str(f.relative_to(path)):sha(f) for f in sorted(path.rglob("*")) if f.is_file()}

def allowed(name):
    path=PurePosixPath(name)
    if path.is_absolute() or ".." in path.parts: raise ValueError("Unsafe archive path")
    n=name.removeprefix("vendor/")
    # Only SDL native software and build files, not sample audio/images/demos.
    if n.startswith("SDL/"):
        rest=n[4:]
        return "/" not in rest or rest.startswith(("src/","include/","cmake/","build-scripts/"))
    if n.startswith("recomp-ui/"):
        return n in {"recomp-ui/LICENSE","recomp-ui/src/recomp_runtime_ui.h",
                     "recomp-ui/src/common/recomp_runtime_ui.c",
                     "recomp-ui/src/common/recomp_runtime_ui_internal.h",
                     "recomp-ui/src/common/launcher_theme.h"}
    if not n.startswith("ndsrecomp/"):return False
    r=n[len("ndsrecomp/"):]
    if r in ("LICENSE","LICENSE-GPL","LICENSE-MIT","THIRD_PARTY_ATTRIBUTION.md",
             "VERSION","SOURCE_REVISION","runner/CMakeLists.txt"):
        return True
    if r.startswith("generated/"):
        return bool(re.fullmatch(r"generated/freebios_arm[79](?:_dispatch)?\.(?:c|h)",r))
    if r in ("runner/src/title_patches.cpp","runner/src/hle_mkds.cpp","runner/src/hle_mph_math.cpp"):
        return False
    return r.startswith(("cmake/","runner/src/","runner/vendor/melonds/",
                         "recompiler/armv4t/","recompiler/support/",
                         "recompiler/third_party/toml.hpp","recompiler/src/codegen_identity.h","external/arm-recomp-core/",
                         "vendor/freebios/","third_party/freebios/"))
def extract(archive,source):
    if sha(archive)!=ARCHIVE_SHA:raise ValueError("Unknown archive revision")
    seen=set()
    with tarfile.open(archive,"r:xz") as tf:
        for m in tf:
            if not allowed(m.name) or m.isdir():continue
            if not m.isfile() or m.name in seen:raise ValueError(f"Unexpected archive member {m.name}")
            dest=source/m.name
            dest.parent.mkdir(parents=True,exist_ok=True)
            dest.write_bytes(tf.extractfile(m).read());seen.add(m.name)
    return len(seen)

def prepare(archive,out):
    source=out/"source"
    count=extract(archive,source)
    runner=source/"vendor/ndsrecomp/runner"
    cmake=runner/"CMakeLists.txt"
    before=inventory(source)
    result=integrate(runner,ROOT/"native")
    if result["input_renderer"]!="026":raise RuntimeError("Not pristine 026")
    integrate(runner,ROOT/"native",check=True)
    after=inventory(source)
    changed={n for n in before.keys()|after.keys() if before.get(n)!=after.get(n)}
    expected={"vendor/ndsrecomp/runner/vendor/melonds/"+n for n in (*RENDERER_FILES,*HEADER_HASHES)}
    if changed!=expected:raise RuntimeError("Unexpected renderer source changes")
    text=cmake.read_text()
    compile_test_anchor="find_package(Python3 COMPONENTS Interpreter QUIET)"
    if text.count(OLD_ANDROID)!=1 or text.count(compile_test_anchor)!=1:
        raise RuntimeError("Unexpected CMake integration anchors")
    # Keep production targets exactly; exclude the upstream test targets from
    # this source-only/mobile packaging configuration.
    cmake.write_text(text.replace(OLD_ANDROID,GENERIC_ANDROID).split(compile_test_anchor)[0])
    (runner/"src/title_patches.cpp").write_text(STUB)
    (runner/"src/generic_android_entry_037.cpp").write_text(ENTRY)
    # This patch is limited to frontend/diagnostics, with exact before/after
    # identities; renderer, core, firmware and state serialization stay 036.
    audio_identity=json.loads((Path(__file__).parent/"runtime037-audio-sha.json").read_text())
    for name,ident in audio_identity.items():
        if sha(runner/"src"/name)!=ident["before"]:raise RuntimeError("Unexpected prepatch "+name)
    call(["patch","--batch","--forward","--fuzz=0","-p1","-i",
          Path(__file__).parent/"runtime037-audio.patch"],cwd=runner)
    for name,ident in audio_identity.items():
        if sha(runner/"src"/name)!=ident["after"]:raise RuntimeError("Unexpected postpatch "+name)
    integrate(runner,ROOT/"native",check=True)
    source_manifest=inventory(source)
    print(f"Prepared generic source files: {count}; exact 036 renderer verified.",flush=True)
    return source,runner,source_manifest,result

def call(cmd,cwd=None):
    print("+"," ".join(map(str,cmd)),flush=True)
    subprocess.run([str(x) for x in cmd],cwd=cwd,check=True,timeout=480)

def capture(cmd):
    return subprocess.check_output(list(map(str,cmd)),text=True,stderr=subprocess.STDOUT,timeout=120)

def verify_lib(lib,readelf,nm,kind):
    hdr=capture([readelf,"-h",lib])
    if "AArch64" not in hdr or "DYN" not in hdr:raise RuntimeError("Incorrect ELF: "+lib.name)
    ph=capture([readelf,"-lW",lib])
    aligns=[int(line.split()[-1],16) for line in ph.splitlines() if line.strip().startswith("LOAD ")]
    if not aligns or min(aligns)<16384:raise RuntimeError("Non-16KiB LOAD alignment: "+lib.name)
    dyn=capture([readelf,"-d",lib])
    needed=re.findall(r"Shared library: \[(.*?)\]",dyn)
    if kind=="runner":
        syms=capture([nm,"-D","--defined-only",lib])
        if "SDL_main" not in syms or "nds_generic_runtime_renderer_revision" not in syms:
            raise RuntimeError("Missing generic native entry/revision export")
        names=capture([nm,"-C","--defined-only",lib])
        if "melonDS::SoftRenderer::RenderFrame(" not in names or "nds_gpu3d_vcount215()" not in names:
            raise RuntimeError("Renderer/bridge not linked")
        if not any(n.startswith("libSDL2") for n in needed):raise RuntimeError("SDL2 dependency absent")
    return {"sha256":sha(lib),"size":lib.stat().st_size,"min_load_alignment":min(aligns),"needed":needed}

def build(ndk,out,source,runner,inventory_expected,result,jobs):
    if "Pkg.Revision = "+NDK_VERSION not in (ndk/"source.properties").read_text():
        raise RuntimeError("Use pinned NDK r27b")
    tools=ndk/"toolchains/llvm/prebuilt/linux-x86_64/bin"
    libout=out/"arm64-v8a";libout.mkdir()
    common=["-G","Ninja","-DCMAKE_BUILD_TYPE=Release",
            "-DCMAKE_TOOLCHAIN_FILE="+str(ndk/"build/cmake/android.toolchain.cmake"),
            "-DANDROID_ABI=arm64-v8a","-DANDROID_PLATFORM=android-28","-DANDROID_STL=c++_static",
            "-DCMAKE_SHARED_LINKER_FLAGS=-Wl,-z,max-page-size=16384"]
    with tempfile.TemporaryDirectory(prefix="nds037-native-") as tmp:
        work=Path(tmp)
        install=work/"sdl-install"
        call(["cmake","-S",source/"vendor/SDL","-B",work/"sdl",*common,
              "-DSDL_SHARED=ON","-DSDL_STATIC=OFF","-DSDL_TEST=OFF","-DSDL_TESTS=OFF",
              "-DCMAKE_INSTALL_PREFIX="+str(install)])
        call(["cmake","--build",work/"sdl","--target","install","-j",jobs])
        cfgs=sorted(set(install.rglob("SDL2Config.cmake")) | set(install.rglob("sdl2-config.cmake")))
        if len(cfgs)!=1:raise RuntimeError("SDL2 installation not uniquely resolved")
        opts=["-DSDL2_DIR="+str(cfgs[0].parent),"-DNDS_SDL_BACKEND=SDL2",
              "-DNDS_ENABLE_COMPUTE_RENDERER=OFF","-DNDS_ENABLE_PCAP_BACKEND=OFF",
              "-DNDS_BOOTSTRAP_FIRMWARE=ON","-DNDS_FREEBIOS_ONLY=ON",
              "-DNDS_RECOMP_UI_ROOT="+str(source/"vendor/recomp-ui"),
              "-DNDS_MOBILE_ROOT=","-DNDS_TITLE_BANK_DIR=","-DNDS_TITLE_BANK_DIRS=",
              "-DNDS_TITLE_ROM_SHA1=","-DNDS_TITLE_ROM_SHA1S=","-DNDS_TITLE_VERSION=",
              "-DNDS_SM64DS_BANK_DIR=","-DNDS_MKDS_IMPLEMENTATION=LLE",
              "-DNDS_MPH_MATH_IMPLEMENTATION=LLE","-DCMAKE_EXPORT_COMPILE_COMMANDS=ON"]
        call(["cmake","-S",runner,"-B",work/"runner",*common,*opts])
        registry=(work/"runner/title_bank_registry.cpp").read_text()
        if "g_dispatch_" in registry or "return false;" not in registry:
            raise RuntimeError("Generated registry has title inputs")
        cmds=json.loads((work/"runner/compile_commands.json").read_text())
        files=[Path(c["file"]) for c in cmds]
        for f in files:
            if "generated" in f.parts and f.name not in {"freebios_arm7.c","freebios_arm7_dispatch.c","freebios_arm9.c","freebios_arm9_dispatch.c"}:
                raise RuntimeError(f"Unexpected generated source {f.name}")
            if f.name in ("hle_mkds.cpp","hle_mph_math.cpp","android_entry.cpp","mobile_frontend.cpp"):
                raise RuntimeError(f"Unexpected title/mobile source {f.name}")
        call(["cmake","--build",work/"runner","--target","nds_runner","-j",jobs,"--","-k","0"])
        runtime=work/"runner/libnds_generic037.so"
        SDL=install/"lib/libSDL2.so"
        if not SDL.is_file():
            choices=list(install.rglob("libSDL2.so"))
            if len(choices)!=1:raise RuntimeError("SDL2 output missing or ambiguous")
            SDL=choices[0]
        shutil.copyfile(runtime,libout/runtime.name)
        shutil.copyfile(SDL,libout/SDL.name)
        if "g_dispatch_" in (work/"runner/title_bank_registry.cpp").read_text():
            raise RuntimeError("Title registry changed")
    integrate(runner,ROOT/"native",check=True)
    if inventory(source)!=inventory_expected:raise RuntimeError("Staged source changed while building")
    report={"scope":"fully linked generic SDL2 runtime; no title or Android launcher",
            "abi":"arm64-v8a","ndk":NDK_VERSION,"api":28,
            "archive_sha256":ARCHIVE_SHA,"renderer_sha256":result["renderer_sha256"],
            "header_sha256":result["header_sha256"],"title_banks":0,
            "title_presentation_hooks":"inert","bios":"FreeBIOS",
            "build_variant":"generic037","source_files":len(inventory_expected),
            "software_renderer":True,"audio_save_source_changed":True,
            "audio_patch_sha256":sha(Path(__file__).parent/"runtime037-audio.patch"),
            "audio_files":json.loads((Path(__file__).parent/"runtime037-audio-sha.json").read_text()),
            "libraries":{name:verify_lib(libout/name,tools/"llvm-readelf",tools/"llvm-nm",kind)
                         for name,kind in (("libnds_generic037.so","runner"),("libSDL2.so","SDL2"))},
            "android_application_created":False,"device_execution":False}
    (out/"BUILD-REPORT.json").write_text(json.dumps(report,indent=2)+"\n")
    (out/"README.md").write_text(DOC)
    (out/"SHA256SUMS.txt").write_text("".join(f"{value}  {name}\n" for name,value in inventory(out).items()))
    print(json.dumps(report,indent=2),flush=True)

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--archive",type=Path,required=True);p.add_argument("--out",type=Path,required=True)
    p.add_argument("--ndk",type=Path);p.add_argument("--jobs",type=int,default=4)
    p.add_argument("--prepare-only",action="store_true")
    args=p.parse_args()
    if not args.prepare_only and args.ndk is None:p.error("--ndk required")
    if not 1<=args.jobs<=8:p.error("jobs must be 1-8")
    out=args.out.resolve()
    if out.exists():raise ValueError("Fresh output path required")
    out.mkdir(parents=True)
    t=prepare(args.archive.resolve(strict=True),out)
    if args.prepare_only:return
    build(args.ndk.resolve(strict=True),out,*t,args.jobs)

if __name__=="__main__":main()
