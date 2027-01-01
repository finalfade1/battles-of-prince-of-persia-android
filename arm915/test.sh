#!/bin/bash
set -eu
g++ -std=c++20 -O2 -Iarm910 -Iarm915 arm915/check.cpp -o /tmp/check915
/tmp/check915
