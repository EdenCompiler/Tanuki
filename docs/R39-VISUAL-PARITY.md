# R39 visual parity — C preview 0.158

This pass ports original authored Lisp assets and visual rules into the native C
runtime, rather than replacing them with visually similar generic primitives.

| Area | Reference comparison |
| --- | --- |
| Architecture | 3,703 matched parts; 36 building forms and 54 civic/environment variants |
| Wildlife | Six authored species; 1,596 matched transforms and pigments; 72 pose frames |
| Bestiary | Seven authored rigs; 1,227 matched mesh keys, matrices and pigments; 63 poses |
| Players | 13 source poses, 41 channels; 40 consecutive contact/IK frames; 28 equipped mesh frames |
| Materials | 11 original baked RGB maps; 622,592 texels, atlas seams and repeat checks |
| Effects | 72 source painter cases, 24 weather cases, 129 matched emitter descriptors |
| Atmosphere | Existing 170 reference scenarios retained |

The renderer uses one shared paint atlas, retains instancing, streamed scenery
budgets, cached shadows and the mobile shader tier. Source point/area effects
are stored as typed events; the C runtime retains its original spell languages.
Save format 67 adds the event tail while retaining compatibility with format 66.

Validation: 155 selected native regression executables passed. The desktop
OpenGL offscreen mobile-profile smoke rendered successfully; this is not a
physical Android performance measurement.

Remaining differences: Redactor-specific geometry, portions of interior
furnishings and ruin masonry, some spell-volume geometry, baked-batch local
material coordinates, and CPU/GPU particle rasterization and postprocessing
pixels. These need further source and image comparisons before claiming exact
visual parity.

## 0.159 — Redactor, furniture, ruins and compositor

- Redactor: six authored mesh streams bit-identical; 7,700 matched parts
  in 105 source poses, plus 864 animation channels in 72 runtime samples.
- Interior: 45 floors with 2,070 source furniture components.
- Ruins: 2,144 static masonry/portal/paving components and 420 dynamic
  gate, altar and secret components in 42 source state combinations.
- Spell volumes: 195 matching transforms, phase, color and opacity across
  36 source painter evaluations; includes fire, water, freeze, fracture,
  steam, healing, wards, rune and ribbon layers.
- Reference compositor: extended the source post effects with exact
  picture-space shock/radial/aberration rules, six-sample chromatic blur,
  flash exposure/tint, original bright threshold and separable near/far
  bloom. On compatible desktop contexts, half-float render targets retain
  source scene-linear emissive values. Mobile keeps its fused fast path.
- Source post effect math compared across 101 time samples. Actual GLES
  validation verifies the four near/far targets, HDR and screen-space
  distortion, independent UI, source colors, particles and mobile fallback.

Residual differences: mobile uses the intentionally economical fused grade
and noise lattice rather than desktop sampling; ribbons and selected spell
shells remain approximations, and static baked batches use world-projected
paint coordinates. The full-frame images are not bit-identical across
renderers and the physical Moto G24 was not tested.
