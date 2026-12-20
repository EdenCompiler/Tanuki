# Redactor Reborn / Living Rigs
This is a focused upgrade to the existing Colors of the Covenant story demo, not a new campaign.

## The boss
- The Redactor now starts at the centre of Bell Court with 42 base HP, a much larger model, larger body radius, dedicated three-phase health gauge and a camera that frames Poko and the boss.
- Phase names: The King's Order, Shattered Mask, The Empty Page. Health thresholds prevent a large hit from deleting later phases; committed wind-ups cannot be interrupted by repeated stun spells. Recovery is vulnerable.
- Three Erased Names (edict): three circles lock to the player's position on commitment. There is no homing after the warning starts. Overlapping seals do not stack damage.
- Broken Covenant (annulus): the inner circle is safe, the marked outer annulus is dangerous, and the region outside the ring is safe. The same inner radius is used by simulation and rendering.
- Subsequent phases introduce these patterns; slash, slam, projectile fans and charge remain in the repertoire. The brush rig, torso and IK arms have attack-specific poses. Phase III exposes the dark core.
- Bell Court has a worn stone court and a ring of witness monuments outside the sealed combat boundary. Nearby trees/rocks are moved away.

## Leaf engine
- `geo-sculpted-profile`: generate a smooth elliptical sculpt from a radius/height profile, rounded ends, fold count, depth, twist and centreline lean. Curved topology and normals are generated once and the mesh is shared.
- `stride-target`: deterministic distance-based contact/swing targets with a zero-height stance and smooth raised swing. `secondary-wave`: analytic lagged follow-through for joints.
- Enemy movement effects maintain travelled distance and last locomotion time; rigs use the authoritative simulation clock, distance-derived gait and eased anticipation/recovery. These fields are entity properties, not a global animation clock.
- Generated fused creature volumes, shaped wing lobes, paw digits, cloth bodies, folded robe/hood/brush meshes. Moth and plant rigs gain secondary wing/antenna/stem motion; mantis and sentinel lift their feet instead of sliding them; human and quadruped residents solve limb lengths with analytic two-bone IK. Animal residents have more independent neck, ear, tail and breathing motion.
- The player already uses world-space paw contact targets and terrain-aware IK. That system remains in place.
- No new native dependency, authored external asset, or save migration. Mesh keys and procedural recipes remain ordinary Common Lisp.
