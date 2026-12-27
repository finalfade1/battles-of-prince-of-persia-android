#!/usr/bin/env python3
"""Integration tests against the known generic vendor renderer source only."""
import argparse
import hashlib
from pathlib import Path
import shutil
import tempfile
from unittest.mock import patch
import apply_nds_renderer_036 as m
from renderer036.common import SCHEDULE_EDITS, apply_edit
from renderer036 import raster,sync,opaque
p=argparse.ArgumentParser(description=__doc__)
p.add_argument("--runner-root",type=Path,required=True)
a=p.parse_args()
root=Path(__file__).resolve().parents[1]
source=a.runner_root/"vendor"/"melonds"
c,h=(source/n for n in m.RENDERER_FILES)
c,h=c.read_text(),h.read_text()
states=[(c,h)]
for i,(x,y) in enumerate(SCHEDULE_EDITS):c=apply_edit(c,x,y,f"027 schedule {i}")
states.append((c,h))
c,h=raster.transform_cpp(c),raster.transform_header(h);states.append((c,h))
c,h=sync.transform_cpp(c),sync.transform_header(h);states.append((c,h))
c=opaque.transform_cpp(c);states.append((c,h))
def fixture(path,state):
    v=path/"vendor"/"melonds";v.mkdir(parents=True)
    for name,data in zip(m.RENDERER_FILES,state):(v/name).write_text(data)
    # Marker stand-ins; integration must never touch unrelated paths.
    (path/"src").mkdir()
    for name in ("frontend.cpp","mobile_audio.h","save.txt"):
        (path/"src"/name).write_bytes(b"untouched "+name.encode())
    return v
def files(root):return {str(x.relative_to(root)):x.read_bytes() for x in root.rglob("*") if x.is_file()}
for idx,state in enumerate(states):
    with tempfile.TemporaryDirectory() as tmp:
        target=Path(tmp);v=fixture(target,state)
        original=files(target)
        r=m.integrate(target,root/"native",dry_run=True)
        assert r["input_renderer"]==m.STAGES[idx] and not r["files_written"] and files(target)==original
        r=m.integrate(target,root/"native")
        assert m.stage_pair(*(v.joinpath(n).read_bytes() for n in m.RENDERER_FILES))==4
        assert {k:val for k,val in files(target).items() if k.startswith("src/")}=={k:val for k,val in original.items() if k.startswith("src/")}
        assert not m.integrate(target,root/"native",check=True)["files_written"]
        final=files(target)
        assert not m.integrate(target,root/"native")["files_written"] and files(target)==final
        print("PASS: "+m.STAGES[idx]+" → exact 030, dry-run, verification, idempotency, unrelated files unchanged")
for scenario in ("foreign-source","mixed-stage","foreign-header","rollback","symlink"):
    with tempfile.TemporaryDirectory() as tmp:
        target=Path(tmp);v=fixture(target,states[0])
        if scenario=="foreign-source":(v/m.RENDERER_FILES[0]).write_text(states[0][0]+"\n/* foreign */")
        elif scenario=="mixed-stage":(v/m.RENDERER_FILES[1]).write_text(states[3][1])
        elif scenario=="foreign-header":(v/m.HEADERS[0]).write_bytes(b"not the candidate")
        elif scenario=="symlink":
            outside=target/"outside";outside.write_bytes(b"not touched");(v/m.HEADERS[0]).symlink_to(outside)
        original=files(target)
        try:
            if scenario=="rollback":
                real=m.write_atomic
                calls=0
                def fail_once(path,data):
                    global calls
                    calls+=1
                    if calls==3:raise OSError("simulated interrupted write")
                    return real(path,data)
                with patch.object(m,"write_atomic",side_effect=fail_once):m.integrate(target,root/"native")
            else:m.integrate(target,root/"native")
        except (ValueError,OSError):pass
        else:raise AssertionError("expected refusal: "+scenario)
        assert files(target)==original,scenario
        print("PASS: "+scenario+" refused/rolled back, original bytes unchanged")
