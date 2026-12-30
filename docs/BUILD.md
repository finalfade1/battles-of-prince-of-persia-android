# Build and verify v0.2.7

[Back to the Android guide](../README.md) · [Package checks](../validation/v0.2.7/packaging-checks.json) · [Test history](../REVIEW.md)

## Verify the download

Download the APK and `SHA256SUMS.txt` from the [same release](https://github.com/finalfade1/battles-of-prince-of-persia-android/releases/tag/v0.2.7). In that directory, run `sha256sum -c SHA256SUMS.txt` on Linux or `Get-FileHash .\Battles_of_Prince_of_Persia_v0.2.7.apk` in PowerShell. Android SDK Build Tools can verify the certificate with `apksigner verify --verbose --print-certs Battles_of_Prince_of_Persia_v0.2.7.apk`.

| Check | Release value |
| --- | --- |
| Android package | `org.finalfade.bpop` · version code 13 · API 28+ · arm64-v8a |
| APK size | 30,320,075 bytes |
| APK SHA-256 | `84273bf141dd425340c459fe63ea2db3844f2d1d0f25e272daed5a98218786a7` |
| Signing certificate SHA-256 | `a8f980486625a02885e0c0ea37aff56ae0bca776abdc730db9aa610cddd3159a` |

The ROM has a different [checksum](../README.md#install-and-play). Only the player needs a cartridge image. The source archives contain all 73 translated banks required to compile the runtime.

## Check the source

Use a clean checkout on Linux with Bash, GNU tar, XZ, patch, Python 3.11+, a C++20 compiler, the SDL2 runtime and JDK 17.

```sh
bash tools/unpack.sh
bash tools/test_host.sh
bash tools/test_save.sh
```

Unpacking checks both archives against [SHA256SUMS](../sources/SHA256SUMS), applies the mobile patches and the 0.2.7 decode cache and checks framework provenance and bank dispatch hashes. The save test uses the core serializer with synthetic device state. The desktop session probe requires a separate desktop runner and an explicit `--rom` path. Keep local captures and saves outside the checkout.

## Compile Android components

Install CMake 3.20+, Ninja, zip, unzip, the Android 35 platform, Build Tools 35.0.0 and NDK r27b. Set `JAVA_HOME` to JDK 17 and `ANDROID_HOME` to your SDK. Run from the repository root.

```sh
export ANDROID_NDK_ROOT="$ANDROID_HOME/ndk/27.1.12297006"
export ANDROID_BUILD_TOOLS="$ANDROID_HOME/build-tools/35.0.0"
export ANDROID_JAR="$ANDROID_HOME/platforms/android-35/android.jar"
export CMAKE_POLICY_VERSION_MINIMUM=3.5
BPOP_NATIVE_ONLY=1 BUILD_JOBS=3 bash build.sh
bash tools/build_launcher.sh
```

The [runtime](../.github/workflows/native.yml) and [launcher](../.github/workflows/launcher.yml) workflows compile the same components separately. To use their artifacts instead, extract `unsigned-launcher` to `build/` and `arm64-runtime` to `build/runtime/`. Use artifacts from matching source. For local compilation, stage the libraries as follows.

```sh
mkdir -p build/runtime
cp -L build/native/libmain.so build/sdl-install/lib/libSDL2.so build/runtime/
```

## Sign a development build

Use a test device or emulator with ARM64 support and no existing installation of this package. Android will reject a different signature over the released app. Uninstalling the release can erase progress.

```sh
mkdir -p build/lib/arm64-v8a
cp build/runtime/libmain.so build/runtime/libSDL2.so build/lib/arm64-v8a/
cp build/launcher-unsigned.apk build/combined.apk
(cd build && zip -q combined.apk lib/arm64-v8a/libmain.so lib/arm64-v8a/libSDL2.so)
"$ANDROID_BUILD_TOOLS/zipalign" -f -P 16 4 build/combined.apk build/aligned.apk
# Run once for a new development key. Keep it outside the checkout.
keytool -genkeypair -keystore "$HOME/bpop-dev.jks" -alias bpopdev -keyalg RSA -keysize 3072 -validity 10000
"$ANDROID_BUILD_TOOLS/apksigner" sign --ks "$HOME/bpop-dev.jks" --ks-key-alias bpopdev --out build/dev.apk build/aligned.apk
"$ANDROID_BUILD_TOOLS/apksigner" verify --verbose --print-certs build/dev.apk
```

The maintainer's update tools check the original signing certificate. The signing key is kept offline from the repository. The runtime also checks the quick-save identity `3a57236-dirty`. Review compatibility before changing that value or the serialized state format.

## Source and licensing

[Provenance](../provenance.json) lists pinned revisions and dispatch hashes. The vendor archive includes the original Android framework changes. Keep additional edits to the ignored source trees in reproducible patches. See [NOTICE.md](../NOTICE.md) and the [bundled notices](../android/assets/licenses) for component-specific terms. The game-derived banks and artwork retain their own rights.
