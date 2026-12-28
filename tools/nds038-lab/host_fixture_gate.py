#!/usr/bin/env python3
"""Check the original stress phase progression on a headless build of the exact 037 generic source.
No Android performance claims; no game content; no repeated renderer parity test.
"""
import argparse, hashlib, json, os, pathlib, shutil, socket, struct, subprocess, time
p=argparse.ArgumentParser();p.add_argument("--runtime",type=pathlib.Path,required=True);p.add_argument("--fixture",type=pathlib.Path,required=True);p.add_argument("--out",type=pathlib.Path,required=True);p.add_argument("--work",type=pathlib.Path,required=True);a=p.parse_args()
a.work.mkdir(parents=True,exist_ok=True)
source=a.work/"source";shutil.copytree(a.runtime/"source/vendor",source)
runner=source/"ndsrecomp/runner";cmake=runner/"CMakeLists.txt"
s=cmake.read_text()
start=s.index('if(NOT ANDROID)\n    message(FATAL_ERROR "This staged generic target is Android-only")')
end=s.index("if(NDS_FREEBIOS_ONLY)",start)
# Host-only build, exact same renderer/device sources and inert title hooks.
cmake.write_text(s[:start]+'set(NDS_BUILD_VARIANT "generic037-host-lab")\n'+s[end:])
b=a.work/"host"
def call(*cmd):
    print("+"," ".join(map(str,cmd)),flush=True);subprocess.run([str(x) for x in cmd],check=True)
call("cmake","-S",runner,"-B",b,"-G","Ninja","-DCMAKE_BUILD_TYPE=Release",
     "-DNDS_SDL_BACKEND=NONE","-DNDS_ENABLE_COMPUTE_RENDERER=OFF","-DNDS_ENABLE_PCAP_BACKEND=OFF",
     "-DNDS_BOOTSTRAP_FIRMWARE=ON","-DNDS_FREEBIOS_ONLY=ON","-DNDS_MOBILE_ROOT=",
     "-DNDS_MKDS_IMPLEMENTATION=LLE","-DNDS_MPH_MATH_IMPLEMENTATION=LLE",
     "-DNDS_TITLE_BANK_DIR=","-DNDS_TITLE_BANK_DIRS=","-DNDS_TITLE_ROM_SHA1=","-DNDS_TITLE_ROM_SHA1S=",
     "-DNDS_RECOMP_UI_ROOT="+str(source/"recomp-ui"))
call("cmake","--build",b,"--target","nds_runner","-j","4")
# Use precisely the fixture that will be packaged; sandbox the host run.
run=a.work/"test";run.mkdir();fixture=run/"fixture.nds";shutil.copyfile(a.fixture,fixture)
sock=socket.socket();sock.bind(("127.0.0.1",0));port=sock.getsockname()[1];sock.close()
env=os.environ.copy();env.update(NDS_DEEP_TRACE="0",NDS_HOSTPROF="off")
args=[str((b/"nds_runner").resolve()),"--serve","--port",str(port),"--rom",str(fixture.resolve()),
    "--freebios","--boot","direct","--generated-firmware","--no-save","--diagnostics","off",
    "--network","off","--local-wireless","off","--wfc","off","--no-coverage-manifest"]
