# Between Two Worlds

The four new frontier settlements now have distinct peoples and architecture. Poko travels between human settlements and animal communities. Their mistrust has a history and is not an immutable alignment: each village can learn to trust a particular traveler.

| Village | People | Architecture and history |
|---|---|---|
| Petalbrook | Animal: fox keeper, hare courier, tanuki forager | Round orchard cottages; humans once cut down their elder trees and fenced the springs. |
| Sunreed | Human traders and couriers | Adobe homes, flat roofs, parapets and cloth shade; uncontrolled magic once burned their granary. |
| Whitepine | Human mountain residents | Timber-and-plaster gables, winter clothes; humans cannot perform Glyphcraft and fear blighted magic. |
| Lotus Landing | Animal: frog keeper, otter courier, tanuki forager | Round cottages on raised platforms; animals remember hunting traps, captivity, and lost homes. |

### Trust and consequences

Each settlement maintains an independent score from -100 to +100. Human villages start at -10 (Wary); animal villages start at 0 (Stranger). The journal's **REPUTATION** tab shows all four scores and the average standing with each culture. Nearby towns also display a local reputation chip.

- Introduce yourself to each resident: **+6 once**.
- Find the settlement's lore scrap and tell its courier: **+8 once** and four mon.
- Clear an ink-raider encounter at the village beacon: **+14** and the existing raid reward. Speak to the forager afterwards: **+5 once**.
- Cast publicly within a human village that has not yet reached Trusted: **-4** per actual cast (even a harmless spell). Animal villages do not penalize Glyphcraft. Trusted humans accept Poko's magic.
- Threaten a peaceful resident with a claw attack: **-15**, villagers scatter for eight seconds. Combat with a real ink foe in the same attack arc does not carry this penalty. Residents are not hostile enemies or damage targets.

| Score | Rank | Benefit |
|---|---|---|
| below 0 | Wary | Village shop refuses trade. |
| 0–9 | Stranger | Village supplies available at normal price. |
| 10–24 | Known | 10% off mon prices. |
| 25–49 | Trusted | 20% off, one trust gift of rice and ink; humans accept public magic. |
| 50+ | Honored | 35% off and one larger trust gift. |

Talk to the Keeper to access the actual village market. Trust gifts are delivered once when you speak to the Keeper at the relevant score. The rice and ink stock is real inventory and the shown discounts are actually charged. See the dialogue, status and prices change in the journal and market.

### Code

- `tanuki/frontier-data.lisp` — culture and layouts.
- `tanuki/cultures.lisp` — procedural human body rig with hip, knee, shoulder, elbow, facial features, animal species, curved cottage roofs and adobe houses.
- `tanuki/reputation.lisp` — pure bounded trust updates, social rules, trade pricing, gifts and alarm.
- `tanuki/frontier.lisp` — culture-specific population, dialogue, lore favors, and raid rewards.
- `tanuki/game.lisp`, `tanuki/ui.lisp` — actual interaction, casting, market and journal integration.
- `tests/world-tests.lisp` — regression tests for cultures, models, public magic, greetings, lore, trade, gifts, crime and UI.

All assets are generated in Common Lisp, drawn with Leaf's native OpenGL renderer. Start with `sbcl --script run.lisp`. This version has no new migration subsystem; the ongoing journal, inventory and save format retain their data-driven flags.

### Validation

105 engine + 508 game tests passed. A scripted actual conversation and gameplay replay verified Sunreed's standing changed from -10 to -4 after greeting, -8 after a public spell, then +12 after returning the village tale and meeting its other residents. The market opened and displayed a 13-mon rice ball price at Known; a separate purchase test verifies the actual debit. The reputation journal tab was reachable with the regular controls.

The final revision uses the engine joint-to-joint limb placement for the human sleeves; the silhouette regression bounds the entire mesh in running poses.
