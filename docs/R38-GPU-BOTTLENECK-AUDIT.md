# Tanuki 0.110 R38: whole-engine performance audit
## Evidence from the Moto G24
The 0.109 screenshot shows 4 FPS, SIM 3 ms, BUILD 38 ms, SUB 9 ms, GPU 249 ms, SWAP 259 ms, scene resolution 88%. A separate picture-in-picture video is visible; repeat with it closed for a controlled device benchmark. GPU timer and swap waiting overlap, so adding them together gives an invalid frame cost. GPU execution dominates; 30 FPS requires a total frame budget of about 33.3 ms. No physical Moto G24 was available in this test environment.

## Investigation and changes
| Area | Finding | Change / disposition |
|---|---|---|
| Geometry submission | Subpixel triangles and repeated vertex processing in rigid parts and scenery | Cache visual-only, attribute-aware spatial cluster LOD; transform-aware conservative projected cell-diagonal threshold at 3 px. Keep source mesh and collision unchanged. Material, art, optics, normal/color groups remain separate. Exact indexed originals retained at close range or high profiles. |
| GPU shading | Generic shader had terrain, material, water, effect, and discard branches even in opaque object draws | Compile distinct canonical opaque and outline shader variants, freeze impossible branches, eliminate discard from opaque shader to enable early depth rejection. Keep legacy mapped/effect/desktop paths. Draw all solids first, then outlines. |
| Sky and shadow | Fullscreen sky was shaded before objects; shadow refresh was induced by whole-batch prop changes | Draw sky at far depth after opaque/ink; depth rejects covered pixels. Reduce mobile economical sunlight map from 512 to 256 and retain existing contact shadows. Static cache excludes movable objects so their physics cannot invalidate the entire static prop and shadow batch every tick. |
| Memory bandwidth | 52-byte interleaved vertices, >8 MB transient upload per frame | Optional GLES3 compact vertex ABI: exact 32-bit positions, SNORM8 normals, half-float HDR RGBA, exact packed material/optics/art. 36 bytes (31% less per vertex); full-format fallback if unavailable or allocation fails. Same CPU geometry/physics. |
| Model math | Sweeps retained every cross section in heap storage and recomputed cap normals | Two rotating 65-vertex rows plus first cap; precompute cap normals once; preserve triangles and paint callback sequencing. |
| Terrain | Existing reference terrain uses cached grid nodes, exact indexed tiles and analytically differentiated texture noise | Retain source heights and visual quality. Tried alternative procedural LUT/vertex-light forward shader; did not beat canonical in controlled software test, disabled by default. |
| World, civilization, economy, AI, magic, collision | Screenshot SIM ~3 ms; spatial building grid, bounded fixed-step catch-up, squared-distance collision reject, retained actor LOD and native kernels already present | Do not change mechanics or reduce simulation fidelity to solve a GPU bottleneck. Next priorities if SIM rises: profile dense settlements, broadphase and query batches; use squared-distance comparisons for render-only filters and substep hotspots when measured. |
| Animation / VFX | CPU stream remains substantial: named folk, wild actors, hero and world-detail meshes | Existing rigid instances retained; next target animated deformation/parts, precompiled vertex buffers with shader pose matrices, cached dynamic world objects with independently changing transforms. Avoid blind rewriting or deleting effects. |
| UI | Upload was already cached and only about 60 KB in the benchmark | Preserve original native-resolution HUD. Add meter counters for triangle/draw/upload/LOD/shadow behavior. |
| Internal compilers | C fallback and ARM64/x86-64 emitted machine-code objects supported | Rebuild direct LLVM ARM64 and x86-64 kernels; retain exact f32 math and C fallbacks (no global fast-math). |

## Matched benchmark
Both 0.109 baseline and 0.110 were run sequentially in the same Linux software-rendered GLES environment, source seed 0 (The Hollow), 1600x720 output, 87.5% 3D resolution, 45 measured frames after 3 warm-ups. Same game start and settings, not a phone emulator or physical GPU. GPU queries include driver work; timings and final-frame counts vary with shadow cache refresh.

