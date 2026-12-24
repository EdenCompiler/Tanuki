# R54 — Pages of the Living World

The presentation pass carries the visual language of the illustrated field journal into the actual adventure. It does not add a new magic system, change quest conditions, regenerate the world or introduce new audio.

## Adventure moments

- Regional arrival, dungeon entrance and exit, shrine and regional recovery, trail recording, shelter return, and dungeon archive recovery issue illustrated, semantically distinct cards with the actual event title and existing message. No rewards are issued by the HUD.
- Cards expire with their original message rather than changing the simulation clock. Replacing the toast or changing the scene invalidates old card data. Photos, menus and dialogue do not show an obsolete adventure card.
- Categorical seals and headings distinguish events without relying exclusively on colour. Built from existing Leaf UI primitives, with no atlas, texture or mesh additions or extra render passes.
- Regional chapter decisions display the option chosen and actual persistent consequence during the existing response, without reapplying the decision.

## Conversations and opening

- The talk folio shows a speaker insignia (Poko/Serpent, Cho, Bunbuku, resident, neutral fallback), role/temperament when known, trust and a progress rule.
- Layout derives from the complete wrapped text before the typewriter reveals it, so rows do not move as letters arrive. The whole folio remains an advance target, with explicit Reveal/Next/Done control; the first press reveals and the next advances.
- All 27 authored atlas contacts are rendered again: the valley life filter previously hid them. They use stable culture-specific profiles and ground-relative feet even when old saves store absolute elevation. Regional contacts use the same obstruction-aware conversational camera as other residents; if no physical entity can be framed, the normal camera remains available.
- The opening film uses wrapped subtitles and shot progress with native mobile instructions.
- New static UI labels have Brazilian Portuguese translations. Existing narrative copy and its existing translations remain intact.

## Verification

See tests/r54-presentation.lisp (real arrival, dialogue, exploration and actual GL proof), tests/r49-campaign-extension.lisp (real decision receipts), tests/r53-mobile-exploration.lisp (actual Android shell touch path and native event card), and previous adventure and native controls tests. Final device frame rate and physical phone GPU/audio are not inferred from headless or host ECL tests.