log=run/"host.log"
with log.open("wb") as logf:
    proc=subprocess.Popen(args,cwd=run,env=env,stdout=logf,stderr=subprocess.STDOUT)
    try:
        for _ in range(100):
            if proc.poll() is not None:raise RuntimeError("Host runtime stopped before connection")
            try:client=socket.create_connection(("127.0.0.1",port),timeout=2);break
            except OSError:time.sleep(.1)
        else:raise RuntimeError("Host runtime startup timeout")
        client.settimeout(150)
        with client,client.makefile("rwb") as conn:
            def req(cmd,**kw):
                conn.write((json.dumps({"cmd":cmd,**kw})+"\n").encode());conn.flush()
                raw=conn.readline()
                if not raw:raise RuntimeError("Debug server closed")
                r=json.loads(raw)
                if "error" in r:raise RuntimeError(f"{cmd}: {r['error']}")
                return r
            def status():
                return struct.unpack("<9I",bytes.fromhex(req("read_mem",cpu=9,addr=0x02001000,len=36)["hex"]))
            def frame():
                r=req("framebuffer",engine="A");rgb=bytes.fromhex(r["rgb"])
                assert r["w"]==256 and r["h"]==192 and len(rgb)==256*192*3
                return hashlib.sha256(rgb).hexdigest(),len({rgb[i:i+3] for i in range(0,len(rgb),3)})
            assert req("ping")["pong"]
            frame_cycles=1120380
            points=[120,360,600,840,1080,1230,1290,1560,1800,1970]
            checks=[];hashes=set();previous=0;max_err=0
            for target in points:
                run=req("run_cycles",arm9=target*frame_cycles)
                assert run["reached"],run
                state=status()
                marker,guest_frames,triangles,phase,audio,iterations,checksum,executed,line=state
                actual_arm9=int(run["cycles"][0]);expected_frame=actual_arm9//frame_cycles
                err=abs(guest_frames-expected_frame);max_err=max(max_err,err)
                assert marker==0x4c414238 and audio==0x41554430,state
                assert guest_frames>previous and err<=2,(state,expected_frame)
                previous=guest_frames
                frame_index=guest_frames-1
                expected_phase=min(frame_index//240,7)
                assert triangles==48 and expected_phase==phase,state
                expected_iterations=(0,1000,2400,3200,6500,0,2400,0)[phase]
                if phase==5:expected_iterations=6500 if (frame_index%240)//60&1 else 1000
                assert iterations==expected_iterations,(state,expected_iterations)
                assert 0<=executed<=iterations and (iterations==0 or executed>0),state
                assert line<263,state
                pix,colors=frame();assert colors>=3
                hashes.add(pix)
                checks.append({"target_frame":target,"guest_frames":guest_frames,
                    "arm9_cycles":actual_arm9,"phase":phase,"iterations":iterations,
                    "executed_iterations":executed,"line_before_geometry":line,"checksum":checksum,"unique_rgb":colors,"guest_frame_error":err})
                print("stress checkpoint",checks[-1],flush=True)
            assert len(hashes)>1 and len({c["checksum"] for c in checks})>1
            # Require a genuinely increased executed CPU load, not merely
            # a nominal request that the deadline throttles into the same level.
            levels=[checks[i]["executed_iterations"] for i in range(5)]
            assert levels[0]==0 and all(a<b for a,b in zip(levels,levels[1:])),levels
            assert checks[6]["executed_iterations"]>checks[5]["executed_iterations"]
            probe=req("audio_samples",start=2**32,count=0)
            produced=probe["produced"];oldest=probe["oldest"]
            pcm=req("audio_samples",start=max(oldest,produced-2048),count=min(2048,produced))
            samples=struct.unpack("<"+"h"*(len(bytes.fromhex(pcm["pcm_s16le"]))//2),bytes.fromhex(pcm["pcm_s16le"]))
            assert len(samples)>=512 and min(samples)<0<max(samples)
            report={"host_fixture_gate":"PASS","scope":"same generic037 headless source; new independent guest load sweep. Host timing not device timing.",
                "fixture_sha256":hashlib.sha256(fixture.read_bytes()).hexdigest(),
                "all_phase_checks_passed":True,"max_guest_frame_error":max_err,
                "checkpoints":checks,"executed_levels":levels,"deadline_guard":True,"audio_samples_checked":len(samples),
                "pcm_min":min(samples),"pcm_max":max(samples),
                "changed_framebuffer":True,"android_device_test":False}
            a.out.write_text(json.dumps(report,indent=2)+"\n");print(json.dumps(report,indent=2),flush=True)
    finally:
        proc.terminate()
        try:proc.wait(timeout=5)
        except subprocess.TimeoutExpired:proc.kill();proc.wait()
        print(log.read_text(errors="replace")[-3500:],flush=True)
