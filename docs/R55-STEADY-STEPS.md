# R55 — Steady Steps

## Implementation

- Exact interaction queries share the same eight-pace neighborhood and distances for a given immutable entity-map snapshot and XZ position. Nearest eligible entity, property semantics, IDs and tie order are unchanged; larger radii retain the original path. Civic eligibility is still checked for every candidate.
- Quest lookup is memoized only inside the same frame/step and for the same immutable game.
- Desktop reuses an identical minimap terrain layer when position, map, fog and scale match. Android's compact Low-end minimap uses 8 rings and 48 segments (formerly 12 and 72), preserving native pixel resolution, real terrain/fog and independently updated markers; other profiles retain original density.
- The exact CPU contact scan uses packed position streams and typed matrix coefficients without changing the mesh or terrain formula. Existing native/mobile specialized contact path remains.
- Road gates, charted exploration sites and unchanged chromatic batch variants retain packed immutable instances, with exact visible-set/terrain/assets/claim-state invalidation.
- Terrain rendered-payload cache retains at most two maps; obsolete speculative terrain/scenery jobs are discarded on region travel (not authoritative collision data). Existing per-map tile capacity is preserved.
- Automatic saves coalesce only if consecutive in the same immutable outbox, preserving load/settings/manual-save order. Android's collision/profile caches are lane-owned and authored dialogue translations initialized on the owner before worker launch.

## Verification

The performance-stability fixture checks exact nearest interaction results, immutable caches, region transitions, terrain residency, exploration claim invalidation and save ordering. The mobile CPU benchmark is a constrained host ECL test, not Android GPU or Moto G24 measurement. No 3D rendering resolution was lowered.

## Desktop CPU frame-construction sample

Same 360-cell authored campaign fixture, low-end profile, stationary opening camera and a remote region, 6 warm-up frames and 80 measured frame descriptions per location, SBCL.

| Scene | R54 average | R55 average | R54 allocation/frame | R55 allocation/frame |
|---|---:|---:|---:|---:|
| Opening (884 entities) | 5.85 ms | 3.75 ms | 2,305,149 B | 1,713,886 B |
| Moonpetal Marches (7 local entities) | 2.85 ms | 1.15 ms | 1,188,518 B | 557,422 B |

This measures CPU-side construction only, not GPU rendering or actual FPS. The host timer quantizes short samples to 4 ms; averages and allocation counters are more useful than its median. Opening simulation average remained 0.50 ms, with a small allocation increase. Device benchmarks remain necessary for thermal and GPU behavior.
