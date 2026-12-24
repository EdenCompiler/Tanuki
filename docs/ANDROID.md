# Android build: R57

R57 uses ECL 26.5.5, OpenGL ES 3, Android API 26 minimum and target 34,
SDK platform 35, build-tools 35, and NDK r27c. Its ARM64 NativeActivity
preview (`org.leaf.tanuki.r57preview`, version 57/5.7-mobile-alpha) installs
separately from R56. No Java/DEX application. The bilingual localization update leaves the verified static valley pack unchanged.

Reproduce the incremental mobile build using the verified R56 APK and the
cross-toolchain setup described below:

    sbcl --script tools/restore-android-baseline.lisp Tanuki-R56-Android-ARM64-Preview.apk --reuse-launcher
    export HOME="$PWD/dist/android/runtime-home"
    export LEAF_R57_CHANGED="leaf-mobile/touch.lisp mobile/tanuki-mobile.lisp tanuki/analysis.lisp tanuki/arena-trials.lisp tanuki/campaign.lisp tanuki/cho-companion.lisp tanuki/civilization.lisp tanuki/coach.lisp tanuki/combat.lisp tanuki/dialogue-personality.lisp tanuki/duel.lisp tanuki/dungeons.lisp tanuki/economy-ui.lisp tanuki/economy.lisp tanuki/frontier.lisp tanuki/game.lisp tanuki/gear-ui.lisp tanuki/gear.lisp tanuki/glyph.lisp tanuki/grimoire-ui.lisp tanuki/heritage.lisp tanuki/life-simulation.lisp tanuki/localization.lisp tanuki/lore.lisp tanuki/magic-progression.lisp tanuki/mastery.lisp tanuki/menu.lisp tanuki/pilgrimage.lisp tanuki/population.lisp tanuki/primer.lisp tanuki/progression-adventure.lisp tanuki/progression-mastery.lisp tanuki/progression-ui.lisp tanuki/relationships.lisp tanuki/reputation.lisp tanuki/ruins.lisp tanuki/save.lisp tanuki/school-dsl.lisp tanuki/shrines.lisp tanuki/skill-tree-ui.lisp tanuki/ui.lisp tanuki/view.lisp tanuki/wardrobe.lisp tanuki/world-generator.lisp"
    ecl -norc -shell mobile/recompile-r57-modules.lisp
    # Set LEAF_TARGET_INFO, LEAF_TARGET_ROOT, LEAF_TARGET_LIBS, LEAF_CLANG.
    export LEAF_TARGET_LINK_LIBS="-lecl -lffi -ldl -lm"
    ecl -norc -shell mobile/compile-native-hot.lisp
    ecl -norc -shell mobile/compile-native-runtime.lisp
    # Reuse the static valley only after verifying the hash and unchanged static inputs.
    sha256sum dist/android/precompiled/valley.bin
    # Expected: 98686aa3656636ddf1edf898b8eb58b604060bf4d9f6603b52769fff9f6c4e44
    printf 'R57 verified unchanged R56 static valley\n' > dist/android/valley-r57.ok
    # Set ANDROID_BUILD_TOOLS, ANDROID_JAR, ANDROID_NDK_HOME, ANDROID_KEYSTORE,
    # ANDROID_KEYSTORE_PASSWORD using the private developer signing setup.
    LEAF_REUSE_R39_LAUNCHER=1 LEAF_PACK_V6=1 LEAF_ANDROID_MANIFEST=mobile/AndroidManifest-R57-preview.xml sbcl --script build-android.lisp
    sbcl --script tools/check-android-elf.lisp dist/android/lib/arm64-v8a "$ANDROID_NDK_HOME"

Both game AOT libraries are rebuilt from R57 source; the current mobile entry,
UI and portable fallback use the same gameplay and performance policies. Native controls support simultaneous movement, camera and actions, a contextual spell workbench, direct conversation choices and an optional keyboard. Physical phone
performance and audio remain unverified.

### Repeatable host-only mobile CPU checks

