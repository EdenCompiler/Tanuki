# Tanuki: playable races and living armies

Leaf remains the unchanged internal engine. The game source now lives in
`Tanuki/tanuki/`; the original `:tanuki` ASDF system and API package
remain compatibility entry points for existing mods.

## Race selection

Choose a mode and its difficulty/loadout/lesson. The Hall of Travelers appears with both animated heroes. Select Tanuki (default) or Serpent, then enter. Campaign, arena, Waves, Creative, Training Grove and Moon Dojo all use the room. Existing saves retain their original race.

- **Serpent:** upright torso, two articulated arms, expressive reptile head, and a continuous lower serpent body with slithering, coiling, striking and rolling pose banks. Claw strikes, extended tail sweep, and coil pulse; slightly
  faster movement. Chapter I opens with the reed exile's story, a distinct
  crossing ambush and an archive lantern ritual, and different village trust.
- **Tanuki:** the original Hollow protagonist, claws and belly drum, original
  story and reputation. Both races retain the two magical disciplines.

Campaign saves record the selected race and restore its encounter registry.

## Military simulation

Six settlements have a persistent standing force, weapons, armor, recruitment,
desertions and casualties. Ironvale exports weapons and armor to other villages;
forges consume actual tool reserves and armies consume food. Famine and destroyed
settlements reduce standing forces. F8 shows the settlement's military ledger.

Each settlement has ten potential visible defenders. Their equipment and
availability reflect local stocks and troop counts. Nearby guards patrol,
respond to hostile enemies and retaliate when their settlement is attacked;
strikes have a windup and must be in reach at impact. Armor mitigates damage.
This is settlement defense and military logistics, not yet inter-state war or
army-command gameplay.

## Implementation

`serpent-hero.lisp` builds procedural meshes, pose banks, hand and waist sockets, and
race-specific models; `military.lisp` implements the military economy and
local defense. `pilgrimage.lisp` selects the campaign route by race.

Run `sbcl --script bin/test.lisp`; focused race/military regressions live in
`tests/serpent-military-tests.lisp`.
