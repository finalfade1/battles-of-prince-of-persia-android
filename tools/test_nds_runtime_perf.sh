#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
for name in mobile_audio_test mobile_stretch_test nds_runtime_perf_test mobile_stretch_perf_test; do
    "${CXX:-g++}" -std=c++17 -O2 -Wall -Wextra -Werror -Inative "tools/$name.cpp" -o "$tmp/$name"
    "$tmp/$name"
done
