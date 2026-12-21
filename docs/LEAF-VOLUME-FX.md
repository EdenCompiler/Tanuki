# Leaf Volume FX and ritual animation (0.35)

This is a direct native-C port of the shape catalogue in the supplied
Lisp `leaf/fxgeo.lisp` and the elemental art conventions of
`tanuki/magic-art.lisp` and `tanuki/view.lisp`. It preserves spell
syntax, damage, cost, field interactions and casting authority.

## Engine catalogue

`Leaf/volume_fx.h/.c` provides 14 shared normalized meshes:
two sculpted flame tongues, droplet, comet, closed splash crown,
crest-matched foam, vapor, closed puddle, faceted ice spires, thick
wind ribbon, leaf, and three deterministic branched lightning shapes.
The source mathematical profiles are independent of the renderer.
Each asset has cached low/high tessellation, seam/pole cleanup and
corrected orientation. The low version contains 10,128 vertices across
the catalogue versus 38,646 in the high version. We no longer re-run
parametric tessellation and numerical normals for every projectile,
splash or fire tongue every frame.

Renderers call `leaf_volume_emit` with a world frame, nonuniform scale,
tint, time, phase and quality level. Flame and vapor tips bend from
the cached shape using time, height and an analytic normal correction.
All other surfaces retain volume, pigment and per-vertex opacity.
The cache has an explicit shutdown function. No imported meshes or
texture files are required.

```c
LeafVolumeInstance fire = {
    .kind = FX_FLAME_A,
    .frame = leaf_volume_upright(V3(0,0,0), 0),
    .scale = V3(.6f, 1.4f, .5f),
    .tint = RGBA(1,.38f,.13f,.9f),
    .time = seconds,
    .low = false
};
leaf_volume_emit(mesh, &fire);
```

Actual projectiles, grounded fire, splash/crown foam and water droplets,
residue pools, frost spires, steam, lightning bolts and orbit/updraft
field marks call the shared engine. Atmospheric vortex retains the source-inspired cloud body but now adds
true winding volumes and entrained flame tongues; the
fire-water combination simulation is unchanged.

## Spell apparatus

`Leaf/motion.h/.c` now exposes a reusable LeafRitualPose sampled from
actual cast preparation and release. The Loom opens its alternating
shed smoothly, the shuttle passes through it, the completed rows
increase with casting progress, the active row shows over/under
crossings, and the associated lattice grows. Mandalas use the same
timing with their original separate glyph-tree geometry: unopened
nodes have lighter pigment, active nodes glow, and the ground seal
reveals and fades. The editor retains a fully readable diagram and
caret focus. C spell execution remains transactional; the animated
preparation focus is a visual effect, not a claim of instruction-by-
instruction VM evaluation. No gameplay timing changes.

## Tests

`volume_fx_test` validates every cached shape and both LODs, finite
geometry and unit normals, orientation, deterministic cache reuse,
animated tip motion without modifying the source mesh, ritual progress
and active Loom row count. `spell-art` and `ritual-art` exercise
actual casting via input and real simulation, not inserted visual props.
