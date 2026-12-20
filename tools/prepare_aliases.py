#!/usr/bin/env python3
"""Make guarded ARM7 banks at the ROM-copy addresses observed in this game."""
from pathlib import Path
import shutil
import sys
import tomllib

root=Path(__file__).resolve().parents[1]
original=Path(sys.argv[1])
image=original.read_bytes()
out=root/'captured/aliases'
out.mkdir(exist_ok=True)
import hashlib
sha1=hashlib.sha1(image).hexdigest()
order=[]
for suffix,base in [('027d0408',0x027d0408),('037f7e90',0x037f7e90)]:
    seeds=root/('captured/seeds/arm7_arm7_'+suffix+'.toml')
    entries=tomllib.loads(seeds.read_text())['entry_point']
    bank='bpop_arm7_alias_'+suffix
    text=f'''[program]
name = "Battles of Prince of Persia observed ARM7 copy"
id = "{bank}"
cpu = "arm7"
isa = "armv4t"
load_address = {hex(base)}
size = {hex(len(image))}
entry_pc = {hex(entries[0]['addr'])}
[identity]
sha1 = "{sha1}"
rom_sha1 = "0479d4a27a41987942ee90dc954d85832f4eac93"
'''
    text+=seeds.read_text()
    (out/(bank+'.toml')).write_text(text)
    (out/(bank+'.bin')).write_bytes(image)
    order.append(bank)
(root/'generated/registration-order.txt').write_text('\n'.join(order)+'\n')
