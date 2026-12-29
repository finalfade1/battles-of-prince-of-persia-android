#!/usr/bin/env python3
"""Build the exact 040 generic renderer pair for ARM64 Android, single original fixture only."""
import argparse, hashlib, json, pathlib, re, shutil, subprocess, sys, tarfile, zipfile
P=pathlib.Path;D=P(__file__).resolve().parent;ROOT=D.parents[1]
sys.path.insert(0,str(D.parent/"nds041"))
import evaluate as e
from build_nds_generic_runtime_036 import extract,STUB,OLD_ANDROID,NDK_VERSION
FIXTURE="ea0f91e06f14482a2bc5a677fb9857d188663f20b35ffcae7fdc27dc211395d8"
def check(v,s):e.check(v,s)
def call(*a,**kw):e.call(*a,**kw)
def cap(*a):return subprocess.check_output(list(map(str,a)),text=True,stderr=subprocess.STDOUT)
def elf(path,tools,runner=False):
    h=cap(tools/"llvm-readelf","-h",path);check("AArch64" in h and "DYN" in h,"Not ARM64 library")
    ph=cap(tools/"llvm-readelf","-lW",path);al=[int(x.split()[-1],16) for x in ph.splitlines() if x.strip().startswith("LOAD ")]
    check(al and min(al)>=16384,"Incorrect 16k ELF alignment")
    ds=cap(tools/"llvm-readelf","-d",path);needed=re.findall(r"Shared library: \[(.*?)\]",ds)
    if runner:
        syms=cap(tools/"llvm-nm","-D","--defined-only",path)
        for sym in ("SDL_main","Java_org_finalfade_nds043lab_RunnerActivity_nativePrepare","Java_org_finalfade_nds043lab_RunnerActivity_nativeStop"):
            check(sym in syms,"Missing JNI/SDL symbol "+sym)
        check(any(x.startswith("libSDL2") for x in needed),"No SDL dependency")
        check(not any("nds043" in x for x in needed),"Unexpected cross-variant dependency")
        names=cap(tools/"llvm-nm","-C","--defined-only",path)
        check("melonDS::SoftRenderer::RenderFrame(" in names and "nds_gpu3d_vcount215()" in names,"Renderer missing")
    return dict(sha256=e.sha(path),size=path.stat().st_size,alignment=min(al),needed=needed)
