#!/bin/bash
set -eu
arm=vendor/ndsrecomp/external/arm-recomp-core/common
g++ -std=c++20 -O2 -Iarm910 -Iarm915 -I"$arm" arm912/check.cpp "$arm"/*.cpp -o /tmp/check912
/tmp/check912 </dev/null
