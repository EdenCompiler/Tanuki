# Android build: R42

NativeActivity ARM64 application using Common Lisp ECL 26.5.5, portable Lisp
FASC and ARM64 ECL ahead-of-time modules. OpenGL ES 3, minimum API 26,
target 34, SDK platform 35. No Java/DEX application. The R42 campaign preview package
`org.leaf.tanuki.r42preview` uses a development certificate distinct from
the earlier R41 preview, so it installs alongside R41 without deleting saves.

## Verified incremental build

Requirements: host ECL 26.5.5 and SBCL, Android ARM64 ECL 26.5.5 SDK
headers/target-info, NDK r27c, Android platform 35, Build Tools 35, JDK,
zip/unzip, private development signing certificate. For the ECL cross
build, use the official ecl 26.5.5 source tag and
`src/util/android-arm64.cross_config` per ECL INSTALL, plus libffi 3.4.8.

    sbcl --script tools/restore-android-baseline.lisp Tanuki-R41-Android-ARM64-Preview.apk --reuse-launcher
    export HOME="$PWD/dist/android/runtime-home"
    export LEAF_R42_CHANGED="tanuki/world.lisp tanuki/game.lisp tanuki/menu.lisp tanuki/save.lisp tanuki/step.lisp tanuki/ui.lisp tanuki/view.lisp tanuki/relationships.lisp tanuki/reputation.lisp tanuki/ruins.lisp tanuki/village-roads.lisp tanuki/world-generator.lisp mobile/tanuki-mobile.lisp"
    ecl -norc -shell mobile/recompile-r42-modules.lisp
    # Set LEAF_TARGET_INFO, LEAF_TARGET_ROOT, LEAF_TARGET_LIBS, LEAF_CLANG.
    # Link to the verified runtime libecl.so and libffi.so; bundled GC/GMP
    # have no separate Android shared library dependencies.
    export LEAF_TARGET_LINK_LIBS="-lecl -lffi -ldl -lm"
    ecl -norc -shell mobile/compile-native-hot.lisp
    ecl -norc -shell mobile/compile-native-runtime.lisp
    # Set ANDROID_BUILD_TOOLS, ANDROID_JAR, ANDROID_NDK_HOME, ANDROID_KEYSTORE,
    # ANDROID_KEYSTORE_PASSWORD using the private developer signing setup.
    LEAF_REUSE_R39_LAUNCHER=1 LEAF_PACK_V6=1 LEAF_ANDROID_MANIFEST=mobile/AndroidManifest-R42-preview.xml sbcl --script build-android.lisp
    sbcl --script tools/check-android-elf.lisp dist/android/lib/arm64-v8a "$ANDROID_NDK_HOME"

This route restores only verified R41 portable modules and prebaked stock assets,
plus the original native ECL launcher/runtime libraries. The modified
portable modules and both native AOT libraries are rebuilt from R42 source.
Mobile policy overrides are bundled from current R42 source; no on-phone
native compilation. Do not reuse a stale native game AOT library across releases.

`LEAF_REUSE_HOT_UNITS` and `LEAF_REUSE_UNITS` may identify unchanged object
groups when iterating inside the same release, after a full build of those
groups. Never reuse cached objects if their source inputs or ABI changed.
The builder requires R42 release markers and portable manifest. Normal full
build remains available using the mobile precompile/bake scripts and the
complete Android ECL target install using `ANDROID_ECL_LIB`.

Device checks remain required: cross-compilation, host ECL portable tests,
desktop GLES and package verification are not physical Moto G24 FPS results.

## Audio
R41 uses callback-free shared stereo AAudio at the device sample rate, with separate existing PCM-provider workers and output writer. The new mobile entry receives normal and parallel state snapshots, pauses on background/exit and reopens on resume or driver error. Original audio content is unchanged. Physical device audibility and FPS remain unverified.

## Campaign module ordering
R42 preserves the verified R41 portable module ordering and explicitly inserts campaign after pilgrimage and dialogue-personality after relationships; the module additions are listed in mobile/r42-module-additions.sexp. The 480km atlas uses lazily generated local districts and the original stock valley asset. Native AOT campaign and dialogue functions are rebuilt. New preview package isolates R41 saves.
