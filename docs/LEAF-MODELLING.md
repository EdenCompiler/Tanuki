# Leaf native modelling toolkit (0.18)

Leaf builds geometry entirely from typed C data and functions. The game
renderer, simulation and modelling engine remain separate. This pass
translates public modelling operations from the supplied World History r2
Common Lisp engine, not the Lisp compiler or its runtime implementation.

## Where to start

| Original capability | Native C header and entry points |
|---|---|
| Solid expressions, implicit volumes and CSG | `Leaf/solid.h`: bounded graph; eight primitives, chain, hard and smooth joins/intersections/cuts, stretch, shell, deformation, custom warp and tint; `solid_mesh` |
| Forge recipes, three.js-like primitives and transforms | `Leaf/forge.h`: primitive and modifier arrays, platonic/geodesic geometry, closed torus and torus knot, repeat/symmetry, bend/twist/taper, inflate/subdivide and ground |
| 2D shape modelling and foundry | `Leaf/foundry.h`: rounded rectangle, circle, ellipse, polygon, star, arch, closed smoothing/resampling, real cutout extrusion, bicubic Bezier patch and shell |
| Organic modelling and loft detail | `Leaf/organic.h`: anatomical stations, asymmetric cross sections, flexible transported sweeps, morph lofts, sculpted radial profiles, LOD keys |
| Procedural paint and mesh sculpting | `Leaf/painting.h`: paint graph, gradients/ramps/noise/spots/stripes/masks, UV projections, material-preserving paint, welded relaxation/displacement, cavity and bounded AO |
| Architecture DSL | `Leaf/grammar.h`: deterministic weighted/repeated module grammar, width constraints, scopes/face splitting, true apertures and frame inserts, hip roofs and solid staircases |
| Existing scene authoring, skeletons and topology | `atelier.h`, `animation.h`, `deform.h`, `topology.h`, `surface.h` |
| Indexed mesh authoring | `Leaf/indexed.h`: indexed parametric grids, explicit UV seams, tangent frames, soup conversion, merge, affine transform/reflection, OBJ |
| Shape extrusion and arbitrary section sweeps | `Leaf/profile.h`: outline offset/mirror, quarter-circle bevel bands, crease-controlled normals, concave caps, rotation-minimizing swept sections |
| Texture-material pipeline | `Leaf/texture.h`: periodic analytic fields and ramps, RGBA8 albedo, tangent normal and packed ORM maps; `Leaf-gl/renderer.h`: indexed GPU draw and material upload |
| Named lazy catalogue | `Leaf/catalogue.h`: register keyed mesh/material factories, lazy cached data and explicit lifetime |
| Original indexed sculpt system | `Leaf/sculpt.h`: cached shared-edge subdivision, flat or welded smooth normals, analytic deformer with Jacobian-derived normals, seam-aware displacement |
| Original unit mesh catalogue | `Leaf/shapes.h`: all 93 named keys including 72 tapered/muscle limb variants, lathe, rounded outline pillows, tapered curved horns, original nearest-aspect/ratio chooser |
| Sample assets, OBJ exporter | `Leaf/showcase.h`, `examples/export_models.c` |

All builders accept an initialized destination (`Mesh mesh = {0};`).
Most functions replace the destination on success; see each header for
its ownership contract. `mesh_free` releases its vertex buffer.
Solid graphs and grammar trees use bounded, typed records. Callbacks are
plain C functions and caller-owned for the duration of generation.

## CSG example: a real hole through a round stone

```c
#include "Leaf/solid.h"

SolidGraph graph;
solid_graph_init(&graph);
SolidId stone = solid_box(&graph, V3(0.8f, 1.0f, 0.35f), 0.14f,
                          RGB(0.55f, 0.65f, 0.72f));
SolidId hole = solid_turn(&graph,
    solid_cylinder(&graph, 0.35f, 0.8f, 0.03f, RGB(0.4f, 0.5f, 0.6f)),
    V3(1.5707963f, 0, 0));
SolidId shape = solid_subtract(&graph, stone, hole, 0.02f);
Mesh mesh = {0};
if (solid_mesh(&mesh, &graph, shape,
    (Bounds){V3(-1,-1.2f,-0.6f),V3(1,1.2f,0.6f)}, 48)) {
    /* Mesh triangles are now ready for Leaf-gl or an OBJ export. */
}
mesh_free(&mesh);
```

