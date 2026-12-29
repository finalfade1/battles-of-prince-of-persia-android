#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/../.."
temp=$(mktemp -d)
trap 'rm -rf "$temp"' EXIT
mkdir -p "$temp"/{patches,tools}
cp tools/apply046.sh "$temp/tools/"
cp patches/mobile-046.patch "$temp/patches/"
cp tools/nds046/test046.cpp "$temp/"
tar -xJf sources/vendor.tar.xz -C "$temp" vendor/ndsrecomp
cd "$temp"
for flag in 0 1 0; do
    NDS_WAKE046=$flag bash tools/apply046.sh
    if [[ -e "test$flag" ]]; then continue; fi
    r=vendor/ndsrecomp
    g++ -std=c++20 -O2 -pthread -ffunction-sections -fdata-sections \
        -I"$r/recompiler/armv4t" -I"$r/external/arm-recomp-core/common" -I"$r/runner/src" \
        "$r/runner/src/gpu2d.cpp" test046.cpp -Wl,--gc-sections \
        -Wl,--wrap=_ZNSt18condition_variable10notify_oneEv -o "test$flag"
    for workers in 0 1 2; do
        result=$(timeout 30 "./test$flag" "$workers")
        echo "$flag $workers $result"
        grep -Fxq 'hash=b40f2e981e298383 writes=576' <<<"$result"
    done
done
