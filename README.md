# Tanuki and the Quoted Moon 1.0.1

A story-driven open-world magical RPG written in Common Lisp, powered by the custom Leaf engine. Play as a tanuki traveler, learn Mandala glyphcraft or the forbidden Margin Loom, restore the world's pigments, and decide what kind of peace its people deserve.

## About the game

The Moon Scribe's sentence remains unfinished. Color has faded from the valley, and the people living beneath the same moon disagree about how magic should be used. With Cho and the villagers you meet, explore ruined temples, uncover lost accounts, restore the world, and find your own answers.

- **Your journey:** choose a traveler name, learn at your own pace, and develop independent magical disciplines through mastery, discovery and invention.
- **Open-world campaign:** ten explorable districts connected by fourteen authored roads, with regional witnesses, magical puzzles, encounters, faction choices, covenant laws and a final confrontation.
- **Spellcraft:** write and combine glyphs in the Mandala and weave fields with the Loom. Test, save, share and prepare your own spells. Each school includes four simple example patterns; your archive starts empty for your own creations. Both disciplines share painterly animated spell VFX, including fluid tornadoes, textured elemental volumes, and bounded particles.
- **A living world:** restoring color changes terrain, habitats, resources and village routines. Explore dungeons, discover archives, and meet people with their own stories and memories.
- **Companions and character builds:** develop your relationship with Cho, recruit regional companions, earn attributes and equipment, and chart your own specialization.
- **Replayable Extras:** train, face trials as Tanuki or Serpent, and use the empty Spell Sandbox to experiment with either school, unlimited ink, and no opponents or timer.
- **Languages:** English and Brazilian Portuguese. The two choices share gameplay and spell mechanics; the native touch spell editor is localized, and character naming supports Portuguese accents.

The continental atlas spans 480 × 480 km geographically. The ten authored 3.6 × 3.6 km local districts load independently during travel; the atlas is not a continuous densely detailed 230,400 km² world.

## Play

Download the **1.0.1** package for your platform from the game's distribution page. Keep the extracted files together; the mods and assets directories belong beside the executable.

| Platform | Launch |
|---|---|
| Linux x86_64 | Extract the archive, run `./tanuki`. If necessary, run `chmod +x tanuki` first. |
| Windows x86_64 | Extract the archive, then run `tanuki.exe`. |
| Android ARM64 | Install the APK on a compatible device, open the app and use the integrated touch controls. |

Desktop supports `--help`, `--version`, `--low-end`, `--mods FOLDER` and `--saves FOLDER`. Use the graphics and language settings for your preferences. Saves remain in your local user data folder unless you explicitly select another location.

Android requires Android 8 (API 26) or newer and OpenGL ES 3.0. Performance depends on device hardware, thermal conditions and graphics settings; target-device FPS is not guaranteed. Back up existing saves before changing installations.

## Run from source

Install SBCL and portable dependencies (CFFI, Alexandria, Babel and Trivial Features), plus GLFW/OpenGL for the desktop renderer.

```sh
sbcl --script run.lisp
sbcl --script run.lisp --version
sbcl --script bin/test.lisp
sbcl --script build-linux.lisp compress
```

For Windows run `sbcl --script build-windows.lisp` on Windows. For Android use ECL 26.5.5, Android NDK/SDK and your own signing key as explained in [Android build requirements](docs/ANDROID.md).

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

More: [Modding SDK](docs/MODDING-SDK.md) · [The Living World](docs/THE-LIVING-WORLD.md) · [The two schools](docs/THE-TWO-SCHOOLS.md) · [Development history](docs/DEVELOPMENT-HISTORY.md).

Public release numbers describe the game distribution. Save format, mod API and internal engine/module build revisions remain independent for compatibility.
