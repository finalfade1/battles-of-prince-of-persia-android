#!/usr/bin/env python3
"""Reuse already-passed, hash-pinned fixture evidence without rerunning the host build."""
import hashlib,json,pathlib,sys,shutil
root=pathlib.Path(__file__).resolve().parent
gate=root/"HOST-GATE-036.json"
report=json.loads(gate.read_text())
assert report["host_fixture_gate"]=="PASS" and report["runtime_artifact"]==18019603506
for name,sha in report["inputs"].items():
    assert hashlib.sha256((root/name).read_bytes()).hexdigest()==sha,f"New host gate required: {name}"
assert hashlib.sha256(pathlib.Path(sys.argv[1]).read_bytes()).hexdigest()==report["fixture_sha256"],"New host gate required: fixture differs"
shutil.copyfile(gate,sys.argv[2])
print("Reused successful original fixture host gate, run",report["evidence_run"],"with exact fixture/source hashes.")
