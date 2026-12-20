# Dungeon floor collision hotfix

This release is based on **Leaf Light**, preserving World Script, spell
progression, low-end rendering, all 29 objectives, and the rest of the demo.

## Reproduced problem

Dungeon masonry and paving were built at the height of the ruin's center.
However, campaign quest/battle terrain sites were applied **after** the ruin
plateaus. The player's heightfield collision could therefore lie several
meters below the floor that was visible in the renderer.

A dense 27×43 grid (1,161 walkable-interior sample points per dungeon)
on the previous layout found these results:

| Dungeon | Original visible paving | Original collision range | Samples >0.15 below center |
| --- | ---: | ---: | ---: |
| Moss Archive | 3.047 | 0.650–3.000 | 335 |
| Sunken Script | 5.047 | 5.000–5.000 | 0 |
| Frost Observatory | 10.047 | 4.184–10.000 | 240 |

The worst visible-floor penetration was roughly 5.86 world units at Frost
Observatory. Sunken Script did not have a large heightfield depression but
still had the original small visual/physical offset.

## Fixed architecture

- The three blueprints define their authoritative floor level (3, 5,
  and 10 world units). A protected rectangular foundation is applied
  after all landscape/quest/travel shaping, so no subsequent site can
  cut through the floor. The outer apron smoothly blends back to terrain.
- There is now a continuous solid floor slab beneath the decorative tiles.
  Each tile's **top face** is exactly the collision level; fine tile joints
  and the diagram are purely visual. The underlying terrain render mesh
  is recessed by 0.12 units to avoid clipping or coplanar flicker.
- The player, feet/IK, enemy placement, physics, dynamic gates and altars
  all use the same floor datum, with full support through every portal.
- Drawing/casting uses the same closed-gate colliders as normal movement.
- Loading an older position beneath a dungeon floor raises that position
  to the floor without changing horizontal position or progression. No
  save format migration is required. Airborne positions above the floor
  are not snapped down.

After the fix, the same dense sample grid has a perfectly level collision
surface in every dungeon (3.000, 5.000, 10.000), with zero points beneath
the physical paving. The actual rendered terrain grid is also tested to
remain below the floor across the footprint, even at the 192-cell
low-cost mesh resolution.

## Verification

- Leaf 136/136, Tanuki 710/710, Leaf Audio 6/6: **852/852 tests**.
- Added tests cover dense floor samples, actual tile top transforms,
  mesh clearance, entrances, closed/open gates, jumping, dodging,
  landing, casting hold, and recovery of an under-floor saved position.
- Full input-driven dungeon QA: 4,402 simulation ticks (73.37 seconds)
  across all three complexes. Real walking through the formerly broken
  Moss Archive southeast sanctum and Frost Observatory northeast
  courtyard, jumping/rolling, guards, key, portal, boss and relic
  interactions. Every in-floor tick checks the player is supported.
  A test fixture starts at each dungeon entrance, with the existing
  upgraded-traveler QA loadout; no teleport inside the dungeon and no
  grant of dungeon progress.
- Full normal-paced campaign on the previous release plus this fix:
  48,977 ticks, 27m 13s; all 29 objectives, all three Redactor phases,
  complete finale. No state injection, teleport, time skip or bypass.

Run the reproducible tests with:
`sbcl --script bin/test.lisp`
`sbcl --script bin/ruins-playthrough.lisp`
`sbcl --script bin/world-script-playthrough.lisp normal`.
