#!/usr/bin/env python3
"""Build a standalone original homebrew runtime test APK, reusing exact ARM64 libraries."""
import argparse, hashlib, json, os, pathlib, re, shutil, subprocess, tarfile, zipfile
p=argparse.ArgumentParser();p.add_argument("--runtime",type=pathlib.Path,required=True);p.add_argument("--archive",type=pathlib.Path,required=True);p.add_argument("--ndk",type=pathlib.Path,required=True);p.add_argument("--sdk",type=pathlib.Path,required=True);p.add_argument("--out",type=pathlib.Path,required=True);p.add_argument("--fixture",type=pathlib.Path,required=True);p.add_argument("--host-report",type=pathlib.Path,required=True);a=p.parse_args()
root=pathlib.Path(__file__).resolve().parent
out=a.out.resolve();out.mkdir(parents=True,exist_ok=False)
work=out/"work";work.mkdir()
runtime=a.runtime.resolve()
host_report=json.loads(a.host_report.read_text())
assert host_report.get("host_fixture_gate")=="PASS" and host_report["fixture_sha256"]==hashlib.sha256(a.fixture.read_bytes()).hexdigest()
assert host_report["all_phase_checks_passed"] and host_report["max_guest_frame_error"]<=2
assert len(host_report["checkpoints"])==10 and host_report["deadline_guard"]
assert host_report["audio_samples_checked"]>=512
report=json.loads((runtime/"BUILD-REPORT.json").read_text())
if report.get("build_variant")!="generic037" or not report.get("audio_save_source_changed"):
    raise ValueError("Not 037 runtime")
if report["audio_patch_sha256"]!=hashlib.sha256((root.parent/"runtime037-audio.patch").read_bytes()).hexdigest():
    raise ValueError("Wrong audio patch")
EXPECTED={"libnds_generic037.so":"352df2495f18a9a806b68cef369a7993de6dd5fae7461f342ac677dd2dfa8d3f",
          "libSDL2.so":"e4d925087432cf6d39de146a7244f36252ed07ac04be80ded6c342be10aaa395"}
assert all(report["libraries"][name]["sha256"]==digest for name,digest in EXPECTED.items())
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def call(*cmd,**kwargs):
    print("+"," ".join(map(str,cmd)),flush=True)
    return subprocess.run([str(v) for v in cmd],check=True,**kwargs)
def capture(*cmd):
    return subprocess.check_output([str(v) for v in cmd],text=True,stderr=subprocess.STDOUT)
def archive_sha(p,expected):
    h=hashlib.sha256()
    with p.open("rb") as f:
        for chunk in iter(lambda:f.read(1024*1024),b""):h.update(chunk)
    if h.hexdigest()!=expected:raise ValueError("Unknown vendor archive identity")
for name,digest in EXPECTED.items():
    if sha(runtime/"arm64-v8a"/name)!=digest:raise ValueError(f"Unexpected {name}")
if report["renderer_sha256"]!="9f44a11c7aa04c706d2f46b1ea189a0d818efb378c333ed875bb8c0b26584e21" or report["title_banks"]!=0:
    raise ValueError("Wrong renderer/source scope")
archive_sha(a.archive,"fbf7add62fe37bc5041be3a0d8559f7db21a30fac099916b2c7695b98252e2ca")
# The exact SDL version's Java JNI layer, with no sample art or application code.
java=work/"java";java.mkdir()
prefix="vendor/SDL/android-project/app/src/main/java/"
with tarfile.open(a.archive,"r:xz") as tf:
    count=0
    for member in tf:
        if not member.name.startswith(prefix) or not member.name.endswith(".java") or not member.isfile():continue
        dest=java/member.name[len(prefix):]
        if ".." in dest.relative_to(java).parts:raise ValueError("Unsafe Java source path")
        dest.parent.mkdir(parents=True,exist_ok=True);dest.write_bytes(tf.extractfile(member).read());count+=1
    if count!=9:raise ValueError(f"Unexpected SDL Java source count {count}")
lic=work/"assets";lic.mkdir()
shutil.copyfile(a.fixture,lic/"nds038-sweep.nds")
# Preserve license notices in the APK and package the matching full source in
# the previous workflow artifact, rather than bundling any game assets here.
license_dir=lic/"licenses";license_dir.mkdir()
src=runtime/"source/vendor"
for path in (src/"SDL/LICENSE.txt",src/"ndsrecomp/LICENSE",src/"ndsrecomp/LICENSE-GPL",src/"ndsrecomp/LICENSE-MIT",
             src/"ndsrecomp/THIRD_PARTY_ATTRIBUTION.md",src/"recomp-ui/LICENSE"):
    if path.is_file():shutil.copyfile(path,license_dir/(path.parent.name+"-"+path.name))
for path in (src/"ndsrecomp/vendor/freebios").rglob("*"):
    if path.is_file() and re.search(r"(license|copying)",path.name,re.I):
        shutil.copyfile(path,license_dir/("freebios-"+path.name))
(license_dir/"SOURCE.txt").write_text("Exact runtime corresponding source and build report:\n"
    "https://github.com/finalfade1/battles-of-prince-of-persia-android/actions/runs/52368296210/artifacts/18080138590\n"
    "Independent test application source: integration branch tools/nds038-lab/\n")
