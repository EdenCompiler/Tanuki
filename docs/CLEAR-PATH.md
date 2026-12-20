# Clear Path — interface and usability pass

## Audit and fixes

| Previous source of clutter | Change |
| --- | --- |
| Every statistic displayed every frame | Compact portrait with health and ink; supply counts stay next to their actual actions. Mon, praise, progress, and supply totals are in the shop/ledger. |
| Five large blank spellbook cards | Display only slots containing saved spells. Their original numeric keys are preserved. |
| Permanent six-button tutorial panel | A thin, clickable shortcut strip. Combat reminders appear in combat or when injured. F9 opens the complete controls page; F10 toggles the detailed HUD. |
| The map and location/reputation spread across three corners | Group location, mini-map and nearby village standing at the top right. |
| Old world notes remain forever | A new note appears briefly (six seconds); an active toast takes precedence. Full HUD mode retains the previous notes view. |
| Repeated framed journal rows | One selected highlight, quiet separators, larger labels; next/previous selection and page navigation clamp to the actual list. |
| Keyboard-only navigation with hidden shortcuts | New pointer hit zones aligned to menu rows, journal tabs and rows, travel, shop item selection and purchase, dialogue advance, spell workspace commands, and HUD links. All existing keyboard controls still work. |
| Dense spell-editor key reminders | Dedicated Test, Keep word, Cast, Close, Undo, Redo actions plus brief contextual editing help. |
| Unaffordable purchase is only explained after attempting it | Selected item price and insufficient balance shown before buying. Selecting an item does not buy it. |
| Entire health bars on distant undamaged enemies | Compact HUD only shows close, damaged, shielded or gaping enemies; boss and dangerous encounter indicators remain. |

The existing hand-painted art style and simulation are preserved. In Settings, HUD detail cycles Compact (default), Full, and Minimal (no objective/shrine reminders). Existing settings without the new field default to Compact. The full HUD is useful in the training grove and remains available to the player. No save migration is required.

## Architecture

- `tanuki/ui.lisp`: pure layout and shared shortcut/button coordinates.
- `tanuki/ui-actions.lisp`: click hit-testing, returning the same game-state actions as keyboard navigation; selection and purchase/travel activation are distinct.
- `tanuki/state.lisp`, `tanuki/step.lisp`, `tanuki/menu.lisp`, `tanuki/save.lisp`: optional HUD detail, transient note timing, and persistent settings.
- `leaf-gl/context.lisp`, `leaf-gl/shell.lisp`: map the desktop cursor to the letterboxed virtual UI; do not steer the camera with mouse movement when the cursor is visible. Optional captured-mouse play releases the pointer in menus.
- `bin/clear-path-capture.lisp`: a real headless OpenGL capture with keyboard and mouse input snapshots, switching Full/Compact, clicking journal/map/shop/editor buttons and opening controls.

## Verification

Automated UI, gameplay and engine tests exercise the same pure game-step used by the windowed game. The actual graphics renderer is used for the scene recording. GLFW's window-size symbol and the letterbox transform were verified at four virtual/window coordinate pairs. A live X11 pointer-event smoke test could not run in this environment because the isolated display could not establish its listening socket; pointer input paths are verified via deterministic snapshots and the native game renderer.

Measured layout footprint: in a village before any spell is saved, the full HUD paper-panel rectangles total 212,452 virtual square pixels versus 108,654 for Compact (48.9% lower). This excludes the shared compass, transient toast, outlines, and decorative geometry.

Release regression suite: 105/105 engine and 525/525 game tests passed (630 total).
