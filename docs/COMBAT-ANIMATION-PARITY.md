# Combat and animation parity (0.32)

Reference: the original Tanuki Lisp engine and game (player.lisp and the
combat, animation and VFX modules in the clean reference supplied by Bruno).
The implementation is native C; no Lisp runtime is needed.

- Leaf/action.h holds small reusable normalized action timelines and contact
  crossing helpers. Tanuki/combat.c owns the combat state and resolves contact
  once rather than treating a mouse click as damage.
- The original 0.36 s slash and 38% strike point, 50% cancel point, 0.22 s
  input buffer, 0.50 s roll and 0.33 s roll invulnerability are represented.
  Attack movement, soft aim, the three-strike combo, hurt recovery and
  projectile deflection are separate from the render frame rate.
- The Poko forepaw and Serpent wrist contacts are obtained from their animated
  anatomy. Poko's four grounded paw contacts and Serpent's grounded tail are
  preserved. Roll, hurt, follow-through and alternate swipes affect the pose.
- Leaf/fxgeo.c contains tapered and lifted 3D crescents, additive core and
  ghost shape, crossed impact crescents, feather rings and terrain-following
  ground warnings. Real attack contacts drive effects, damage labels and
  camera impulses. Enemy warning sectors, rings, charge lanes and ranged
  fans flash from amber toward red as they approach impact.
- Combat receive handles guarding, invulnerability, interruption and
  knockback. Hit-stop freezes simulation and still allows buffered inputs.
- Save format v7 retains the previous version 5/6 prefix and resets transient
  combat state on load. Current C HP/progression scaling is unchanged.

Verification: native combat timeline fixture, historical save tests, broad
native core and renderer/UI suites; genuine 210-frame gameplay routes on
both playable characters. Each logged six resolved strikes, seven enemy
contacts, a projectile swat and a successful Flame cast.

This is a source-guided combat pass, not a claim that every animation,
enemy behavior, effect and balance value of the Lisp game is already
identical. Linux routes were tested locally; Windows was cross-compiled.
