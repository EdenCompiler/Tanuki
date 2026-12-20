# Wayfarer: exploration through Glyphcraft

Three new glyphs are available from a fresh adventure. They are normal SELF
forms and work in the mandala, the spellbook, and composed Lisp-like spells.

| Shortcut | Form | Ink | Effect |
|---|---|---:|---|
| G | (TIDEWALK SELF) | 2 | Walk on deep water for 16 seconds. |
| R | (WINDSTEP SELF) | 2 | Higher jumps and leaf gliding for 14 seconds. |
| T | (SEEKPATH SELF) | 1 | Reveal unrecovered marks within 90 world units. |

Hold SPACE after launching a jump to glide. A cast freezes the adventure clock
normally, and the duration runs only while exploring. Tidewalk's ground surface
uses the same terrain function as the renderer. If the glyph runs out over water,
the player returns to the most recent dry grounded bank rather than getting
stuck or drowning. Waterwalking does not give immunity to damage. The existing
sealed combat arenas retain their boundaries and do not permit travel shortcuts.

Seven treasure marks reward 12 mon, one pot of ink (up to capacity), and one
praise each, once per adventure. Recovered marks persist in the save; recovering
all seven extends both movement buffs by 6 seconds. The Glyphs journal (J, right
to GLYPHS) explains each glyph and shows the atlas progress. Teal diamonds on
the world map and minimap identify revealed but unrecovered marks. Seekpath
reveals locations, not automatic travel destinations.

The Moon Islet and Wind Crag introduce the techniques near the Stone Circle.
The Lost Stamp introduces the search mechanic. Four more marks reward exploring
the outer orchard, steppe, tundra and fen. Each formation is carved with the
existing terrain site grammar and shares the same height function with physics.
Steep authored crags require a jump to clear the rise; ordinary hills retain their
existing movement. These locations are optional and do not modify the demo's
main quest ordering.

## Code layout

* `tanuki/traversal.lisp`: registered verbs, immutable buffs, water recovery,
  cache collection, reward progression, journal rows, map pins, native VFX.
* `tanuki/terrain.lisp`: reusable site recipes for islands/mesas/stamps.
* `tanuki/player.lisp`: explicit movement capabilities and cliff contact.
* `tanuki/game.lisp`: actual gameplay entry points and shortcuts.
* `tanuki/view.lisp`, `tanuki/minimap.lisp`, `tanuki/ui.lisp`: procedural
  magical rings, airborne ink ribbons, treasure stamps and compact status.
* `tests/traversal-tests.lisp`: deterministic tests for cost, timers, obstacle
  blocking, recovery, mastery, persistence, rewards and geometry.
* `bin/wayfarer-capture.lisp`: actual input-driven gameplay recording using
  the native headless OpenGL renderer (no simulated video overlay).

To run the game: `sbcl --script run.lisp`. To run the existing full test suite:
`sbcl --script bin/test.lisp`.