## Forge example: a repeated geometric ornament

```c
#include "Leaf/forge.h"

Mesh ornament = {0};
ForgePrimitive petal = {.kind=FORGE_ELLIPSOID,
    .size=V3(.2f,.1f,.55f), .segments=32, .sides=16,
    .color=RGB(.83f,.46f,.55f)};
ForgeStep recipe[] = {
    FORGE_STEP(FORGE_TURN, -.4f, 0, 0, 0),
    FORGE_STEP(FORGE_COPIES_Y, 0, .3f, .8f, 8),
    FORGE_STEP(FORGE_GROUND, 0, 0, 0, 0)
};
bool ok = forge_build(&ornament, petal, recipe, 3);
mesh_free(&ornament);
```

The C Forge is a deterministic recipe, not a string evaluator; CSG
boolean operations are explicitly separate from joining/repeating meshes.

## Inspect and export

In Tanuki: Extras → Workshop → Group → Model Forge. Ten generated
samples demonstrate hollow CSG, cut-through arched contours, regular
torus knot, Bezier shell, anatomical loft, repeated components, layered
paint, fitted architectural grammar, an engraved enamel seal and twisted fluted horn. Choose **Measure → Topology**
to inspect the actual generated vertex/face counts. Every sample passes
a native topology test: zero boundary/nonmanifold edges, no degenerate
triangles, and positive volume. The petal array intentionally contains
nine separate closed components.

```sh
make model-export
mkdir -p exported
./build/leaf-model-export exported
```

The exporter uses the same model source without SDL. The first eight samples
export positions and normals. Samples 08 and 09 additionally export indexed
positions, normals and UVs plus an MTL and three TGA maps. Connect the normal
map as a tangent-space normal, and split the ORM RGB into ambient occlusion,
roughness and metalness in the external editor. All maps are generated code,
not stock images. The OBJ MTL references the albedo; normal/ORM files are
provided separately because portable MTL does not define their PBR semantics.

## Indexed UV pipeline

```c
#include "Leaf/profile.h"
#include "Leaf-gl/renderer.h"

LeafContour shape = {0};
LeafIndexedMesh mesh = {0};
if (contour_star(&shape, 1.f, .8f, 6) &&
    profile_extrude(&mesh, &shape, .4f, .07f, 5, 2, .7f, true, RGB(1,1,1))) {
    /* mesh.vertices retain UVs and tangent-space basis;
       mesh.indices are 32-bit CPU authoring indices. */
}
indexed_free(&mesh);
contour_free(&shape);
```

Use `indexed_parametric` for original-style explicit UV grids, or
`indexed_from_mesh` for existing streaming meshes. It welds only identical
position, normal, color, packed material and UV attributes, preserving seams.
`indexed_transform` uses inverse-transpose normals and fixes reflected
winding; `indexed_merge` rebases index arrays. The authoring mesh owns
its memory and is independent of SDL/OpenGL. GPU resources are separate:
`gpu_indexed_upload` uses 16-bit indices for GLES2 portability (maximum
65,536 distinct vertices per draw). `gpu_material_upload` accepts power-of-two
RGBA8 maps with repeat addressing and mipmaps. `renderer_indexed` submits to
the actual deferred opaque, silhouette and shadow passes. Normal-map relief
is disabled in the low-end tier; albedo and ORM still work. Keep GPU resources
alive until the queued frame is consumed. Unmapped dynamic meshes retain
their existing Vertex ABI and rendering path.

The catalogue owns mesh/map allocations. Register all factories before
holding borrowed pointers, because registry growth can invalidate pointers.
Profile sweeps accept an ordinary C path callback and optional scale/twist
callbacks. Very sharp reversals or self-intersecting input profiles are
rejected; arbitrary swept-surface self-collision is not automatically repaired.

## Validation and remaining differences

