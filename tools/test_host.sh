#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
if [[ ! -d vendor ]]; then bash tools/unpack.sh; fi
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
for name in audio stretch color layout gestures sizes tutorial frontend render_cache; do
    flags=()
    if [[ $name != audio && $name != stretch && $name != color ]]; then flags+=(native/mobile_layout.cpp); fi
    if [[ $name == frontend || $name == render_cache ]]; then
        flags+=(-Ivendor/SDL/include -Ivendor/ndsrecomp/runner/src native/mobile_frontend.cpp -pthread -l:libSDL2-2.0.so.0)
    fi
    "${CXX:-g++}" -std=c++17 -Inative "tools/mobile_${name}_test.cpp" "${flags[@]}" -o "$tmp/$name"
    "$tmp/$name"
done
if command -v java >/dev/null && java com.sun.tools.javac.Main -version >/dev/null 2>&1; then
    java com.sun.tools.javac.Main -encoding UTF-8 -d "$tmp" \
        android/java/org/finalfade/bpop/TouchHints.java tools/TouchHintsTest.java
    java -ea -cp "$tmp" org.finalfade.bpop.TouchHintsTest
    java com.sun.tools.javac.Main -encoding UTF-8 -d "$tmp" android/java/org/finalfade/bpop/SaveTransfer.java tools/SaveTransferTest.java
    java -ea -cp "$tmp" org.finalfade.bpop.SaveTransferTest
else
    echo 'Skipping TouchHintsTest because the Java compiler is unavailable.' >&2
fi
