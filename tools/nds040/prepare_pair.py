#!/usr/bin/env python3
"""Prepare a verified source-only matched pair for an existing generic NDS runner."""
import argparse, hashlib, json, os, pathlib, sys, shutil, tempfile
P=pathlib.Path
TOOLS=P(__file__).resolve().parents[1]
sys.path.insert(0,str(TOOLS))
from apply_nds_renderer_036 import integrate,EXPECTED,HEADER_HASHES
BASE_FRONT="3674c399d6fbb4329001325c4603069dcd7d35c49bcca55ee5cda879ceca51bb"
SOURCE="src/frontend.cpp"
RENDER="vendor/melonds/"
RENDERERS=(RENDER+"GPU3D_Soft.cpp",RENDER+"GPU3D_Soft.h")
EXTRA=tuple(RENDER+x for x in HEADER_HASHES)
MEASURE="src/nds040_measure.h"
IDENTITY="src/nds040_identity.h"
ALLOWED={SOURCE,MEASURE,IDENTITY,*RENDERERS,*EXTRA}
# Use existing phase timing values and audio counters. No new clocks per frame.
EDITS=(
('#include "mobile_audio.h"\n','#include "mobile_audio.h"\n#include "nds040_measure.h"\n'),
('    uint64_t mobile_audio_log_start = SDL_GetPerformanceCounter();\n',
'''    const bool ab040 = bpop_mobile_active() && nds040_enabled();
    Nds040Measure ab040_measure{};
    if (ab040) ab040_measure.begin(stderr, SDL_GetPerformanceCounter(), frequency, kAudioFrequency,
        audio_queue.underruns.load(std::memory_order_relaxed),
        audio_queue.extended_frames.load(std::memory_order_relaxed), SDL_GetCurrentAudioDriver());
    uint64_t mobile_audio_log_start = SDL_GetPerformanceCounter();
'''),
('        phase_present_ticks += SDL_GetPerformanceCounter() - phase1;\n',
'''        const uint64_t frame_present_ticks = SDL_GetPerformanceCounter() - phase1;
        phase_present_ticks += frame_present_ticks;
'''),
('        if (bpop_mobile_active() && counter - mobile_audio_log_start >= frequency * 5u) {\n',
'''        if (ab040) ab040_measure.observe(stderr, counter, shown_frames, frame_emu_ticks, frame_present_ticks,
            frame_drain_ticks, skip_mobile_present, audio_started, mobile_audio_recovering, turbo_active,
            static_cast<bool>(audio), queued, mobile_audio.steady_frames(),
            audio_queue.callback_frames.load(std::memory_order_relaxed), current_underruns,
            audio_queue.extended_frames.load(std::memory_order_relaxed),
            synthetic_presents, nds_perf_governor_history_total());
        if (bpop_mobile_active() && counter - mobile_audio_log_start >= frequency * 5u) {
'''),
('''    const uint64_t audio_underruns =
        audio_queue.underruns.load(std::memory_order_relaxed);
''',
'''    const uint64_t audio_underruns =
        audio_queue.underruns.load(std::memory_order_relaxed);
#if defined(NDS_MOBILE_FRONTEND)
    if (ab040) ab040_measure.end(stderr, shown_frames, audio_underruns,
        audio_queue.extended_frames.load(std::memory_order_relaxed));
#endif
'''))
def sha(b):return hashlib.sha256(b).hexdigest()
def check(root,rel):
    p=root/rel
    if root.resolve()!=root or p.parent.resolve()!=p.parent or p.is_symlink():
        raise ValueError(f"Unsafe path {rel}")
    if p.exists() and not p.is_file():raise ValueError(f"Not a regular file {rel}")
    return p
def inventory(root):
    return {str(p.relative_to(root)):sha(p.read_bytes()) for p in root.rglob("*") if p.is_file()}
def baseline(root):
    old={r:check(root,r).read_bytes() if check(root,r).is_file() else None for r in sorted(ALLOWED)}
    if sha(old[SOURCE] or b"")!=BASE_FRONT:raise ValueError("Not the pinned uninstrumented 026 generic mobile frontend")
    if tuple(sha(old[r] or b"") for r in RENDERERS)!=EXPECTED[0]:raise ValueError("Not pristine 026 renderer")
    if any(old[r] is not None for r in (*EXTRA,MEASURE,IDENTITY)):raise ValueError("Unexpected preexisting instrumentation/renderer helper")
    return old
def write(path,data):
    path.parent.mkdir(parents=True,exist_ok=True)
    path.write_bytes(data)
def instrument(b):
    s=b.decode()
    for a,c in EDITS:
        if s.count(a)!=1:raise ValueError("Incompatible frontend anchor")
        s=s.replace(a,c,1)
    return s.encode()
