# Android C NativeActivity build

This preview uses only the C NDK runtime and platform NativeActivity. It uses
EGL/GLES2 graphics and OpenSL ES audio, with a capped 1152-pixel-wide landscape
surface on larger displays. No Lisp/ECL runtime, Gradle project or Java source
is bundled.

Build requirements:
- Android NDK r27c or compatible C11 toolchain
- Android platform 35 android.jar and Build Tools 35
- your development or release signing key

Set these environment variables in your shell:
```sh
export ANDROID_NDK_HOME=/path/to/android-ndk-r27c
export ANDROID_BUILD_TOOLS=/path/to/build-tools/35.0.0
export ANDROID_JAR=/path/to/platforms/android-35/android.jar
export ANDROID_KEYSTORE=/path/to/developer-key.p12
export ANDROID_KEY_ALIAS=yourAlias
# Set ANDROID_KEYSTORE_PASSWORD securely in your local shell.
./Leaf-mobile/build-android.sh
```

The resulting APK is `build/android/Tanuki-Native-C.apk`.
ABI arm64-v8a, minimum Android 8.0 (API26), target 34. This is a preview build,
not a production release or a substitute for device testing. The prior
R9 APK remains installed under its own package name. The new APK is tiny
because models, audio, shaders and terrain are generated from C and it
contains no language VM or massive data packs.

The desktop Linux render/playtest and Android ARM64 CPU regression tests
can be performed in the development environment. A real Android phone or
full Android emulator is still necessary to verify EGL window events, actual
GPU time, touch behaviour, audio output and thermal/memory performance.
