# Android build: R40

NativeActivity ARM64 application using Common Lisp ECL 26.5.5, portable Lisp
FASC and ARM64 ECL ahead-of-time modules. OpenGL ES 3, minimum API 26,
target 34, SDK platform 35. No Java/DEX application. The R40 preview package
`org.leaf.tanuki.r40preview` uses a development certificate distinct from
the earlier R39 release, so it installs alongside R39 without deleting saves.

## Verified incremental build

Requirements: host ECL 26.5.5 and SBCL, Android ARM64 ECL 26.5.5 SDK
headers/target-info, NDK r27c, Android platform 35, Build Tools 35, JDK,
zip/unzip, private development signing certificate. For the ECL cross
build, use the official ecl 26.5.5 source tag and
`src/util/android-arm64.cross_config` per ECL INSTALL, plus libffi 3.4.8.

    sbcl --script tools/restore-android-baseline.lisp Tanuki-R39-Android-ARM64.apk --reuse-launcher
    export HOME="$PWD/dist/android/runtime-home"
    export LEAF_R40_CHANGED="leaf-gl/visibility.lisp leaf-gl/renderer.lisp tanuki/flora.lisp tanuki/low-end.lisp tanuki/view.lisp tanuki/cinematic.lisp tanuki/world-generator.lisp"
    ecl -norc -shell mobile/recompile-r40-modules.lisp
    # Set LEAF_TARGET_INFO, LEAF_TARGET_ROOT, LEAF_TARGET_LIBS, LEAF_CLANG.
    # Link to the verified runtime libecl.so and libffi.so; bundled GC/GMP
    # have no separate Android shared library dependencies.
    export LEAF_TARGET_LINK_LIBS="-lecl -lffi -ldl -lm"
    ecl -norc -shell mobile/compile-native-hot.lisp
    ecl -norc -shell mobile/compile-native-runtime.lisp
    # Set ANDROID_BUILD_TOOLS, ANDROID_JAR, ANDROID_NDK_HOME, ANDROID_KEYSTORE,
    # ANDROID_KEYSTORE_PASSWORD using the private developer signing setup.
    LEAF_REUSE_R39_LAUNCHER=1 LEAF_PACK_V6=1 LEAF_ANDROID_MANIFEST=mobile/AndroidManifest-R40-preview.xml sbcl --script build-android.lisp
    sbcl --script tools/check-android-elf.lisp dist/android/lib/arm64-v8a "$ANDROID_NDK_HOME"

This route restores only verified R39 portable modules and prebaked stock assets,
plus the original native ECL launcher/runtime libraries. The seven modified
portable modules and both native AOT libraries are rebuilt from R40 source.
Mobile policy overrides are bundled from current R40 source; no on-phone
native compilation. Do not reuse a stale native game AOT library across releases.

`LEAF_REUSE_HOT_UNITS` and `LEAF_REUSE_UNITS` may identify unchanged object
groups when iterating inside the same release, after a full build of those
groups. Never reuse cached objects if their source inputs or ABI changed.
The builder requires R40 release markers and portable manifest. Normal full
build remains available using the mobile precompile/bake scripts and the
complete Android ECL target install using `ANDROID_ECL_LIB`.

Device checks remain required: cross-compilation, host ECL portable tests,
desktop GLES and package verification are not physical Moto G24 FPS results.
