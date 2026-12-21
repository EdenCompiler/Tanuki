# Source-inspired Quotation Wood (0.38)
 
The original `tanuki/flora.lisp` and `tanuki/terrain.lisp` use seeded
placement attempts, habitat-density fields, and shared spatial occupancy,
rather than a single random choice per terrain tile. The C port previously
used a jittered grid for this forest. This update ports the design to native C.

## Engine and world
- `Leaf/scatter.c` is a small reusable, pointer-free spatial occupancy
  grid. It rejects nearby solid placements across species and grid-cell
  boundaries. The source-style SplitMix32 sequence advances for every
  attempted placement, even when a placement is rejected.
- `Tanuki/woodland.c` generates the six original vegetation forms:
  quotation trees, round trees, ambient pines, mushroom clusters, grass
  and rocks. The regional source roster is supplemented with ambient trees
  for the expanded C world. Height, slope, shoreline, monument and path
  filters apply before generation. The layout is cached by terrain/seed and
  never depends on camera traversal.
- Forest solids and shrine posts participate in player and placement
  clearance and grounded wildlife steering, using the same cached positions.
  Existing wildlife initially inside a collider can leave it. Flight is
  unchanged. This does not implement destructible vegetation.
- The two original moon pools and shrine coordinates/radius are retained.
  Worn pigment tracks connect the court, dry shoreline and far clearing;
  they are an authored C adaptation, not bridges or compulsory roads.
- The old unbroken sandy-looking floor is still the original 7m shrine
  platform, now with stone inlay, visibly mossy weathered edges, scattered
  edging stones and small grass clusters. The floor follows the terrain.
  The quotation trees recover the source pale bark and golden foliage.
- Meadow flowers occur on the same deterministic 9.5% grass rule as the
  source; grass and mushrooms fade by distance for the low-end profile.

## Verification
`tests/woodland_test.c` checks deterministic placement, changed seeds,
cross-cell spacing, solid collision agreement, source species coverage,
valid ground height, clear trails and the accessible shrine center.
At seed 12345678: 599 placements, 198 solid natural colliders
(127 quote trees, 22 round trees, 41 pines, 28 mushroom clusters,
373 grass tufts and 8 rocks). The counts refer to the entire region;
rendered geometry is distance-filtered.

`./build/tanuki --playtest --scenario painted-valley-play --frames 150`
and `--scenario wildlife-walk --frames 120` exercise the real game update,
player movement and active wildlife; the optional same-camera photo route
is `--scenario painted-valley`.
