# Moonwright's Grimoire

Glyphcraft is an editable Lisp-like language. This expansion makes its pages
personal, reusable and specialized without replacing its original VM.

## Getting started
- **K** opens the Grimoire while exploring; **Ctrl+K** opens its Inscribe page
  while writing a spell in the mandala. The compact HUD and workbench have
  matching pointer controls.
- **Patterns** offers six editable spell recipes. Select one and press Enter
  to open it in the real mandala. Patterns with unlearned glyphs are marked
  locked and cannot be loaded or previewed before learning them.
- Edit the glyph sentence using the ordinary mandala keyboard/pointer tools.
  **Ctrl+T** simulates the page on a copy of the actual world. It reports
  status, effect count and actual ink usage without spending ink or affecting
  creatures, XP, or world state.
- **Inscribe** a unique name (1–24 letters/numbers/spaces/hyphens), then Enter.
  Up to sixteen personal spells are persisted in the archive; malformed,
  unknown and locked glyph sentences cannot be saved. Contextual trial failures,
  such as no enemy nearby, don't stop a structurally valid page being saved.
- Archive pages can be recalled and edited. **F1–F5** or the five Bind buttons
  assign the selected page to a quick-cast slot. The HUD shows its custom name.
  **Delete** twice removes an archive page; independent quick-slot copies remain.
  To replace a page with the same name, explicitly confirm by pressing Enter a second time.
- **T** tests the selected archive/pattern on a copy. Editing, binding and
  attunement use ordinary game state and save alongside the inventory.

## Six editable patterns

| Pattern | Glyph sentence |
|---|---|
| Moonlance | `(seq (mark nearest-foe) (strike nearest-foe))` |
| Rainglass | `(seq (drench nearest-foe) (rime nearest-foe) (shatter nearest-foe))` |
| Thunder Bath | `(seq (monsoon nearest-foe) (surge nearest-foe))` |
| Hearth Ward | `(seq (ward self) (mend self))` |
| Ember Veil | `(seq (kindle nearest-foe) (drench nearest-foe))` |
| Wind Compass | `(seq (windstep self) (seekpath self))` |

Patterns are ordinary Glyphcraft tokens, not hardcoded special attacks. Use
the original language's sequence, map, conditional, variable and user-defined
word features to create more complicated spells.

## Disciplines
Choose one at a time on the **Disciplines** tab. The neutral Unbound option
keeps the exact original game balance.

| Discipline | Rank I | Rank II | Rank III |
|---|---|---|---|
| Storm Scribe | +1 positive spell damage per effect | +2 | +3 |
| Ward Binder | +2s Ward/Mirror, +1 paid healing | +4s, +2 | +6s, +3 |
| Moon Weaver | 15% ink reduction | 22% | 30% |

Progress is independent for the three schools. Rank I begins immediately;
complete 4 and 10 matching paid casts to reach II and III.
Storm earns a practice from positive damage effects, Ward from protection
or healing, Moon from paid magic. Each completed cast grants at most one
practice; free nouns, inert quoted leaves, previews, aborted/blotted or
exhausted casts do not award mastery. Isolated trials/duels/training do not
change adventure mastery.

Actual word effects are adjusted inside the VM before applying them to the
world, so a nested spell or a user-defined function still benefits from a
discipline. Moon Weaver adjusts **both** the affordability check and actual
spend; the preview uses the same rules. Zero-damage stuns remain zero.
Attunement, archive and ranks persist through the existing save codec.

## Implementation
- `tanuki/mastery.lisp`: independent school progression, effect modifiers,
  pattern data and validated immutable archive.
- `tanuki/grimoire-ui.lisp`: folio, typed names, preview and quick-slot binding.
- `tanuki/glyph.lisp`, `combat.lisp`, `game.lisp`: context, real cost and
  effect integration and successful cast completion.
- `tests/mastery-tests.lisp`: archive validation, preview/live affordability,
  effect transformations, mastery, save persistence, menus and locked patterns.
- `bin/grimoire-showcase.lisp`: live input route, editable pattern, actual
  inscription, binding, cast and specialization preview.