# Build only the new tiny JNI bridge. Existing native libraries are copied byte-for-byte.
ndk=a.ndk/"toolchains/llvm/prebuilt/linux-x86_64/bin"
libdir=runtime/"arm64-v8a";bridge=work/"libnds_lab_bridge.so"
call(ndk/"aarch64-linux-android28-clang++","-std=c++17","-O2","-fPIC","-shared",
     "-fvisibility=hidden","-Wl,--no-undefined","-Wl,-z,max-page-size=16384",
     "-I"+str(src/"SDL/include"),root/"native/lab_bridge.cpp",str(libdir/"libnds_generic037.so"),
     str(libdir/"libSDL2.so"),"-static-libstdc++","-o",bridge)
hdr=capture(ndk/"llvm-readelf","-h",bridge);assert "AArch64" in hdr and "DYN" in hdr
ph=capture(ndk/"llvm-readelf","-lW",bridge);aligns=[int(x.split()[-1],16) for x in ph.splitlines() if x.strip().startswith("LOAD ")]
assert aligns and min(aligns)>=16384
dyn=capture(ndk/"llvm-readelf","-d",bridge)
assert "[libnds_generic037.so]" in dyn and "[libSDL2.so]" in dyn
syms=capture(ndk/"llvm-nm","-D","--defined-only",bridge)
assert all(x in syms for x in (" lab_main","Java_org_finalfade_nds038lab_RunActivity_nativePrepare","Java_org_finalfade_nds038lab_RunActivity_nativeCommand"))
# Android build tools only, no app dependencies or Gradle downloads.
sdk=a.sdk;platform=sdk/"platforms/android-35/android.jar";bt=sdk/"build-tools/35.0.0"
assert platform.is_file() and (bt/"aapt2").is_file()
classes=work/"classes";classes.mkdir();dex=work/"dex";dex.mkdir()
compiled=work/"resources.zip"
call(bt/"aapt2","compile","--dir",root/"res","-o",compiled)
base=work/"base.apk"
call(bt/"aapt2","link","-o",base,"-I",platform,"--manifest",root/"AndroidManifest.xml","-A",lic,compiled)
sources=sorted(java.rglob("*.java"))+sorted((root/"java").rglob("*.java"))
call("javac","-encoding","UTF-8","-source","8","-target","8","-classpath",platform,"-d",classes,*sources)
classfiles=sorted(classes.rglob("*.class"))
call(bt/"d8","--lib",platform,"--min-api","28","--output",dex,*classfiles)
with zipfile.ZipFile(base,"a",compression=zipfile.ZIP_STORED) as z:
    for d in sorted(dex.glob("classes*.dex")):z.write(d,d.name)
    for name in EXPECTED:z.write(libdir/name,"lib/arm64-v8a/"+name)
    z.write(bridge,"lib/arm64-v8a/"+bridge.name)
aligned=work/"aligned.apk"
call(bt/"zipalign","-P","16","-f","4",base,aligned)
# Unique test package; generated ephemeral key, not the existing app's key.
keystore=work/"test-key.jks"
call("keytool","-genkeypair","-keystore",keystore,"-storepass","android","-keypass","android",
    "-alias","nds038lab","-keyalg","RSA","-keysize","2048","-validity","10000","-dname","CN=NDS Runtime Lab 038 Test")
apk=out/"NDS_Runtime_Lab_038_v0.38.0.apk"
call(bt/"apksigner","sign","--ks",keystore,"--ks-pass","pass:android","--key-pass","pass:android",
    "--ks-key-alias","nds038lab","--out",apk,aligned)
call(bt/"apksigner","verify","--verbose","--print-certs",apk)
call(bt/"zipalign","-c","-P","16","4",apk)
badging=capture(bt/"aapt2","dump","badging",apk)
assert "package: name='org.finalfade.nds038lab'" in badging and "native-code: 'arm64-v8a'" in badging
with zipfile.ZipFile(apk) as z:
    assert z.testzip() is None
    for name,digest in EXPECTED.items():
        assert hashlib.sha256(z.read("lib/arm64-v8a/"+name)).hexdigest()==digest
    assert hashlib.sha256(z.read("assets/nds038-sweep.nds")).hexdigest()==sha(a.fixture)
    assert set(n for n in z.namelist() if n.startswith("lib/"))=={"lib/arm64-v8a/"+n for n in (*EXPECTED,bridge.name)}
    assert not any(n.endswith((".nds",".rom",".gba",".mp3",".ogg")) and n!="assets/nds038-sweep.nds" for n in z.namelist())
shutil.copyfile(a.host_report,out/"HOST-FIXTURE-REPORT.json")
summary={"apk":apk.name,"apk_sha256":sha(apk),"apk_bytes":apk.stat().st_size,"package":"org.finalfade.nds038lab",
         "version":"0.38.0","runtime_sha256":EXPECTED,"bridge_sha256":sha(bridge),
         "fixture_sha256":sha(a.fixture),"signed":True,"16k_aligned":True,
         "exact_android_runtime_reused":True,"physical_device_tested":False,
         "original_fixture_host_validation":json.loads(a.host_report.read_text()),"separate_test_package":True,
         "signing":"ephemeral test key"}
(out/"BUILD-REPORT.json").write_text(json.dumps(summary,indent=2)+"\n")
print(json.dumps(summary,indent=2),flush=True)
# Avoid uploading signing key, temporary files, or duplicate libraries.
shutil.rmtree(work)
