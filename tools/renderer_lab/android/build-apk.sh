#!/usr/bin/env bash
set -euo pipefail
runner=$(realpath "$1")
mkdir -p "$2"
out=$(realpath "$2")
src=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$src/../../.." && pwd)
: "${ANDROID_HOME:?Set ANDROID_HOME}"
: "${ANDROID_NDK_HOME:?Set ANDROID_NDK_HOME}"
tools="$ANDROID_HOME/build-tools/35.0.0"
jar="$ANDROID_HOME/platforms/android-35/android.jar"
test -f "$jar"
bash "$src/../build.sh" "$runner" "$out/native" android
mkdir -p "$out/classes" "$out/dex" "$out/package/lib/arm64-v8a" "$out/package/assets"
javac --release 8 -classpath "$jar" -d "$out/classes" "$src/MainActivity.java"
"$tools/d8" --min-api 28 --lib "$jar" --output "$out/dex" $(find "$out/classes" -name '*.class')
"$tools/aapt2" link -o "$out/unsigned.apk" --manifest "$src/AndroidManifest.xml" -I "$jar"
cp "$out/dex/classes.dex" "$out/package/"
cp "$out/native/libndslab.so" "$out/package/lib/arm64-v8a/"
cp "$src/../LICENSE-GPL-3.0.txt" "$out/package/assets/LICENSE-GPL-3.0.txt"
cp "$src/../SOURCE.txt" "$out/package/assets/SOURCE.txt"
(cd "$out/package" && zip -q -r "$out/unsigned.apk" classes.dex lib assets)
"$tools/zipalign" -P 16 -f 4 "$out/unsigned.apk" "$out/aligned.apk"
# Separate, disposable test key. Not the title's existing application ID/key.
keytool -genkeypair -keyalg RSA -keysize 2048 -validity 365 -keystore "$out/lab.jks" \
  -storepass android -keypass android -alias ndslab -dname 'CN=NDS renderer lab test' -noprompt
"$tools/apksigner" sign --ks "$out/lab.jks" --ks-pass pass:android --key-pass pass:android \
  --out "$out/NDS_Runtime_Recovery_Lab_v0.1.apk" "$out/aligned.apk"
"$tools/apksigner" verify --verbose --print-certs "$out/NDS_Runtime_Recovery_Lab_v0.1.apk"
"$tools/zipalign" -c -P 16 -v 4 "$out/NDS_Runtime_Recovery_Lab_v0.1.apk"
"$tools/aapt2" dump badging "$out/NDS_Runtime_Recovery_Lab_v0.1.apk"
(cd "$out" && sha256sum NDS_Runtime_Recovery_Lab_v0.1.apk > SHA256SUMS.txt)
