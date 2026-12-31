#!/bin/bash
set -eu
r=vendor/ndsrecomp/runner
g++ -std=c++20 -O2 -I"$r/src" -I"$r/vendor/melonds" -I"$r/../external/arm-recomp-core/common" diag029/check.cpp "$r/src/emu_profile.cpp" "$r/src/dispatch_timing.cpp" -o /tmp/trace029
/tmp/trace029
