#!/usr/bin/env bash
set -euo pipefail
project_root=$(cd -- "$(dirname -- "$0")" && pwd)
deps_root=${BPOP_DEPS_ROOT:-"$project_root/vendor"}
cmake_bin=${CMAKE_BIN:-cmake}
ninja_bin=${NINJA_BIN:-ninja}
ninja_bin=$(command -v "$ninja_bin")
: "${ANDROID_NDK_ROOT:?Set ANDROID_NDK_ROOT to the extracted Android NDK r27b}"
: "${ANDROID_BUILD_TOOLS:?Set ANDROID_BUILD_TOOLS to SDK Build Tools 35.0.0}"
: "${ANDROID_JAR:?Set ANDROID_JAR to the SDK Android 35 android.jar}"
: "${JAVA_HOME:?Set JAVA_HOME to JDK 17 or newer}"
bash "$project_root/tools/unpack.sh"
# Do not let the outer Git checkout override the archived framework ID.
export GIT_CEILING_DIRECTORIES="$(cd "$deps_root" && pwd -P)"
build_root="$project_root/build"
mkdir -p "$build_root"
"$cmake_bin" -S "$deps_root/SDL" -B "$build_root/sdl" -G Ninja \
    -DCMAKE_MAKE_PROGRAM="$ninja_bin" -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_TOOLCHAIN_FILE="$ANDROID_NDK_ROOT/build/cmake/android.toolchain.cmake" \
    -DANDROID_ABI=arm64-v8a -DANDROID_PLATFORM=android-28 -DANDROID_STL=c++_static \
    -DSDL_SHARED=ON -DSDL_STATIC=OFF -DSDL_TEST=OFF -DSDL_TESTS=OFF \
    -DCMAKE_SHARED_LINKER_FLAGS=-Wl,-z,max-page-size=16384 \
    -DCMAKE_INSTALL_PREFIX="$build_root/sdl-install"
"$cmake_bin" --build "$build_root/sdl" --target install -j "${BUILD_JOBS:-4}"
"$cmake_bin" -S "$deps_root/ndsrecomp/runner" -B "$build_root/native" -G Ninja \
    -DCMAKE_MAKE_PROGRAM="$ninja_bin" -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_TOOLCHAIN_FILE="$ANDROID_NDK_ROOT/build/cmake/android.toolchain.cmake" \
    -DANDROID_ABI=arm64-v8a -DANDROID_PLATFORM=android-28 -DANDROID_STL=c++_static \
    -DSDL2_DIR="$build_root/sdl-install/lib/cmake/SDL2" -DNDS_SDL_BACKEND=SDL2 \
    -DNDS_ENABLE_COMPUTE_RENDERER=OFF -DNDS_BOOTSTRAP_FIRMWARE=ON -DNDS_FREEBIOS_ONLY=ON \
    -DNDS_RECOMP_UI_ROOT="$deps_root/recomp-ui" -DNDS_MOBILE_ROOT="$project_root/native" \
    -DNDS_TITLE_BANK_DIR="$project_root/generated" \
    -DCMAKE_SHARED_LINKER_FLAGS=-Wl,-Bsymbolic-functions \
    -DNDS_TITLE_VERSION=bpop-0.2.6 \
    -DNDS_TITLE_ROM_SHA1=0479d4a27a41987942ee90dc954d85832f4eac93
"$cmake_bin" --build "$build_root/native" --target nds_runner -j "${BUILD_JOBS:-4}"
grep -Fxq '#define NDS_RUNNER_BUILD_ID "3a57236-dirty"' "$build_root/native/generated/nds_build_id.h" || {
    echo "Unexpected quick-save build ID. Review compatibility before packaging." >&2
    exit 1
}
if [[ ${BPOP_NATIVE_ONLY:-0} == 1 ]]; then exit 0; fi
python3 "$project_root/tools/package_apk.py" --build-tools "$ANDROID_BUILD_TOOLS" \
    --android-jar "$ANDROID_JAR" --jdk "$JAVA_HOME" --sdl "$deps_root/SDL" \
    --native "$build_root/native/libmain.so" --sdl-lib "$build_root/sdl-install/lib/libSDL2.so"
