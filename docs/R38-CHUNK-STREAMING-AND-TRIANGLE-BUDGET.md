# Tanuki C 0.111 — Chunk streaming and visible geometry budget

## Why this build
The Moto G24 validation screenshot of 0.110 showed 7 FPS, SIM 1 ms, BUILD 51 ms, SUB 34 ms, GPU 200 ms, SWAP 99 ms, 88% scene resolution, 445k submitted triangles, 117 draws, 6.1 MB stream, 11k LOD triangles avoided, and a shadow update. Simulation is cheap; control actual geometry, CPU mesh assembly and GPU fragment work. GPU query and swap overlap, and their values must not be added to infer wall clock.

## Streaming architecture
The previous reference terrain renderer retained 160m terrain tiles, while scenery was assembled into a large range batch and invalidated as focus moved. The mobile low-end and Performance profiles now use:
- 80m terrain surface tiles (8 reference cells per side). Nearest 3×3 loads first, outer 5×5 ring progressively loads up to three extra terrain uploads per normal frame. Terrain/water tiles beyond active window are released.
- 24m authored vegetation/scenery chunks, using a direct signed chunk-to-batch directory built from the reference file at initialization. Only requested chunk batches are expanded. Procedural maps without reference scenery use stable coordinate-based 8m generation cells, grouped into 24m chunks.
- Near 3×3 scenery loads first; outer chunks load in nearest-ring order, two per subsequent frame. 36 cache slots and at most 25 active/resident scenery chunks; stale chunks' GPU buffers are freed. Low-end skips the outer ring.
- A separate retained cache for the authored opening, shrine courts and roads. Civic geometry is divided into 24m spatial tiles on mobile. Frustum rejection avoids drawing off-camera scenery.
- Each chunk chooses near/mid/far source geometry and compact attribute-aware geometry. The central ring intentionally retains recognizable high-priority landmarks. Grass is confined to the nearest chunk, object detail is reduced in distant chunks, and decorative geometry can be omitted after the scenery triangle budget is exhausted. This is a visual render budget, not a cap on all game triangles. Performance's target is 45,000 submitted streamed-scenery triangles, Low-end's target is 28,000; the immediate chunk is exempt from omission so a particularly dense near chunk may exceed the soft limit. Important terrain, buildings, characters, VFX, and shadows are accounted separately. Collision, quests, civilization, world state, and saves remain unchanged when visual chunks unload. Compact world placement/height metadata remains resident for physics and simulation; the engine does not deserialize or expand the entire world into GPU geometry.

## Triangle and math workload
- Density-adaptive whole-chunk simplification preserves painted material/art/normal groups; target budgets per chunk are 10k, 4k and 1.8k triangles, not arbitrary triangle truncation. Whole-asset far LOD and a coarser retained variant are available when budget pressure requires them.
- Economy unit-mesh catalogue reduces sphere, torus, horn, leaf, ring, rounded limb and other visual primitive tessellation while the normal desktop catalogue is unchanged. Separate retained compact sculpt and Poko facial/body/ear/paw meshes; animated morph correspondence is not modified.
- Reduce mobile road subdivisions, use the cached lower-resolution lantern meshes, exclude unnecessary off-camera actors, and lower the mobile ink/detail budgets. Keep source skins, material colors and original visual shader.
- Joint selection replaces repeated logarithms with equivalent geometric-midpoint comparisons. Joint rendering precomputes root yaw and reciprocal scales once, not per vertex.
- The economical shadow cache refresh budget is 50k triangles with up to 60-frame reuse where stable; broader projection and quantized thresholds avoid repeated updates. The original source look is retained rather than shipping a slower experimental shader.
- Performance allows 75% resolution only when severely pressured (>80 ms sustained); 88% remains the normal reduced tier. Native HUD output retained, Balanced/Ultra remain unchanged. The new meter shows actual GPU renderer name, resident/active chunk counts, terrain count, new uploads, world scenery budget and distant chunks omitted.

## Matched software-rendered benchmark
Both builds use native C x86-64 kernels, same reference seed 0, 1600×720 output, 87.5% 3D scene, 60 measured frames after three warmups on the same software-backed Linux GLES context. Final frame happened to include a static shadow refresh for both builds.

