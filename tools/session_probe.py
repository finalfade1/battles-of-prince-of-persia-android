#!/usr/bin/env python3
"""One continuous game session, controlled at the runtime's debug boundary."""
import json
import argparse
import os
from pathlib import Path
import socket
import subprocess
import sys
import time
from PIL import Image

root = Path(__file__).resolve().parents[2]
parser=argparse.ArgumentParser()
parser.add_argument('--resume',type=Path)
parser.add_argument('--runner',type=Path,default=root/'build/desktop/nds_runner')
parser.add_argument('--rom',type=Path,required=True,help="Path to your own unmodified European AB2P .nds file")
parser.add_argument('--out',type=Path,default=root/'build/startup')
args=parser.parse_args()
out = args.out.resolve()
out.mkdir(parents=True, exist_ok=True)
env = {**os.environ, 'NDS_HOSTPROF': 'off', 'NDS_DEEP_TRACE': '0'}
log = (out / ('continuation.log' if args.resume else 'session.log')).open('wb')
proc = subprocess.Popen([
    str(args.runner.resolve()), '--rom', str(args.rom.resolve()),
    '--freebios', '--boot', 'direct', '--generated-firmware', '--serve',
    '--port', '19864', '--no-save', '--coverage-manifest', str(out/'coverage.json')
], cwd=out, env=env, stdout=log, stderr=log)
try:
    for i in range(100):
        if proc.poll() is not None: raise RuntimeError('Native runner exited during boot')
        try:
            sock = socket.create_connection(('127.0.0.1',19864),timeout=0.5)
            break
        except OSError: time.sleep(0.1)
    else: raise RuntimeError('Debug server did not open')
    sock.settimeout(90)
    f = sock.makefile('rwb')
    def cmd(name, **args):
        f.write((json.dumps({'cmd':name, **args})+'\n').encode()); f.flush()
        line = f.readline()
        if not line: raise RuntimeError('Native runner closed the connection')
        return json.loads(line)
    def advance(frames):
        target = int(cmd('event_counts')['vblank9']) + int(frames)
        for i in range(100):
            r = cmd('run_to_event',event='vblank9',count=target,max_rounds=2000000)
            if r.get('terminal') or r.get('stalled'): return r
            if int(cmd('event_counts')['vblank9']) >= target: return r
        raise RuntimeError('Frame target not reached')
    def shot(name):
        ims=[]
        for engine in ['A','B']:
            b=cmd('framebuffer',engine=engine)
            if 'rgb' not in b: raise RuntimeError(str(b))
            ims.append(Image.frombytes('RGB',(b['w'],b['h']),bytes.fromhex(b['rgb'])))
        im=Image.new('RGB',(256,384));im.paste(ims[0]);im.paste(ims[1],(0,192))
        path=out/name; im.save(path);return str(path)
    if args.resume:
        result=cmd('state_load',path=str(args.resume.resolve()))
        if not result.get('ok'):raise RuntimeError('Could not continue the same campaign: '+str(result))
    print('READY', flush=True)
    history = (out/'operations.jsonl').open('a',encoding='utf-8')
    for line in sys.stdin:
        parts = line.strip().split()
        if not parts: continue
        try:
            if parts[0]=='advance': result=advance(int(parts[1]))
            elif parts[0]=='shot': result=shot(parts[1])
            elif parts[0]=='key':
                bit={'a':0,'b':1,'select':2,'start':3,'right':4,'left':5,
                     'up':6,'down':7,'r':8,'l':9,'x':10,'y':11}[parts[1]]
                cmd('keys',mask=0x0fff & ~(1<<bit));result=advance(int(parts[2]))
                cmd('keys',mask=0x0fff)
            elif parts[0]=='touch':
                cmd('touch',x=int(parts[1]),y=int(parts[2]),down=True)
                result=advance(int(parts[3]));cmd('touch',x=0,y=0,down=False)
            elif parts[0]=='query': result=cmd(parts[1],**(json.loads(' '.join(parts[2:])) if len(parts)>2 else {}))
            elif parts[0]=='quit': break
            else: raise ValueError('Unknown operation')
            record=json.dumps({'operation':line.strip(),'result':result})
            history.write(record+'\n');history.flush();print(record,flush=True)
        except Exception as error:
            record=json.dumps({'error':str(error)})
            history.write(record+'\n');history.flush();print(record,flush=True)
    history.close()
finally:
    if proc.poll() is None: proc.terminate()
    try: proc.wait(timeout=10)
    except subprocess.TimeoutExpired: proc.kill();proc.wait()
    log.close()
