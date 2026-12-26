#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
sha256sum -c sources/SHA256SUMS
tmp=$(mktemp -d .unpack.XXXXXXXX)
trap 'rm -rf "$tmp"' EXIT
for name in vendor generated; do
    if [[ ! -d $name ]]; then
        tar -xJf "sources/$name.tar.xz" -C "$tmp"
        mv "$tmp/$name" "$name"
    fi
done
if ! grep -Eq 'bpop_quick_command|bpop_save_action' vendor/ndsrecomp/runner/src/frontend.cpp; then
    patch --batch --forward -d vendor/ndsrecomp -p1 < patches/mobile-013.patch
fi
if ! grep -q 'panels\[0\]\.prepare' vendor/ndsrecomp/runner/src/frontend.cpp; then
    patch --batch --forward -d vendor/ndsrecomp -p1 < patches/mobile-023.patch
fi
if ! grep -q 'bpop_save_action' vendor/ndsrecomp/runner/src/frontend.cpp; then
    patch --batch --forward -d vendor/ndsrecomp -p1 < patches/mobile-026.patch
fi
python3 tools/check_sources.py
# Experimental generic runtime candidate, deliberately opt-in until the
# current archived source and Android device have been validated.
if [[ ${NDS_RUNTIME_PERF:-0} == 1 ]]; then
    python3 tools/apply_nds_runtime_perf.py \
        --runner-root vendor/ndsrecomp/runner --native-root native
fi
