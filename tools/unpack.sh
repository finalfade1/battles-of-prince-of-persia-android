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
python3 tools/check_sources.py
