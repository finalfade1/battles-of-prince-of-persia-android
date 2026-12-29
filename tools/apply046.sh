#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
file=vendor/ndsrecomp/runner/src/gpu2d.cpp
base=0111f1c10eab95002d8fc7a12705e8aca1b833fb97d825054e0b7823e3570c01
candidate=9ab00b973e0fef375e60457c3c0bdaa1019269f0428aeb483fd6c02ed0971e1b
case "${NDS_WAKE046:-0}" in
    1) expected=$candidate; opts=(--forward) ;;
    0) expected=$base; opts=(--reverse) ;;
    *) echo "NDS_WAKE046 must be 0 or 1" >&2; exit 2 ;;
esac
actual=$(sha256sum "$file" | cut -d' ' -f1)
if [[ "$actual" != "$base" && "$actual" != "$candidate" ]]; then
    echo "Unrecognized GPU2D source. No changes applied." >&2
    exit 1
fi
if [[ "$actual" != "$expected" ]]; then
    tmp=$(mktemp "$file.XXXXXX")
    trap 'rm -f "$tmp"' EXIT
    patch --batch --fuzz=0 "${opts[@]}" -o "$tmp" "$file" < patches/mobile-046.patch
    echo "$expected  $tmp" | sha256sum -c -
    chmod --reference="$file" "$tmp"
    mv "$tmp" "$file"
fi
echo "$expected  $file" | sha256sum -c -