Stage the packed release assets under a disposable HOME (never an existing
player save folder), then run from the project root:

    mkdir -p /tmp/tanuki-cpu-check/leaf-app
    cp dist/android/assets/sculpts.bin /tmp/tanuki-cpu-check/
    cp dist/android/precompiled/{valley,albedo}.bin /tmp/tanuki-cpu-check/leaf-app/
    HOME=/tmp/tanuki-cpu-check taskset -c 0,1 prlimit --as=3221225472:3221225472 ecl -norc -shell tests/r55-mobile-cpu-benchmark.lisp
    HOME=/tmp/tanuki-cpu-check taskset -c 0,1 prlimit --as=3221225472:3221225472 ecl -norc -shell tests/r55-mobile-pipeline-stability.lisp

The 100-frame fixture uses the signed release's portable modules and Android
policy code, authentic touch movement/camera and baked streaming data. It
reports cold world setup, warm CPU step/frame construction quantiles, batch
and triangle counts, and streaming residency. The 3 GiB address-space bound
and two-core host affinity are deliberately constrained, but the x86 host,
portable ECL fallback, and absence of physical Mali GPU rendering mean
these are not Moto G24 FPS, memory usage, native AOT or thermal measurements.

### R54 → R55 controlled host results

One sequential, unloaded comparison used the same x86 host ECL 26.5.5,
CPU cores 0 and 1, 3 GiB virtual address-space cap, fresh isolated homes,
identical baked sculpt/valley bytes, 100 touch-driven frames and 90 warm
samples (first 10 excluded). Simulation movement was 11.98 m in each run.

| Metric (host CPU only) | R54 | R55 |
| --- | ---: | ---: |
| Simulation median | 12.05 ms | 7.72 ms |
| Simulation p90 | 22.79 ms | 19.74 ms |
| Frame construction median | 35.47 ms | 27.30 ms |
| Frame construction p90 | 73.31 ms | 54.25 ms |
| Mean HUD stage | 17.81 ms | 7.09 ms |
| Mean entity preparation stage | 8.62 ms | 9.95 ms |
| Cold world setup | 782.5 ms | 761.3 ms |
| First cold frame construction | 943.95 ms | 840.86 ms |
| Warm p50/p90 triangle counts | 90,891 / 94,111 | 90,891 / 94,111 |
| Warm p50/p90 batch counts | 223 / 223 | 223 / 223 |

Both runs retained 118/9,756 stock batches, 35/354 meshes, and opened four
stream packets. Both used the portable bytecode runtime and prepared actual
frame descriptions, but did not submit physical GPU draws. Native ARM64
device FPS, thermal throttling, memory use, audio, and installation behavior
are **not** inferred from these measurements. One noisy preliminary R55 run
overlapping compilation showed higher p90; the table is the deliberate
unloaded repeat. The separate live parallel test completed 24 ordered
movement frames and stopped its workers cleanly on opening the journal.

## Historical R54 release notes

R54 uses ECL 26.5.5, OpenGL ES 3, Android API 26 minimum and target 34,
SDK platform 35, build-tools 35, and NDK r27c. Its ARM64 NativeActivity
preview (`org.leaf.tanuki.r54preview`, version 54/5.4-mobile-alpha) installs
separately from R53. No Java/DEX application. Narrative presentation states are
computed from persistent state, leaving the verified static valley pack
unchanged.

Reproduce the incremental mobile build using the verified R53 APK and the
cross-toolchain setup described below:

    sbcl --script tools/restore-android-baseline.lisp Tanuki-R53-Android-ARM64-Preview.apk --reuse-launcher
    export HOME="$PWD/dist/android/runtime-home"
    export LEAF_R54_CHANGED="tanuki/campaign.lisp tanuki/cinematic.lisp tanuki/civilization.lisp tanuki/dungeons.lisp tanuki/frontier.lisp tanuki/game.lisp tanuki/localization.lisp tanuki/progression-adventure.lisp tanuki/relationships.lisp tanuki/save.lisp tanuki/ui-actions.lisp tanuki/ui.lisp tanuki/view.lisp tanuki/world-generator.lisp"
    ecl -norc -shell mobile/recompile-r54-modules.lisp
    # Set LEAF_TARGET_INFO, LEAF_TARGET_ROOT, LEAF_TARGET_LIBS, LEAF_CLANG.
    export LEAF_TARGET_LINK_LIBS="-lecl -lffi -ldl -lm"
    ecl -norc -shell mobile/compile-native-hot.lisp
    ecl -norc -shell mobile/compile-native-runtime.lisp
    # Reuse the static valley only after verifying the hash and unchanged static inputs.
    sha256sum dist/android/precompiled/valley.bin
    # Expected: 98686aa3656636ddf1edf898b8eb58b604060bf4d9f6603b52769fff9f6c4e44
    printf 'R54 verified unchanged R53 static valley\n' > dist/android/valley-r54.ok
    # Set ANDROID_BUILD_TOOLS, ANDROID_JAR, ANDROID_NDK_HOME, ANDROID_KEYSTORE,
    # ANDROID_KEYSTORE_PASSWORD using the private developer signing setup.
    LEAF_REUSE_R39_LAUNCHER=1 LEAF_PACK_V6=1 LEAF_ANDROID_MANIFEST=mobile/AndroidManifest-R54-preview.xml sbcl --script build-android.lisp
    sbcl --script tools/check-android-elf.lisp dist/android/lib/arm64-v8a "$ANDROID_NDK_HOME"

