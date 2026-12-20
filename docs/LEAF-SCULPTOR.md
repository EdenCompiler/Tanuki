# Leaf Sculptor: detailed geometry directly from Lisp

Sculptor extends Foundry, not replaces it. The renderer still takes standard
indexed Leaf meshes (positions, normals, UVs, vertex colors). All new
functions live in the renderer-independent core `leaf/detail.lisp`.
They can be used directly or as FORGE generators/modifiers. Model recipes
are evaluated once and shared between instances; no per-frame modelling.

## 1. Real carving, stamping and embossing

A relief field is a pure function `(x y) -> depth` in model units. Stroke
width is the radius of the smooth falloff; signed height supports raised
or recessed strokes. Disc stamps, custom formulas, and fields blended by
sum, maximum or minimum can generate a complete decorative design.

```lisp
(let ((design (relief-combine
                (list (relief-stroke '((-0.6 -0.4) (0 0.6) (0.6 -0.4))
                                     0.07 0.12)
                      (relief-disc 0 0 0.16 -0.06))
                :mode :sum)))
  (forge :engraved-shield
    (relief-medallion 1.0 0.2 design :segments 96 :rings 36)
    (paint (paint-gradient :z -0.02 0.12
                           (rgb 0.2 0.3 0.35) (rgb 1.0 0.8 0.35)))))
```

Use `geo-relief-panel width height thickness field` for rectangular panels,
or `geo-relief-medallion radius thickness field` for circular forms.
The front follows the depth field, with continuous area-weighted normals,
a real closed sidewall and a flat back. The back uses a lightweight convex
fan instead of duplicating the dense front grid. Negative depths are
clamped to preserve at least 2% of the base thickness. Both generators
support configurable sampling density and emit UVs.

Use relief across a curved object by applying a continuous deformer after
generation; the geometry's normals follow the deformation. The new
cottage and clay roofs demonstrate this: individual courses and shallow
ribs are genuine geometry, not merely a color texture.

## 2. Interpolated shape sections

`geo-morph-loft` interpolates corresponding vertices of differently shaped
cross-sections with Catmull-Rom splines. The result is a cohesive connected
skin rather than just a succession of hard-edged rings. Use the FORGE
generator `(morph-loft rings :samples 5 :caps t)`.

```lisp
(let ((rings (loop for z in '(0.0 0.2 0.8 1.1)
                   for r in '(0.12 0.45 0.3 0.07)
                   collect (loft-section (shape-circle r :segments 36)
                                        (mat4-translation (v3 0 0 z))))))
  (forge :ornate-finial (morph-loft rings :samples 8)
    (turn (- (/ +pi+ 2)) 0 0)))
```

Cross-sections must have matching point counts and consistent ordering.
End caps should be convex and planar. Excessive spline overshoot or
overlapping sections can yield self-intersections; tune profile positions.

## 3. Cubic deformation cages

`mesh-lattice` applies a 4×4×4 cubic Bernstein deformation to an arbitrary
mesh. Supply a function taking integer lattice coordinates i,j,k and
returning a V3 offset (in model units). Bounding-box coordinates interpolate
the offsets smoothly. The same position is mapped consistently across UV
and hard-edge duplicates; normals follow the deformation Jacobian.

```lisp
(forge :shaped-body (icosahedron 1 :detail 3)
  (lattice (lambda (i j k)
             (declare (ignore k))
             (v3 (* 0.12 (- i 1.5) (/ j 3.0)) 0 0))))
```

For higher-quality character shaping, start with adequate tessellation.
Use moderate offsets to avoid folds and inversion.

## 4. Radial surface ornament

`mesh-radial-relief` scales a Y-axis model's radial distance by a periodic
function of angle and height. It is useful for flutes, stylized plant
stems, decorative columns, horns and ceramic ribs.

```lisp
(forge :fluted-column
  (cylinder 0.5 0.5 2.0 :segments 96 :rings 12)
  (radial-relief (lambda (a y)
                   (* (cos (* 12 a)) (sin (* +pi+ (/ y 2.0)))))
                 :amount 0.12)
  (clean))
```

A periodic field avoids a discontinuity at the angular seam. Use adequate
segments for small angular features. The radial multiplier must stay
positive; the implementation clamps it away from zero.

## 5. Seam-safe displacement

`mesh-surface-displace mesh field amount` uses welded geometric positions
and area-weighted normals to move all rendering vertices at a position
together. Unlike displacing each vertex by its individual shading normal,
this does not pull UV or normal seams apart. Crease-aware normals are
recalculated after displacement.

```lisp
(forge :engraved-stone (icosahedron 1 :detail 2)
  (loop-subdivide :iterations 1 :crease +pi+)
  (surface-displace (lambda (x y z)
                      (sin (+ (* 8 x) (* 4 y) (* 5 z))))
                    0.025 :crease +pi+))
```

It is not an adaptive remesher: subdivide sufficiently before fine
displacement. Keep displacement smaller than local feature size.
The previous Foundry tools remain available for topology diagnostics,
cleanup, subdivision, multi-hole extrusion and OBJ export.

## 6. Game examples

- `:sculptor-moon-relief` — crescent and stars raised above a colored plaque,
  with a beaded border and scrolling clouds.
- `:sculptor-vine-panel` — carved stems, leaves, buds and border on the gate.
- `:sculptor-lantern-cap` — curved fluted tile canopy.
- `:sculptor-finial` — interpolated lobed ornament, used on lanterns and cottages.
- `:sculptor-stone-base` — shaped, seam-safe subtle stone relief.
- `:cottage-roof`, `:sculptor-tiled-roof` — closed curved roofing with actual
  thatch or ceramic tile courses.

All examples are generated by Lisp, registered as ordinary shared meshes,
and used in the world. In Extras → Model Workshop → Meshes, inspect the
new names and switch Measure to Mesh topology. No save format changes.

`bin/sculptor-capture.lisp` records the Model Workshop and a village visit
using the native OpenGL renderer. Engine-only examples and tests are
included in the standalone archive.
