#!/usr/bin/env python3
"""Run a direct pristine-026 vs integrated-036 generic software renderer test.

Requires the generic archive's unpacked runner and the generic 033 lab files
from ea4fa9c1e3fbbc16fd38c649a5b34d53a95c6352. Builds only synthetic host
fixtures; never a guest executable or APK. Does not modify either input.
"""
import argparse
import hashlib
import re
from pathlib import Path
import shutil
import subprocess
import tempfile

from apply_nds_renderer_036 import EXPECTED, RENDERER_FILES, integrate, stage_pair

ROOT = Path(__file__).resolve().parents[1]
LAB_FILES = ("build.sh", "lab.cpp", "lab.h", "fence_test.h", "recovery_model.h",
             "platform.cpp", "main.cpp")
NATIVE_FILES = ("mobile_audio.h", "mobile_stretch.h", "mobile_recovery_policy.h",
                "mobile_recovery_trace.h", "mobile_perf.h")

LAB_HASHES = {
    "tools/renderer_lab/build.sh": "54663becd364c33a2b67e5eef7e920f119ced0c7bc31e7c8eff5dd3e5b81de71",
    "tools/renderer_lab/lab.cpp": "b3110b5188b1782fb38eaee0d61dfe485cc33206ab07ee99537a22349033ed3f",
    "tools/renderer_lab/lab.h": "9586542af5dc50a4fea6e6b28ae9c85106ff08309209a1098dccc5305abc5831",
    "tools/renderer_lab/fence_test.h": "3b9754de67534a1dbee878ed1fb74bcb4884913ed938c5805fc7656debc190fa",
    "tools/renderer_lab/recovery_model.h": "a878610915789c21609f3c1ac2b28a043e884e85b541542570b85c25f076d376",
    "tools/renderer_lab/platform.cpp": "bdb4871253ce92fde997c0716962af4865fcda097b4c09550681d0e13729ab6a",
    "tools/renderer_lab/main.cpp": "6f61c85a04cb3661bda69e02c313f97217a3666486b58e0664171c6de482ec9f",
    "native/mobile_audio.h": "3002f5a2b3410adc34a1c257ece2f60a88bb45d92ff93f3bec43a77913900c15",
    "native/mobile_stretch.h": "574405cd14e6494f4e97d78d43f092e269d4e32751c322a4b7067360488807f6",
    "native/mobile_recovery_policy.h": "8541a74ba7f5b93341fd4cab6c050a3371864d9e298c58e0e467b976a0f18784",
    "native/mobile_recovery_trace.h": "4710934ee79d0729d81a670a624131739c2c8267b3bdf76275f7370ce678fecf",
    "native/mobile_perf.h": "2589ebf243901ec8417ef0207c82ce37e66c8dfd55147279d9885c135290822d",
}

def checked_copy(source, relative, destination):
    data = (source/relative).read_bytes()
    if hashlib.sha256(data).hexdigest() != LAB_HASHES[relative]:
        raise ValueError(f"Unexpected 033 lab source: {relative}")
    destination.write_bytes(data)

def replace_once(value, old, new):
    if value.count(old) != 1:
        raise ValueError(f"033 lab anchor mismatch: {old[:80]}")
    return value.replace(old, new, 1)

def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--runner-root", type=Path, required=True)
    p.add_argument("--lab-source-root", type=Path, required=True,
                   help="Directory containing tools/renderer_lab and native generic 033 files")
    p.add_argument("--trials", type=int, choices=(1, 2), default=2)
    a = p.parse_args()
    runner = a.runner_root.resolve(strict=True)
    source = a.lab_source_root.resolve(strict=True)
    vendor = runner/"vendor/melonds"
    if stage_pair(*( (vendor/name).read_bytes() for name in RENDERER_FILES )) != 0:
        raise ValueError("Direct reference must be pristine 026")
    with tempfile.TemporaryDirectory(prefix="nds036-direct-") as tmp:
        work = Path(tmp)
        target = work/"integrated/vendor/melonds"
        target.mkdir(parents=True)
        for name in RENDERER_FILES:
            shutil.copyfile(vendor/name, target/name)
        result = integrate(work/"integrated", ROOT/"native")
        assert result["output_renderer"] == "030"
        integrate(work/"integrated", ROOT/"native", check=True)
        lab = work/"tools/renderer_lab"
        native = work/"native"
        lab.mkdir(parents=True)
        native.mkdir()
        for name in LAB_FILES:
            checked_copy(source, "tools/renderer_lab/"+name, lab/name)
        for name in NATIVE_FILES:
            checked_copy(source, "native/"+name, native/name)
        for name in ("NdsScanlineSchedule.h", "NdsScanlineFence.h"):
            shutil.copyfile(target/name, native/name)
        build = (lab/"build.sh").read_text()
        begin = build.index("from apply_nds_runtime_perf import CHANGES, apply_edit")
        end = build.index("# Test-only accessors and timing fields;")
        # Read the actual 036-produced files, not a separately implemented patch.
        build = build[:begin] + """original=(v/'GPU3D_Soft.cpp').read_text()
header=(v/'GPU3D_Soft.h').read_text()
integrated=root/'integrated/vendor/melonds'
candidate_header=(integrated/'GPU3D_Soft.h').read_text()
candidate_source=(integrated/'GPU3D_Soft.cpp').read_text()
""" + build[end:]
        (lab/"build.sh").write_text(build)
        cpp = (lab/"lab.cpp").read_text()
        cpp = replace_once(cpp, "027 control / 030 cumulative renderer (031 excluded).",
                           "Pristine 026 control / exact 036-integrated 030 renderer (031 excluded).")
        (lab/"lab.cpp").write_text(cpp)
        print("Reference SHA256:", *EXPECTED[0], flush=True)
        print("Integrated SHA256:", *EXPECTED[-1], flush=True)
        subprocess.run(["bash", str(lab/"build.sh"), str(runner), str(work/"build"), "host"],
                       check=True)
        report = subprocess.check_output([str(work/"build/renderer-lab"), str(a.trials)], text=True)
        print(report, end="")
        if "FAIL:" in report or "PASS: burst-sequence" not in report:
            raise RuntimeError("Direct parity failed")
        expected = {1: (420, 123863040, "ec1437063f9c8927"),
                    2: (840, 247726080, "8903e3508e85ee47")}[a.trials]
        observed = re.search(r"^frame_pairs=(\d+) buffer_words_compared=(\d+) digest=([0-9a-f]+)$", report, re.M)
        if not observed or (int(observed[1]), int(observed[2]), observed[3]) != expected:
            raise RuntimeError("Unexpected parity counts or digest")
        if "96 generations, 3072 concurrent/repeated/out-of-order requests, no-consumer wake count=0" not in report:
            raise RuntimeError("Unexpected fence coverage")
        print("PASS: pinned 026-to-036 source, lab fixture, parity counts and digest", flush=True)
        if stage_pair(*((vendor/name).read_bytes() for name in RENDERER_FILES))!=0:
            raise RuntimeError("Reference was altered")

if __name__ == "__main__":
    main()
