# Tanuki R36 — Mobile Recovery

## Device evidence
Bruno's Moto G24 screenshot of R35 shows 5 FPS, SIM 21 ms, VIEW 207 ms,
HUD 104 ms, SUB 126 ms, UP 4 ms, SCN 5 ms, UI 113 ms, P90 235 ms, DIRECT PACK.
These are different rolling stage wall-time measurements, not a sum or GPU hardware
timer. Clearly the major regression is view/HUD and submission, not evidence that
terrain resolution itself must be reduced.

## Reproduced root cause
The R35 speculative minimap update hardcoded (1150,595,72); the compact exploration
HUD requests (1150,125,70). The arena HUD requests (99,204,62). The key includes
these parameters. On every real compact HUD refresh the speculative helper built
the wrong map, and the real HUD rebuilt the correct one. It also invalidated the
HUD cache. Our previous test only exercised the lower-right layout and missed this
interaction. Exact portable ECL R35 reproduction at rest: five iterations,
ten layout rebuilds, elapsed 146.894, 136.270, 92.981, 113.093 and 95.044 ms.

## Recovery
- Restore R34's one-draw UI renderer, original UI cache and cache cleanup behavior.
- Remove R35 speculative minimap progress entirely. Build only on an actual
  minimap request, using its position, radius, terrain/fog and map range.
- Prepack the exact terrain geometry at the actual view-worker cache miss and
  hand the packed vector to the render owner, which no longer triangulates the
  immutable layer itself. No change to glyphs, terrain resolution, geometry, or
  fog of war. R35's experimental segmented VBO path is not active.
- Retain R35's phased distant actor scheduling and stage meter (phone SIM 21 ms
  in the report; this is not proof it improves every scene).

## Verified
- The actual ECL mobile-loaded game-ui entry point, not just an isolated demo,
  was called twelve times with compact top-right HUD at 0.25-second simulated
  intervals: exactly one atlas build. Switched to the full HUD and back, verified
  correct coordinates and packed vertex equality. On this portable ECL host,
  first refresh 175 ms (includes cold caches), subsequent refreshes 26.5–49.9 ms.
  These are NOT mobile FPS; the actual Android runtime has AOT-compiled functions.
- Eight software Mesa GLES frames, including removing and restoring the atlas:
  identical framebuffer pixels between packed and unpacked atlas paths.
- All 6 ARM64 APK libraries passed ELF dependency closure and 16KiB alignment,
  APK v2/v3 signing validated, ZIP verified. VersionCode 36; same package and
  preview signing certificate as R34/R35, install as an update.
- Script `mobile/test-r36-hud-regression.lisp` is the new actual HUD test;
  `bin/r36-hud-gpu-check.lisp` tests real GLES framebuffer parity.

## Moto G24-like Android emulator
Downloaded the official Android 14 AOSP ARM64-v8a r04 ROM and Android Emulator
37.4.5 for Linux with SHA1 verified against Google's SDK repository indexes.
The ROM was the only Android system image used. Set 3072 MiB RAM, 8 virtual CPU
cores, 720x1612 display, landscape, ARM64, no Play Store. The profile is approximate:
it does not simulate the specific heterogeneous Cortex cores or Mali GPU.

The cloud host is x86_64, lacks /dev/kvm and a hardware GPU. Both normal and
documented forced-TCG emulator launches immediately failed:
`Avd's CPU Architecture 'arm64' is not supported by the QEMU2 emulator on x86_64 host. System image must match the host architecture.`
No x86 Android ROM was substituted. No APK was executed inside a booted Android
OS in this environment. The host ECL and GLES tests are separate component tests.

The maintained tool `tools/moto-g24-avd.lisp` configures the exact profile and
collects real in-world timing logs and screenshot using official ADB on a suitable
ARM64 Android emulator host. It checks AVD name, ABI, API, RAM and display before
testing and rejects other emulators or physical devices. Use official SDK:
`sdkmanager "emulator" "platform-tools" "system-images;android-34;default;arm64-v8a"`.
Then:
```
sbcl --script tools/moto-g24-avd.lisp profile --sdk /path/to/Android/Sdk
sbcl --script tools/moto-g24-avd.lisp boot --sdk /path/to/Android/Sdk
sbcl --script tools/moto-g24-avd.lisp measure --sdk /path/to/Android/Sdk --apk dist/android/Tanuki-Android.apk
```
Navigate to gameplay in the emulator before measuring or use `--tap x,y,delay`
to automate a known route. The script requires actual in-world stage samples.
Future testing needs an ARM64 emulator-capable host or the actual phone to
establish FPS, power, and thermal performance.

Sources:
- [Android Emulator acceleration requirements](https://developer.android.com/studio/run/emulator-acceleration)
- [Android Emulator command-line options](https://developer.android.com/studio/run/emulator-commandline)
- [Moto G24 product specifications](https://www.motorola.com/sa/en/p/phones/moto-g/24/pmipmgp37mb)
- [R35 research and benchmark report](R35-STUTTER-CONTROL.md)
