#!/usr/bin/env python3
"""Run matched, full generic host runtime A/B on independent fill-rate work.
No existing game/app, title banks, original launcher, firmware dump, or game content.
"""
import argparse,hashlib,json,math,os,pathlib,re,shutil,socket,statistics,struct,subprocess,sys,time
P=pathlib.Path
D=P(__file__).resolve().parent;ROOT=D.parents[1]
sys.path.insert(0,str(ROOT/"tools"))
from build_nds_generic_runtime_036 import extract,STUB,OLD_ANDROID
sys.path.insert(0,str(ROOT/"tools/nds040"))
from prepare_pair import prepare,apply,inventory
from compare import parse,pct
PAIR="8a96284eb403f38d9bb07a21c6db609aa1a930b26443ec8bb0bf648849213c39"
CAP=960
CYCLE=1120380
NATIVE_HASHES=json.loads('''{"mobile_audio.h":"af94784bafeee65adc72df32e6aac5477db26ffae754291b1a20fadc9eb7f7d4","mobile_color.h":"207c9f84297e443f6a9ec7da6cfd19d297729fda486c63f121c3265aa8db3609","mobile_frontend.h":"7284c17f509e32457c71c2ec02bc57334f1a10ff6e756637673618d360b12de6","mobile_quicksave.h":"bffd5acdcff113f5e1f2a0d06aea8bf866d4d888c8606ec2788592f368527308","mobile_stretch.h":"522b3e5f2baf0456693527ff49a338ac77d9e1211eef4fc6058b40c1ac449fc1"}''')
def check(b,msg):
    if not b:raise RuntimeError(msg)
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def call(*args,**kw):
    print("+"," ".join(map(str,args)),flush=True)
    subprocess.run(list(map(str,args)),check=True,**kw)
