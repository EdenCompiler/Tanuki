# R30: dense ECS queries and simulation relevance

## Design

The persistent map remains the source of truth for all entity values and for
the existing spell, mod, save, rewind and snapshot APIs. A read-side ECS view
packs entity IDs and coordinates into typed, contiguous component arrays and
keeps a column of references to immutable entity records. The dense projection
is scoped to a frame's entity-map identity; a changed entity map gets its own
columns. Equal but independently created maps are not interchangeable. Spatial
queries return matching records in stable ID order and preserve exact
single-float ground distances. Non-single-float mod-authored radius values
use the original generic comparison, not a rounded bound.

* Group queries restrict combat to registered foes and projectile/pickup kinds,
  preserving deterministic ID ordering. For crowded fights the tactical
  neighbor query scans packed positions instead of repeatedly decoding
  record positions. Attack permit arbitration keeps the original stable sort
  (a proposed top-K replacement failed a priority differential test).
* Single nearest-property lookup no longer builds or sorts a world-sized list.
  The first two queries visit the persistent map; repeated lookups on the same
  frame's unchanged snapshot reuse its dense component projection. The same
  lowest-ID tie rule and civic eligibility filters remain.
* Immutable multi-property patches apply directly to the persistent property
  map, producing a single new entity record rather than a record, pair and
  temporary list for each property. True no-op updates retain the current
  snapshot.
* Soldiers and local wildlife use relevant kind/radius selections before
  expensive movement and eligibility tests. Ecological frozen-candidate
  cells reuse Leaf's bounded packed integer keys, with the same large-key
  compatibility fallback and original candidate ordering.
* Peaceful actors in the intermediate distance bands have elapsed-time
  steering intervals. Desktop uses the same tier idea as Android: full
  simulation through 40 m, approximately 12.5 Hz from 40–60 m, approximately
  8.3 Hz from 60–82 m. Android's previous low-end bands are retained. Near
  combat, active pursuit, threats and fleeing do not receive the new
  intermediate-tier throttle. Existing distant coarse updates, economic
  turn catch-up, ecology, births/deaths, mana, collision checks and save
  representation are unchanged. This deliberately changes off-center
  peaceful movement cadence, not authoritative combat semantics.

The architecture is a hybrid ECS, not a wholesale mutable rewrite. The
typed position projection and packed spatial keys are used by active game
paths. Arbitrary velocity, health, phase, and custom mod properties remain
on persistent records; transient effect bursts batch their component patches.
Moving those properties into typed columns without breaking mod-authored
numeric values and snapshot semantics is a separate migration, not required
for the measured spatial-query win. Rendering and authoritative physics
continue to run through their existing paths.

## Reproduction and evidence

```sh
sbcl --script bin/r30-simulation-check.lisp
```

The SBCL test exercised 2,857 checks: radius and nearest-property parity
over two modified snapshots, exact single/double/rational radii, boundary
ties, spell noun ordering, packed snapshot isolation, component patch
parity, combat permit arbitration and cadence selection.

Microbenchmark: 2,048 generated entities, 5,000 repeated queries,
unchanged snapshot, warm cache. R28 baseline reads its cached sorted
entity list and copies/filters it as in the corresponding old query.

| Kernel | R28 | R30 |
| --- | ---: | ---: |
| Nearest property | 316.008 ms, 164.02 MB allocated | 80.003 ms, 0.393 MB allocated |
| Two-kind radius | 172.004 ms, 164.19 MB allocated | 12.001 ms, 0.524 MB allocated |

This is a stable-snapshot host CPU microbenchmark with other build work in
progress, not a physical mobile FPS test. In a second run, the corresponding
times were 452→32 ms and 200→16 ms. Allocated-byte reductions were consistent.

The whole desktop gameplay entry point was also exercised through the
R28 scripted frame route. Mobile uses the same Lisp source; the
`mobile/test-r30-ecs-portable.lisp` runner loads the actual R32 portable
modules before performing the checks, rather than simulating an Android API.

The actual ECL 26.5.5 Android portable module runner subsequently passed
all 2,857 checks as well. On the host, using portable bytecode (not native
ARM64 execution), the 5,000-query comparisons were 32,416.17→8,228.84 ms for
nearest property and 6,742.52→4,245.07 ms for the two-kind radius query.
ECL does not expose the SBCL allocated-byte counter here. Physical-device
frame timing remains unverified.
