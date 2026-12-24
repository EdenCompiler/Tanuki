# Live field calligraphy

The active spell's source operations determine an ordered set of original
stroke emblems. The drawing and casting phases show the same glyphs with a
moving inscription front driven by cast release and VM progress. Mandala
produces a circular inscription; Loom, with actual warp/thread/bind source,
produces an angular field. Element families have distinct strokes and colors.
These are visual representations of existing spell semantics, not additional
gameplay powers.

Marks use a single shared tapered 16-triangle brush-strip mesh. Ground points
are sampled at both ends and the strip follows the terrain slope. At most
six emblems are represented (four in low-end live drawing); the ring and
glyphs are rendered as one mesh/material instance group. A single temporary
release inscription is emitted when the player's VM first produces an actual
effect; cancelled or blotted casts do not receive it. The release uses at
most nine flecks. Existing camera, elemental volumes and physics remain
authoritative.

Physical footfalls use subdued dust instead of luminous sparks/orbs; physical
earth impacts travel outward across the terrain with a sparse eight-segment
ground wave and soil particles, while arcane shock retains its luminous
dome. No new audible effects or music are generated.

Test: tests/r47-live-calligraphy.lisp verifies the in-frame brush mesh,
partial live anticipation, actual paid lantern spell and release event,
bounded mark/particle counts, and sloped-ground physical versus arcane shock.
