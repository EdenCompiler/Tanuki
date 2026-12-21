# Leaf detailed organic modelling and high-resolution presentation

v0.28 translates six additional original game sculptures from
`tanuki/sculpts.lisp`: hare body/ear, songbird body, hawk body, organic wing
and garden tree. The native Workshop exposes every sculpture at original
high resolution. The same generated meshes are used by living wildlife;
high tier is limited by camera distance and dynamic vertex count, and the
low tier keeps smaller bodies, ears, paws and wing shells.

## Branching implicit armatures

The original Lisp `solid-armature` is now a reusable C typed DSL:

```c
LeafArmatureNode nodes[] = {
    {{0,0,0},.25f}, {{0,1,0},.18f},
    {{-.6f,1.5f,0},.12f}, {{.6f,1.5f,.2f},.14f}
};
LeafArmatureEdge links[] = {{0,1},{1,2},{1,3}};
Mesh tree = {0};
mesh_armature(&tree, nodes, 4, links, 3, .05f, 44,
              RGB(.65f,.45f,.25f), NULL, NULL);
```

Nodes/links represent a graph with arbitrary branching or isolated nodes.
Tapered capsule links blend into one skin, not overlapping cylinder pieces.
Inputs are validated; automatic padded bounds keep junctions inside the
meshing volume; balanced CSG union limits recursion; output is transactional.
The original five-branch garden tree is built with this DSL, grounded and
painted, and planted in animal villages' actual farm plots. Code-generated
leaf sprays and sculpted crowns complete each garden.

Wing rest volume smoothly joins six tapered feather quills and the covert.
Two-bone weights bend the single closed surface without splitting the tip.
Nine lazily cached bend poses per side/detail tier are selected during flight;
mirror transforms preserve winding and attach to the true shoulder. Both
songbird and hawk reuse this geometry with their original shape/pose/tint.
The hare's fused skull/body/tail volume, curved sweep ears and contact IK
share the same base; the high tier matches original sample resolutions.
Low detail reduces small sub-pixel paws to a lightweight articulated shape.

## Rendering clarity

Desktop windows request native HiDPI drawable size. Logical SDL pointer
coordinates are mapped to physical pixels before UI hit testing. Use
`./build/tanuki --resolution 1920x1080` (ranges 640x360 through 3840x2160).
Balanced/quality can resolve at native size through 4K, subject to GPU
framebuffer support. Performance/low uses the original immediate path;
low additionally has an optional native-size edge-smoothing resolve without
allocating a shadow map, bloom buffer or applying a second color grade.
UI is composed after the resolve, maintaining readable text and vector panels.
`--no-aa` disables edge filtering for older hardware or comparisons. A failed
or oversized framebuffer falls back to direct drawing, rather than crashing.

The meshes and rendering are still code-generated, native C. No external
asset or Lisp runtime is needed. The result is closer, but not yet complete
visual parity.
