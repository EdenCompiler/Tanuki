# R39 ink foe combat

The original Lisp registry supplies heart capacity, incoming base damage,
poise and gaping metadata for the 18 visible ink foes. Native C bodies keep
their existing stored HP; each species converts canonical four-unit damage
to its original heart scale, including existing 3:1 or 4:1 spawned foes.
Shield blocks non-piercing damage completely. The two-heart mark bonus,
matching weaknesses, Redactor's 60% and 25% phase floors and gaping on zero
HP are handled centrally. The source user-facing VIGOR field reads in hearts
and bounds damage even after mark/weakness modifiers; STRIKE and claws use
source gear bonuses. Drum breaks shields, stuns and respects poise.
Ordinary source strike contacts convert authored incoming hearts to the
hero's actual rank and purchase-dependent capacity; guard subtracts hearts.
Elemental glyphs use rank-capped damage, matching storm/shatter weakness and
bounded stun rules, preserving independent wet/frozen/burn status clocks.

`tests/export-r39-combat.lisp` evaluates 990 original handle-damage outcomes
across 18 foe species, five phases, marked/guard/pierce/dot/break and elemental
flags and lethal strikes. The native test alternates native 3:1 and 4:1 HP
scales; checks damage/death/gape outcomes and integrated VIGOR/STRIKE.
The save layout remains v52. Complete foe AI trajectories, all elemental
sequences, drop/reward behavior and the remaining incoming boss/projectile
attacks are not claimed as exact.
