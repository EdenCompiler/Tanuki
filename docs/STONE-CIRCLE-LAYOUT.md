# Stone Circle: curated demo opening

The Hollow's initial district now uses a deliberately laid out environmental
design, not uniform random scenery. The Stone Circle has a distinct warm
courtyard, Bunbuku's open-sided tea pavilion, paired stone lanterns and
asymmetric groves framing the shrine approaches. A worn-earth path network
leads to the Bell, the lake shore, Lantern Court, Stone Garden and the Imp Ring.

## Implementation
- `tanuki/opening-layout.lisp`: shared authored walk centerlines, independent
  courtyard/footpath masks, seeded planting beds, curated trees and rocks, a
  procedural pavilion written in the Leaf model DSL, and lantern locations.
- `tanuki/terrain.lisp`: paints surface masks directly onto the existing
  heightfield mesh; its shader transitions softly into the same biome pigment.
  There are no yellow block overlays, elevated paving colliders or changes to
  traversal heights. All original routes and puzzle sites retain the same height
  function. Mask channels default to white outside the opening district.
- `tanuki/flora.lisp`: reserves the opening district from random scattering;
  uses the authored clusters, rejects submerged/corridor plants, registers
  matching solid prop colliders and retains the existing scene batching/LOD.
- `tanuki/view.lisp`: lamp pools, no duplicate floating scrolls at the carved
  witness monuments, and no locked, unrelated ink-ring overlays in Bell Demo.
  Non-demo combat rules, entities, pickups, routes and save data remain intact.
- `tanuki/game.lisp`: camera starts facing the pavilion and first bell.
- `tanuki/witness.lisp`: optional chapter's bell requires closer approach in
  the ordinary opening so it cannot obscure the intended Bunbuku interaction.
  The Bell Demo interaction radius and all fight stages are unchanged.
- `tests/witness-tests.lisp`: opening layout mask, scenery corridor and paving
  regression tests, plus independent campaign-specific bell prompt test.

The route centerline height check found a minimum of 0.000 for all four
paths (wading limit -1.200). The full Bell Demo was completed from title
through live player inputs, including both combat arenas and the choice
at the altar, in 2322 simulation ticks at 60 Hz (38.7 seconds).
No new campaign content or additional scope; this is a demo polish update.
