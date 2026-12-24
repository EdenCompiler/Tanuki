# Tanuki and the Quoted Moon

A story-driven open-world magical RPG written in Common Lisp, powered by the custom Leaf engine. Play as Tanuki or Serpent, learn Glyphcraft or the forbidden Margin Loom, restore the world's pigments, and decide what kind of peace its people deserve.

## R46 — Lantern restoration (campaign preview)

Every lit lantern now restores its surroundings, and finishing an authored group restores one broad connected patch without bypassing shrine requirements. Older saves are repaired. See [R46 lantern restoration](docs/R46-LANTERN-RESTORATION.md).

### R45 — Learned adventure

Independent Mandala and Loom mastery, discoverable knowledge, real character attributes, authored equipment builds, adaptive enemies and a new illustrated character record. The quest journal links earned research, the world and player decisions. See the [R45 progression guide](docs/R45-INTEGRATED-PROGRESSION.md).

### The Stone Circle

- **Opening district:** an authored stone plaza, distinct tea pavilion and storehouse, Ume's garden, directional routes, fewer obstructions and clearer first objective. Creative Sandbox removed from Extras.
- **One canonical world:** ten explorable 3.6 × 3.6 km terrain districts connected by fourteen authored roads. The continental atlas spans 480 × 480 km; travel loads regional districts rather than rendering the entire continent as a continuous dense terrain. This is geographic extent, not 230,400 km² of continuous walkable detail.
- **Campaign:** regional witnesses, non-linear investigation, magical puzzles, encounters, faction choices, covenant laws and the final confrontation. Settlement life continues alongside your adventure.
- **Character-led dialogue:** distinct authored voices, personal topics, player responses, persistent memories, ordinary citizens' work and relationships, and regional circumstances.
- **World colour:** restore real terrain/material pigments through quest actions; locally healed territory persists across travel and saves.
- **Dungeons:** ten fixed world entrances, reusable modular interiors and constrained room layouts with genuine keys, gates, encounters, loot and return paths. Cleared state survives saving and re-entry.
- **Road encounters:** conditional regional enemy packs, territorial wolves and boars, and named opportunistic thieves and outlaws with dialogue, consequences, recovery and combat. Encounters are bounded and preserve the fixed world.
- **Original art and lore:** the Moon Scribe's unfinished sentence, Yamata-no-Kakko and Bunbuku's missing-ring reveal are foregrounded again. The campaign begins wholly ink-blighted, with the old violet hatching and warm moving restoration front. Shrines, plants, quests and relic recovery return physical pigments.
- **Engine:** R40 streamed geometry budgets and R41 direct packed instance submission, scenery selection caching, and native Android audio remain available.

Read [the R44 opening guide](docs/R44-THE-STONE-CIRCLE.md), [R43 world/dungeon research](docs/R43-WORLD-AND-DUNGEON-RESEARCH.md), [original lore and color restoration](docs/R43-ORIGINAL-LORE-AND-COLORS.md), [the campaign guide](docs/R42-CAMPAIGN.md), [worldbuilding research and design](docs/R42-WORLDBUILDING-RESEARCH.md), [R40 geometry budget](docs/R40-GEOMETRY-BUDGET.md), and [R41 performance/audio](docs/R41-PERFORMANCE-AND-ANDROID-AUDIO.md).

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
