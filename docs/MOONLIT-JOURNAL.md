# The Moonlit Journal — interface overhaul

A new native UI replacing the old debug-like black boxes and 5×7 pixel text. The design is a lacquered field journal: charcoal/teal cards, moon-gold details, cream lettering, green trust, and colored ink.

## Playing

- Compact health and ink meters with drawn heart, ink and coin symbols, real quantities, shrine/lore progress and supply counts.
- Minimal compass with a quest needle and distance. Contextual shrine hints, one short valley notification, a local reputation card, and a separate location/moon-phase plaque.
- Five centered spell cards, small keycaps for movement/combat and shortcuts. Interact prompts appear only when an NPC is nearby.
- The minimap is closer to the current location. Unknown terrain is a dim silhouette rather than an empty black tile; surveyed cells retain full color. Fog of war, explored progress and pins remain game data.
- Existing foe/boss health, photo mode, tutorial, guide, duels and controls retain their functions and use the same interface material.

## Glyphcraft

Three separated columns for searchable palette, editable page, and inspector/trial feedback. The larger panel fits more lines and keeps the live mandala visible above the workbench. Spell slots and the actual key bindings remain available. Drafting and the VM still use the original simulation, not a new mockup.

## Menus, conversations and commerce

Title page with display serif, moon emblem, and live world behind it. Menus retain navigation, settings, slots and input behavior. Story cards become cream paper pages; NPC dialogue now has a speaker heading, progress and culture/reputation context. Markets have clear stock cards, pricing, bag quantities, and an item-detail panel. The journal has list/detail spreads for objectives, lore and bestiary, scrollable deeds and waystones, geographic map tiles and independent reputation standings.

## Native implementation

- `leaf/frame.lisp`: extended the pure frame protocol with rounded rectangles, discs and convex polygons.
- `leaf-gl/font.lisp` and `leaf-gl/font-data.lisp`: antialiased 64-sample font cells; body and display fonts are generated as native run-length data. No runtime font files or additional dependencies. `tools/build-ui-font.py` regenerates them from the freely licensed DejaVu faces; see `docs/FONT-LICENSE.txt`.
- `leaf-gl/renderer.lisp` uses the existing batching pass; UI shapes and glyphs are drawn through the same native OpenGL path. The particle glyph shader retains its upper-bank atlas lookup.
- `tanuki/ui-skin.lisp`: shared design tokens, vector icons, meters, keycaps and folio cards.
- `tanuki/ui.lisp`: HUD, editor, journal, dialogue, market and menu redesign.
- `bin/interface-capture.lisp`: scripted gameplay video using the real game state and native renderer.
- `tests/hud-tests.lisp`: regression tests for layout, shapes, map and journal.

Run `sbcl --script run.lisp` for the native game. The world, combat, magic, NPC schedules and reputation logic from Between Two Worlds are unchanged.

**Verified:** all 105 engine tests and 512 game tests passed (617 total), including layout overlap and map-fog checks.
