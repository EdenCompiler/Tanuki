# Leaf precision geometry (Tanuki C 0.31)

Reference: Bruno's supplied Tanuki-main engine archive, commit
84c42eebd4d1db9dbb0f2188dc5439afba629b52, specifically
`leaf/precision.lisp`, `docs/LEAF-ENGINE-0.6.md`, and the actual use
in `tanuki/railway.lisp`, `frontier.lisp` and `culture-architecture.lisp`.
This is native C11, not an embedded Lisp runtime.

## Public engine API

| C API from Leaf/precision.h | Original Leaf function |
| --- | --- |
| precision_annular | geo-annular-profile |
| precision_gear | geo-toothed-wheel |
| precision_fluted | geo-fluted-column |
| precision_masonry_panel | geo-masonry-panel |

All four output ordinary renderer-independent indexed geometry with normals,
colors, UVs and tangents. Destinations are replaced only after successful
validation; invalid input preserves the previous asset. Annular polygons have
real holes (no hidden disk); clockwise profile winding is checked. Uniform
cyclic coordinates keep seams weldable. The engine retains the existing
52-byte streaming vertex ABI.

Example:

```c
LeafIndexedMesh cog = {0};
if (precision_gear(&cog, (LeafGearSpec){
    .radius = 1.5f, .teeth = 24, .root_ratio = .82f,
    .bore = .3f, .thickness = .18f, .bevel = .025f
}, RGB(.72f,.45f,.23f))) {
    // gpu_indexed_upload() or indexed_write_obj(), without rebuilding teeth.
    indexed_free(&cog);
}
```

The fluted sweep uses the source's end mouldings, taper and cosine channels,
with explicit axial and radial resolution. Masonry clips the actual top and
side bricks to the panel's bounds and leaves real mortar recesses. Each brick
has seeded pigment and closed chamfered geometry. The direct static-batch
variant uses the same dimensions and seed on large lower-cost panels.

## In-game use

- Sunreed metal facade emblems and working human artifact workbenches use
  the true bore gear. The workbench's rotating gear and charge light depend
  on the existing seal supply / tool production economy; destroyed workshops
  do not render machines. No new resource production is performed by rendering.
- Railway wheels use a closed toroidal tire, axle and rotating bevel-edged
  gear hub, plus cab windows, boiler dome, coupling and cowcatcher. The wheel
  angle comes from travelled distance. Near/far cached parts avoid rebuilding
  gear and flute geometry each frame.
- Animal village wells use fluted carved columns. Human building facades
  use real staggered bevel-edged masonry with clipped boundary courses.
- Active rail routes exclude procedural trees and boulders from the actual
  sampled track corridor. Unbuilt routes do not clear the landscape.
- Model Workshop / Model Forge includes a gear, fluted column and masonry
  panel; the same public functions feed the offline model exporter.

## Verification

`make test` checks closed/watertight gear and zero-bevel ring, through bore,
positive signed volume, fluted caps and taper, deterministic clipped bricks,
and all thirteen Workshop examples. Polity regression checks that actual
seal consumption illuminates the generated charge core and that destroying
the settlement hides its machine. Railway regression checks the actual
sampled corridor, including absence before construction. Native gameplay
routes inspect the working station and populated Sunreed workshop.

This is visual mechanical modelling, not a certified manufacturing profile.
