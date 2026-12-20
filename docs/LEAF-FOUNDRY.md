# Leaf Foundry: procedural 3D modelling

Leaf remains a pure Common Lisp engine; Leaf-GL remains a separate rendering
backend consuming ordinary frame packets. The new geometry functions work
without OpenGL, and all output is compatible with existing materials, UVs,
instance batches, animation parts and the FORGE DSL.

## Solid profiles

```lisp
(in-package :leaf)
(forge :window
  (extrude-holes (shape-arch 9.6 8.3 :segments 40)
                 (list (shape-arch 6.4 7.1 :bottom 0.18 :segments 40))
                 0.72))
```

`geo-extrude-holes` tessellates a solid with genuine interior openings,
including front/back caps and sidewalls. The contours may be concave,
but must be simple; holes must be strictly interior and disjoint (no
touching, crossing or nested holes). A hole closed at the bottom makes
a solid threshold. Use existing transforms and mesh composition for more
complex assemblies. This is not a general arbitrary-mesh boolean solver.

## Curved surfaces

```lisp
(let ((grid (loop for j below 4 collect
                  (loop for i below 4 collect
                    (list (- i 1.5) (* 0.25 (sin (* j 0.8))) j)))))
  (geo-bezier-shell grid 0.08 :u-steps 12 :v-steps 16))
```

A 4×4 grid of XYZ points defines a bicubic Bézier surface in two parameters.
Use `bezier-patch-point` to sample it, `geo-bezier-patch` for an open
surface or `geo-bezier-shell` for a closed, offset shell with capped rim.
Avoid folded grids and thicknesses larger than the local curvature radius.

## Topology and mesh refinement

```lisp
(forge :smooth-stone
  (icosahedron 1.0 :detail 0)
  (loop-subdivide :iterations 2 :crease +pi+))
(mesh-topology (geo-box 1 1 1))
(mesh-crease-normals (geo-box 1 1 1) :angle (/ +pi+ 4))
```

- `mesh-topology`: epsilon-position welding (default 1e-5 model units) for inspection, face and edge
  counts, disconnected components, Euler characteristic, signed volume,
  open/nonmanifold/inconsistent edges, duplicate and degenerate triangles.
- `mesh-clean`: removes duplicate/degenerate faces and unnecessary vertices.
- `mesh-weld`: canonicalizes near-coincident vertex positions while
  preserving UV, color and normal seams.
- `mesh-crease-normals`: calculates area-weighted normals within a chosen angle.
- `mesh-loop-subdivide`: smooths vertices and subdivides triangles, preserving
  hard creases and open boundaries. UVs and colors interpolate independently.
  Each iteration quadruples the triangle count; capped at four iterations.
- `mesh-write-obj`: writes portable geometry, normals and UVs to an output stream.

```lisp
(with-open-file (out "stone.obj" :direction :output :if-exists :supersede)
  (mesh-write-obj (geo-icosahedron 1 :detail 2) out))
```

OBJ export does not include materials or skeletons and is not an importer.
Topology analysis is edge-based; a watertight report does not guarantee
non-self-intersection or absence of overlapping disconnected components.

## Tanuki integration

Petalbrook and the other villages now use open arch gates, carved hall
lattices, star crests, pierced lantern cages, real curved lotus petal shells
and smooth stone bases. All seven new registered meshes pass the topology
diagnostic with no open, nonmanifold or inconsistently oriented edges.
In Extras → Model Workshop, choose Meshes, select a foundry mesh, then
choose Measure → Mesh topology to inspect its diagnostics.

The new modules are `leaf/topology.lisp` and `leaf/foundry.lisp`.
Asset recipes are in `tanuki/sculpts.lisp`; world placements are in
`tanuki/frontier.lisp`. No game save format changes.