Both game AOT libraries are rebuilt from R54 source; the current mobile entry,
UI and portable fallback use the same narrative presentation and game data. Native controls support simultaneous movement, camera and actions, a contextual spell workbench, direct conversation choices and an optional keyboard. Physical phone
performance and audio remain unverified.

## Historical R53 release notes

R53 uses ECL 26.5.5, OpenGL ES 3, Android API 26 minimum and target 34,
SDK platform 35, build-tools 35, and NDK r27c. Its ARM64 NativeActivity
preview (`org.leaf.tanuki.r53preview`, version 53/5.3-mobile-alpha) installs
separately from R52. No Java/DEX application. Authored exploration states are
computed from persistent state, leaving the verified static valley pack
unchanged.

Reproduce the incremental mobile build using the verified R52 APK and the
cross-toolchain setup described below:

    sbcl --script tools/restore-android-baseline.lisp Tanuki-R52-Android-ARM64-Preview.apk --reuse-launcher
    export HOME="$PWD/dist/android/runtime-home"
    export LEAF_R53_CHANGED="tanuki/cho-companion.lisp tanuki/game.lisp tanuki/minimap.lisp tanuki/progression-adventure.lisp tanuki/progression-mastery.lisp tanuki/progression-ui.lisp tanuki/school-dsl.lisp tanuki/traversal.lisp tanuki/ui-actions.lisp tanuki/ui.lisp tanuki/world-generator.lisp"
    ecl -norc -shell mobile/recompile-r53-modules.lisp
    # Set LEAF_TARGET_INFO, LEAF_TARGET_ROOT, LEAF_TARGET_LIBS, LEAF_CLANG.
    export LEAF_TARGET_LINK_LIBS="-lecl -lffi -ldl -lm"
    ecl -norc -shell mobile/compile-native-hot.lisp
    ecl -norc -shell mobile/compile-native-runtime.lisp
    # Reuse the static valley only after verifying the hash and unchanged static inputs.
    sha256sum dist/android/precompiled/valley.bin
    # Expected: 98686aa3656636ddf1edf898b8eb58b604060bf4d9f6603b52769fff9f6c4e44
    printf 'R53 verified unchanged R52 static valley\n' > dist/android/valley-r53.ok
    # Set ANDROID_BUILD_TOOLS, ANDROID_JAR, ANDROID_NDK_HOME, ANDROID_KEYSTORE,
    # ANDROID_KEYSTORE_PASSWORD using the private developer signing setup.
    LEAF_REUSE_R39_LAUNCHER=1 LEAF_PACK_V6=1 LEAF_ANDROID_MANIFEST=mobile/AndroidManifest-R53-preview.xml sbcl --script build-android.lisp
    sbcl --script tools/check-android-elf.lisp dist/android/lib/arm64-v8a "$ANDROID_NDK_HOME"

Both game AOT libraries are rebuilt from R53 source; the current mobile entry,
UI and portable fallback use the same exploration and encounter data. Native controls support simultaneous movement, camera and actions, a contextual spell workbench, direct conversation choices and an optional keyboard. Physical phone
performance and audio remain unverified.

## Historical R52 release notes

R52 uses ECL 26.5.5, OpenGL ES 3, Android API 26 minimum and target 34,
SDK platform 35, build-tools 35, and NDK r27c. Its ARM64 NativeActivity
preview (`org.leaf.tanuki.r52preview`, version 52/5.2-mobile-alpha) installs
separately from R51. No Java/DEX application. Companion, relationship and touch-interface states are
computed from persistent state, leaving the verified static valley pack
unchanged.