def build(archive,work,overlay=None):
    source=work/"framework";extract(archive,source)
    vendor=source/"vendor";r=vendor/"ndsrecomp/runner"
    # Only generic mobile policy edits from stable 026; the original mobile
    # frontend implementation is never extracted or compiled.
    for n,h in NATIVE_HASHES.items():
        check(sha(ROOT/"native"/n)==h,"Unexpected stable mobile header "+n)
    for i in ("013","023","026"):
        with (ROOT/"patches"/f"mobile-{i}.patch").open("rb") as stream:
            call("patch","--batch","--forward","--fuzz=0","-p2","-d",r,stdin=stream)
    (r/"src/title_patches.cpp").write_text(STUB)
    cmake=r/"CMakeLists.txt";txt=cmake.read_text()
    check(txt.count(OLD_ANDROID)==1 and txt.count("find_package(Python3 COMPONENTS Interpreter QUIET)")==1,"CMake anchors")
    txt=txt.replace(OLD_ANDROID,'''if(ANDROID OR NOT NDS_FREEBIOS_ONLY OR NOT NDS_BOOTSTRAP_FIRMWARE
       OR NDS_TITLE_BANK_DIR OR NDS_TITLE_BANK_DIRS OR NDS_TITLE_ROM_SHA1
       OR NDS_TITLE_ROM_SHA1S OR NDS_TITLE_VERSION OR NDS_SM64DS_BANK_DIR
       OR NOT NDS_SDL_BACKEND STREQUAL "SDL2" OR NDS_ENABLE_COMPUTE_RENDERER
       OR NDS_ENABLE_PCAP_BACKEND OR NOT NDS_MPH_MATH_IMPLEMENTATION STREQUAL "LLE"
       OR NOT NDS_MKDS_IMPLEMENTATION STREQUAL "LLE")
    message(FATAL_ERROR "041 is a generic host-only independent test")
endif()
set(NDS_BUILD_VARIANT "generic041-host")
''').split("find_package(Python3 COMPONENTS Interpreter QUIET)")[0]
    cmake.write_text(txt)
    doc=prepare(r,work/"pair",ROOT/"native");check(doc["pair"]==PAIR,"Changed 040 pair")
    mobile=work/"mobile";mobile.mkdir()
    for n in NATIVE_HASHES:shutil.copy2(ROOT/"native"/n,mobile/n)
    for n in ("mobile_frontend.cpp","mobile_layout.cpp"):shutil.copy2(D/n,mobile/n)
    # Build one shared SDL2 from the archived generic code; same driver for both.
    sdl=work/"sdl-install"
    call("cmake","-S",vendor/"SDL","-B",work/"sdl-build","-G","Ninja","-DCMAKE_BUILD_TYPE=Release",
         "-DSDL_SHARED=ON","-DSDL_STATIC=OFF","-DSDL_TEST=OFF","-DSDL_TESTS=OFF",
         "-DSDL_X11=OFF","-DSDL_WAYLAND=OFF","-DSDL_KMSDRM=OFF","-DSDL_OPENGL=OFF","-DSDL_OPENGLES=OFF",
         "-DSDL_DUMMYAUDIO=ON","-DSDL_DUMMYVIDEO=ON","-DCMAKE_INSTALL_PREFIX="+str(sdl))
    call("cmake","--build",work/"sdl-build","--target","install","-j","4")
    conf=list(sdl.rglob("SDL2Config.cmake"))+list(sdl.rglob("sdl2-config.cmake"))
    check(len(conf)==1,"SDL2 config resolution")
    shared=[x for x in sdl.rglob("libSDL2*.so*") if x.is_file() and not x.is_symlink()]
    check(len(shared)==1,"SDL2 shared library resolution: "+str(shared))
    runner_sources={};binaries={};source_flags={}
    for variant in ("control","candidate"):
        dest=work/variant;shutil.copytree(r,dest)
        # Preserve vendor relative paths in cmake by putting each runner in
        # its own complete generic framework tree (never original game sources).
        target=work/(variant+"-framework");shutil.copytree(vendor/"ndsrecomp",target/"ndsrecomp")
        actual=target/"ndsrecomp/runner"
        shutil.rmtree(actual);shutil.move(str(dest),actual)
        apply(actual,work/"pair",variant)
        if overlay is not None: overlay(actual,variant)
        runner_sources[variant]=inventory(target/"ndsrecomp")
        b=work/(variant+"-build")
        opts=["-DSDL2_DIR="+str(conf[0].parent),"-DNDS_SDL_BACKEND=SDL2","-DNDS_ENABLE_COMPUTE_RENDERER=OFF",
              "-DNDS_ENABLE_PCAP_BACKEND=OFF","-DNDS_BOOTSTRAP_FIRMWARE=ON","-DNDS_FREEBIOS_ONLY=ON",
              "-DNDS_RECOMP_UI_ROOT="+str(vendor/"recomp-ui"),"-DNDS_MOBILE_ROOT="+str(mobile),
              "-DNDS_TITLE_BANK_DIR=","-DNDS_TITLE_BANK_DIRS=","-DNDS_TITLE_ROM_SHA1=","-DNDS_TITLE_ROM_SHA1S=",
              "-DNDS_TITLE_VERSION=","-DNDS_SM64DS_BANK_DIR=","-DNDS_MKDS_IMPLEMENTATION=LLE","-DNDS_MPH_MATH_IMPLEMENTATION=LLE",
              "-DCMAKE_EXPORT_COMPILE_COMMANDS=ON"]
        call("cmake","-S",actual,"-B",b,"-G","Ninja","-DCMAKE_BUILD_TYPE=Release",*opts)
        registry=(b/"title_bank_registry.cpp").read_text()
        check("g_dispatch_" not in registry and "return false;" in registry,"Unexpected generated title registry")
        commands=json.loads((b/"compile_commands.json").read_text());normalized={}
        for item in commands:
            file=P(item["file"])
            if "generated" in file.parts:
                check(file.name in {"freebios_arm7.c","freebios_arm7_dispatch.c","freebios_arm9.c","freebios_arm9_dispatch.c"},"Unexpected generated input")
            check(file.name not in ("hle_mkds.cpp","hle_mph_math.cpp","android_entry.cpp"),"Unexpected title input")
            key=str(file).replace(str(target),"<source>").replace(str(b),"<build>")
            normalized[key]=item["command"].replace(str(target),"<source>").replace(str(b),"<build>")
        source_flags[variant]=normalized
        call("cmake","--build",b,"--target","nds_runner","-j","4")
        binaries[variant]=b/"nds_runner";check(binaries[variant].is_file(),"Missing linked host runner")
        check(inventory(target/"ndsrecomp")==runner_sources[variant],"Source mutated by build")
    left,right=runner_sources["control"],runner_sources["candidate"]
    diff={k for k in left.keys()|right.keys() if left.get(k)!=right.get(k)}
    check(diff=={"runner/"+i for i in doc["only_differences"]},"Unexpected source differences")
    check(source_flags["control"]==source_flags["candidate"],"Compiler invocation mismatch")
    report={"pair":PAIR,"source_differences":sorted(diff),"compiler_commands_identical":True,
            "generic_host_binaries":{v:sha(p) for v,p in binaries.items()},"sdl_sha256":sha(shared[0]),"title_banks":0}
    return binaries,shared[0].parent,report