| Metric | 0.109 | 0.110 |
|---|---:|---:|
| FPS | 10.41 | 14.27 |
| CPU scene build, ms | 11.41 | 5.02 |
| Render/submit wall time, ms | 92.79 | 66.88 |
| Finish/swap wall time, ms | 3.27 | 3.19 |
| Latest GPU elapsed query, ms | 77.17 | 59.38 |
| Scene upload bytes, last frame | 8,660,576 | 6,281,888 |
| Static indexed occurrences | 657,429 | 613,008 |
| Rigid instance expanded vertex occurrences | 157,800 | 124,008 |
| Shadow cache reuse count | 0 | 39 |
| Draws / triangles, last frame including refresh | 140 / 547,368 | 140 / 512,673 |
| LOD triangle reduction, before multipass | N/A | 23,431 |

37.1% more software-rendered FPS, 56.0% less CPU construction time, 27.5% less upload volume. These are controlled proxy measurements, not claimed Moto G24 FPS. The frame capture maintains the same reference terrain, art, models and HUD. The test build uses a separate Android package identity to preserve the installed 0.109 and its saves; new saves are separate. Do not uninstall existing game for this preview.

## Diagnostic controls
- `LEAF_NO_LOD=1` retains full source geometry in mobile profiles.
- `LEAF_FULL_VERTEX=1` retains original 52-byte GPU vertex format.
- `LEAF_LEGACY_INK=1` uses legacy per-object order.
- `LEAF_EARLY_SKY=1` restores early sky.
- `LEAF_EXPERIMENTAL_FORWARD=1` enables rejected terrain-only shader for research, not default.
- `LEAF_WORLD_PROFILE=1` logs world CPU build phases. `TANUKI_BENCH_RESOLUTION_TIER=1` fixes scene scale for controlled desktop benchmark.

## Primary research and industry guidance
- [Arm Mali tile-based rendering architecture](https://developer.arm.com/community/arm-community-blogs/b/mobile-graphics-and-gaming-blog/posts/the-mali-gpu-an-abstract-machine-part-2---tile-based-rendering): depth rejection, bandwidth and tile pass considerations.
- [Arm Mali Bifrost shader core architecture](https://developer.arm.com/community/arm-community-blogs/b/mobile-graphics-and-gaming-blog/posts/the-mali-gpu-an-abstract-machine-part-4---the-bifrost-shader-core): shader and register/bandwidth tradeoffs.
- [Arm Mali Bifrost performance counters](https://developer.arm.com/community/arm-community-blogs/b/mobile-graphics-and-gaming-blog/posts/mali-bifrost-family-performance-counters): microtriangle, shader and varying bottleneck diagnosis.
- [Arm performance studio guidance](https://developer.arm.com/community/arm-community-blogs/b/mobile-graphics-and-gaming-blog/posts/finding-and-fixing-hidden-performance-problems-in-mobile-games-with-arm-performance-studio): profile hidden pressure before changing quality.
- [Lindstrom, Out-of-Core Simplification of Large Polygonal Models](https://www.cs.princeton.edu/courses/archive/spring2001/cs598b/papers/lindstrom00.pdf): inspiration for spatial clustering. Leaf implementation is conservative, attribute-aware centroid clustering, not a reproduction of the paper's quadric method.
- [Garland and Shaffer, A Multiphase Approach to Efficient Surface Simplification](https://mgarland.org/files/papers/multiphase.pdf): motivate precompiled visual LOD and avoiding per-frame topology changes.
- [Pajarola and DeCoro, Efficient traversal of view-dependent LOD meshes](https://doi.org/10.1109/TVCG.2004.1272735): screen-dependent detail selection.

## Remaining hardware validation
On the Moto G24, close picture-in-picture/recording, start The Hollow with matching settings, wait for loading and capture the two meter rows after 20 seconds. Record stationary and moving FPS, GPU, SWAP, triangles, draw count and shadow refresh state. If GPU remains >33 ms, use ARM hardware counters or Android GPU Inspector on a connected device to isolate tiler vs shading and bandwidth, then measure shadow quality, opaque material and particle budgets separately. Do not assume software FPS predicts device FPS.
