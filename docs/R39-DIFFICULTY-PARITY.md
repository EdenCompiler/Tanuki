# 0.143 — R39 adventure difficulty

The native Mandala and Margin Loom language are unchanged. Mechanics follow the supplied Lisp R39 archive.

| Difficulty | Foe HP | Incoming damage | Ink recovery | Coins dropped |
|---|---:|---:|---:|---:|
| Gentle | 0.75 | 0.5 | 1.5 | 1 |
| Normal | 1 | 1 | 1 | 1 |
| Fierce | 1.5 | 1.5 | 0.7 | 1.3 |

Whole heart and coin counts round upward exactly as the source does; armor is applied after incoming damage scaling. Existing foes keep their HP and coin scaling from their own spawn time even if the player changes difficulty mid-adventure. Gape recovery and Redactor phase thresholds use actual scaled hearts, while the native model health representation stays intact. The moon phase still modifies ink recovery after the difficulty scalar.

New character selection presents all three adventure difficulties. Pause settings change the current world’s difficulty, while title settings change the next adventure default. Scored trial difficulty remains fixed.

Save v55 appends adventure difficulty and per-creature birth difficulty; v54 and earlier migrate to Normal without altering saved health or rewards. No incompatible change to the preceding save layout.

Actual source oracle: 54 original foe HP/coin scalings, 72 guarded damage outcomes, 180 ink recovery states; native game-step, per-spawn snapshot, save round-trip and previous save migration. Regenerate with:
`sbcl --script tests/export-r39-difficulty.lisp /path/to/Tanuki-main/ tests/fixtures/r39_difficulty.h`.
