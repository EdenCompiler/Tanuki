# Leaf Organic

Advanced 3D modelling and connected sculpted forms in native Common Lisp.
This is an additive upgrade to Foundry and Sculptor. The pure core remains
independent of OpenGL and the game. New functions are in `leaf/organic.lisp`
and work with FORGE and ordinary indexed MeshData.

## Robust implicit surface meshing

```lisp
(forge :hollow-lantern
  (implicit (solid-subtract (solid-sphere 1.0) (solid-cylinder 0.35 1.2))
    :size 1.25 :resolution 64 :edge-refine 2))
```

`geo-implicit` samples any existing signed-distance solid, triangulates a
consistent six-tetrahedra decomposition per voxel, and caches every shared
grid edge. It has deterministic face connectivity, gradient normals, color
sampling, and box-projected UVs. It supports all existing Leaf SDF shapes,
smooth blending, subtraction, painting and warps.

- `resolution`: 4–128 cells across the longest axis.
- `size` or `bounds`: model-space domain with a margin around the sculpture.
- `edge-refine`: 0–8 field refinement passes.
- `edge-margin`: clamps crossings away from grid corners (default 0.04 of
  an edge), improving numerical stability at the cost of small positional
  approximation. Use a finer grid for more precision.
- `strict`: reject sampled bounds that cut through the solid.

The older `geo-solid` surface-nets method is still available when a lighter
mesh is preferable. Implicit geometry is sampled: a feature smaller than
the grid can disappear; no method guarantees arbitrary self-intersection
free geometry. Use `mesh-topology` and choose adequate resolution.

## Branching armature volumes

Nodes have position and radius; edges are pairs of zero-based node
indices. Each edge becomes a tapered capsule and junctions are blended
as a volume, then meshed into one continuous skin. An isolated node
becomes a sphere. This is useful for fingers, branches, roots, joints,
antlers and creatures.

```lisp
(let ((nodes '((0 0 0 0.3) (0 0.8 0 0.2) (0.6 1.3 0 0.09)
               (-0.5 1.2 0.15 0.1) (0 1.6 0.1 0.08)))
      (edges '((0 1) (1 2) (1 3) (1 4))))
  (forge :branch
    (armature nodes edges :blend 0.05 :resolution 48 :method :tetra)))
```

`solid-armature` returns the SDF for combining with other solids;
`armature-bounds` estimates a padded domain, and `geo-armature` generates
the mesh directly. `:method :nets` uses the lighter surface-net method.
Nodes do not have to be a tree; loops and disconnected pieces are possible.

## Profile-changing sweeps

`geo-flex-sweep` adds a freely programmable cross-section to a smooth
3D path. Supply SECTION(u, angle) returning local cross-section X,Y as
two values. Frames follow the tangent via transported normals. Adjust
width and thickness independently, change section profile along the
length, optionally add twist. Capped ends need nonzero, convex,
non-overlapping planar sections.

```lisp
(forge :curved-horn
  (flex-sweep
    (path-through (list (v3 0 0 0) (v3 0.15 0.4 0.02)
                        (v3 0.4 0.8 0.1) (v3 0.2 1.2 0.2)))
    (lambda (u a)
      (values (* (- 0.23 (* 0.2 u)) (cos a))
              (* (- 0.15 (* 0.125 u)) (sin a))))
    :steps 38 :segments 36 :twist (lambda (u) (* u 0.4))))
```

## Continuous skeletal mesh binding

`mesh-bind-skin mesh bones` computes smooth weights from distances to
bone segments. Each vertex stores up to four unboxed uint16 bone indices
and four single-float weights, normalized to one. Optional influences,
falloff, softness control blending. Bind once; `mesh-pose-skin` creates
a posed version, preserving the mesh UVs, colors and triangle indices.

```lisp
(let* ((rest (geo-box 1 2 1 :segments 8))
       (bones (list (list (v3 0 -1 0) (v3 0 0 0))
                    (list (v3 0 0 0) (v3 0 1 0))))
       (binding (mesh-bind-skin rest bones :influences 2 :falloff 3.0)))
  (mesh-pose-skin rest binding
    (list (mat4-identity) (mat4-rotation-z 0.3))))
```

The matrices must be bind-space-to-posed-space transforms, typically
global bone pose times inverse global bind matrix. Each transforms the
position and its inverse transpose transforms normals; weights blend
both. This is CPU linear-blend skinning, not a complete IK system or
GPU skeletal shader. Strong bends may collapse volume, so use sensible
poses and adjust the binding when needed.

## Tanuki integration

- Hares have one continuous sculpted body, head, cheeks, paws and tail; separate soft
  sweeps for ears and existing hop animation.
- Birds have a continuous torso and head, fused feather-wing meshes and five
  baked skinned bend poses per side. The existing wing joints still
  flap continuously; the tips now change shape, not just angle.
- Stylized human head geometry includes a jaw, chin, recessed orbit,
  nose and ears as one surface. Human hands have connected palm,
  four tapered fingers, thumb and wrist.
- Village gardens use connected branched ornamental trees with curved
  leaf shapes. All assets are generated at load time and shared by
  instances, preserving the existing engine/render split.

Explore models and meshes in Extras → Model Workshop. Mesh topology
inspection and portable OBJ export remain available, including for a
baked posed mesh. The previous game mechanics and save format are
unchanged.

### Distance-based mesh detail

Five costly animal/human meshes are also regenerated at a lower sampling
resolution. `mesh-lod-key` selects from sorted (minimum-distance mesh-key)
pairs; Tanuki applies it only to entity rendering batches at 10–12 world
units from the player. The model API and Workshop retain high-resolution
assets. Shared low-resolution geometry cuts roughly 70–73% of triangles
for those parts with no change to part placement, collision, or saves.
This is discrete LOD (no morphing/hysteresis yet).