Original Leaf Lisp is still the source of the semantics. These ports
provide the equivalent modelling building blocks, rather than executing
Lisp or preserving every original symbol signature. The original indexed UV authoring and regular UV-mapped material pipeline
now have working native equivalents. Full automatic catalogue, existing asset
migration, triplanar maps, material-atlas batching, glTF and some sculpt/shape
operations remain incomplete.
No claim of complete pixel or engine feature parity is made.


## 0.17 original unit catalogue and sculpt API

```c
#include "Leaf/shapes.h"

LeafIndexedMesh ear = {0}, refined = {0};
if (leaf_unit_named(&ear, "ear")) {
    indexed_subdivide(&refined, &ear, 1); /* 4 triangles per original triangle */
}
indexed_free(&refined);
indexed_free(&ear);
```

`indexed_lathe` revolves a rising profile with optional crisp shoulders and
caps. `indexed_pillow` inflates a star-shaped polygon along a smooth
Catmull-Rom outline; every pole emits only nondegenerate triangles.
`indexed_limb` makes round joint caps tangent to the tapered shaft, plus an
optional proximal muscle envelope. `leaf_limb_choice` selects the nearest
original family/aspect using log-space distances. `leaf_unit_catalogue`
registers 21 basic meshes and 72 limb variants (capsule, bone and spike,
each 12 aspects, two profiles). Geometry is lazy; no asset files required.
The 90 solid assets are verified watertight and the disc, ring and quad
are intentionally open. Existing game ear and blossom assets now use
pillow builders; Poko and animal ears retain painted inner pigment.
The Workshop **Unit library** group browses all 93 named meshes and
caches the selected inspection mesh. The rock uses world-space triplanar
material sampling (three orthogonal projections blended by normal weights);
albedo/ORM work in both profiles and normal-map relief is high quality only.

Export every unit model with original names, indexed faces and explicit UVs:

```sh
make unit-export
mkdir -p unit-models
./build/leaf-unit-export unit-models
```

This is unit-mesh and sculpt API parity, not an assertion that all of
Tanuki's original creature rigs, buildings or scene materials are
already identical. The original high-level named asset catalogue,
GPU instanced batching and material atlases remain to be migrated.


## 0.18 high-level model and game-specific sculpt catalogue

`AtelierPoseFn` receives the immutable part recipe and an initialized copy
to evaluate animation expressions. Transforms, visibility, tint, asset and
limb radius may change per frame while the hierarchy remains structural.
Invisible joints still place their descendants. `atelier_visit_pose`
retains all resolved placement records until the visitor returns;
`atelier_bake_pose` builds a transactional native mesh. The default
`atelier_visit` and `atelier_bake` remain compatible with static models.
Pose-resolved limbs are now continuous, tangent-ended round or anatomical
capsules using the indexed limb generator, not three intersecting blobs.

`Tanuki/sculpts.h` separates the game's 24 original-name reconstructed art
recipes from the 93 neutral unit shapes. Each has high and lite geometry
generated lazily and cached. The catalogue includes the real cut-through
gate, arch trim, crest, lattice and lantern cage; curved lotus petals,
crescent/cloud/star relief, vine panel, fluted canopy and finial; anatomical
beast/insect/cloth bodies, paw, fist, hoof, boot and wing; continuous human
head and mirrored open hands; and organic leaf. The named village gate
and frontier lantern are complete hierarchical assemblies made from those
parts, with a posed lamp. The new catalogue drives actual Petalbrook
lanterns/finials, hall crests, Lotus ornament, opening lanterns and monument
carvings, as well as close resident cloth, head and open-hand geometry.
Geometry is based on the original Lisp formulas, with native sampling
choices rather than byte-for-byte equality to original meshes.
Old game collision footprints and low-detail character paths are preserved.

Browse **Extras → Workshop → Game sculpts**. Export the lite geometry
(indexed OBJ with UVs and normals); optional `--high` exports larger meshes:

```sh
make sculpt-export
mkdir -p sculpts
./build/tanuki-sculpt-export sculpts
```

The full original game catalogue (pose variants, all creatures and buildings,
wardrobe and spell art) is not yet complete; these 26 names are one ported
subset.
