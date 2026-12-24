# R56 — Readable mobile spell composition

R56 changes only the native mobile spell workbench in `tanuki/grimoire-ui.lisp`.
The desktop workbench, spell languages, validators, permissions, saves,
archives, and exactly four example spells per school remain unchanged.
The R55 rendering and simulation optimizations are untouched.

- Six larger glyph cards per palette page (279×71 logical pixels), with
  contextually useful permitted verbs, subjects, fields, or numeric values
  shown first. Paging and category filters retain the full existing palette.
- Nine wider source cells per page (204×57), high contrast dark ink on
  parchment, explicit page controls, and an insertion caret. Long glyph
  names break across lines instead of being reduced to tiny print.
- Large editing buttons, undo/redo, copy/paste, ring navigation and safe
  preview. Both compiler and preview text wrap, with a More button for
  additional pages rather than silently clipping long explanations.
- Portuguese workbench labels and unchanged raw glyph spelling. The existing
  keyboard toggle remains clear of the action bar.

Regression: `tests/r52-touch-spell-editor.lisp` exercises the original
pointer flow, and `tests/r56-touch-readability.lisp` tests Android's actual
viewport transform, touch events, input mapping and game-step at
1612×720 and 960×540, including both schools, archive, live cast, preview,
pagination, hit rectangle separation and localization. Host runtime tests
are not a claim of physical-device performance.
