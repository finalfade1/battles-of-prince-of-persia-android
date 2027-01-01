#!/bin/bash
set -eu
arm=vendor/ndsrecomp/external/arm-recomp-core/common
g++ -std=c++20 -O2 -Iarm910 -Iarm914 -Iarm915 -I"$arm" arm916/check.cpp "$arm"/*.cpp -o /tmp/check916
/tmp/check916 </dev/null
