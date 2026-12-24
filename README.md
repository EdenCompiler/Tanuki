# Tanuki and the Quoted Moon

A story-driven open-world magical RPG written in Common Lisp, powered by the custom Leaf engine. Play as Tanuki or Serpent, learn Glyphcraft or the forbidden Margin Loom, restore the world's pigments, and decide what kind of peace its people deserve.

## R55 — Steady Steps

Performance and stability pass: exact contextual queries reuse one local entity neighborhood, stationary desktop minimaps retain their sampled backdrop, and the compact low-end Android minimap reduces vector tessellation on rebuild. Static trail/road instance buffers are retained; terrain caches keep two maps resident, obsolete background jobs are discarded, and duplicate same-frame autosave requests coalesce. [Read the performance guide](docs/R55-STEADY-STEPS.md).

### R54 — Pages of the Living World

World travel, magical restoration, explored trails and recovered memories now appear as distinct illustrated event cards in the real game HUD. Dialogue frames support visible speaker insignia, a reading progress bar, responsive text and a touch-friendly advance action; regional chapter decisions display their actual recorded consequences. The original opening film has clearer paced subtitles. [Read the presentation guide](docs/R54-PAGES-OF-THE-LIVING-WORLD.md).

### R53 — Trails of the Quoted Moon

Thirty new authored exploration sites across all ten districts: ten vistas that chart the land, ten magical shelters with bounded rest and local return travel, and ten relic sites with live glyph puzzles and regional stories. A field-journal Trails section, optional Cho directions and paid Seekpath help players venture off the main road, while each discovery contributes to Journey progression. [Read the exploration guide](docs/R53-TRAILS-OF-THE-MOON.md).

### R52 — On the Road

Cho now travels throughout the campaign and develops four new personal stories. Three recruitable companions share the Wanderer's journeys, while regional contacts follow local routines, remember conversations and respond to world restoration. Android receives touch-first controls and a dedicated spell construction workbench for Mandala and Loom. [Read the companion and mobile guide](docs/R52-ON-THE-ROAD.md).

### R51 — The Wanderer's Record

Seven Journey ranks connect the restored world, campaign decisions, dungeon discoveries and named encounters with permanent build points and crafting experience. Four milestone-based Callings, six attributes, four discovery-gated equipment recipes and eight additional field research notes give players distinct paths through the campaign. [Read the progression guide](docs/R51-THE-WANDERERS-RECORD.md).

### R50 — The Hidden Archives

Ten expanded dungeons contain 34 new rooms, 22 real magical marks, 12 ordered floor-plate interactions, alternative combat challenges, physical return passages, and distinct local stories and architecture. The original treasure routes remain intact. [Read the dungeon expansion guide](docs/R50-THE-HIDDEN-ARCHIVES.md).

### R49 — The surviving accounts

Nine fully authored regional inquiries add two-person investigations, real evidence, eighteen meaningful choices, persistent outcomes and a new seven-witness Council gate for fresh campaigns. The closing story reflects the player's choices. [Read the extended campaign guide](docs/R49-THE-SURVIVING-ACCOUNTS.md).

### R48 — The living pigments

Restoration now reaches all ten campaign districts. Nine new authored refuges use real Light and Growth magic, spatial pigment recovery, finite springs and forage, wildlife, renewable materials, regional economy and recovered dungeon paths. [Read the regional restoration guide](docs/R48-WORLD-RESTORATION.md).

### R47 — A living storybook (opening-region preview)

Lantern Court recovery changes wildlife, resources, Ume and the woodland route; Cho has personal conversations and scouting. The nearby Margin Vault has a unique alternate puzzle route. The grimoire supplies exactly four simple examples per school. See [R47 opening polish](docs/R47-OPENING-STORYBOOK.md).

### R46 — Lantern restoration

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

### R56 mobile workbench
See [R56 mobile spell readability](docs/R56-MOBILE-SPELL-READABILITY.md) for the native touch editor update and regression checks.

### R57 — bilingual localization

English and Brazilian Portuguese use the same campaign and spell mechanics. R57 adds five authored locale catalogs, typed dynamic messages, native touch labels, compiler/preview localization, and bilingual replay checks. See [localization notes](docs/R57-LOCALIZATION-PARITY.md) and [Serpent Extras](docs/R57-SERPENT-EXTRAS.md).

### R58 — A Name for the Traveler

Choose a custom tanuki name when beginning a new campaign. The mobile-friendly keyboard includes Portuguese accents, and the name appears in dialogue, the HUD, the character record and save summaries. [Traveler naming details](docs/R58-TRAVELER-NAME.md).
