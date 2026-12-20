#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
if [[ ! -d vendor ]]; then bash tools/unpack.sh; fi
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
for name in audio stretch layout gestures frontend render_cache; do
    flags=()
    if [[ $name != audio && $name != stretch ]]; then flags+=(native/mobile_layout.cpp); fi
    if [[ $name == frontend || $name == render_cache ]]; then
        flags+=(-Ivendor/SDL/include -Ivendor/ndsrecomp/runner/src native/mobile_frontend.cpp -pthread -l:libSDL2-2.0.so.0)
    fi
    "${CXX:-g++}" -std=c++17 -Inative "tools/mobile_${name}_test.cpp" "${flags[@]}" -o "$tmp/$name"
    "$tmp/$name"
done
