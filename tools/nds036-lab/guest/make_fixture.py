#!/usr/bin/env python3
"""Pack only our original dual-core diagnostic program in a minimal NDS image."""
import argparse, hashlib, json, pathlib, struct, subprocess
p=argparse.ArgumentParser()
p.add_argument("--ndk",type=pathlib.Path,required=True)
p.add_argument("--out",type=pathlib.Path,required=True)
a=p.parse_args()
root=pathlib.Path(__file__).resolve().parent
tools=a.ndk/"toolchains/llvm/prebuilt/linux-x86_64/bin"
a.out.mkdir(parents=True,exist_ok=True)
def compile_core(core,arch,origin):
    elf=a.out/f"{core}.elf"; binary=a.out/f"{core}.bin"
    subprocess.run([str(tools/"clang"),"--target=arm-none-eabi",f"-march={arch}","-marm",
        "-O2","-ffreestanding","-fno-builtin","-fno-stack-protector","-fno-unwind-tables",
        "-fno-asynchronous-unwind-tables","-nostdlib","-fuse-ld=lld",
        f"-Wl,-T,{root/'guest.ld'}",f"-Wl,--defsym,GUEST_ORIGIN={origin:#x}",
        "-Wl,--build-id=none",str(root/f"{core}.c"),"-o",str(elf)],check=True)
    subprocess.run([str(tools/"llvm-objcopy"),"-O","binary",str(elf),str(binary)],check=True)
    data=binary.read_bytes()
    assert 0<len(data)<0x4000,data[:16]
    return data+b"\0"*(-len(data)%4)
arm9=compile_core("arm9","armv5te",0x02004000)
arm7=compile_core("arm7","armv4t",0x03800000)
rom=bytearray(131072)
rom[:12]=b"NDS036 LAB  "
rom[12:16]=b"Z036"
rom[16:18]=b"00"
# Homebrew offset >= 0x8000: no encrypted commercial secure area.
struct.pack_into("<8I",rom,0x20,0x8000,0x02004000,0x02004000,len(arm9),
                0xc000,0x03800000,0x03800000,len(arm7))
struct.pack_into("<I",rom,0x80,len(rom))
struct.pack_into("<I",rom,0x84,0x200)
# Logo fields deliberately zero. This fixture uses only direct boot / FreeBIOS.
def crc16(data):
    crc=0xffff
    for byte in data:
        crc^=byte
        for _ in range(8): crc=(crc>>1)^ (0xa001 if crc&1 else 0)
    return crc
struct.pack_into("<H",rom,0x15c,crc16(rom[0xc0:0x15c]))
struct.pack_into("<H",rom,0x15e,crc16(rom[:0x15e]))
rom[0x8000:0x8000+len(arm9)]=arm9
rom[0xc000:0xc000+len(arm7)]=arm7
out=a.out/"nds036-fixture.nds";out.write_bytes(rom)
print(json.dumps({"fixture":out.name,"sha256":hashlib.sha256(rom).hexdigest(),
    "arm9_size":len(arm9),"arm7_size":len(arm7),"original_content_only":True},indent=2))
