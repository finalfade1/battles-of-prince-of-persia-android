#!/usr/bin/env bash
# Compile only the Android shell. Local signing and native libraries stay separate.
set -euo pipefail
cd "$(dirname "$0")/.."
: "${ANDROID_HOME:?Set ANDROID_HOME to the SDK directory}"
bt="$ANDROID_HOME/build-tools/35.0.0"
api="$ANDROID_HOME/platforms/android-35/android.jar"
bash tools/unpack.sh
out=$(mktemp -d)
trap 'rm -rf "$out"' EXIT
mkdir -p "$out/classes" "$out/dex" build
find android/java vendor/SDL/android-project/app/src/main/java -name '*.java' | sort > "$out/inputs"
javac --release 8 -encoding UTF-8 -classpath "$api" -d "$out/classes" @"$out/inputs"
jar cf "$out/classes.jar" -C "$out/classes" .
"$bt/d8" --release --min-api 28 --lib "$api" --output "$out/dex" "$out/classes.jar"
"$bt/aapt2" compile --dir android/res -o "$out/res.zip"
manifest=android/AndroidManifest.xml
if [[ ${NDS_PROFILE046:-0} == 1 ]]; then
    python3 tools/profile046.py "$manifest" "$out/AndroidManifest.xml"
    manifest="$out/AndroidManifest.xml"
fi
"$bt/aapt2" link --manifest "$manifest" -I "$api" -A android/assets -o "$out/base.apk" "$out/res.zip"
zip -qj "$out/base.apk" "$out/dex/classes.dex"
"$bt/zipalign" -f -P 16 4 "$out/base.apk" build/launcher-unsigned.apk
"$bt/aapt" dump badging build/launcher-unsigned.apk > build/launcher-info.txt
head -n 12 build/launcher-info.txt
grep -q "package: name='org.finalfade.bpop'" build/launcher-info.txt
"$bt/aapt2" dump xmltree build/launcher-unsigned.apk --file res/drawable/app_icon.xml | tee build/launcher-icon.txt
grep -q 'adaptive-icon' build/launcher-icon.txt
unzip -p build/launcher-unsigned.apk res/drawable-nodpi-v4/prince_cover.webp > "$out/cover.webp" || unzip -p build/launcher-unsigned.apk res/drawable-nodpi/prince_cover.webp > "$out/cover.webp"
cmp android/res/drawable-nodpi/prince_cover.webp "$out/cover.webp"
