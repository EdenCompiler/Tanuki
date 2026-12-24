# R37 — Lisp Foundry

This update focuses on the Leaf compiler and build tools while preserving the R36 mobile UI recovery. Gameplay, graphical resolution, saves and content are not intentionally changed.

## Numerical native compiler

The compiler emits exact-size LLVM vector groups for adjacent homogeneous records: 4+2 lanes for the six morph position/normal components. It loads every result before storing (including in-place morphs), never evaluates an extra padding lane, and retains strict f32 add/multiply order. Arbitrary/custom scalar expressions continue to use the original scalar lowering, including divisions, square roots, comparisons and selects. Parameter identifiers are also checked for collisions after normalization to LLVM names.

The host compiler frontend is now Common Lisp, using SBCL's FFI to LLVM, or the official NDK Clang executable. LLVM/Clang remains a build dependency only. The target game does not ship the compiler for these trusted numerical kernels. The ABI is unchanged (2); CPU/Lisp paths are retained.

```sh
sbcl --script tools/build-leaf-native.lisp --output dist/native/libleaf_kernels.so
sbcl --script tools/build-leaf-native.lisp --target aarch64-android \
    --clang "$NDK_CLANG" --output dist/android/lib/arm64-v8a/libleaf_kernels.so
# Optional measured size-selection; don't assume the smaller native library is faster.
sbcl --script tools/build-leaf-native.lisp --target aarch64-android \
    --clang "$NDK_CLANG" --size --output dist/native/compact.so
```

Verified x86_64 scalar/SIMD f32 bit equality on 15 record sizes including zero, tails and untouched fields. 20,000 x 8,192 records: host medians scalar 212 ms, explicit SIMD 204 ms; timing variance overlaps, so no strong speedup is claimed. ARM64 shared libs generated via both LLVM FFI and Clang paths. The independent freestanding ARM64 reference test (distance, blend, affine mesh, morph and untouched lanes) ran under QEMU user-mode and returned 0 for normal, size and Clang variants. This was ARM64 instruction execution, not an Android ROM or mobile FPS simulation. ARM shared libraries have 16 KiB aligned ELF segments; LLVM speed profile 2,856 B, size profile 2,408 B (15.7% smaller).

## Geometry asset compiler

V5 is a lossless representation of the same v4 shared vertex/index banks. Each 12-float vertex lane that is uniform across all records is emitted once, while nonconstant lanes are encoded in separate byte planes. Index buffers retain 16/32-bit selection and are byte-planar. The decoder restores the original interleaved arrays; no vertex quantization, decimation, texture reduction, or geometry changes. Older v1-v4 loaders remain accepted.

Actual R32 mesh archive (484 meshes) was converted by the new Lisp v2-to-v4 compiler, and its bytes matched both the historical Python compiler and R36 stock bank precisely. V4 -> v5 -> v4 byte-for-byte round-trip also matched; the actual Leaf reader independently checked all 484 unique meshes with equal vertices and indices.

| Stock geometry bank | V4 | V5 |
|---|---:|---:|
| Bytes before compression | 24,060,731 | 20,843,671 |
| Bytes using gzip -9 | 12,226,831 | 8,998,775 |
| Host SBCL load + native bulk-copy median | 20 ms | 44 ms |

Raw savings 3,217,060 bytes (13.4%); compressed savings 3,228,056 bytes (26.4%). The earlier R36 actual APK contained a deflated geometry bank of 12,197,181 B, so comparable archive compression indicates ~3.2 MB potential APK savings, **not the size of a newly built APK**. Only stock asset loading has additional byte-plane reconstruction; normal gameplay uses the original interleaved mesh arrays. V5 is opt-in (`LEAF_PACK_V5=1`) until Android startup and device testing establish the tradeoff.

```sh
sbcl --script tools/pack-meshes.lisp sculpts-v4.bin sculpts-v5.bin --v5
sbcl --script tools/pack-meshes.lisp sculpts-v5.bin sculpts-v4-roundtrip.bin
sbcl --script bin/r33-pack-check.lisp sculpts-v4.bin sculpts-v5.bin
```

## Spell frontend

