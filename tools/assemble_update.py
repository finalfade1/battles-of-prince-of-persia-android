"""Combine separately compiled Android launcher and runtime artifacts for local signing."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil
import xml.etree.ElementTree as ET
import struct
import subprocess
import tempfile
import zipfile

ROOT = Path(__file__).resolve().parents[1]
baseline = json.loads((ROOT / 'provenance.json').read_text())
libraries = ['lib/arm64-v8a/libmain.so', 'lib/arm64-v8a/libSDL2.so']


def sha(path):
    with path.open('rb') as f:
        return hashlib.file_digest(f, 'sha256').hexdigest()


def check_signer(jar, apk):
    text = subprocess.check_output(['java', '-jar', jar, 'verify', '--verbose',
                                    '--print-certs', apk], text=True)
    signers = [line.split(':', 1)[1].strip().lower() for line in text.splitlines()
               if line.startswith('Signer #') and 'certificate SHA-256 digest:' in line]
    if signers != [baseline['signer_certificate_sha256']]:
        raise ValueError('Unexpected signing identity')
    print(apk.name, 'signature verified', signers[0])


def check_resources(apk):
    with zipfile.ZipFile(apk) as z, apk.open('rb') as raw:
        if z.testzip() or len(set(z.namelist())) != len(z.namelist()):
            raise ValueError('Damaged or duplicate ZIP entry')
        if z.getinfo('resources.arsc').compress_type != zipfile.ZIP_STORED:
            raise ValueError('Expected an uncompressed resource table')
        for info in z.infolist():
            if info.compress_type == zipfile.ZIP_STORED:
                raw.seek(info.header_offset + 26)
                name, extra = struct.unpack('<HH', raw.read(4))
                if (raw.tell() + name + extra) % 4:
                    raise ValueError('Unaligned data for ' + info.filename)
        cover, = [n for n in z.namelist() if n.endswith('/prince_cover.webp')]
        if z.read(cover) != (ROOT / 'android/res/drawable-nodpi/prince_cover.webp').read_bytes():
            raise ValueError('Artwork mismatch')


def check_runtime(folder):
    ns = '{http://schemas.android.com/apk/res/android}'
    release = ET.parse(ROOT / 'android/AndroidManifest.xml').getroot().get(ns + 'versionName')
    identity = (folder / 'nds_build_id.h').read_text().splitlines()
    if (f'#define NDS_GAME_VERSION "bpop-{release}"' not in identity or
        f'#define NDS_RUNNER_BUILD_ID "{baseline["runtime_build_id"]}"' not in identity):
        raise ValueError('Mismatched native release or save identity')
    for name in libraries:
        library = folder / Path(name).name
        with library.open('rb') as f:
            header = f.read(64)
            if header[:6] != b'\x7fELF\x02\x01' or struct.unpack_from('<H', header, 18)[0] != 183:
                raise ValueError('Expected an arm64 Android library')
            offset = struct.unpack_from('<Q', header, 32)[0]
            entry_size, count = struct.unpack_from('<HH', header, 54)
            loads = 0
            for i in range(count):
                f.seek(offset + i * entry_size)
                segment = f.read(entry_size)
                if struct.unpack_from('<I', segment)[0] == 1:
                    loads += 1
                    if struct.unpack_from('<Q', segment, 48)[0] < 16384:
                        raise ValueError('Native library lacks 16 KiB alignment')
            if not loads:
                raise ValueError('Missing load segments')
        print(library.name, sha(library))


def main():
    p = argparse.ArgumentParser()
    for name in ('baseline', 'launcher', 'runtime', 'apksigner-jar', 'output'):
        p.add_argument('--' + name, required=True, type=Path)
    args = p.parse_args()
    if sha(args.baseline) != baseline['artifact_sha256']:
        raise ValueError('Use the original signed v0.1.1 audio APK')
    if args.output.exists():
        raise FileExistsError(args.output)
    key = Path(os.environ['BPOP_KEYSTORE'])
    env = dict(os.environ)
    env.setdefault('BPOP_KEY_PASS', env['BPOP_STORE_PASS'])
    check_signer(args.apksigner_jar, args.baseline)
    check_resources(args.launcher)
    check_runtime(args.runtime)
    with tempfile.TemporaryDirectory() as temporary, zipfile.ZipFile(args.baseline) as old:
        unsigned = Path(temporary) / 'assembled.apk'
        signed = Path(temporary) / 'signed.apk'
        shutil.copyfile(args.launcher, unsigned)
        with zipfile.ZipFile(unsigned, 'a', compression=zipfile.ZIP_DEFLATED) as out:
            if any(n.startswith(('lib/', 'META-INF/')) for n in out.namelist()):
                raise ValueError('Expected an unsigned launcher without native code')
            for name in libraries:
                out.write(args.runtime / Path(name).name, name)
        subprocess.run(['java','-jar',args.apksigner_jar,'sign','--ks',key,
                        '--ks-key-alias','personal','--ks-pass','env:BPOP_STORE_PASS',
                        '--key-pass','env:BPOP_KEY_PASS','--out',signed,unsigned],
                       check=True,env=env)
        check_signer(args.apksigner_jar, signed)
        check_resources(signed)
        with zipfile.ZipFile(signed) as new:
            stable = lambda z: {n for n in z.namelist() if n.startswith(('lib/', 'assets/'))}
            if stable(new) != stable(old):
                raise ValueError('Unexpected library or asset inventory')
            for name in stable(old):
                expected = ((args.runtime / Path(name).name).open('rb')
                            if name in libraries else old.open(name))
                with expected as a, new.open(name) as b:
                    if hashlib.file_digest(a, 'sha256').digest() != hashlib.file_digest(b, 'sha256').digest():
                        raise ValueError('Unexpected file content: ' + name)
            with zipfile.ZipFile(args.launcher) as initial:
                for name in initial.namelist():
                    if initial.read(name) != new.read(name):
                        raise ValueError('Launcher file changed: ' + name)
        args.output.parent.mkdir(parents=True,exist_ok=True)
        shutil.copyfile(signed, args.output)
        print('Verified native code, assets, launcher and resource alignment.')
        print(sha(args.output),args.output)


if __name__ == '__main__':
    main()