Reproduce the incremental mobile build using the verified R51 APK and the
cross-toolchain setup described below:

    sbcl --script tools/restore-android-baseline.lisp Tanuki-R51-Android-ARM64-Preview.apk --reuse-launcher
    export HOME="$PWD/dist/android/runtime-home"
    export LEAF_R52_CHANGED="leaf-mobile/touch.lisp mobile/tanuki-mobile.lisp tanuki/cho-companion.lisp tanuki/dialogue-personality.lisp tanuki/game.lisp tanuki/grimoire-ui.lisp tanuki/relationships.lisp tanuki/ui-actions.lisp tanuki/ui.lisp tanuki/view.lisp"
    ecl -norc -shell mobile/recompile-r52-modules.lisp
    # Set LEAF_TARGET_INFO, LEAF_TARGET_ROOT, LEAF_TARGET_LIBS, LEAF_CLANG.
    export LEAF_TARGET_LINK_LIBS="-lecl -lffi -ldl -lm"
    ecl -norc -shell mobile/compile-native-hot.lisp
    ecl -norc -shell mobile/compile-native-runtime.lisp
    # Reuse the static valley only after verifying the hash and unchanged static inputs.
    sha256sum dist/android/precompiled/valley.bin
    # Expected: 98686aa3656636ddf1edf898b8eb58b604060bf4d9f6603b52769fff9f6c4e44
    printf 'R52 verified unchanged R51 static valley\n' > dist/android/valley-r52.ok
    # Set ANDROID_BUILD_TOOLS, ANDROID_JAR, ANDROID_NDK_HOME, ANDROID_KEYSTORE,
    # ANDROID_KEYSTORE_PASSWORD using the private developer signing setup.
    LEAF_REUSE_R39_LAUNCHER=1 LEAF_PACK_V6=1 LEAF_ANDROID_MANIFEST=mobile/AndroidManifest-R52-preview.xml sbcl --script build-android.lisp
    sbcl --script tools/check-android-elf.lisp dist/android/lib/arm64-v8a "$ANDROID_NDK_HOME"

Both game AOT libraries are rebuilt from R52 source; the current mobile entry,
UI and portable fallback use the same companion, spell and relationship data. Native controls support simultaneous movement, camera and actions, a contextual spell workbench, direct conversation choices and an optional keyboard. Physical phone
performance and audio remain unverified.

## Historical R51 release notes

R51 uses ECL 26.5.5, OpenGL ES 3, Android API 26 minimum and target 34,
SDK platform 35, build-tools 35, and NDK r27c. Its ARM64 NativeActivity
preview (`org.leaf.tanuki.r51preview`, version 51/5.1-mobile-alpha) installs
separately from R50. No Java/DEX application. Progression and research are
computed from persistent state, leaving the verified static valley pack
unchanged.

Reproduce the incremental mobile build using the verified R50 APK and the
cross-toolchain setup described below:

    sbcl --script tools/restore-android-baseline.lisp Tanuki-R50-Android-ARM64-Preview.apk --reuse-launcher
    export HOME="$PWD/dist/android/runtime-home"
    export LEAF_R51_CHANGED="tanuki/gear-ui.lisp tanuki/gear.lisp tanuki/grimoire-ui.lisp tanuki/magic-progression.lisp tanuki/models.lisp tanuki/progression-mastery.lisp tanuki/progression-ui.lisp tanuki/save.lisp tanuki/serpent-hero.lisp"
    ecl -norc -shell mobile/recompile-r51-modules.lisp
    # Set LEAF_TARGET_INFO, LEAF_TARGET_ROOT, LEAF_TARGET_LIBS, LEAF_CLANG.
    export LEAF_TARGET_LINK_LIBS="-lecl -lffi -ldl -lm"
    ecl -norc -shell mobile/compile-native-hot.lisp
    ecl -norc -shell mobile/compile-native-runtime.lisp
    # Reuse the static valley only after verifying the hash and unchanged static inputs.
    sha256sum dist/android/precompiled/valley.bin
    # Expected: 98686aa3656636ddf1edf898b8eb58b604060bf4d9f6603b52769fff9f6c4e44
    printf 'R51 verified unchanged R50 static valley\n' > dist/android/valley-r51.ok
    # Set ANDROID_BUILD_TOOLS, ANDROID_JAR, ANDROID_NDK_HOME, ANDROID_KEYSTORE,
    # ANDROID_KEYSTORE_PASSWORD using the private developer signing setup.
    LEAF_REUSE_R39_LAUNCHER=1 LEAF_PACK_V6=1 LEAF_ANDROID_MANIFEST=mobile/AndroidManifest-R51-preview.xml sbcl --script build-android.lisp
    sbcl --script tools/check-android-elf.lisp dist/android/lib/arm64-v8a "$ANDROID_NDK_HOME"