| Metric | 0.110 | 0.111 |
|---|---:|---:|
| FPS | 11.86 | 16.26 |
| Submitted triangles (last frame including shadow) | 512,673 | 259,752 |
| Shadow triangles (last frame) | 106,637 | 49,949 |
| Static mesh vertex occurrences | 613,008 | 246,681 |
| Rigid expanded vertex occurrences | 124,008 | 71,688 |
| Dynamic streamed vertices | 174,408 | 138,792 |
| Scene upload bytes | 6,281,888 | 4,999,712 |
| Draw calls | 140 | 109 |
| CPU BUILD ms | 5.38 | 4.80 |
| Frame submit/render wall ms | 80.39 | 57.90 |
| Latest GPU query ms | 69.42 | 57.25 |
| Shadow reuses | 52 | 56 |
| Visible streamed scenery triangles | N/A | 39,769 / 45,000 |

49.3% fewer submitted triangles, 59.8% fewer static vertex occurrences, 20.4% fewer upload bytes, 37.1% more FPS in this controlled proxy. Not a physical Moto G24 or mobile GPU result. Experimental texture-driven fragment shader variants had poorer software-GPU results and were not enabled by default.

## Streaming verification
Automated 65-frame traversal jumps 26m in X and 25m in Z between sample segments across chunk borders, and returns to the start. It asserts no more than 25 terrain or scenery chunks resident. Initial 9+9 tiles, 25/25 once filled; settled frames have zero new uploads; after movement 13–23 active scenery chunks refill to 25; sampled visible scenery ranged from 12,862 to 44,972 triangles under the 45k target. Traversal completed without cache capacity errors; final frame 230,195 total triangles (no shadow update). Source reference terrain oracle passed 4,096 exact desktop and 4,096 seeded Lisp heights. Unit catalogue, mesh packing, actor pose, frame budget, and six native-kernel correctness suites passed (six test programs total).

The Android preview uses package org.leaf.tanuki.fastpreview, version 111, and the same signing certificate as version 110. Upgrade in place; previous 0.110 preview saves remain intact. The prior older package is still separate.

## Research basis
- Losasso & Hoppe, [Geometry clipmaps: Terrain rendering using nested regular grids](https://hhoppe.com/proj/geomclipmap/). A nested viewer-centric cached grid with incremental updates inspires bounded local streaming, not a claim that Leaf implements their full multiresolution geo-clipmap.
- Asirvatham & Hoppe, [Terrain Rendering Using GPU-Based Geometry Clipmaps](https://developer.nvidia.com/gpugems/gpugems2/part-i-geometric-complexity/chapter-2-terrain-rendering-using-gpu-based-geometry). Avoid reshaping the entire mesh as the viewer moves; render and update only relevant portions.
- Arm, [Primitive culling](https://support.arm.com/documentation/102540/0100/Primitive-culling). Avoid generating or submitting small unnecessary primitives; simplify geometry based on projected importance.
- Arm, [Finding and fixing hidden performance problems in mobile games](https://developer.arm.com/community/arm-community-blogs/b/mobile-graphics-and-gaming-blog/posts/finding-and-fixing-hidden-performance-problems-in-mobile-games-with-arm-performance-studio). Profile actual tile/fragment/geometry pressure.
- Unity and Arm, [Tackling profiling for mobile games](https://unity.com/blog/games/tackling-profiling-for-mobile-games-with-unity-and-arm). Reducing microtriangle density improves efficiency.

## Reproduction and next validation
Run the native desktop command with SDL offscreen, software GLES and TANUKI_BENCH_RESOLUTION_TIER=1, --mobile-benchmark --resolution 1600x720 --frames 60 --seed 0. TANUKI_BENCH_CHUNK_WALK=1 enables the traversal test. On phone, upgrade, wait for the progressively filling chunks, record the three meter rows with no picture-in-picture, and compare standing/walking. If still slow, actual hardware counters and stage timings are the next step; profiling software rendering is not a substitute for physical mobile GPU validation.
