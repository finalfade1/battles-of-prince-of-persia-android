#!/usr/bin/env python3
"""Verify independent generic 040 source pair, observer and Android compilation.
No game image, guest banks, full executable, or app is read or built."""
import argparse,hashlib,json,pathlib,shutil,subprocess,tarfile,sys
from prepare_pair import prepare,apply,baseline,inventory
P=pathlib.Path
ROOT=P(__file__).resolve().parents[2]
D=P(__file__).resolve().parent
ARCHIVE="fbf7add62fe37bc5041be3a0d8559f7db21a30fac099916b2c7695b98252e2ca"
MOBILE={"mobile_audio.h":"af94784bafeee65adc72df32e6aac5477db26ffae754291b1a20fadc9eb7f7d4",
"mobile_color.h":"207c9f84297e443f6a9ec7da6cfd19d297729fda486c63f121c3265aa8db3609",
"mobile_frontend.h":"7284c17f509e32457c71c2ec02bc57334f1a10ff6e756637673618d360b12de6",
"mobile_quicksave.h":"bffd5acdcff113f5e1f2a0d06aea8bf866d4d888c8606ec2788592f368527308",
"mobile_stretch.h":"522b3e5f2baf0456693527ff49a338ac77d9e1211eef4fc6058b40c1ac449fc1"}
PREFIX="vendor/ndsrecomp/runner/"
HEADERS=("vendor/ndsrecomp/runner/src/","vendor/ndsrecomp/runner/vendor/melonds/","vendor/ndsrecomp/recompiler/armv4t/",
"vendor/ndsrecomp/external/arm-recomp-core/common/","vendor/SDL/include/","vendor/recomp-ui/src/")
UNITS=("src/frontend.cpp","src/gpu3d.cpp","vendor/melonds/GPU3D_Soft.cpp","vendor/melonds/GPU3D.cpp","vendor/melonds/Savestate.cpp")
RENDER_UNITS=UNITS[1:]
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def run(args,**kwargs):
    print("+"," ".join(map(str,args)),flush=True)
    return subprocess.run(list(map(str,args)),check=True,**kwargs)
def extract(archive,dest):
    if sha(archive)!=ARCHIVE:raise ValueError("Wrong generic archive")
    selected=set()
    with tarfile.open(archive,"r:xz") as t:
        for m in t:
            if not m.isfile():continue
            allowed=(m.name in {PREFIX+x for x in UNITS}
                or (m.name.startswith(HEADERS) and P(m.name).suffix.lower() in (".h",".hpp",".inl",".inc",".def")))
            if not allowed:continue
            p=P(m.name)
            if p.is_absolute() or ".." in p.parts or m.name in selected:raise ValueError("Unsafe source entry")
            dst=dest/p;dst.parent.mkdir(parents=True,exist_ok=True);dst.write_bytes(t.extractfile(m).read());selected.add(m.name)
    if not {PREFIX+x for x in UNITS}<=selected:raise ValueError("Missing generic compilation source")
    return len(selected)
