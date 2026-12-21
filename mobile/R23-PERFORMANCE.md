# R23: cell residency and less scene reconstruction

R22 is the first build Bruno confirmed allowed prolonged exploration on his
phone. His R22 screenshot shows 20 FPS, CPU total 76 ms, parallel simulation
32 ms, scene preparation 44 ms, drawing 23 ms, submission 17 ms, p90 157 ms.
The next target is scene preparation and long stalls, not lower resolution.

- Read all cold meshes and instance arrays for a visible cell set from one
  lazily opened packet stream; warm frames never open the packet. The 180-frame
  matched route needed 9 file opens rather than 214 independent mesh/array opens.
  The original 900-frame route needed 54 rather than 409 opens.
- Retain the exact selected cell/LOD batch list and the generated/civic-filtered
  static scene while the signature, terrain, land scars and road plan are
  unchanged. No distance thresholds or collision geometry changed. On the
  matched short route, 165 scene visibility evaluations reused the list.
- Stock model functions that don't inspect presentation-only props no longer
  create and populate a disposable entity record. A 363-model/2,189-part
  comparison matched the R22 output exactly, including mod guard behavior.
- Reuse each limb's exact terrain cell and road/ruin candidate result instead
  of querying the same footprint again for the support plane. 294 support
  depths matched R22 exactly, and 3,750 terrain/road samples remain exact.
- Expanded developer diagnostics show frontier, camera, combined land and
  frame-policy, entities, player, HUD, submission and p90 presentation time.

## Benchmarks

Two-core, 3 GiB address-space native ECL / Mesa GLES at 1600x720. Matched
180-frame route: median presentation interval 71.78 vs 75.04 ms, p90 100.47
vs 107.39 ms. Three screenshots (frames 25, 60, 120) were pixel-identical
to R22. Isolated median scenery preparation 0.079 vs 0.396 ms in comparable
R23 scene tests. Overall frame preparation and driver timings vary by route.

Experiments *not shipped*: a shader short-circuit variant produced exactly
the same pixels but was slower on Mesa; distant coarse actor collision and
sharded update scheduling passed actor deadlines but did not improve the
full 900-frame CPU route. The shipping simulation cadence is unchanged.

These are host measurements, not new physical ARM phone FPS. The user-confirmed
working R22 is still the latest real-device result; sustained 30 FPS is open.
