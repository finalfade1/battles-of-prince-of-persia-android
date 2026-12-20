#!/usr/bin/env python3
"""Promote observed code to guarded C, retaining Tier 3 for unobserved code."""
import argparse
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import subprocess

ROOT = Path(__file__).resolve().parents[1]

def main():
    p=argparse.ArgumentParser()
    p.add_argument('--recompiler',type=Path,required=True)
    p.add_argument('--workers',type=int,default=4)
    a=p.parse_args()
    output=ROOT/'generated'
    logs=ROOT/'build/emission'
    logs.mkdir(parents=True,exist_ok=True)
    configs=sorted((ROOT/'captured/images').glob('*.toml')) + sorted((ROOT/'captured/aliases').glob('*.toml'))
    def emit(config):
        bank=config.stem
        with (logs/(bank+'.log')).open('w') as log:
            subprocess.run([str(a.recompiler),'--config',str(config),'--bin',str(config.with_suffix('.bin')),
                '--out',str(output),'--bank',bank,'--validate-live-bytes','--shards','4'],
                check=True,stdout=log,stderr=subprocess.STDOUT)
        if not (output/(bank+'_dispatch.c')).is_file():raise RuntimeError('Missing output: '+bank)
        return bank
    with ThreadPoolExecutor(max_workers=a.workers) as pool:
        for bank in pool.map(emit,configs):print(bank,flush=True)

if __name__=='__main__':main()
