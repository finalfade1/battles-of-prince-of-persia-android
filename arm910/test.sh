#!/bin/bash
set -euo pipefail
root=$PWD
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
cd vendor/ndsrecomp/runner
arm=../external/arm-recomp-core/common
flags=(-std=c++20 -O2 -pthread -I"$root/arm910" -Itests -Isrc -Ivendor/melonds -I../recompiler/armv4t -I"$arm" -I../recompiler/support -I../recompiler/third_party)
g++ "${flags[@]}" "$root/arm910/check.cpp" tests/savestate_test_stubs.cpp src/{savestate,bus,cp15,scheduler,spu,runtime_arm,dispatch_timing,emu_profile,pc_profile}.cpp "$arm"/*.cpp ../recompiler/support/sha1.cpp -o "$tmp/parity"
"$tmp/parity"