def prepare(root,out,native):
    root=root.resolve(strict=True);old=baseline(root)
    if out.exists():raise ValueError("Output must be fresh")
    measure=(P(__file__).parent/"nds040_measure.h").read_bytes()
    changed=instrument(old[SOURCE])
    pair=sha((BASE_FRONT+EXPECTED[0][0]+EXPECTED[-1][0]+sha(changed)+sha(measure)).encode())
    with tempfile.TemporaryDirectory(prefix="nds040-pair-",dir=out.parent) as tmp:
        stage=P(tmp)
        for variant in ("control","candidate"):
            dest=stage/variant
            for r in RENDERERS:write(dest/r,old[r])
            if variant=="candidate":
                integrate(dest.resolve(),native.resolve());integrate(dest.resolve(),native.resolve(),check=True)
            write(dest/SOURCE,changed);write(dest/MEASURE,measure)
            renderer=EXPECTED[0 if variant=="control" else -1][0]
            write(dest/IDENTITY,(f'#pragma once\n#define NDS040_VARIANT "{variant}"\n#define NDS040_PAIR "{pair}"\n#define NDS040_RENDERER "{renderer}"\n').encode())
        a,b=(inventory(stage/v) for v in ("control","candidate"))
        diff={p for p in a.keys()|b.keys() if a.get(p)!=b.get(p)}
        if diff!=set(RENDERERS+EXTRA+(IDENTITY,)):raise ValueError("Source pair differs beyond renderer and label")
        doc={"schema":1,"pair":pair,"input":{p:sha(v) if v is not None else None for p,v in old.items()},
             "control":a,"candidate":b,"only_differences":sorted(diff),"frontend_identical":True,"measurement_identical":True}
        (stage/"PAIR.json").write_text(json.dumps(doc,indent=2)+"\n")
        shutil.copytree(stage,out)
    return doc
def apply(root,pair_dir,variant):
    root=root.resolve(strict=True);baseline(root)
    pair_dir=pair_dir.resolve(strict=True);doc=json.loads((pair_dir/"PAIR.json").read_text())
    content=pair_dir/variant;inv=inventory(content)
    expected=set((SOURCE,MEASURE,IDENTITY,*RENDERERS)+(EXTRA if variant=="candidate" else ()))
    if set(inv)!=expected or inv!=doc[variant]:raise ValueError("Invalid overlay file inventory")
    # Recompute the known transform; a modified overlay is not accepted merely
    # because its manifest was also changed.
    with tempfile.TemporaryDirectory() as tmp:
        verified=P(tmp)/"verified"
        fresh=prepare(root,verified,TOOLS.parent/"native")
        if fresh!=doc or inventory(verified/variant)!=inv:raise ValueError("Overlay does not match reproducible pair")
    snapshots={r:check(root,r).read_bytes() if check(root,r).exists() else None for r in inv}
    done=[]
    try:
        for r in sorted(inv):
            dst=check(root,r);dst.parent.mkdir(parents=True,exist_ok=True)
            payload=(content/r).read_bytes()
            if snapshots[r]==payload:continue
            mode=dst.stat().st_mode&0o777 if dst.exists() else 0o644
            fd,tmp=tempfile.mkstemp(prefix=dst.name+".",dir=dst.parent)
            try:
                with os.fdopen(fd,"wb") as f:f.write(payload)
                os.chmod(tmp,mode)
                os.replace(tmp,dst);done.append(r)
            finally:
                if os.path.exists(tmp):os.unlink(tmp)
        if any(sha(check(root,r).read_bytes())!=inv[r] for r in inv):raise IOError("Readback mismatch")
    except BaseException:
        for r in reversed(done):
            p=check(root,r);old=snapshots[r]
            if old is None:p.unlink(missing_ok=True)
            else:write(p,old)
        raise
    return {"applied":variant,"pair":doc["pair"],"written":sorted(done)}
if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__);sub=p.add_subparsers(dest="cmd",required=True)
    make=sub.add_parser("prepare");make.add_argument("--runner-root",type=P,required=True);make.add_argument("--out",type=P,required=True)
    make.add_argument("--native-root",type=P,default=TOOLS.parent/"native")
    run=sub.add_parser("apply");run.add_argument("--runner-root",type=P,required=True);run.add_argument("--pair-dir",type=P,required=True);run.add_argument("--variant",choices=["control","candidate"],required=True)
    a=p.parse_args()
    result=prepare(a.runner_root,a.out.resolve(),a.native_root) if a.cmd=="prepare" else apply(a.runner_root,a.pair_dir,a.variant)
    print(json.dumps(result,indent=2))
