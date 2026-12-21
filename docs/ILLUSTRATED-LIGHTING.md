# Illustrated world and low-cost shadows (0.36)

Reference: the provided Lisp renderer (`leaf-gl/renderer.lisp`,
`leaf-gl/shaders.lisp`), the pine/crown definitions in `tanuki/sculpts.lisp`,
and actual images `docs/painted-valley.jpg`, `docs/quotation-wood-ecology.jpg`
and `docs/storybook-model.jpg`. No game rules or placement coordinates changed.

## Lighting

The original low-end profile has a 512×512 shadow target. Previously C
selected its direct draw path for every low-end frame, so the real
cast shadows were absent. The desktop app now opts into a 512 map,
a snapped player-centered 48-meter light box and four-tap PCF. A capped
180,000-triangle caster pass prioritizes characters and nearby illustrated
objects, then other opaque objects, then terrain. Rendered shadows and
normal-resolution UI remain independent. Bloom stays off in low quality.
Depth/target or stream failure still falls back to the immediate path and
cheap contact shadows. On an especially weak PC, run:

```sh
./tanuki --cheap-shadows
```

The switch preserves low-profile direct rendering, including contact
decals. The normal/high profiles retain the existing desktop shadow target.
This is a visual quality improvement with a bounded performance cost,
not a claim that software-rendered shadow maps are free.

To bring the forest closer to the source's warm key and purple shadows,
terrain and tagged bark/leaf pigments now use the actual illustrated
three-band lighting equation from the source. Broad grassy washes and
short jittered brush marks are retained; the fine relief and high-frequency
contrast are softened so the ground reads as paint rather than noisy
photographic texture.

## Scenery detail and batching

`Leaf/scene_batch.h/.c` implements whole-object near/far partitioning by
distance and a vertex budget. This is reusable for any static scene cache.
Objects are never cut at a distance sphere and the exact input triangles
are preserved. The game records emitted mesh ranges with its existing
scenery occlusion bounds, builds a near inked GPU batch and far regular
batch, and only updates these when the existing terrain scenery cache
rebuilds. The nearby low-profile outline batch is restricted to 145,000
vertices. Previously large combined vegetation batches could lose all
outlines as soon as they became too large.

Close/model-level conifers use a finer curved source profile with a
preserved sharp hem, subtle irregular skirt and seeded lean. The remote
tier stays cheap. Crown pigments include cavity shading along the source
sculpt's lobe joins. Ritual courts use continuous grain rather than
uniform beige fill or tiled block patterns. Collision and building placement
are unchanged.

## Validation

The scenery batch fixture checks nearest-first budget, triangle conservation,
range validation and stable output ordering. Native OpenGL tests separately
verify the existing direct fallback and actual 512-square shadow map
darkens a receiver, with a capped caster count. Before/after captures
use the exact same deterministic photo viewpoint in Quotation Wood.
Live gameplay tests navigate the painted valley and the opening and exercise
real player movement and spellcasting.

This is an incremental artist/renderer parity pass, not complete visual
equivalence. Larger professional renderer features (GPU instancing of
each individual vegetation asset, more source materials, full scenery LOD
and weather cohesion) remain useful follow-up work.
