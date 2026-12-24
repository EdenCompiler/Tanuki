# Tanuki and the Quoted Moon

A real-time magical sandbox written in Common Lisp, powered by the custom Leaf engine. Discover Glyphcraft and the Margin Loom, explore a changing world of settlements and wildlife, build spells, fight in arenas, and play as Tanuki or Serpent.

## Current development: R38 — Predictive Foundry

- **Native compiler:** typed f32 kernels compile to x86-64 or ARM64 with exact IEEE floating-point operations; contiguous record SIMD avoids speculative padding lanes. The ordinary Common Lisp paths remain available.
- **Asset compiler:** lossless shared geometry banks, with v6 adaptive predictive compression and exact native decoding.
- **Mobile:** orphaned HUD buffer uploads, cached base HUD, native spatial filtering and detailed stage timings.
- **Tooling:** project-owned tools are Common Lisp; no Python runtime/build-script requirement.

See [R38 compiler and build guide](docs/R38-PREDICTIVE-FOUNDRY.md) and [full player and engine reference](docs/PLAYER-AND-ENGINE-GUIDE.md) for controls, architecture, examples and prior releases.

## Run and test

Install SBCL and the portable dependencies (CFFI, Alexandria, Babel, Trivial Features), plus GLFW/OpenGL for the desktop renderer.

```sh
sbcl --script run.lisp
sbcl --script bin/test.lisp
sbcl --script build-linux.lisp compress
```

For Windows run `sbcl --script build-windows.lisp` on Windows. For Android use ECL 26.5.5, Android NDK/SDK and your own signing key as explained in [Android build requirements](docs/ANDROID.md). The ARM64 app is not validated by x86 desktop measurements.

## Source layout

| Directory | Role |
|---|---|
| leaf/ | Math, geometry, procedural assets, animation, physics, texture and shader DSLs |
| leaf-native/ | Typed SSA compiler and numerical kernels |
| leaf-gl/ | Desktop and mobile GPU renderer |
| leaf-mobile/, mobile/ | Android NativeActivity, touch and AOT build |
| leaf-audio/ | Audio engine and score representation |
| tanuki/ | Game rules, world, characters, magic, gameplay and interface |
| mods/ | Built-in and user-extensible game content |
| tools/, bin/, tests/ | Lisp developer tooling, benchmarks and regressions |

Project-owned build and utility scripts are Lisp. Build-time vendor tools remain external (LLVM or Clang, ImageMagick, Inkscape, Android SDK, NDK, zip); none of the tooling is required to play the packaged game.

More: [Modding SDK](docs/MODDING-SDK.md) · [The Living World](docs/THE-LIVING-WORLD.md) · [R36 mobile recovery](docs/R36-MOBILE-RECOVERY.md).
