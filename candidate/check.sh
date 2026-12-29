#!/bin/bash
set -eu
core=external/arm-recomp-core/common
cxx=${CXX:-g++}
for flag in 0 1;do
 "$cxx" -std=c++20 -O3 -DFF_DECODE_CACHE=$flag -I"$core" -Irecompiler/armv4t -Irunner/src -c runner/src/tier3.cpp -o /tmp/tier3-$flag.o
done
"$cxx" -std=c++20 -O3 -I"$core" candidate/test.cpp "$core"/{arm_ir,arm_decode,thumb_decode,interpreter}.cpp -o /tmp/dtest
/tmp/dtest
