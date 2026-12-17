#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
: "${ANDROID_NDK:?Set ANDROID_NDK to the Android NDK directory}"
: "${ANDROID_BUILD_TOOLS:?Set ANDROID_BUILD_TOOLS to an SDK build-tools directory}"
: "${ANDROID_JAR:?Set ANDROID_JAR to the SDK platform android.jar}"
: "${POCKET_SIGNING_KEY:?Set POCKET_SIGNING_KEY to the signing keystore path}"
: "${POCKET_SIGNING_PASS_FILE:?Set POCKET_SIGNING_PASS_FILE to a private keystore password file}"
output="${1:-./PocketChess.apk}"
work=$(mktemp -d);trap 'rm -rf "$work"' EXIT
mkdir -p "$work/classes" "$work/dex" "$work/lib/armeabi-v7a" "$work/lib/arm64-v8a" "$work/lib/x86_64"
ndk="$ANDROID_NDK/toolchains/llvm/prebuilt/linux-x86_64/bin"
for entry in 'armv7a-linux-androideabi24:armeabi-v7a' 'aarch64-linux-android24:arm64-v8a' 'x86_64-linux-android24:x86_64'; do
 abi=${entry##*:};target=${entry%%:*};"$ndk/$target-clang++" -std=c++17 -O2 -DNDEBUG -fPIC -fvisibility=hidden -shared -static-libstdc++ -Wl,--strip-all ../chess.cpp ../engine.cpp native.cpp -o "$work/lib/$abi/libpocket.so"
done
javac --release 8 -classpath "$ANDROID_JAR" -d "$work/classes" src/com/pocketchess/MainActivity.java
"$ANDROID_BUILD_TOOLS/d8" --lib "$ANDROID_JAR" --min-api 24 --release --output "$work/dex" $(find "$work/classes" -name '*.class')
"$ANDROID_BUILD_TOOLS/aapt" package -f -M AndroidManifest.xml -I "$ANDROID_JAR" -A assets -F "$work/unsigned.apk"
cp "$work/dex/classes.dex" "$work/classes.dex"
(cd "$work" && zip -q unsigned.apk classes.dex lib/*/*.so)
"$ANDROID_BUILD_TOOLS/zipalign" -f 4 "$work/unsigned.apk" "$work/aligned.apk"
"$ANDROID_BUILD_TOOLS/apksigner" sign --ks "$POCKET_SIGNING_KEY" --ks-pass "file:$POCKET_SIGNING_PASS_FILE" --out "$output" "$work/aligned.apk"
"$ANDROID_BUILD_TOOLS/apksigner" verify --verbose "$output"
