#!/bin/sh
# Native Android build. No Gradle, Java or Lisp sources.
# Set ANDROID_NDK_HOME, ANDROID_BUILD_TOOLS, ANDROID_JAR and signing variables.
set -eu
cd "$(dirname "$0")/.."
: "${ANDROID_NDK_HOME:?Set path to Android NDK}"
: "${ANDROID_BUILD_TOOLS:?Set path to Android SDK build-tools}"
: "${ANDROID_JAR:?Set path to Android platform android.jar}"
: "${ANDROID_KEYSTORE:?Set path to your signing keystore}"
: "${ANDROID_KEY_ALIAS:?Set key alias}"
: "${ANDROID_KEYSTORE_PASSWORD:?Set keystore password in environment}"
HOST_TAG=${ANDROID_HOST_TAG:-linux-x86_64}
CLANG="$ANDROID_NDK_HOME/toolchains/llvm/prebuilt/$HOST_TAG/bin/aarch64-linux-android26-clang"
GLUE="$ANDROID_NDK_HOME/sources/android/native_app_glue"
OUT=build/android
mkdir -p "$OUT/lib/arm64-v8a" "$OUT/assets"
cp -R mods "$OUT/assets/"
"$CLANG" -std=c11 -O2 -fPIC -shared -I"$GLUE" -D_POSIX_C_SOURCE=200809L \
 Leaf/*.c Leaf-gl/renderer.c Tanuki/*.c Leaf-mobile/android.c Leaf-mobile/touch.c Leaf-mobile/audio_android.c "$GLUE/android_native_app_glue.c" \
 -Wl,-u,ANativeActivity_onCreate -Wl,-z,max-page-size=16384 -lEGL -lGLESv2 -lOpenSLES -landroid -llog -ldl -lm -o "$OUT/lib/arm64-v8a/libtanuki.so"
"$ANDROID_BUILD_TOOLS/aapt2" compile --dir Leaf-mobile/res -o "$OUT/resources.zip"
"$ANDROID_BUILD_TOOLS/aapt2" link -o "$OUT/unsigned.apk" -I "$ANDROID_JAR" --manifest Leaf-mobile/AndroidManifest.xml -A "$OUT/assets" --auto-add-overlay -R "$OUT/resources.zip"
(cd "$OUT" && zip -q -0 unsigned.apk lib/arm64-v8a/libtanuki.so)
"$ANDROID_BUILD_TOOLS/zipalign" -f -P 16 4 "$OUT/unsigned.apk" "$OUT/aligned.apk"
"$ANDROID_BUILD_TOOLS/apksigner" sign --ks "$ANDROID_KEYSTORE" --ks-key-alias "$ANDROID_KEY_ALIAS" --ks-pass env:ANDROID_KEYSTORE_PASSWORD --out "$OUT/Tanuki-Native-C.apk" "$OUT/aligned.apk"
"$ANDROID_BUILD_TOOLS/apksigner" verify "$OUT/Tanuki-Native-C.apk"
