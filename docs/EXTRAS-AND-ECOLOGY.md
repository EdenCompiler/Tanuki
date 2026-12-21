# Extras, Ink Siege, and habitat generation

## Menu organization

The title and pause menu's original Practice door is now **Training**, in the
same position. It contains Training Grove and Moon Dojo. **Extras** offers:

- **Arena Trials:** Lantern Gauntlet, Moon Rush, Rival Circuit and Endless Ink.
- **Waves:** Ink Siege, a separate ten-wave, untimed challenge.
- **Creative Sandbox:** the independent open world with all glyphs, infinite ink,
  flying, debug and placement tools.

The public demo exposes these side modes while Continue, New Game, Load Game
and the alternate story chapter retain their red crossed-out release locks.
If Creative is opened from an adventure's Extras, Return to Adventure resumes
the suspended adventure with its inventory, quest state, and settings intact.
No challenge save or Creative edit overwrites the story save.

## Waves: Ink Siege

Ten wave configurations use the actual AI, elemental interactions, physical
simulation, spell VM and combat rules. Mixed enemy groups escalate, with Gama
on wave five and Daruma plus an open-parenthesis enemy on wave ten. There is
no clock-based defeat; health and surviving all waves matter. Every completed
wave restores up to three hearts and five ink; every third wave replenishes
one rice and ink pot, capped at three each. Scores and medals are stored in the
independent trial record. Pick one of four actual loadouts. The existing HUD
layout preference applies here too.

## Universal Grimoire

Press **K** while playing (including Training, Creative, arena, Waves and
Dojo). The Grimoire also opens from pause and during casting/dialogue/other
modal play: Escape closes it and restores the interrupted screen and cast.
During an active cast, dialogue, photo or shop action the archive is
read-only; resume gameplay before editing. In the mandala, use **Ctrl+K**
because K is normal text input. Challenge archives contain the prepared pages
and can be edited/imported locally; side sessions never autosave story data.
The usual copy/share and spell validation still apply.

## Habitat generation

The same deterministic seed now controls broad groves, glades and smaller
species patches instead of uniform scatter. Wild vegetation extends to the
full 960-unit world, with seeded biome-specific densities. Trees and rocks
share a spatial occupancy grid, preventing overlapping solid specimens across
species. Steep slopes reject large objects; shoreline vegetation respects
height ranges. The actual curved frontier trail and campaign corridors keep
clear buffers, and protected sites, villages, authored opening and shrine
plateaus remain unchanged. Existing terrain collision and render LOD/chunking
are retained; no external assets are needed.

## Faster compilation

The entry point now maintains a per-source stable byte fingerprint manifest.
It invalidates only stale compiled modules and lets ASDF rebuild dependent
modules, instead of deleting every engine/game/renderer FASL whenever any
source changes. This remains safe when extracting an update with old file
timestamps. Changes to a system definition invalidate that system, not every
other system. Test source changes do not invalidate the runtime. The first
launch after upgrading migrates the prior cache once.

Linux/Windows standalone builds reuse the validated incremental cache by
default. Pass `clean` (optionally with `compress`) for a full release rebuild.

Native captures: [Extras](extras-menu.jpg), [Waves Grimoire](waves-grimoire.jpg),
[Quotation Wood](quotation-wood-ecology.jpg).

Measured on the development machine with the actual `run.lisp --help` entry:
cache migration/cold compilation **20.8 seconds** and unchanged warm launch
**6.9 seconds**. Cold time includes all source modules and the loaded game
definitions; warm time does not compile changed code. Times vary by hardware.
A subsequent edit of the Grimoire invalidated **one stale module** instead of
the entire 191-module cache; the measured incremental launch was **7.6 seconds**.
