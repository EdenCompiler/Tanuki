# Leaf Light — low-end hardware release

The demo keeps its full terrain, all 29 objectives, the original physics,
60 Hz simulation, NPC behavior, World Script and all boss phases.
Performance settings affect the rendering description and GPU, never the
authoritative world or combat rules.

## How to use it

Choose **Settings → Graphics → Graphics quality → Low-end**.
New installations start on **Performance**, with Balanced and Quality
available for stronger cards. Settings continue to persist normally.
Low-end reduces scene size independently of the HUD; the map and text
remain at the actual window resolution. It uses a lighter native UI
target, so vector-edge antialiasing is less elaborate than other presets.

For machines with weak integrated graphics:

```sh
sbcl --script run.lisp --low-end
```

The packaged executable also accepts `--low-end`, which starts at
960×540, with Low-end selected for that session. The Graphics screen
allows moving between presets live. Enable the frame-rate meter to
measure the actual playable frame rate; turn off weather if necessary.
A supported OpenGL 3.3 driver remains necessary. This release does not
claim a verified minimum GPU or guaranteed FPS on untested hardware.

| Preset | 3D scale | Shadow map | Scene samples | UI resolution |
| --- | --- | --- | --- | --- |
| Low-end | 62%, capped at 960×540 internal | 512 | 1 | native, 1 sample |
| Performance (default) | 70% | 768 | 1 | native, 4 samples |
| Balanced | 90% | 1024 | 1 | native, 4 samples |
| Quality | 100% | 2048 | 4 | native, 4 samples |

Low-end uses lower noise octave counts, simplified materials, fewer
nearest point lights and a single depth-shadow lookup. Performance uses
four shadow taps rather than nine. The original pigments, facial markings,
cel shading, and visual gameplay cues remain. Low-end trades distant
ornamental relief detail, vegetation density and extra bloom passes for
frame time. It does not use a pixelated UI or change the collision meshes.

## Engineering changes

- **Character/detail geometry:** lazily generated low-vertex stock LODs
  from the same SDFs, lathe curves, relief field and paint recipes.
  Poko's open/closed/half/blinking face variants retain their actual
  markings and animation; the head drops from 73,196 to 18,936 triangles.
  Body, paws, tail, ears, primitives, carved architecture, lanterns and
  lotus details are reduced, without replacing them by unrelated boxes.
  Mod-provided replacement meshes are not substituted.
- **Terrain:** low-end and Performance select coarser interiors for
  distant tiles. Every boundary vertex (including its normal, UV and
  color) is copied exactly from the source, so transitions are
  crack-free. Near terrain retains exact original triangles; collision
  always uses the original height function.
- **Scenery:** tighter tile distances and earlier small-vegetation LOD.
  Nearby landmarks/enemies remain visible. The mist masks distant LOD
  changes; the actual generated objects and colliders still exist.
- **Draw-call reduction:** visible static tile groups with identical
  mesh, surface and outline are coalesced after camera or light-frustum
  culling. The two passes have independent groups. Groups reuse packed
  instance vectors while their exact visible-batch list is unchanged.
- **Render targets:** a single-sample HDR scene is rendered to its
  sampled texture directly, instead of blitting it to a redundant
  second target. Low-end uses a small quarter-resolution bloom and
  skips the far blur chain. All profiles preserve HDR color and
  native 2D compositing.
- **GPU residency:** offscreen tile VAOs/instance buffers are evicted
  after a grace period or when the cache exceeds its soft budget.
  Current-frame resources never get evicted, and shared meshes are
  released only when no resident VAO uses them. Revisited objects
  upload again correctly. Identical instance vectors are not reuploaded.
- **Particles:** only indefinite decorative ambient particle streams
  are distance/count thinned. Timed hit effects, warning geometry,
  program effects, and enemy AI remain intact.
- Fixed a pre-existing symbol collision: the UI's color mixing helper
  no longer redefines the engine's geometry paint combinator.

## Verification

`bin/performance-bench.lisp` measures synchronized rendering time in
identical real game states at 960×540. `bin/performance-tests.lisp`
checks seams, LODs, independent culling, live preset switching, native
UI, direct single-sample targets, GPU eviction and re-upload.

The development machine exposes a software OpenGL renderer (llvmpipe),
not a physical integrated GPU; the measurements are comparative.
The gameplay capture renders every simulated frame at 30 fps offline,
not by claiming the software renderer itself achieved that rate.

See `low-end-results.txt` for measurements and verification.