def build(a):
    out=a.out.resolve();out.mkdir();work=a.work.resolve();work.mkdir()
    check(e.sha(a.fixture)==FIXTURE and a.fixture.stat().st_size==131072,"Not exact original 041 fixture")
    check("Pkg.Revision = "+NDK_VERSION in (a.ndk/"source.properties").read_text(),"Wrong NDK")
    src=work/"source";extract(a.archive,src);vendor=src/"vendor";runner=vendor/"ndsrecomp/runner"
    for n,h in e.NATIVE_HASHES.items():check(e.sha(ROOT/"native"/n)==h,"Changed stable mobile header")
    for i in ("013","023","026"):
        with (ROOT/"patches"/f"mobile-{i}.patch").open("rb") as f:call("patch","--batch","--forward","--fuzz=0","-p2","-d",runner,stdin=f)
    (runner/"src/title_patches.cpp").write_text(STUB)
    cmake=runner/"CMakeLists.txt";s=cmake.read_text()
    check(s.count(OLD_ANDROID)==1 and s.count("find_package(Python3 COMPONENTS Interpreter QUIET)")==1,"Unexpected CMake anchors")
    s=s.replace(OLD_ANDROID,'''if(NOT ANDROID OR NOT NDS_FREEBIOS_ONLY OR NOT NDS_BOOTSTRAP_FIRMWARE
    OR NDS_TITLE_BANK_DIR OR NDS_TITLE_BANK_DIRS OR NDS_TITLE_ROM_SHA1
    OR NDS_TITLE_ROM_SHA1S OR NDS_TITLE_VERSION OR NDS_SM64DS_BANK_DIR
    OR NDS_ENABLE_COMPUTE_RENDERER OR NDS_ENABLE_PCAP_BACKEND
    OR NOT NDS_SDL_BACKEND STREQUAL "SDL2"
    OR NOT NDS_MPH_MATH_IMPLEMENTATION STREQUAL "LLE"
    OR NOT NDS_MKDS_IMPLEMENTATION STREQUAL "LLE"
    OR NOT NDS043_LIBRARY MATCHES "^nds043(control|candidate)$")
    message(FATAL_ERROR "043 accepts only the independent generic matched ARM64 test")
endif()
set(NDS_BUILD_VARIANT "generic043-android")
set_property(SOURCE src/main.cpp APPEND PROPERTY COMPILE_DEFINITIONS main=nds043_main)
target_sources(nds_runner PRIVATE src/nds043_entry.cpp)
set_target_properties(nds_runner PROPERTIES OUTPUT_NAME "${NDS043_LIBRARY}")
target_link_options(nds_runner PRIVATE "-Wl,-z,max-page-size=16384" "-Wl,--no-undefined")
target_link_libraries(nds_runner PRIVATE log android)
''').split("find_package(Python3 COMPONENTS Interpreter QUIET)")[0]
    cmake.write_text(s);shutil.copy2(D/"native/entry.cpp",runner/"src/nds043_entry.cpp")
    doc=e.prepare(runner,work/"pair",ROOT/"native");check(doc["pair"]==e.PAIR,"Wrong 040 pair")
    mobile=work/"mobile";mobile.mkdir()
    for n in e.NATIVE_HASHES:shutil.copy2(ROOT/"native"/n,mobile/n)
    for n in ("mobile_frontend.cpp","mobile_layout.cpp"):shutil.copy2(D.parent/"nds041"/n,mobile/n)
    ndk=a.ndk;tools=ndk/"toolchains/llvm/prebuilt/linux-x86_64/bin"
    common=["-G","Ninja","-DCMAKE_BUILD_TYPE=Release","-DCMAKE_TOOLCHAIN_FILE="+str(ndk/"build/cmake/android.toolchain.cmake"),
            "-DANDROID_ABI=arm64-v8a","-DANDROID_PLATFORM=android-28","-DANDROID_STL=c++_static",
            "-DCMAKE_SHARED_LINKER_FLAGS=-Wl,-z,max-page-size=16384"]
    install=work/"sdl-install"
    call("cmake","-S",vendor/"SDL","-B",work/"sdl",*common,"-DSDL_SHARED=ON","-DSDL_STATIC=OFF","-DSDL_TEST=OFF","-DSDL_TESTS=OFF","-DCMAKE_INSTALL_PREFIX="+str(install))
    call("cmake","--build",work/"sdl","--target","install","-j","4")
    conf=list(install.rglob("SDL2Config.cmake"))+list(install.rglob("sdl2-config.cmake"));check(len(conf)==1,"SDL config missing or ambiguous")
    sl=list(install.rglob("libSDL2.so"));check(len(sl)==1,"SDL2 missing")
    libs=work/"libs";libs.mkdir();shutil.copyfile(sl[0],libs/"libSDL2.so")
    checks={"libSDL2.so":elf(libs/"libSDL2.so",tools)}
    inventories={};cmds={}
    for v in ("control","candidate"):
        target=work/(v+"-framework");shutil.copytree(vendor/"ndsrecomp",target/"ndsrecomp")
        actual=target/"ndsrecomp/runner";e.apply(actual,work/"pair",v);inventories[v]=e.inventory(target/"ndsrecomp")
        b=work/(v+"-build")
        opts=["-DSDL2_DIR="+str(conf[0].parent),"-DNDS_SDL_BACKEND=SDL2","-DNDS_ENABLE_COMPUTE_RENDERER=OFF","-DNDS_ENABLE_PCAP_BACKEND=OFF",
              "-DNDS_BOOTSTRAP_FIRMWARE=ON","-DNDS_FREEBIOS_ONLY=ON","-DNDS_RECOMP_UI_ROOT="+str(vendor/"recomp-ui"),"-DNDS_MOBILE_ROOT="+str(mobile),
              "-DNDS_TITLE_BANK_DIR=","-DNDS_TITLE_BANK_DIRS=","-DNDS_TITLE_ROM_SHA1=","-DNDS_TITLE_ROM_SHA1S=","-DNDS_TITLE_VERSION=","-DNDS_SM64DS_BANK_DIR=",
              "-DNDS_MKDS_IMPLEMENTATION=LLE","-DNDS_MPH_MATH_IMPLEMENTATION=LLE","-DCMAKE_EXPORT_COMPILE_COMMANDS=ON","-DNDS043_LIBRARY=nds043"+v]
        call("cmake","-S",actual,"-B",b,*common,*opts)
        registry=(b/"title_bank_registry.cpp").read_text();check("g_dispatch_" not in registry and "return false;" in registry,"Title registry populated")
        normalized={}
        for x in json.loads((b/"compile_commands.json").read_text()):
            f=P(x["file"])
            if "generated" in f.parts:check(f.name in {"freebios_arm7.c","freebios_arm7_dispatch.c","freebios_arm9.c","freebios_arm9_dispatch.c"},"Unexpected generated source")
            check(f.name not in {"hle_mkds.cpp","hle_mph_math.cpp","android_entry.cpp"},"Unexpected title source")
            k=str(f).replace(str(target),"<source>").replace(str(b),"<build>")
            normalized[k]=x["command"].replace(str(target),"<source>").replace(str(b),"<build>")
        cmds[v]=normalized
        call("cmake","--build",b,"--target","nds_runner","-j","4")
        name="libnds043"+v+".so";shutil.copyfile(b/name,libs/name);checks[name]=elf(libs/name,tools,True)
        check(e.inventory(target/"ndsrecomp")==inventories[v],"Source changed during build")
    left,right=inventories["control"],inventories["candidate"]
    diff={k for k in left.keys()|right.keys() if left.get(k)!=right.get(k)}
    check(diff=={"runner/"+i for i in doc["only_differences"]},"Beyond 040 renderer and label")
    check(cmds["control"]==cmds["candidate"],"Compiler command difference")
    # Same archived SDL Android Java bindings, no samples or third-party app source.
    java=work/"java";java.mkdir();prefix="vendor/SDL/android-project/app/src/main/java/"
    with tarfile.open(a.archive,"r:xz") as t:
        count=0
        for m in t:
            if m.isfile() and m.name.startswith(prefix) and m.name.endswith(".java"):
                p=java/m.name[len(prefix):];check(".." not in p.relative_to(java).parts,"Unsafe Java path")
                p.parent.mkdir(parents=True,exist_ok=True);p.write_bytes(t.extractfile(m).read());count+=1
        check(count==9,"Unexpected SDL Java count")
    assets=work/"assets";assets.mkdir();shutil.copy2(a.fixture,assets/"nds041-fill.nds")
    lic=assets/"licenses";lic.mkdir()
    for p in (vendor/"SDL/LICENSE.txt",vendor/"ndsrecomp/LICENSE",vendor/"ndsrecomp/LICENSE-GPL",vendor/"ndsrecomp/LICENSE-MIT",vendor/"ndsrecomp/THIRD_PARTY_ATTRIBUTION.md",vendor/"recomp-ui/LICENSE"):
        if p.is_file():shutil.copy2(p,lic/(p.parent.name+"-"+p.name))
    for p in (vendor/"ndsrecomp/vendor/freebios").rglob("*"):
        if p.is_file() and re.search(r"(license|copying)",p.name,re.I):shutil.copy2(p,lic/("freebios-"+p.name))
    (lic/"SOURCE.txt").write_text("Corresponding generic sources: repository branch perf/runtime-043-android-pair, tools/nds043/; exact renderer from tools/nds040/ with hash-locked archive and source-only patch workflow. No existing title included.\n")
    # Build and verify raw APK with Android build tools (no remote dependencies).
    platform=a.sdk/"platforms/android-35/android.jar";bt=a.sdk/"build-tools/35.0.0"
    check(platform.is_file() and (bt/"aapt2").is_file(),"Android build tools missing")
    classes=work/"classes";classes.mkdir();dex=work/"dex";dex.mkdir()
    compiled=work/"resources.zip";base=work/"base.apk"
    call(bt/"aapt2","compile","--dir",D/"res","-o",compiled)
    call(bt/"aapt2","link","-o",base,"-I",platform,"--manifest",D/"AndroidManifest.xml","-A",assets,compiled)
    call("javac","-encoding","UTF-8","-source","8","-target","8","-classpath",platform,"-d",classes,*sorted(java.rglob("*.java")),*sorted((D/"java").rglob("*.java")))
    call(bt/"d8","--lib",platform,"--min-api","28","--output",dex,*sorted(classes.rglob("*.class")))
    with zipfile.ZipFile(base,"a",compression=zipfile.ZIP_STORED) as z:
        for d in sorted(dex.glob("classes*.dex")):z.write(d,d.name)
        for name in checks:z.write(libs/name,"lib/arm64-v8a/"+name)
    aligned=work/"aligned.apk";call(bt/"zipalign","-P","16","-f","4",base,aligned)
    key=work/"test-key.jks"
    call("keytool","-genkeypair","-keystore",key,"-storepass","android","-keypass","android","-alias","nds043lab","-keyalg","RSA","-keysize","2048","-validity","10000","-dname","CN=NDS Renderer 043 Diagnostic")
    apk=out/"NDS_Renderer_AB_043.apk"
    call(bt/"apksigner","sign","--ks",key,"--ks-pass","pass:android","--key-pass","pass:android","--ks-key-alias","nds043lab","--out",apk,aligned)
    call(bt/"apksigner","verify","--verbose","--print-certs",apk);call(bt/"zipalign","-c","-P","16","4",apk)
    key.unlink()
    badging=cap(bt/"aapt2","dump","badging",apk);check("package: name='org.finalfade.nds043lab'" in badging and "native-code: 'arm64-v8a'" in badging,"Wrong package")
    check("android.permission.INTERNET" not in badging,"Unexpected network permission")
    with zipfile.ZipFile(apk) as z:
        check(z.testzip() is None,"Corrupt APK")
        check({n for n in z.namelist() if n.startswith("lib/")}=={"lib/arm64-v8a/"+n for n in checks},"Unexpected libraries")
        for name,r in checks.items():check(hashlib.sha256(z.read("lib/arm64-v8a/"+name)).hexdigest()==r["sha256"],"Library digest mismatch")
        check(hashlib.sha256(z.read("assets/nds041-fill.nds")).hexdigest()==FIXTURE,"Fixture digest mismatch")
        check([n for n in z.namelist() if n.endswith((".nds",".rom",".gba",".mp3",".ogg",".wav"))]==["assets/nds041-fill.nds"],"Unexpected content")
    report={"stage":"043","scope":"Generic original independent workload; not a game update","pair":doc["pair"],"fixture_sha256":FIXTURE,
            "source_differences":sorted(diff),"compiler_commands_identical":True,"libraries":checks,"title_banks":0,"package":"org.finalfade.nds043lab",
            "apk":apk.name,"apk_sha256":e.sha(apk),"apk_bytes":apk.stat().st_size,"signed_and_zipaligned":True,"physical_device_tested":False,
            "run_order":["control","candidate","candidate","control","control","candidate"],"frames_each":960}
    (out/"BUILD-REPORT.json").write_text(json.dumps(report,indent=2)+"\n");shutil.copy2(work/"pair/PAIR.json",out/"PAIR.json")
    print(json.dumps(report,indent=2),flush=True)
if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    for n in ("archive","fixture","ndk","sdk","work","out"):p.add_argument("--"+n,type=P,required=True)
    build(p.parse_args())