Loom compilation now walks the remaining token count linearly without copying the entire input list or repeatedly measuring the tail. Diagnostics reuse the already compiled form rather than compiling it twice. Mandala parse reversal destructively reverses only locally allocated lists, not player input. 3,072 differential comparisons against the R36 lexer/compiler including malformed forms and partial drafts passed; original tokens were unchanged. In a 100,000-compile host microbenchmark median time 164.01 -> 92.00 ms; allocation 321,611,840 -> 225,611,312 B (29.85% lower). These are compiler-specific measurements, not frame rates.

## Clean source and Lisp tools

All 15 project-owned Python scripts were removed from the active source. Ten maintained replacements plus shared Lisp helpers handle numeric compiler builds, asset packing, mod packaging, icon generation, font RLE, title texture, ELF checking, RUNPATH relocation, baseline restore and device-profile testing; the low-end benchmark is Lisp as well. Historical R9/R28/R32 repackers and migration helpers no longer run on the current release and are retired in favor of the maintained baseline extractor/full build. No generated Python bytecode or interpreter dependency remains. Vendor command-line tools (zip/unzip, ImageMagick, Inkscape, readelf, Android SDK/NDK, taskset/prlimit) are explicit development dependencies. The font and icon regeneration paths were smoke tested without modifying the existing game assets; new font rasterization may differ from the old Pillow-based developer tool. The new title converter exactly reproduced the existing RGBA file. Two portable mod fixtures were byte-identical to the former tool. ELF RUNPATH relocation and ARM ELF checker passed. Emulator profile and log parser tested with I/O fixtures, not a booted Android OS. The previous full guide was relocated into docs, never discarded.

## Build R37

The previous computer session was replaced. The R36 source and APK were recovered and the exact ECL 26.5.5 host and ARM64 target runtime, libffi 3.4.8, NDK r27c and Build Tools 35 were rebuilt. The earlier private preview key was unavailable, so R37 has a fresh test certificate and a **separate package** (org.leaf.tanuki.r37app). Install alongside R36; it does not read or modify R36 private saves. The APK is 24,270,638 bytes, versus 27,453,230 bytes for R36. It was checked for CRC, version, 253 portable modules, six ARM64 ELF dependency closures, 16KiB alignment and v2/v3 signature. ECL 26.5.5 loaded the exact v5 asset reader and verified 484 meshes; the portable host load took 3609.7 ms for v5 versus 262.8 ms for v4 before native acceleration, so startup could be longer. Physical phone FPS and boot remain unverified.

On a host with the ECL 26.5.5 Android toolchain and original signing key, use the supported R36 baseline or full portable precompile:

```sh
sbcl --script tools/restore-android-baseline.lisp Tanuki-R36-Android-ARM64.apk
HOME="$PWD/dist/android/runtime-home" ecl -norc -shell mobile/recompile-r37-modules.lisp
# Set LEAF_TARGET_INFO, LEAF_TARGET_ROOT, LEAF_TARGET_LIBS and LEAF_CLANG
# using the ECL Android cross-toolchain. Rebuild both native modules.
HOME="$PWD/dist/android/runtime-home" ecl -norc -shell mobile/compile-native-hot.lisp
HOME="$PWD/dist/android/runtime-home" ecl -norc -shell mobile/compile-native-runtime.lisp
# Set ANDROID_BUILD_TOOLS, ANDROID_JAR, ANDROID_NDK_HOME, ANDROID_ECL_LIB,
# ANDROID_KEYSTORE, ANDROID_KEYSTORE_PASSWORD and LEAF_ANDROID_MANIFEST.
LEAF_ANDROID_MANIFEST=mobile/AndroidManifest-R37-recovery.xml \
  LEAF_PACK_V5=1 sbcl --script build-android.lisp
sbcl --script tools/check-android-elf.lisp dist/android/lib/arm64-v8a "$ANDROID_NDK_HOME"
```

Default AOT uses -O2; optional `LEAF_AOT_PROFILE=compact` selects -Os. The new section/link flags and R37 ECL AOT changes completed the APK build and ELF checks. The optional compact AOT profile remains untested. Do not reuse stale AOT objects across release/profile changes. The delivered test package ID is org.leaf.tanuki.r37app, version 37. The old R34/R35/R36 package may only be updated with its original certificate.

Full SBCL suites: Leaf 154/155; Tanuki 843/865, same pass totals as historical baseline; the 23 known historical failures are not represented as a clean suite. The dedicated compiler, mesh and ARM tests passed. No physical Moto G24 FPS is asserted. No commit/push was made.
