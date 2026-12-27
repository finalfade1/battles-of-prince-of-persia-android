#!/usr/bin/env python3
"""Integrate only the validated generic 027–030 software renderer.

Works on the known archived generic runner, without reading or modifying the
frontend, audio, save implementation, firmware, translated code, or title data.
Unknown or mixed renderer revisions fail closed before any write.
"""
from pathlib import Path
import argparse
import hashlib
import json
from renderer036.common import SCHEDULE_EDITS, apply_edit, write_atomic
from renderer036 import raster, sync, opaque

STAGES = ("026", "027", "028", "029", "030")
# Paired SHA-256 values from the verified archived generic vendor source and
# the exact recovered transforms. These guards also detect partial/mixed edits.
EXPECTED = (
    ("de55d8fa0e4f2cfe4c1570b28c9f76f7d8a983d3441f28b87174580c7f5f5e2a", "f5f82bdcef32ff84fc0d1ccbf8321a7adb56e5601c8b00ce5d953fd5d1e4c8f6"),
    ("60729bfa96645478b876a28650e553ae9c66b32b7956836c434c02ec98f82ac3", "f5f82bdcef32ff84fc0d1ccbf8321a7adb56e5601c8b00ce5d953fd5d1e4c8f6"),
    ("e3f55b69351a27a627ae742fa8a1d5c859c5dbbdd99289322a65e916555859b7", "7c91d73d8478f9b8ed60cb43e15af32d6bf8d16bc0a1ec2a11b9f51a64d81a86"),
    ("9c11c478c3dd4262285d82722c43098533392dfcb7e2029bf8f2a2118789f1a1", "bc5e329c1ded7fffccb73fed09454a318a7719c844a282114ab8b5af110f39e5"),
    ("9f44a11c7aa04c706d2f46b1ea189a0d818efb378c333ed875bb8c0b26584e21", "bc5e329c1ded7fffccb73fed09454a318a7719c844a282114ab8b5af110f39e5"),
)
RENDERER_FILES=("GPU3D_Soft.cpp","GPU3D_Soft.h")
HEADERS=("NdsScanlineSchedule.h","NdsScanlineFence.h")
def digest(data):
    return hashlib.sha256(data).hexdigest()

def stage_pair(cpp, header):
    pair=(digest(cpp),digest(header))
    if pair not in EXPECTED:
        raise ValueError("Unknown/mixed software renderer source pair; refused without writing. "
                         "031 texture-cache variants and instrumentation are not accepted. "
                         f"Source sha256={pair[0]} header sha256={pair[1]}")
    return EXPECTED.index(pair)

def advance(cpp, header, stage_index):
    c,h=cpp.decode("utf-8"),header.decode("utf-8")
    if stage_index<1:
        for i,(a,b) in enumerate(SCHEDULE_EDITS):
            c=apply_edit(c,a,b,f"027 schedule {i+1}")
    if stage_index<2:c,h=raster.transform_cpp(c),raster.transform_header(h)
    if stage_index<3:c,h=sync.transform_cpp(c),sync.transform_header(h)
    if stage_index<4:c=opaque.transform_cpp(c)
    result=c.encode("utf-8"),h.encode("utf-8")
    if (digest(result[0]),digest(result[1]))!=EXPECTED[-1]:
        raise ValueError("Final renderer digest differs from validated 030 output; refused.")
    return result

def integrate(runner_root, native_root, dry_run=False, check=False):
    runner_root=Path(runner_root).resolve(strict=True)
    native_root=Path(native_root).resolve(strict=True)
    directory=runner_root/"vendor"/"melonds"
    # Reject files that resolve outside the chosen generic runtime tree.
    if not directory.is_dir() or directory.resolve()!=directory:
        raise ValueError("Expected a real vendor/melonds directory")
    paths={name:directory/name for name in RENDERER_FILES+HEADERS}
    for path in paths.values():
        if path.is_symlink():raise ValueError(f"Refusing symlink: {path.name}")
        if path.exists() and not path.is_file():raise ValueError(f"Not a regular file: {path.name}")
    if not all(paths[n].is_file() for n in RENDERER_FILES):
        raise ValueError("Missing generic software renderer source files")
    before={name:path.read_bytes() if path.exists() else None for name,path in paths.items()}
    idx=stage_pair(*(before[name] for name in RENDERER_FILES))
    after=dict(zip(RENDERER_FILES,advance(*(before[n] for n in RENDERER_FILES),idx)))
    for n in HEADERS:
        payload=(native_root/n).read_bytes()
        # Verify exact, pinned integration header bytes before writing anything.
        if digest(payload)!=HEADER_HASHES[n]:
            raise ValueError(f"Unexpected candidate header bytes: {n}")
        if before[n] is not None and before[n]!=payload:
            raise ValueError(f"Existing header differs: {n}; no files changed")
        after[n]=payload
    changed=[n for n in RENDERER_FILES+HEADERS if before[n]!=after[n]]
    if check and changed:raise ValueError(f"Not fully integrated: {', '.join(changed)}")
    written=[]
    if not dry_run and not check:
        try:
            for name in changed:
                write_atomic(paths[name],after[name])
                written.append(name)
            for name in paths:
                if paths[name].read_bytes()!=after[name]:
                    raise IOError(f"Readback mismatch: {name}")
        except BaseException:
            for name in reversed(written):
                if before[name] is None:paths[name].unlink(missing_ok=True)
                else:write_atomic(paths[name],before[name])
            raise
    return {"input_renderer":STAGES[idx],"output_renderer":"030",
            "planned_changed_files":changed,"files_written":written,
            "mode":"check" if check else ("dry-run" if dry_run else "apply"),
            "renderer_sha256":EXPECTED[-1][0],"header_sha256":EXPECTED[-1][1],
            "audio_frontend_save_files_accessed":False,"031_included":False}

# Header digest values are computed from the validated 030 candidate source.
HEADER_HASHES = {
    "NdsScanlineSchedule.h":"e425aa857a21ed2ff753352351c756551af40c8839535b5b7a272674cf751174",
    "NdsScanlineFence.h":"9206f7cb7648e73cc411888f20e73fb59ea2def3bc919d5f5f7da3336b703791",
}
def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--runner-root",type=Path,required=True)
    p.add_argument("--native-root",type=Path,default=Path(__file__).resolve().parents[1]/"native")
    mode=p.add_mutually_exclusive_group()
    mode.add_argument("--dry-run",action="store_true")
    mode.add_argument("--check",action="store_true")
    a=p.parse_args()
    try:
        print(json.dumps(integrate(a.runner_root,a.native_root,a.dry_run,a.check),indent=2))
    except (OSError,ValueError) as e:
        p.exit(1,f"Renderer integration refused: {e}\n")
if __name__=="__main__":main()
