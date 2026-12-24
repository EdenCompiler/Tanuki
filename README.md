# Tanuki and the Quoted Moon

**A 3D open-world adventure and programmable magic sandbox, built with the Leaf engine.**

[![Language: C11](https://img.shields.io/badge/language-C11-555555)](https://en.wikipedia.org/wiki/C11_(C_standard))
![Platforms: Linux, Windows, Android](https://img.shields.io/badge/platforms-Linux%20%7C%20Windows%20%7C%20Android-5865a8)
![Status: active development](https://img.shields.io/badge/status-active%20development-398a62)
![Version: 0.161](https://img.shields.io/badge/preview-0.161-98734a)

Tanuki is a native action-adventure sandbox set in a valley of living ink,
forgotten shrines, and growing settlements. Explore as a tanuki or serpent,
learn two distinct traditions of magic, discover the valley's history, and
change the world through the spells you write. The game combines hand-crafted
encounters with a persistent simulated world.

> **Development status:** playable native C preview. The original Common Lisp
> game is the behavioral reference for an ongoing port. Feature, visual and
> performance parity are evaluated independently; this is not a final release.

## Features

- **Open world:** seeded terrain, streaming scenery, rivers, villages,
  interiors, travel glyphs, shrines, quests and ruins.
- **Player-authored magic:** Mandala and Margin Loom have separate native
  languages, a grimoire, programmable operations and persistent spells.
- **Physical magic:** terrain-aware collision, momentum, gravity, material
  mixing, moving fields, finite elemental doses and destructible structures.
- **Combat:** claw, dodge, belly drum, boss phases, ink rings, arena and
  practice modes. Encounters use committed attack geometry and telegraphs.
- **Living civilizations:** residents, households, trade, research, roads,
  settlement growth, defenders, destruction and a historical archive.
- **Modding and creation:** native ModC content, sandbox tools and
  code-authored meshes, materials, animation and effects.

## Build and run

### Linux

Install a C11 compiler (GCC or Clang), GNU Make, CMake, and SDL2.
On Debian/Ubuntu:

```sh
sudo apt install build-essential cmake libsdl2-dev
git clone https://github.com/EdenCompiler/Tanuki.git
cd Tanuki
cmake -S . -B build-cmake -DCMAKE_BUILD_TYPE=Release
cmake --build build-cmake -j
```

Run the built executable from the repository root so it can locate `assets/`
and `mods/`. The included CMake configuration on GitHub assembles the split
reference asset packs automatically. The standalone source archive already
contains the packed assets. For the Makefile path:

```sh
make -j
./build/tanuki
make test
```

You can also build `build/tanuki-native` with the native kernel target.
SDL2 supplies the desktop window and input; Leaf owns the game simulation
and rendering logic.

### Windows

Use a C11-capable compiler, CMake, and SDL2 development files. Configure with
the appropriate compiler and SDL2 SDK, then build using
`cmake --build build-cmake --config Release`. See `build-windows.sh` for the
cross-compilation workflow. Windows requires separate device validation.

### Android

The game builds directly to an **arm64-v8a APK** through the Android NDK, EGL,
GLES and NativeActivity. No Java game code or Gradle project is required.

Install NDK r27c or a compatible toolchain, Android platform 35 and build-tools
35, and configure a signing key. Follow [Android build instructions](docs/ANDROID.md),
then run:

```sh
sh Leaf-mobile/build-android.sh
```

Output: `build/android/Tanuki-Native-C.apk`. Minimum Android 8.0 (API 26).
The development preview is not a substitute for profiling on real devices.

## Controls

| Action | Desktop |
|---|---|
| Move / run / jump | WASD / Shift / Space |
| Orbit camera | Arrow keys or right mouse |
| Claw / dodge / drum | F or left mouse / C or Ctrl / V or U |
| Interact | Enter |
| Spells / cast quick slot | E / 1–5 |
| Grimoire / journal / inventory / atlas | K / J / I / M |
| Eat rice / drink ink | Q or X / Z |
| Travel glyphs | G / R / T |
| Help / pause | F9 / Esc |
| Save / load | Ctrl+F5 / Ctrl+F9 |

Android provides touch controls, an on-screen spell bar, contextual actions,
and touch-friendly menus. In the spell editor, Tab switches school,
Ctrl+Q casts, and Shift+F1–F5 binds a quick slot.

## Project layout

| Directory | Purpose |
|---|---|
| `Leaf/` | Portable C engine: math, physics, geometry, models, animation, materials, effects, audio and native kernels |
| `Leaf-gl/` | GPU renderer, UI drawing and SDL2 desktop backend |
| `Leaf-mobile/` | Android lifecycle, touch, audio and APK packaging |
| `Tanuki/` | Game rules, world, combat, magic, characters, UI, persistence and simulation |
| `assets/` | Reference terrain, sculpture and scenery packs |
| `mods/`, `examples/` | Content packs, spells and engine examples |
| `tests/` | Native integration tests and original Lisp differential fixtures |
| `docs/` | Engine internals, supported systems and migration progress |

## Documentation

- [Architecture](docs/ARCHITECTURE.md) · [Mobile and engine architecture](docs/R39-ARCHITECTURE-AND-MOBILE.md)
- [Native Mandala and Loom language/VM](docs/R39-NATIVE-ADVANCED-VM.md) · [Loom and restart behavior](docs/R39-LOOM-RESTART-PARITY.md)
- [Modeling](docs/LEAF-MODELLING.md) · [Animation runtime](docs/LEAF-MOTION-RUNTIME.md) · [Shaders and VFX](docs/LEAF-SHADER-VFX.md)
- [Physical simulation](docs/R39-PRECISE-PHYSICS.md) · [Integrated physics](docs/R39-INTEGRATED-PHYSICS.md)
- [Civic destruction](docs/R39-CIVIC-DAMAGE.md) · [Boss encounter replay](docs/R39-BOSS-REPLAY.md)
- [Living world simulation and source registry](docs/R39-LIVING-REPLAY.md)
- [Shared entity registry and dormant wildlife](docs/R39-ENTITY-REGISTRY.md)
- [Dynamic city simulation and full source replay](docs/R39-DYNAMIC-CITY-REPLAY.md)
- [Military AI, border logistics and source replay](docs/R39-MILITARY-REPLAY.md)
- [Territorial wards and fortress challenges](docs/CONQUEST.md)
- [Original story presentation and Kindred dialogue](docs/R39-STORY-PRESENTATION.md)
- [School law and conditional Accord conversations](docs/R39-SCHOOL-LAW-AND-ACCORD.md)
- [ModC SDK](docs/MODC.md) · [Port status](docs/PORT-STATUS.md)

## Development and testing

```sh
make -j
make test
# Or using CMake:
ctest --test-dir build-cmake --output-on-failure
```

The Lisp runtime is **not a runtime dependency** of the native game. Lisp
export scripts under `tests/` run the reference implementation to generate
test oracles. The C tests compare original behavior, then exercise the native
integration and save/load paths. Save formats are versioned; the native C
preview does not directly load the original Lisp save format.

Contributions should preserve the native C implementation, keep source
behavioral differences explicit, and include meaningful regression tests.
Report bugs with the game version, platform, reproduction steps, and the
performance overlay or relevant log when available.

## Licensing

The bundled mods carry their individual MIT notices, and third-party font
notices are retained. No additional license is asserted for the game or
engine itself. See Git history and the individual content notices for
attribution.

For the latest visual reference comparisons, see [R39 visual parity](docs/R39-VISUAL-PARITY.md).

ModC API 7 adds persistent events, validated world effects, native spell
libraries and portable mods for desktop and Android. See [ModC SDK](docs/MODC.md).
The original Common Lisp R39 implementation is preserved on the
[lisp branch](https://github.com/EdenCompiler/Tanuki/tree/lisp).

API 8 adds programmable custom opponents and attack callbacks, custom
practice courses, branching stories, and native materials/texture/shader
programs. The optional [Arcane School mod](examples/mods/arcane-school/mod.mc)
demonstrates all four systems.