def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument("--archive",type=P,required=True);p.add_argument("--work",type=P,required=True);p.add_argument("--report",type=P,required=True)
    p.add_argument("--ndk",type=P);a=p.parse_args()
    work=a.work.resolve();work.mkdir(parents=True,exist_ok=False);report=a.report.resolve();report.mkdir(parents=True,exist_ok=False)
    v=work/"framework";count=extract(a.archive,v);runner=v/PREFIX
    for name,digest in MOBILE.items():
        if sha(ROOT/"native"/name)!=digest:raise ValueError("Mismatched stable generic mobile header "+name)
    for i in ("013","023","026"):
        with (ROOT/"patches"/f"mobile-{i}.patch").open("rb") as inp:run(["patch","--batch","--forward","-d",runner,"-p2"],stdin=inp)
    initial=inventory(runner)
    doc=prepare(runner,work/"pair",ROOT/"native")
    if inventory(runner)!=initial:raise ValueError("Pair preparation modified source")
    results={}
    ndkb=None
    if a.ndk:
        if "Pkg.Revision = 27.1.12297006" not in (a.ndk/"source.properties").read_text():raise ValueError("Use pinned NDK r27b")
        ndkb=a.ndk/"toolchains/llvm/prebuilt/linux-x86_64/bin"
    for variant in ("control","candidate"):
        r=work/variant
        shutil.copytree(runner,r)
        applied=apply(r,work/"pair",variant)
        observed=inventory(r)
        actual={k for k in initial.keys()|observed.keys() if initial.get(k)!=observed.get(k)}
        if actual!=set(applied["written"]):raise ValueError("Unexpected modification outside generic overlay")
        inc=[r/"src",r/"vendor/melonds",ROOT/"native",v/"vendor/SDL/include",v/"vendor/ndsrecomp/recompiler/armv4t",v/"vendor/recomp-ui/src",v/"vendor/ndsrecomp/external/arm-recomp-core/common"]
        flags=["-std=c++17","-DNDS_HAVE_SDL2=1","-DNDS_MOBILE_FRONTEND=1"]+["-I"+str(x) for x in inc]
        run(["g++",*flags,"-fsyntax-only",r/"src/frontend.cpp"])
        run(["g++",*flags,"-fsyntax-only",r/"vendor/melonds/GPU3D_Soft.cpp"])
        run(["g++","-std=c++17","-Wall","-Wextra","-Werror","-O2","-I"+str(r/"src"),D/"measure_test.cpp","-o",work/(variant+"-measure")])
        run([work/(variant+"-measure"),work/(variant+".log")])
        result={"host_generic_translation_units":"PASS","observer":"PASS","files_changed":sorted(actual)}
        if ndkb:
            # Compile both actual generic frontends and all renderer-dependent units,
            # do not link into any game or standalone executable.
            built={}
            for unit in UNITS:
                obj=work/(variant+"-"+P(unit).stem+".o")
                run([ndkb/"aarch64-linux-android28-clang++",*flags,"-O2","-DNDEBUG","-fPIC","-c",r/unit,"-o",obj])
                hdr=subprocess.check_output([str(ndkb/"llvm-readelf"),"-h",str(obj)],text=True)
                if "AArch64" not in hdr or "REL (Relocatable file)" not in hdr:raise ValueError("Wrong object architecture/type")
                built[unit]={"sha256":sha(obj),"bytes":obj.stat().st_size}
            result["android_arm64_objects"]=built
        results[variant]=result
    # Corrupt a candidate overlay or original source; refuse BEFORE any mutation.
    reject=work/"reject";shutil.copytree(runner,reject)
    f=reject/"src/frontend.cpp";f.write_bytes(f.read_bytes()+b"\n// incompatible\n")
    before=inventory(reject)
    try:apply(reject,work/"pair","candidate")
    except ValueError:pass
    else:raise AssertionError("Mismatched frontend accepted")
    if inventory(reject)!=before:raise AssertionError("Rejected source mutated")
    shutil.rmtree(reject);shutil.copytree(runner,reject)
    tampered=work/"tampered";shutil.copytree(work/"pair",tampered)
    f=tampered/"candidate/src/nds040_measure.h";f.write_bytes(f.read_bytes()+b"\n// tampered\n")
    before=inventory(reject)
    try:apply(reject,tampered,"candidate")
    except ValueError:pass
    else:raise AssertionError("Tampered pair accepted")
    if inventory(reject)!=before:raise AssertionError("Rejected source mutated")
    run([sys.executable,D/"test_compare.py",work])
    shutil.copy2(work/"pair/PAIR.json",report/"PAIR.json")
    output={"qualification":"PASS","archive_sha256":ARCHIVE,"generic_source_files":count,"variants":results,
       "pair":doc["pair"],"only_differences":doc["only_differences"],"mismatch_and_tamper_rejection":"PASS",
       "artificial_measurement_tests":5,"ndk_compilation":bool(ndkb),"physical_gameplay_tested":False,
       "game_or_apk_built":False,"note":"Pure source/object qualification. Artificial samples are not device speed results."}
    (report/"QUALIFICATION.json").write_text(json.dumps(output,indent=2)+"\n")
    print(json.dumps(output,indent=2),flush=True)
if __name__=="__main__":main()
