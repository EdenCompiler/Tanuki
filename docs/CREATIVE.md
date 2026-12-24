# Creative Sandbox

Open **Extras → Creative Sandbox** from the main menu. This creates a fresh, fully colored
open world for free experimentation. The story demos, Practice, and Moon Dojo
remain separate. Creative sessions are disposable: they never overwrite or load
a campaign save. Copy spell codes out of the Grimoire to keep your creations.

## Controls

| Control | Action |
|---|---|
| F3 | Toggle live debug HUD |
| F6 | Toggle free flight |
| WASD | Move (including during flight) |
| Space / Ctrl | Ascend / descend during flight |
| Shift | Faster flight |
| F7 | Open Creative Tools |
| K | Open the Grimoire |
| 1–5 | Cast the five quick-slot spells |
| Esc | Pause, reset the sandbox or return to title |

The debug HUD reports position, biome, clock, ink, health, object counts, flight,
AI state and local atmospheric measurements. All glyphs and mastery rank five
are available from the start. Ink is not spent by spells; invulnerability is
enabled. Both can be disabled in Creative Tools to test normal resource balance.

## Creative Tools

- Spawn a practice dummy, imp, ink spitter or movable crate, stone, barrel or pot.
  Placement occurs on clear ground in front of your camera. Limit: 40 placed
  entities per session to protect performance.
- Freeze enemy decision-making while retaining physical reactions.
- Override the regional atmosphere with clear, stormy, dry or cold conditions.
  This changes actual atmospheric inputs used by natural magic.
- Toggle restored world colors, travel to another biome, clear placed entities,
  reset active elemental and kinetic effects or restart the sandbox.

## Initial spells

The default slots contain fire, water, an arcane vortex, a momentum rewrite and
a summoned boulder. They all use the actual game magic and physics simulation.
Change them in the Grimoire, paste compatible TQ1 spell codes, or compose your
own programs. Spell interpreter fuel, finite simulation limits and object caps
remain in place even with infinite ink.

## Implementation

`tanuki/creative.lisp` owns the mode, tools, spawn/teleport helpers and free-flight
controller. Its public predicates guard the shared game systems so story
progression, progression costs, saves, and input bindings retain their original
behavior outside Creative. `tests/creative-tests.lisp` covers these boundaries.
`bin/creative-playthrough.lisp` exercises the sandbox through real menu and
game input, with optional native rendering and audio capture.
