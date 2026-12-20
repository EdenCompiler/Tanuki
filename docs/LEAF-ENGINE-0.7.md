# Leaf 0.7 — Illustration Studio

Leaf's pure Lisp modelling and graphics APIs gain code-generated stylized
materials and a reusable volume-based roof DSL. Neither asset downloads nor
bitmap image files are needed.

## New APIs
- `field-brush-wash`: banded pigment pools and elongated brush marks.
- `field-plaster-pigment`: limewash and fine stone flecks.
- `field-wood-planks`: seeded plank tones, wavy grain and recessed join masks.
- `field-roof-shingles`: staggered curved shingle courses. Row count is even
  so the texture repeats seamlessly.
- `tex-illustrated`: art-directed three-stop pigment ramp.
- `geo-profile-roof`: closed extruded gable, gambrel, monitor, shed, swept or
  barrel roof. Front/back closures are part of the mesh.
- `geo-pavilion-roof`: closed bell, cap and curled lotus pavilion roof.

Example:

```lisp
(let* ((paint (texture-colour :cedar 256
               (tex-illustrated (field-wood-planks :boards 6 :seed 33))))
       (skin (make-surface :name :cedar :style :illustration
               :albedo-map paint :map-scale .45f0
               :map-projection :triplanar :map-strength .92f0))
       (roof (geo-profile-roof 6f0 8f0 2f0 :gambrel :key :barn-roof)))
  (values skin roof))
```

The shader now offers object-space, meter-scaled triplanar albedo projection,
blended by local face normal. This prevents texture stretching on long walls
and wide roofs without requiring hand-authored UVs. Existing UV materials
remain compatible; normal maps still use their UV tangent frame. Mipmap
filtering attenuates distant strokes and texture detail without requiring
new geometry per building. The illustration lighting is more chromatic and
brighter at the key, while preserving warm highlights and cool shadow bands.

Game camera and terrain presentation corrections remain in the Tanuki layer.
The engine itself does not depend on the game.
