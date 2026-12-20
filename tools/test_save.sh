#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
root=$PWD
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
if [[ ! -d vendor ]]; then bash tools/unpack.sh; fi
cd vendor/ndsrecomp/runner
arm=../external/arm-recomp-core/common
flags=(-std=c++20 -pthread -I"$root/native" -Isrc -Ivendor/melonds -I../recompiler/armv4t -I"$arm" -I../recompiler/support -I../recompiler/third_party)
"${CXX:-g++}" "${flags[@]}" "$root/tools/mobile_save_test.cpp" tests/savestate_test_stubs.cpp \
   src/{savestate,savestate_slots,bus,cp15,scheduler,spu,runtime_arm,dispatch_timing,emu_profile,pc_profile}.cpp \
   "$arm"/*.cpp ../recompiler/support/sha1.cpp -o "$tmp/save"
"$tmp/save" "$tmp"