def common_args(binary,fixture):
    return [str(binary), "--rom",str(fixture),"--freebios","--boot","direct","--generated-firmware","--identity-mac","02:00:00:36:00:01",
            "--no-save","--network","off","--local-wireless","off","--wfc","off","--no-coverage-manifest","--diagnostics","off"]
def env(sdl_dir):
    e=os.environ.copy();e.update(SDL_VIDEODRIVER="dummy",SDL_AUDIODRIVER="dummy",SDL_RENDER_DRIVER="software",
        LD_LIBRARY_PATH=str(sdl_dir),NDS_HOSTPROF="off",NDS_DEEP_TRACE="0")
    return e
def correctness(binary,fixture,folder,sdl_dir):
    folder.mkdir()
    s=socket.socket();s.bind(("127.0.0.1",0));port=s.getsockname()[1];s.close()
    with (folder/"debug.log").open("wb") as log:
        proc=subprocess.Popen(common_args(binary,fixture)+["--serve","--port",str(port)],cwd=folder,env=env(sdl_dir),stdout=log,stderr=subprocess.STDOUT)
        try:
            for _ in range(150):
                check(proc.poll() is None,"Debug runtime exited")
                try:client=socket.create_connection(("127.0.0.1",port),timeout=2);break
                except OSError:time.sleep(.1)
            else:raise RuntimeError("Debug runtime timeout")
            client.settimeout(120)
            with client,client.makefile("rwb") as conn:
                def req(cmd,**kw):
                    conn.write((json.dumps({"cmd":cmd,**kw})+"\n").encode());conn.flush()
                    line=conn.readline();check(line,"Debug connection closed")
                    result=json.loads(line);check("error" not in result,f"{cmd}: {result.get('error')}");return result
                checks=[]
                for point in (120,360,600,840,950):
                    r=req("run_cycles",arm9=point*CYCLE);check(r["reached"],"Guest deadline not reached")
                    st=struct.unpack("<10I",bytes.fromhex(req("read_mem",cpu=9,addr=0x02001000,len=40)["hex"]))
                    marker,frames,triangles,phase,audio,it,checksum,executed,line,radius=st
                    check(marker==0x4c414239 and audio==0x41554430 and triangles==48,"Guest fixture status mismatch")
                    check(abs(frames-int(r["cycles"][0])//CYCLE)<=2 and frames>=point-2,"Guest phase misaligned")
                    expect=0 if frames-1<240 else 1 if frames-1<720 else 2
                    check(phase==expect and it==2400 and radius==(3700 if phase==1 else 770) and 0<executed<=it and line<263,"Unexpected fixture work")
                    digests={}
                    for e in ("A","B"):
                        f=req("framebuffer",engine=e);rgb=bytes.fromhex(f["rgb"])
                        check(f["w"]==256 and f["h"]==192 and len(rgb)==256*192*3,"Invalid framebuffer")
                        digests[e]=hashlib.sha256(rgb).hexdigest()
                        if e=="A":check(len(set(rgb[i:i+3] for i in range(0,len(rgb),3)))>=3,"Unrendered fixture")
                    probe=req("audio_samples",start=2**32,count=0);n=min(2048,probe["produced"]-probe["oldest"])
                    check(n>=512,"Insufficient PCM")
                    pcm=bytes.fromhex(req("audio_samples",start=probe["produced"]-n,count=n)["pcm_s16le"])
                    values=struct.unpack("<"+"h"*(len(pcm)//2),pcm)
                    check(min(values)<0<max(values),"Non-varying PCM")
                    checks.append({"point":point,"state":list(st),"cycles":r["cycles"],"pixels":digests,
                                   "pcm_sha256":hashlib.sha256(pcm).hexdigest(),"pcm_frames":n})
                    print("checkpoint",json.dumps(checks[-1]),flush=True)
                return checks
        except Exception:
            print((folder/"debug.log").read_text(errors="replace")[-3500:],flush=True);raise
        finally:
            proc.terminate()
            try:proc.wait(timeout=5)
            except subprocess.TimeoutExpired:proc.kill();proc.wait()
def interactive(binary,fixture,folder,sdl_dir,enabled=True):
    folder.mkdir()
    e=env(sdl_dir);e.update(NDS_AB040="1" if enabled else "0",NDS_FRONTEND_MAX_FRAMES=str(CAP),
                            NDS_FRONTEND_STATS="1")
    e.pop("NDS_FRONTEND_REQUIRE_AUDIO",None)
    args=common_args(binary,fixture)+["--interactive","--screen-layout","stacked","--fullscreen","off",
        "--adaptive-widescreen","none","--internal-resolution","1","--supersampling","1","--texture-upscale","1",
        "--antialiasing","0","--frame-interpolation","off","--performance-governor","off"]
    log=folder/"runtime.log"
    try:
        with log.open("wb") as f:call(*args,cwd=folder,env=e,stdout=f,stderr=subprocess.STDOUT,timeout=180)
    except Exception:
        print(log.read_text(errors="replace")[-3500:],flush=True);raise
    text=log.read_text(errors="replace")
    m=re.search(r"\[sdl\] soak: frames=(\d+) seconds=([\d.]+) fps=([\d.]+) audio_started=(\d+) queue_errors=(\d+) underruns=(\d+).*?frame_fnv=\(([^)]+)\)",text)
    check(m and int(m[1])==CAP and int(m[4])==1 and int(m[5])==0,"Incomplete SDL run or audio error: "+str(log))
    result={"frames":int(m[1]),"seconds":float(m[2]),"fps":float(m[3]),"underruns":int(m[6]),"frame_fnv":m[7]}
    if not enabled:
        check("[nds040-window]" not in text and "[nds040-session]" not in text,"Disabled observer emitted samples")
        return result
    h,w,tail=parse(log);check(h["pair"]==PAIR and h["driver"]=="dummy" and tail["frames"]==CAP,"Unexpected session")
    check(tail["underruns"]==result["underruns"],"Audio accounting mismatch")
    check(w[-1]["synthetic1"]==0 and w[-1]["governor1"]==0,"Unexpected policy changes")
    cb={x["quantum"] for x in w};check(len(cb)==1 and min(cb)>0,"Callback quantum changed")
    samples=[s for row in w for s in row["samples"]]
    check(len(samples)==CAP and not any(s[4]&8 for s in samples) and all(s[4]&16 for s in samples),"Unexpected turbo/audio loss")
    result["callback_frames"]=next(iter(cb))
    result["extended_frames"]=tail["extended"]-int(h["extended"])
    result["skipped_draws"]=sum(bool(s[4]&1) for s in samples)
    result["session_tail_underruns"]=tail["tail_underruns"]
    # Compare identical frame-index ranges rather than approximate timer windows.
    # Avoid phase boundaries and startup/stop. Real per-frame percentiles.
    result["phases"]={}
    for name,start,stop in (("light",90,210),("heavy",270,690),("recovery",750,930)):
        q=samples[start-1:stop];core=[s[0] for s in q];total=[s[0]+s[1] for s in q];gap=[s[3] for s in q]
        result["phases"][name]={"frames":len(q),"core_median_ms":statistics.median(core)/1000,"core_p95_ms":pct(core,.95),
          "core_p99_ms":pct(core,.99),"core_present_p99_ms":pct(total,.99),"interval_p95_ms":pct(gap,.95),
          "interval_p99_ms":pct(gap,.99),"over50_gaps":sum(x>50000 for x in gap),"over100_gaps":sum(x>100000 for x in gap)}
    return result
def main():
    a=argparse.ArgumentParser(description=__doc__);a.add_argument("--archive",type=P,required=True);a.add_argument("--fixture",type=P,required=True)
    a.add_argument("--work",type=P,required=True);a.add_argument("--report",type=P,required=True);a=a.parse_args()
    work=a.work.resolve();work.mkdir(parents=True,exist_ok=False);report=a.report.resolve();report.mkdir(parents=True,exist_ok=False)
    fixture=a.fixture.resolve(strict=True);check(fixture.read_bytes()[:16]==b"NDS041 FILL Z041" and fixture.stat().st_size==131072,"Unrecognized independent fixture")
    binaries,sdl,built=build(a.archive.resolve(),work)
    gates={v:correctness(bin,fixture,work/(v+"-correctness"),sdl) for v,bin in binaries.items()}
    check(gates["control"]==gates["candidate"],"Guest status/framebuffer/PCM mismatch")
    (report/"CORRECTNESS.json").write_text(json.dumps(gates,indent=2)+"\n")
    (report/"BUILD.json").write_text(json.dumps(built,indent=2)+"\n")
    # Keep all trial data; no capture is selectively dropped.
    disabled={v:interactive(bin,fixture,work/(v+"-disabled"),sdl,False) for v,bin in binaries.items()}
    trials=[]
    for i,order in enumerate((("control","candidate"),("candidate","control"),("control","candidate")),1):
        row={}
        for v in order:
            row[v]=interactive(binaries[v],fixture,work/f"pair{i}-{v}",sdl)
            check(row[v]["frame_fnv"]==disabled[v]["frame_fnv"],"Final framebuffer changed with observer")
        check(row["control"]["frame_fnv"]==row["candidate"]["frame_fnv"],"SDL final framebuffer mismatch")
        check(row["control"]["callback_frames"]==row["candidate"]["callback_frames"],"Callback quantum differs")
        c,d=row["control"],row["candidate"]
        cp,dp=c["phases"]["heavy"],d["phases"]["heavy"]
        row["checks"]={"heavy_core_p95_improves_5pct":dp["core_p95_ms"]<=cp["core_p95_ms"]*.95,
          "heavy_core_present_p99_no_regression":dp["core_present_p99_ms"]<=cp["core_present_p99_ms"]+.5,
          "heavy_cadence_p99_no_regression":dp["interval_p99_ms"]<=cp["interval_p99_ms"]+1,
          "heavy_long_gaps_no_regression":dp["over50_gaps"]<=cp["over50_gaps"] and dp["over100_gaps"]<=cp["over100_gaps"],
          "audio_shortages_no_regression":d["underruns"]<=c["underruns"],
          "audio_extension_no_regression":d["extended_frames"]<=c["extended_frames"],
          "skip_no_regression":d["skipped_draws"]<=c["skipped_draws"],
          "full_run_fps_no_regression":d["fps"]>=c["fps"]-.5}
        row["heavy_p95_change_pct"]=(dp["core_p95_ms"]/cp["core_p95_ms"]-1)*100
        trials.append(row);print("trial",i,json.dumps(row),flush=True)
        (report/"COMPLETED-TRIALS.json").write_text(json.dumps(trials,indent=2)+"\n")
        for v in order:shutil.copy2(work/f"pair{i}-{v}"/"runtime.log",report/f"pair{i}-{v}.log")
    outcome={"stage":"041","scope":"Fully linked generic host runtime, SDL dummy audio/video; independent opaque fill-rate fixture. Not Android gameplay.",
             "build":built,"fixture_sha256":sha(fixture),"guest_correctness":{"pass":True,"checkpoints":gates["control"]},
             "observer_disabled_reference":disabled,"pairs":trials,
             "median_heavy_core_p95_change_pct":statistics.median(t["heavy_p95_change_pct"] for t in trials),
             "decision":"HOST_SCREEN_PROMISING" if all(all(t["checks"].values()) for t in trials) else "HOLD",
             "device_tested":False,"game_or_apk_built":False}
    (report/"MATCHED-REPORT.json").write_text(json.dumps(outcome,indent=2)+"\n")
    shutil.copy2(work/"pair/PAIR.json",report/"PAIR.json")
    for p in work.glob("pair*-*/runtime.log"):shutil.copy2(p,report/(p.parent.name+".log"))
    for p in work.glob("*-disabled/runtime.log"):shutil.copy2(p,report/(p.parent.name+".log"))
    print("RESULT:",outcome["decision"],"median heavy p95 change",outcome["median_heavy_core_p95_change_pct"],flush=True)
if __name__=="__main__":main()
