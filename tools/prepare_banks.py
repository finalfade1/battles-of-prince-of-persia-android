#!/usr/bin/env python3
"""Extract the supplied exact game and generate processor-specific bank inputs."""
import hashlib
import json
import struct
import sys
from pathlib import Path

EXPECTED = "1dfaff0e2a0f1308caecefaa3c87a45bca7029086b7f93de19d7323969a44e66"

def main():
    rom = Path(sys.argv[1]).read_bytes()
    if hashlib.sha256(rom).hexdigest() != EXPECTED:
        raise SystemExit("This project requires the supplied AB2P cartridge image.")
    out = Path(sys.argv[2])
    out.mkdir(parents=True, exist_ok=True)
    manifest = {"rom_sha256": EXPECTED, "rom_sha1": hashlib.sha1(rom).hexdigest(),
                "game_code": rom[12:16].decode(), "segments": []}
    for cpu, offset, isa in [("arm9", 0x20, "armv5te"), ("arm7", 0x30, "armv4t")]:
        file_offset, entry, load, size = struct.unpack_from("<4I", rom, offset)
        image = rom[file_offset:file_offset + size]
        if len(image) != size: raise SystemExit("Truncated program segment")
        (out / f"{cpu}.bin").write_bytes(image)
        digest = hashlib.sha1(image).hexdigest()
        mode = "thumb" if entry & 1 else "arm"
        config = f'''[program]
name = "Battles of Prince of Persia {cpu}"
id = "bpop_{cpu}"
cpu = "{cpu}"
isa = "{isa}"
load_address = {hex(load)}
size = {hex(size)}
entry_pc = {hex(entry)}
[identity]
sha1 = "{digest}"
[[entry_point]]
addr = {hex(entry & ~1)}
mode = "{mode}"
name = "cartridge_entry"
'''
        (out / f"{cpu}.toml").write_text(config)
        manifest["segments"].append({"cpu": cpu, "offset": file_offset, "entry": entry,
                                    "load": load, "size": size, "sha1": digest})
    (out / "input-manifest.json").write_text(json.dumps(manifest, indent=2) + "\n")
    print(json.dumps(manifest, indent=2))

if __name__ == "__main__": main()
