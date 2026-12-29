#!/usr/bin/env python3
"""Package the already compiled arm64 libraries with the small Android launcher."""
import argparse
import os
from pathlib import Path
import json
import shutil
import subprocess
import zipfile

ROOT = Path(__file__).resolve().parents[1]

def main():
    p = argparse.ArgumentParser()
    p.add_argument('--build-tools', type=Path, required=True)
    p.add_argument('--android-jar', type=Path, required=True)
    p.add_argument('--jdk', type=Path, required=True)
    p.add_argument('--sdl', type=Path, required=True)
    p.add_argument('--native', type=Path, required=True)
    p.add_argument('--sdl-lib', type=Path, required=True)
    p.add_argument('--out', type=Path, default=ROOT/'dist/Battles_of_Prince_of_Persia_v0.2.3.apk')
    args = p.parse_args()
    work = ROOT/'build/package'
    work.mkdir(parents=True, exist_ok=True)
    classes = work/'classes'
    dex = work/'dex'
    for directory in [classes, dex]:
        if directory.exists(): shutil.rmtree(directory)
        directory.mkdir()
    env = {**os.environ, 'JAVA_HOME':str(args.jdk), 'PATH':str(args.jdk/'bin')+os.pathsep+os.environ['PATH']}
    def run(*command): subprocess.run([str(x) for x in command], check=True, env=env)
    sources = sorted((ROOT/'android/java').rglob('*.java')) + sorted((args.sdl/'android-project/app/src/main/java').rglob('*.java'))
    response = work/'javac-sources.txt'
    response.write_text('\n'.join('"'+str(f)+'"' for f in sources)+'\n')
    run(args.jdk/'bin/javac', '-encoding','UTF-8','--release','8','-classpath',args.android_jar,'-d',classes,'@'+str(response))
    jar = work/'classes.jar'
    with zipfile.ZipFile(jar,'w',zipfile.ZIP_DEFLATED) as z:
        for f in sorted(classes.rglob('*.class')): z.write(f,f.relative_to(classes))
    run(args.build_tools/'d8','--release','--min-api','28','--lib',args.android_jar,'--output',dex,jar)
    compiled = work/'resources.zip'
    run(args.build_tools/'aapt2','compile','--dir',ROOT/'android/res','-o',compiled)
    manifest = ROOT/'android/AndroidManifest.xml'
    if os.environ.get('NDS_PROFILE046') == '1':
        from profile046 import profile
        profile(manifest, work/'profile-manifest.xml')
        manifest = work/'profile-manifest.xml'
    base = work/'base.apk'
    run(args.build_tools/'aapt2','link','-o',base,'-I',args.android_jar,'--manifest',manifest,
        '-A',ROOT/'android/assets',compiled)
    with zipfile.ZipFile(base,'a',zipfile.ZIP_DEFLATED,compresslevel=6) as z:
        for f in dex.glob('*.dex'): z.write(f,f.name)
        z.write(args.native,'lib/arm64-v8a/libmain.so')
        z.write(args.sdl_lib,'lib/arm64-v8a/libSDL2.so')
    aligned = work/'aligned.apk'
    run(args.build_tools/'zipalign','-P','16','-f','4',base,aligned)
    key = Path(os.environ.get('BPOP_KEYSTORE', ROOT/'signing/personal-build.keystore'))
    if not key.is_file() or not os.environ.get('BPOP_STORE_PASS'):
        raise SystemExit("Original private keystore and BPOP_STORE_PASS required for an update.")
    env.setdefault('BPOP_KEY_PASS', env['BPOP_STORE_PASS'])
    signed = work/'signed.apk'
    run(args.build_tools/'apksigner','sign','--ks',key,'--ks-key-alias','personal',
        '--ks-pass','env:BPOP_STORE_PASS','--key-pass','env:BPOP_KEY_PASS','--out',signed,aligned)
    report = subprocess.check_output([args.build_tools/'apksigner','verify','--verbose',
                                      '--print-certs',signed], env=env, text=True)
    expected = json.loads((ROOT/'provenance.json').read_text())['signer_certificate_sha256']
    signers = [line.split(':',1)[1].strip().lower() for line in report.splitlines()
               if line.startswith('Signer #') and 'certificate SHA-256 digest:' in line]
    if signers != [expected]:
        raise SystemExit("Wrong signing certificate. Refusing to export an incompatible update.")
    print(report)
    args.out.parent.mkdir(parents=True,exist_ok=True)
    shutil.copyfile(signed, args.out)
    run(args.build_tools/'zipalign','-c','-P','16','4',args.out)
    run(args.build_tools/'aapt','dump','badging',args.out)
    print(args.out)

if __name__=='__main__':main()
