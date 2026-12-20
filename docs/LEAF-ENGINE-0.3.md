# Leaf 0.3 — atmosphere and graphics
Leaf continues to expose immutable frame descriptions independently of the OpenGL backend. No image assets or new runtime dependencies.

## Atmosphere
Three new optional V4 fields on `make-atmosphere` / `atmosphere-with`:
- `:fog-layer` = altitude of dense fog, exponential falloff (per metre), residual uniform-air fraction, integrated-fog blend. Default `(v4 -2 .075 .35 .65)`. Blend 0 retains endpoint fog. The renderer samples start/middle/end of the view ray with Simpson weights to approximate the height profile; not a volumetric raymarch.
- `:clouds` = coverage, opacity, procedural noise scale, drift speed, default `(v4 .38 .68 .035 .55)`. Set opacity zero for clear sky; cloud deck is projected at a finite world-space height and masks celestial light. Cheap profile-adaptive 2D noise; no texture or additional graphics pass.
- `:water-motion` = wind X/Z, ripple normal amplitude, phase speed. Default `(v4 .8 .45 .65 1)`. Directional waves and Fresnel reflection; near-camera noise detail skipped in Low-end. This is shading only, not displaced or collidable water.
Rain, mist, snow and dust affect these controls in Tanuki's weather system. Restored/desaturated atmospheric pigment remains controlled by Chapter I.

## Lighting
Fixed the directional shadow projection snapping to a fixed world-space point. Smoothly blend near the shadow-map outer edge instead of abruptly cutting off shadows. Existing PCF tap counts and resolution profiles retained. Robust moon basis for a vertical light direction.

## Post effects
`make-postfx` now accepts `:contrast` (neutral 1), `:shadow-tint` and `:highlight-tint` (RGB color multiplier, A mix amount, neutral alpha 0). These act after tone mapping, before UI; no extra full-screen pass. Existing post controls remain compatible.

## Examples
```lisp
(leaf:atmosphere-with (leaf:make-atmosphere)
  :clouds (leaf:v4 .9 .86 .03 1.5)
  :fog-layer (leaf:v4 2 .11 .18 .85)
  :water-motion (leaf:v4 .8 .6 1.4 1.7))
(leaf:make-postfx :contrast 1.08
  :shadow-tint (leaf:v4 .85 .91 1 .3)
  :highlight-tint (leaf:v4 1 .92 .76 .2))
```

Native tests: `sbcl --script bin/graphics-check.lisp` (when launched from Tanuki with ASDF configured); tests use actual EGL/OpenGL frame readback across all four profiles. `bin/graphics-playthrough.lisp` tests public creative controls and can capture live gameplay into raw RGB at 1280×720, 30 Hz. CPU test suites remain independently runnable.
