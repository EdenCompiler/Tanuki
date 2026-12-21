# Native UI parity audit (v0.19)

Reference: the clean Tanuki World History Lisp source (r2), not a mockup.
Both applications were launched using their real UI renderer at 960×540.
The audit captures title, settings, exploration, combat, programmer, pause,
grimoire archive, satchel and journal. The native workbench is captured
separately because it is not the reference archive page.

## Changes

- Leaf-gl's storybook text path restores the original atlas cell advance (6/8
  of the glyph size), explicit Caveat/Nunito selection, and coverage mipmaps
  for smooth small text. The proportional text path is retained for existing
  native code-editor metrics.
- The original hand-inked Poko and Serpent stamps are generated from circles
  and polygon geometry. Lacquer, woven, charm, combat and inkwork panels now
  have separate rims, fibres, stitching and brass marks.
- Exploration uses continuous heart/ink meters, grouped quick links, regional
  paper tint and a less obstructive layout. Prepared-slot bars appear when
  combat is relevant. Combat uses separate status, region, enemy and spell
  plates; programmer exposes actual VM school/state, recovery, draft token
  count, pressure, humidity, temperature and draw statistics.
- Title, settings and pause follow the original compact gold-lacquer
  lettering and selection rows. The native option values and working menu
  destinations are retained.
- K opens the physical archive; F1 opens the spell workbench. The archive
  supports patterns and both native spell languages. The journal has quieter
  inline tabs and smaller reference-style entries.
- The satchel now separates Supplies, Loadout, Crafting and Materials. It
  exposes actual supply amounts, equipped gear, stats and item actions.

## Reproducible test

```sh
make ui-parity-capture
mkdir -p build/ui-audit
SDL_VIDEODRIVER=offscreen ./build/ui-parity-capture build/ui-audit
make test
SDL_VIDEODRIVER=offscreen make test-visual
```

The real playtest route `--playtest --scenario ui-programmer --frames 180`
uses native input, moves the player and casts both disciplines.

## Remaining differences

This is an incremental visual and functional port, not a claim of total
pixel-identical UI parity. The original and native world state, seed,
camera, quests, enemy placement, health scale and spell syntax differ.
The native ASL and Loom are intentionally retained. The reference has
more contextual quest cards and guidance, different trial/arena details,
some different journal sections and distinct widget compositions on several
secondary screens (wardrobe, commerce, dialogue, mods, skills and atlas).
Future parity work should audit those screens and the exact input flow,
use real reference screenshots, and preserve native feature functionality.

## Spell workbench (v0.20)

The original Lisp game was run at 960x540 in draw mode on an empty
Covenant page, a completed radiance rewrite, and a completed Margin warp.
The C port now follows its same viewport, parchment palette, tabs and
filter, code pane, inspector, spell-slot strip, and seven action buttons.
C retains the custom Arcane Seal Language (ASL) and flat Loom grammar
rather than reintroducing Lisp syntax. It also retains Patterns, Disciplines,
Skill trees, Clear page and imported mod spells in a narrow inspector footer.

Click the search bar or press Ctrl+F to filter glyphs; Up/Down chooses and
Enter inserts. Click the code page to type directly. All, Forms, Verbs,
Nouns, Mine and Recipes organize the catalogue. Loom's All palette offers
the actual typed operands for an unfinished warp instruction. Recipe and
archive loading never replace the underlying compiler. The check uses
spell_compile only when school or draft changes; diagnostics show source
location and underline. Ctrl+T tests against a copy of the real world and
displays the true result without mutating it. Ctrl+Q casts, Ctrl+S inscribes,
Ctrl+Z/Y undo/redo, K opens the archive in play, F1 opens the editor,
and Tab switches disciplines. Clicking a slot while holding Shift binds it.

Native editor wrapping preserves source bytes and maps clicks and the
caret through identical visual lines. The real ui-author playtest
opens the editor, clears, searches and inserts a seal, types its code,
tests, casts, switches to Loom, chooses a typed operand and casts again.
The test requires two recorded casts and a return to playable state.

The direct visual comparison intentionally uses equivalent rather than
identical languages: Loom is the same grammar, whereas the Covenant
reference uses old parenthesized forms and the native executable uses ASL.
The reference world's lighting, terrain, health scale, and starting items
are not modified by this programming UI update.
