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
EXPECTED={"libnds_generic036.so":"685acf1e7e64b1e296021d2d34e6962108006657bb2b001f41d103f8ad2df6a6",
          "libSDL2.so":"00950d68dd9ac8ea5b52a45b13f999eef0214770552873cce2fad0245c4fad3a"}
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
report=json.loads((runtime/"BUILD-REPORT.json").read_text())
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
shutil.copyfile(a.fixture,lic/"nds036-fixture.nds")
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
    "https://github.com/finalfade1/battles-of-prince-of-persia-android/actions/runs/52221366439/artifacts/18019603506\n"
    "Independent test application source: integration branch tools/nds036-lab/\n")
# Build only the new tiny JNI bridge. Existing native libraries are copied byte-for-byte.
ndk=a.ndk/"toolchains/llvm/prebuilt/linux-x86_64/bin"
libdir=runtime/"arm64-v8a";bridge=work/"libnds_lab_bridge.so"
call(ndk/"aarch64-linux-android28-clang++","-std=c++17","-O2","-fPIC","-shared",
     "-fvisibility=hidden","-Wl,--no-undefined","-Wl,-z,max-page-size=16384",
     "-I"+str(src/"SDL/include"),root/"native/lab_bridge.cpp",str(libdir/"libnds_generic036.so"),
     str(libdir/"libSDL2.so"),"-static-libstdc++","-o",bridge)
hdr=capture(ndk/"llvm-readelf","-h",bridge);assert "AArch64" in hdr and "DYN" in hdr
ph=capture(ndk/"llvm-readelf","-lW",bridge);aligns=[int(x.split()[-1],16) for x in ph.splitlines() if x.strip().startswith("LOAD ")]
assert aligns and min(aligns)>=16384
dyn=capture(ndk/"llvm-readelf","-d",bridge)
assert "[libnds_generic036.so]" in dyn and "[libSDL2.so]" in dyn
syms=capture(ndk/"llvm-nm","-D","--defined-only",bridge)
assert all(x in syms for x in (" lab_main","Java_org_finalfade_nds036lab_RunActivity_nativePrepare","Java_org_finalfade_nds036lab_RunActivity_nativeCommand"))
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
    "-alias","nds036lab","-keyalg","RSA","-keysize","2048","-validity","10000","-dname","CN=NDS Runtime Lab 036 Test")
apk=out/"NDS_Runtime_Lab_036_v0.36.1.apk"
call(bt/"apksigner","sign","--ks",keystore,"--ks-pass","pass:android","--key-pass","pass:android",
    "--ks-key-alias","nds036lab","--out",apk,aligned)
call(bt/"apksigner","verify","--verbose","--print-certs",apk)
call(bt/"zipalign","-c","-P","16","4",apk)
badging=capture(bt/"aapt2","dump","badging",apk)
assert "package: name='org.finalfade.nds036lab'" in badging and "native-code: 'arm64-v8a'" in badging
with zipfile.ZipFile(apk) as z:
    assert z.testzip() is None
    for name,digest in EXPECTED.items():
        assert hashlib.sha256(z.read("lib/arm64-v8a/"+name)).hexdigest()==digest
    assert hashlib.sha256(z.read("assets/nds036-fixture.nds")).hexdigest()==sha(a.fixture)
    assert set(n for n in z.namelist() if n.startswith("lib/"))=={"lib/arm64-v8a/"+n for n in (*EXPECTED,bridge.name)}
    assert not any(n.endswith((".nds",".rom",".gba",".mp3",".ogg")) and n!="assets/nds036-fixture.nds" for n in z.namelist())
shutil.copyfile(a.host_report,out/"HOST-FIXTURE-REPORT.json")
summary={"apk":apk.name,"apk_sha256":sha(apk),"apk_bytes":apk.stat().st_size,"package":"org.finalfade.nds036lab",
         "version":"0.36.1","runtime_sha256":EXPECTED,"bridge_sha256":sha(bridge),
         "fixture_sha256":sha(a.fixture),"signed":True,"16k_aligned":True,
         "exact_android_runtime_reused":True,"physical_device_tested":False,
         "original_fixture_host_validation":json.loads(a.host_report.read_text()),"separate_test_package":True,
         "signing":"ephemeral test key"}
(out/"BUILD-REPORT.json").write_text(json.dumps(summary,indent=2)+"\n")
print(json.dumps(summary,indent=2),flush=True)
# Avoid uploading signing key, temporary files, or duplicate libraries.
shutil.rmtree(work)
