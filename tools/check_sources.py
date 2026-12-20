"""Check the packaged baseline without executing any game code."""
import hashlib
import json
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
data = json.loads((ROOT / 'provenance.json').read_text())

def verify(path, digest):
    if hashlib.sha256((ROOT / path).read_bytes()).hexdigest() != digest:
        raise SystemExit(f"Unexpected content in {path}")

verify('patches/ndsrecomp-android.patch', data['framework_patch_sha256'])
revision = (ROOT / 'vendor/ndsrecomp/SOURCE_REVISION').read_text().strip()
if revision != data['dependencies']['ndsrecomp']['revision']:
    raise SystemExit('Framework revision mismatch')
banks = {b['bank']: b['dispatch_sha256'] for b in data['banks']}
files = {p.name.removesuffix('_dispatch.c') for p in (ROOT/'generated').glob('*_dispatch.c')}
if len(banks) != 73 or files != set(banks):
    raise SystemExit('Unexpected bank inventory')
for bank, digest in banks.items():
    verify(f'generated/{bank}_dispatch.c', digest)
print(f'Framework revision, runtime patch and {len(banks)} bank dispatch files verified.')
