# Leaf performance update

## What was slow?

The previous Moon Arena video used sparse gameplay samples and a 12 fps
encode. That alone can make motion look choppy. The game also had a genuine
rendering bottleneck: instanced decoration used its highest-detail mesh
even for distant trees, rocks and grass, and every candidate batch was
submitted to both the camera and the shadow pass.

## In-game controls

From **Settings → Graphics** choose:
- **Balanced (default)** — 90% 3D render scale, single-sample scene,
  1024px shadow map and distance-based scenery. Full-size antialiased UI.
- **Performance** — 70% 3D render scale, single-sample scene, less
  distant scenery detail and one fewer far bloom blur pass. Full-size UI.
- **Quality** — 100% scene scale, 4x MSAA, 2048px shadows and detailed
  scenery over a longer range. Full-size antialiased UI.

The **Frame-rate meter** shows measured window presentation FPS and mean
milliseconds per frame (averaged over half a second). This is not the
recording FPS or an estimate of your GPU. Weather is still independently
configurable. Settings persist locally; campaign saves are unchanged.

## Engine changes

- `tanuki/flora.lisp`: 24-unit static tiles and prebuilt medium/far meshes
  generated from the same trunk, crown, boulder, pine and foliage recipes.
  All variants share packed transforms and materials; no rebuild per frame.
  Only very distant small grass/reed geometry is omitted; colliders and
  generated placements are unaffected.
- `tanuki/terrain.lisp`: draw the heightfield as exact indexed tiles.
  Boundary vertices and normals are copied from the original mesh, so
  terrain collision, the minimap, and the terrain silhouette are unchanged.
- `leaf-gl/visibility.lisp`: conservative bounding boxes and six-plane
  frustum checks. The camera and light get separate visibility lists;
  out-of-camera shadow casters still cast shadows when inside the light view.
  Bounds are lazily cached with weak keys for immutable meshes/batches.
- `leaf-gl/renderer.lisp`, `gpu.lisp`: upload only geometry needed by
  either visible pass; cache shader uniform locations per GL renderer;
  use actual single-sample renderbuffer storage when requested; resize
  3D targets separately from the native-resolution UI.
- `tanuki/world.lisp`, `view.lisp`, `step.lisp`: scoped query memoization
  against the persistent entity map, single-pass entity grouping, caching
  static stock architectural parts, and ground queries only where lights
  or combat effects need them. The simulation and save structures remain pure.
- `leaf-gl/font.lisp`: build UI vertices directly and use adaptive vector
  circle tessellation rather than 80 vertices for every tiny map marker.
  The map remains native-resolution, gradient/vector, antialiased.
- `leaf/loop.lisp`, `leaf-gl/shell.lisp`: keep the 60Hz simulation, but
  allow up to a quarter-second of fixed-step catch-up after a moderate
  render stall. The accumulator remains bounded; no variable physics step.

## Measuring

Run `sbcl --script bin/performance-bench.lisp` in a configured project
(CFFI, EGL and OpenGL needed). It uses the default 384-cell world and an
actual arena state, measures the simulation, view and synchronized render
at 960x540, excluding three warm-up frames. Averages on this machine's
software renderer are comparative, not a promise of on-device FPS.
`bin/performance-tests.lisp` checks tile seams, generated LOD meshes,
independent camera/light culling, live graphics changes and GL errors.

The 30 fps gameplay clip uses two actual 60Hz simulation ticks per export
frame, without frame interpolation or artificial repeated snapshots.
Since the native renderer is software-only here, the video is rendered
offline at that sampling cadence and does not claim real-time 30 fps.

See `performance-results.txt` for the measured results and regression suite.
