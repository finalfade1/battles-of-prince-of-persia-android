#!/usr/bin/env python3
"""Exercise only the original fixture on a host build of the same generic runtime source.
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
        client.settimeout(90)
        with client,client.makefile("rwb") as conn:
            def req(cmd,**kw):
                conn.write((json.dumps({"cmd":cmd,**kw})+"\n").encode());conn.flush()
                raw=conn.readline()
                if not raw:raise RuntimeError("Debug server closed")
                r=json.loads(raw)
                if "error" in r:raise RuntimeError(f"{cmd}: {r['error']}")
                return r
            def status():
                return struct.unpack("<5I",bytes.fromhex(req("read_mem",cpu=9,addr=0x02001000,len=20)["hex"]))
            def frame():
                r=req("framebuffer",engine="A");rgb=bytes.fromhex(r["rgb"])
                assert r["w"]==256 and r["h"]==192 and len(rgb)==256*192*3
                return hashlib.sha256(rgb).hexdigest(),len({rgb[i:i+3] for i in range(0,len(rgb),3)})
            assert req("ping")["pong"]
            assert req("run_cycles",arm9=14000000)["reached"]
            one=status(); pix1,c1=frame()
            print("fixture first state",one,"image colors",c1,flush=True)
            assert one[0]==0x4c414230 and one[4]==0x41554430 and one[1]>=5,one
            assert c1>=3,("No varied 3D output",c1)
            # Query audio ring bounds safely without requesting retained data.
            probe=req("audio_samples",start=2**32,count=0)
            produced=probe["produced"];oldest=probe["oldest"]
            pcm=req("audio_samples",start=max(oldest,produced-2048),count=min(2048,produced))
            samples=struct.unpack("<"+"h"*(len(bytes.fromhex(pcm["pcm_s16le"]))//2),bytes.fromhex(pcm["pcm_s16le"]))
            assert len(samples)>=512 and min(samples)<0<max(samples),("Missing alternating audio",len(samples),min(samples,default=0),max(samples,default=0))
            state=run/"slot.ndsstate"
            assert req("state_save",path=str(state.resolve()))["ok"] and state.stat().st_size>0
            assert req("run_cycles",arm9=100000000)["reached"]
            two=status();pix2,c2=frame()
            print("fixture advanced state",two,"image colors",c2,flush=True)
            assert two[1]>one[1]+30 and pix2!=pix1 and c2>=3,(one,two,c1,c2)
            assert req("state_load",path=str(state.resolve()))["ok"]
            restored=status()
            assert restored==one,(restored,one)
            assert req("run_cycles",arm9=20000000)["reached"]
            resumed=status()
            assert resumed[1]>restored[1],(resumed,restored)
            report={"host_fixture_gate":"PASS","scope":"same 037 generic source, host headless, original generated fixture only",
                "fixture_sha256":hashlib.sha256(fixture.read_bytes()).hexdigest(),"guest_frames_before":one[1],
                "guest_frames_advanced":two[1],"guest_frames_restored":restored[1],"guest_frames_after_restore":resumed[1],
                "first_frame_unique_rgb":c1,"advanced_frame_unique_rgb":c2,"framebuffer_hash_changed":True,
                "audio_samples_checked":len(samples),"pcm_min":min(samples),"pcm_max":max(samples),
                "state_file_size":state.stat().st_size,"exact_guest_counter_restore":True,"android_device_test":False}
            a.out.write_text(json.dumps(report,indent=2)+"\n");print(json.dumps(report,indent=2),flush=True)
    finally:
        proc.terminate()
        try:proc.wait(timeout=5)
        except subprocess.TimeoutExpired:proc.kill();proc.wait()
        print(log.read_text(errors="replace")[-3500:],flush=True)