Both game AOT libraries are rebuilt from R51 source; the current mobile entry,
UI and portable fallback use the same progression data. Physical phone
performance and audio remain unverified.

## Historical R50 release notes


R50 uses ECL 26.5.5, OpenGL ES 3, Android API 26 minimum and target 34,
SDK platform 35, build-tools 35, and NDK r27c. Its ARM64 NativeActivity
preview (`org.leaf.tanuki.r50preview`, version 50/5.0-mobile-alpha) installs
separately from R49. No Java/DEX application. The expanded dungeon rooms,
mechanisms and dynamic scenery are generated from dungeon state, leaving the
verified static valley pack unchanged.

Reproduce the incremental mobile build using the verified R49 APK and the
cross-toolchain setup described below:

    sbcl --script tools/restore-android-baseline.lisp Tanuki-R49-Android-ARM64-Preview.apk --reuse-launcher
    export HOME="$PWD/dist/android/runtime-home"
    export LEAF_R50_CHANGED="tanuki/dungeons.lisp tanuki/game.lisp tanuki/progression-adventure.lisp tanuki/progression-ui.lisp"
    ecl -norc -shell mobile/recompile-r50-modules.lisp
    # Set LEAF_TARGET_INFO, LEAF_TARGET_ROOT, LEAF_TARGET_LIBS, LEAF_CLANG.
    export LEAF_TARGET_LINK_LIBS="-lecl -lffi -ldl -lm"
    ecl -norc -shell mobile/compile-native-hot.lisp
    ecl -norc -shell mobile/compile-native-runtime.lisp
    # Reuse the static valley only after verifying the hash and unchanged static inputs.
    sha256sum dist/android/precompiled/valley.bin
    # Expected: 98686aa3656636ddf1edf898b8eb58b604060bf4d9f6603b52769fff9f6c4e44
    printf 'R50 verified unchanged R49 static valley\n' > dist/android/valley-r50.ok
    # Set ANDROID_BUILD_TOOLS, ANDROID_JAR, ANDROID_NDK_HOME, ANDROID_KEYSTORE,
    # ANDROID_KEYSTORE_PASSWORD using the private developer signing setup.
    LEAF_REUSE_R39_LAUNCHER=1 LEAF_PACK_V6=1 LEAF_ANDROID_MANIFEST=mobile/AndroidManifest-R50-preview.xml sbcl --script build-android.lisp
    sbcl --script tools/check-android-elf.lisp dist/android/lib/arm64-v8a "$ANDROID_NDK_HOME"

Both game AOT libraries are rebuilt from R50 source and the current dungeon
geometry passes through the mobile rendering policy. Physical phone performance
and audio remain unverified.

## Historical R49 release notes


R49 uses ECL 26.5.5, OpenGL ES 3, Android API 26 minimum and target 34,
SDK platform 35, build-tools 35, and NDK r27c. Its ARM64 NativeActivity
preview (`org.leaf.tanuki.r49preview`, version 49/4.9-mobile-alpha) has a
separate development signature from R48. No Java/DEX application.
The new regional narrative quests and evidence sites are live state and
geometry; the verified R48 static valley cache remains unchanged.

