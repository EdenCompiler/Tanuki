# R27: parallel player geometry and less simulation allocation

The physical target remains 30 FPS on Moto G24 and similar low-end Android
devices. The latest physical measurement provided was R22 approaching 20 FPS
(CPU 76 ms, simulation 32, view 44, draw 23). R27 targets scene preparation
and simulation allocation rather than reducing resolution, visual quality,
world size, animation cadence or gameplay.

## Exact optimizations

- The current immutable entity map retains sorted multi-kind queries.
  Fast kind-cache hits no longer allocate a change hash table; a cold
  lineage query allocates one only if a relevant entity actually changed.
  Callers still receive private list copies. 2,400 native grouped queries
  and 100 wildlife snapshots matched the original ordering and values.
- Build wildlife candidate groups/grid only on ticks that actually need an
  ecological decision. The frozen initial state keeps precisely the old
  candidate order. Registered wildlife kinds use the same sapience filter.
  The actual old/new ecology fixture matched all entities and flags.
- Specialized Y-root affine composition reduces serpent pose matrix work
  and preserves arbitrary local homogeneous columns. 1,000 native root
  transforms matched the original matrix product exactly.
- For a proven non-flat triangle only, derive a conservative maximum
  footprint height from the existing plane, rather than five calls through
  the terrain closure. Preserve the original sampler in flat/road/ruin
  cases and near the flatness boundary. 3,465 test part depths and the
  existing 294 contact comparison matched exactly.

## Adaptive parallel player preparation

A persistent, bounded ECL player-geometry lane can prepare the same full
player mesh/IK/contact results while the scene lane constructs the rest of
the frame. Every result comes from the same authoritative game snapshot.
No duplicate presentations, intermediate approximations or time prediction
are used. No OpenGL calls leave the renderer thread.

The extra lane is considered only for the stock game when the OS affinity
mask exposes at least four CPUs. Calibration warms each of two 120-frame
windows (30 warm-up, 90 samples), compares the median and tail critical
path across simulation, view and presentation, and retains the third lane
only if it improves the actual measured budget without overloading the
simulation. Failure closes the bounded mailbox and falls back to the local
player builder. Mods retain their earlier safe sequential callbacks.

The developer meter displays R27-PAR for the regular two-stage pipeline,
R27-3LANE while the third lane is active, and R27-AOT in sequential native
mode. Synthetic calibration tests select faster critical paths and reject
overloaded simulation; invalid pose jobs return an error rather than
stalling the worker.

## Measured host results

- Four-core constrained CPU pipeline, 360 frames: view median 8.59 → 6.11
  ms (~29%); interval 8.71 → 6.43 ms. Two-core route improved only slightly
  and had worse simulation tail latency, so the extra lane is not used on
  two-core affinity sets.
- Four-core actual software GLES route (180 frames, native 1600×720):
  full scene preparation median 13.65 → 10.86 ms, p90 34.42 → 31.68 ms.
  Presentation median 72.54 → 73.93 ms on software rendering, so actual
  device calibration is essential. Frames 25, 60 and 120 are pixel
  identical with the player lane on/off.
- Forced third lane, 900-frame traversing real GLES stress route:
  77.44717 m movement, 54 packet opens, 775 visible-set hits, readable
  559700-byte asynchronous save and clean worker shutdown. Four-core
  presentation median 57.53 ms, p90 79.76 ms (not a phone FPS result).
- R26 repaired title preview, R25 portable Mods and R24 icon remain included.

Rejected experiments: intermediate movement presentations reduced full
scene update frequency; contact branch-and-bound pruned 84/489 candidate
scans but regressed full CPU tests. Both are excluded. No resolution,
animation detail or content was removed. Physical 30 FPS is not yet verified.

The final two-core fallback route (no third lane) also passed 900 frames
with the same 77.44717 m, 54 opens, 775 hits and drained autosave. Compared
with the two-core R24 native host run, median step 13.43 → 11.84 ms,
view 16.02 → 14.73 ms, presentation interval 60.32 → 59.42 ms. Compared
with R26's two-core run, the interval was 64.02 → 59.42 ms. These are
host-software-rendering comparisons, not physical ARM FPS predictions.
