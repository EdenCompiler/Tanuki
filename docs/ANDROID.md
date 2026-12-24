# Android build: R38

The current ARM64 Android NativeActivity app uses Common Lisp (ECL 26.5.5) and OpenGL ES 3 through CFFI. Game code stays Lisp. LLVM/NDK, SDK tools and vendor native glue are build dependencies. Minimum API 26, target 34, SDK platform 35.

## Build prerequisites
- SBCL, ECL 26.5.5 on host and ARM64 target runtime, libffi 3.4.8, CFFI and its Lisp dependencies.
- Android NDK r27c, SDK platform 35, Build Tools 35, JDK, zip/unzip.
- A private signing key. An update must use the same certificate and package ID. Never include the key, password or generated binaries in Git.

## Incremental build from verified R37

    sbcl --script tools/restore-android-baseline.lisp Tanuki-R37-Android-ARM64.apk
    export HOME="$PWD/dist/android/runtime-home"
    ecl -norc -shell mobile/recompile-r38-modules.lisp
    # Configure LEAF_TARGET_INFO, LEAF_TARGET_ROOT, LEAF_TARGET_LIBS, LEAF_CLANG,
    # optionally LEAF_TARGET_LINK_LIBS for the exact ARM64 ECL toolchain:
    ecl -norc -shell mobile/compile-native-hot.lisp
    ecl -norc -shell mobile/compile-native-runtime.lisp
    # Set ANDROID_BUILD_TOOLS, ANDROID_JAR, ANDROID_NDK_HOME, ANDROID_ECL_LIB,
    # ANDROID_KEYSTORE and ANDROID_KEYSTORE_PASSWORD.
    LEAF_PACK_V6=1 sbcl --script build-android.lisp
    sbcl --script tools/check-android-elf.lisp dist/android/lib/arm64-v8a "$ANDROID_NDK_HOME"

The builder verifies release stamps, requires both native libraries, aligns 16KiB ELF/ZIP entries and verifies the signed APK. Default APK manifest is mobile/AndroidManifest-R38.xml, package org.leaf.tanuki.r37app. A previous installation can be updated only with its original certificate. Never uninstall an older app to resolve a signature mismatch until saves are backed up.

For a full rebuild use mobile/bake-valley.lisp, mobile/bake-meshes.lisp, mobile/bake-textures.lisp and mobile/precompile.lisp rather than mixing different portable module versions.

## Device and host checks
The official ARM64 Android 14 emulator profile has 3 GB RAM and 720x1612 display; see tools/moto-g24-avd.lisp. An x86 host may reject this ARM64 image; do not infer Moto G24 performance from another ROM or desktop GLES. Native numerical tests run under QEMU user-mode but are not a booted Android OS. Test frame rates and thermal performance on the phone.

R38 meter: F frontier, HUD game HUD generation, SCN scene submission, UI full UI/presentation stage, HB base HUD packing, UB UI geometry assembly, UU buffer upload, UD UI draw submission, P90 frame interval.