Reproduce the incremental mobile build using the verified R48 APK and the
cross-toolchain setup described below:

    sbcl --script tools/restore-android-baseline.lisp Tanuki-R48-Android-ARM64-Preview.apk --reuse-launcher
    export HOME="$PWD/dist/android/runtime-home"
    export LEAF_R49_CHANGED="tanuki/campaign.lisp tanuki/game.lisp tanuki/progression-adventure.lisp tanuki/view.lisp"
    ecl -norc -shell mobile/recompile-r49-modules.lisp
    # Set LEAF_TARGET_INFO, LEAF_TARGET_ROOT, LEAF_TARGET_LIBS, LEAF_CLANG.
    export LEAF_TARGET_LINK_LIBS="-lecl -lffi -ldl -lm"
    ecl -norc -shell mobile/compile-native-hot.lisp
    ecl -norc -shell mobile/compile-native-runtime.lisp
    # Reuse the static valley only after verifying the hash and unchanged static inputs.
    sha256sum dist/android/precompiled/valley.bin
    # Expected: 98686aa3656636ddf1edf898b8eb58b604060bf4d9f6603b52769fff9f6c4e44
    printf 'R49 verified unchanged R48 static valley\n' > dist/android/valley-r49.ok
    # Set ANDROID_BUILD_TOOLS, ANDROID_JAR, ANDROID_NDK_HOME, ANDROID_KEYSTORE,
    # ANDROID_KEYSTORE_PASSWORD using the private developer signing setup.
    LEAF_REUSE_R39_LAUNCHER=1 LEAF_PACK_V6=1 LEAF_ANDROID_MANIFEST=mobile/AndroidManifest-R49-preview.xml sbcl --script build-android.lisp
    sbcl --script tools/check-android-elf.lisp dist/android/lib/arm64-v8a "$ANDROID_NDK_HOME"

Both game AOT libraries are rebuilt from R49 source. The changed Android
streaming policy is included as source in the compiled bundle and in the
native scene group. Physical phone performance remains unverified.

## Historical R48 release notes


R48 is an ARM64 NativeActivity preview (`org.leaf.tanuki.r48preview`, version
48/4.8-mobile-alpha), with its private development signature, separate from R47.
It uses ECL 26.5.5, GLES 3, API 26 minimum and target 34, SDK platform 35 and
NDK r27c. No Java/DEX application. The R47 static valley cache is unchanged:
all regional restoration rites, habitats, resources, and recovered gates are
computed from live campaign state.

For a verified incremental build from the signed R47 APK, use the existing
cross-toolchain environment described below and the R48 release scripts:

    sbcl --script tools/restore-android-baseline.lisp Tanuki-R47-Android-ARM64-Preview.apk --reuse-launcher
    export HOME="$PWD/dist/android/runtime-home"
    export LEAF_R48_CHANGED="leaf/mat4.lisp tanuki/campaign.lisp tanuki/ecosystem.lisp tanuki/game.lisp tanuki/gear.lisp tanuki/opening-layout.lisp tanuki/progression-adventure.lisp tanuki/ruins.lisp tanuki/view.lisp tanuki/world-generator.lisp tanuki/world.lisp"
    ecl -norc -shell mobile/recompile-r48-modules.lisp
    # Set LEAF_TARGET_INFO, LEAF_TARGET_ROOT, LEAF_TARGET_LIBS, LEAF_CLANG.
    export LEAF_TARGET_LINK_LIBS="-lecl -lffi -ldl -lm"
    ecl -norc -shell mobile/compile-native-hot.lisp
    ecl -norc -shell mobile/compile-native-runtime.lisp
    # Reuse the verified static valley only after checking its hash and no static-input changes.
    sha256sum dist/android/precompiled/valley.bin
    # Expected: 98686aa3656636ddf1edf898b8eb58b604060bf4d9f6603b52769fff9f6c4e44
    printf 'R48 verified unchanged R47 static valley\n' > dist/android/valley-r48.ok
    # Set ANDROID_BUILD_TOOLS, ANDROID_JAR, ANDROID_NDK_HOME, ANDROID_KEYSTORE,
    # ANDROID_KEYSTORE_PASSWORD using the private developer signing setup.
    LEAF_REUSE_R39_LAUNCHER=1 LEAF_PACK_V6=1 LEAF_ANDROID_MANIFEST=mobile/AndroidManifest-R48-preview.xml sbcl --script build-android.lisp
    sbcl --script tools/check-android-elf.lisp dist/android/lib/arm64-v8a "$ANDROID_NDK_HOME"

Do not carry over game AOT libraries from R47. Both are compiled from R48
source. `leaf/mat4.lisp` is deliberately refreshed with the game modules so the
portable path includes the current transform helpers, even if native
acceleration must be disabled after a device interruption. Physical phone
performance and audio playback still require on-device verification.

## Historical R42 setup and compiler requirements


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
