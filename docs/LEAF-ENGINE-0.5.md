# Leaf 0.5 — spatial architecture and profiling

Original Common Lisp code inspired by the following professional engine patterns:
- [Unreal World Partition](https://dev.epicgames.com/documentation/en-us/unreal-engine/level-streaming-in-unreal-engine): select local cells from a large world.
- [Godot visibility ranges](https://docs.godotengine.org/en/stable/tutorials/3d/visibility_ranges.html): independent coarse scene selection and geometric detail levels.
- [Jolt Physics broad phase](https://jrouwe.github.io/JoltPhysicsDocs/5.5.0/): bound checks before detailed collision work.
- [Unity LOD Group](https://docs.unity3d.com/es/current/Manual/class-LODGroup.html): screen-relative sizes rather than distance alone.

No new dependencies. The existing immutable frame protocol, procedural asset
library and split renderer are unchanged.

## Spatial grid

```lisp
(let ((grid (leaf:make-spatial-grid
             (list (leaf:make-spatial-entry :min-x -5 :min-z -3
                     :max-x 7 :max-z 3 :payload :bridge :layer 1)
                   (leaf:make-spatial-entry :min-x 10 :min-z 4
                     :max-x 12 :max-z 9 :payload :hut :layer 2))
             :cell-size 8f0)))
  (leaf:spatial-grid-query grid -8 -6 8 6 :mask 1))
```

Query returns payloads, plus the number of unique entries examined as its second
value. AABB overlaps are exact in XZ, inclusive at edges, sorted in source order.
Large objects that would fill more than 64 cells are handled in a spill list;
large queries fall back to an exact linear scan. Layer filtering uses a 32-bit
mask. `spatial-grid-circle-query` is a conservative bounding-square query;
the caller performs radial/shape-specific tests. Entries are immutable by
convention. This is a planar spatial partition, not a 3D physics BVH.

### Tanuki integration
- Game scenery still uses cached 24-unit tiles and distance-matched mesh variants.
  A shared partition finds nearby cells without scanning the entire tile list.
  Exact distance to the tile edge still determines the final selection.
- Packed static circle colliders keep the same API and memory layout. Large
  immutable arrays get weakly cached indices. Continuous swept collision,
  depenetration, projectile wall hits, travelling fields, and enemy navigation
  now use the same broadphase. Narrow-phase collision mathematics and ordering
  are unchanged. Depenetration requeries after every push to catch an obstacle
  reached by the push. Small sets remain simple local loops.
- Closed ruin gates reuse packed arrays instead of rebuilding them on every
  query. Unlocking changes the selected array, so the gate vanishes immediately.
- No quest, NPC, physics body, or simulation state is removed by render selection.
  Assets are still generated in memory; asynchronous disk streaming is not added.

## Screen-space LOD selection
`screen-relative-size` estimates vertical screen coverage of a model from
diameter, view depth and vertical field of view, conservatively handling near
objects. `select-screen-lod` maps coverage to a descending list of dotted
pairs (threshold . mesh-key), ending at zero; pass previous index and a
hysteresis fraction to reduce rapid switching. These reusable functions are
available to new game systems; Tanuki's current tile detail policy is retained.

## Renderer instrumentation
`leaf-gl:renderer-stats` includes submitted scene/shadow triangle counts,
opaque batches culled, resident meshes and batches, instance uploads, and
CPU submissions by visibility, residency, shadow, scene, post and UI phase.
The timings are CPU wall-clock command submission measurements, not GPU timer
queries, and no synchronous GPU fence has been added to the render loop.
The optional FPS meter displays triangles, culled batches and CPU submit time.
The headless gameplay capture additionally overlays actual local collider and
triangle counts; it records at fixed 30 Hz, not a real-time FPS benchmark.

## Tests
- `sbcl --script bin/test-engine.lisp` verifies accelerated and brute-force
  overlap consistency, layer masks, duplicate suppression, negative coordinates,
  large entries, exact old collision results, and screen-LOD hysteresis.
- `sbcl --script bin/spatial-check.lisp` checks 14,400 sample bounds; the local
  test query examines 9 entries and returns the same 9 overlaps, then checks real
  OpenGL culling and profile counters.
- Tanuki `bin/spatial-playthrough.lisp fast` uses actual sandbox controls;
  supply a raw RGB path for the 1280x720 capture.
