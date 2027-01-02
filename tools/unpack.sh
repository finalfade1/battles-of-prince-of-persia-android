#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
sha256sum -c sources/SHA256SUMS
tmp=$(mktemp -d .unpack.XXXXXXXX)
trap 'rm -rf "$tmp"' EXIT
for name in vendor generated; do
    if [[ ! -d $name ]]; then
        tar -xJf "sources/$name.tar.xz" -C "$tmp"
        mv "$tmp/$name" "$name"
    fi
done
if ! grep -Eq 'bpop_quick_command|bpop_save_action' vendor/ndsrecomp/runner/src/frontend.cpp; then
    patch --batch --forward -d vendor/ndsrecomp -p1 < patches/mobile-013.patch
fi
if ! grep -q 'panels\[0\]\.prepare' vendor/ndsrecomp/runner/src/frontend.cpp; then
    patch --batch --forward -d vendor/ndsrecomp -p1 < patches/mobile-023.patch
fi
if ! grep -q 'bpop_save_action' vendor/ndsrecomp/runner/src/frontend.cpp; then
    patch --batch --forward -d vendor/ndsrecomp -p1 < patches/mobile-026.patch
fi
python3 tools/check_sources.py

# Apply the same cache and compile switch as the verified ARM64 build.
here=vendor/ndsrecomp
if ! grep -q '^#define FF_DECODE_CACHE 1' "$here/runner/src/tier3.cpp"; then
    patch --batch --fuzz=0 -d "$here" -p1 < candidate/decoder.patch
    cp candidate/decode_cache.h "$here/runner/src/"
    sed -i '1i#define FF_DECODE_CACHE 1' "$here/runner/src/tier3.cpp"
fi

if ! grep -q 'BpopRetry save_retry' "$here/runner/src/frontend.cpp"; then
    patch --batch --fuzz=0 -d "$here" -p1 < candidate/recovery.patch
fi
cp candidate/{decode_cache,recovery}.h "$here/runner/src/"

runner="$here/runner"
if ! grep -q 'probe029.h' "$runner/src/frontend.cpp"; then
    patch --batch --fuzz=0 -d "$runner" -p1 < diag029/probe.patch
fi
cp diag029/{mobile_attribution,probe029}.h "$runner/src/"
cp diag029/NdsScanlineWaitTelemetry.h "$runner/vendor/melonds/"

if ! grep -q 'fast910.h' "$runner/src/tier3.cpp"; then
    patch --batch --fuzz=0 -d "$runner/src" -p1 < arm910/arm.patch
fi
cp arm910/{fast910,hot910}.h "$runner/src/"

if ! grep -q 'render211::Report' "$runner/src/frontend.cpp"; then
    patch --batch --fuzz=0 -d "$runner" -p1 < render211/integrate.patch
fi
cp render211/{Render211,NdsScanlineSchedule,NdsScanlineFence}.h "$runner/vendor/melonds/"

if ! grep -q 'native912.h' "$runner/src/tier3.cpp"; then
    patch --batch --fuzz=0 -d "$runner/src" -p1 < arm912/native.patch
fi
cp arm912/native912.h "$runner/src/"
sed -i 's/\[probe910\] v0.2.11 /[probe910] v0.2.12 arm912=targeted_t3_counts_pc_sampled /' "$runner/src/frontend.cpp"
if ! grep -q 'counts\[area\]' "$runner/src/tier3.cpp"; then
    patch --batch --fuzz=0 -d "$runner/src" -p1 < arm912/six.patch
fi
if ! grep -q 'sequence914.h' "$runner/src/tier3.cpp"; then
    patch --batch --fuzz=0 -d "$runner/src" -p1 < arm914/runtime.patch
fi
cp arm914/sequence914.h "$runner/src/"
if ! grep -q 'arm915::Window' "$runner/src/tier3.cpp"; then
    patch --batch --fuzz=0 -d "$runner/src" -p1 < arm915/runtime.patch
fi
cp arm915/profile915.h "$runner/src/"
if ! grep -q 'loops916.h' "$runner/src/tier3.cpp"; then
    patch --batch --fuzz=0 -d "$runner/src" -p1 < arm916/runtime.patch
fi
cp arm916/loops916.h arm910/metrics916.h "$runner/src/"

if ! grep -q 'outer918.h' "$runner/src/tier3.cpp"; then
    patch --batch --fuzz=0 -d "$runner/src" -p1 < arm914/outer918.patch
fi
cp arm914/outer918.h "$runner/src/"

if ! grep -q 'entry919.h' "$runner/src/tier3.cpp"; then
    patch --batch --fuzz=0 -d "$runner/src" -p1 < arm914/entry919.patch
fi
cp arm914/entry919.h "$runner/src/"
