# C 0.108 — high-fidelity mobile rendering
0.107 was too aggressive: the user's Moto G24 screenshot shows 11 FPS, 2 ms simulation, 88 ms render, 1 ms swap, and 50% scene resolution. The thick outline was partly caused by calculating ink width in native pixels and applying it to a half-resolution raster. This release addresses the visual regression without discarding the previous indexed meshes, GPU instances, retained HUD, or dynamic streaming buffers.

## What professional mobile engines do
- [Arm, Console-quality game rendering on mobile](https://developer.arm.com/community/arm-community-blogs/b/mobile-graphics-and-gaming-blog/posts/console-quality-game-rendering-on-mobile): remove redundant work first, batch geometry, specialize shader variants, keep tile-renderer bandwidth in mind.
- [Arm, high-performance rendering responsibilities](https://developer.arm.com/community/arm-community-blogs/b/mobile-graphics-and-gaming-blog/posts/mali-performance-5-an-application-s-performance-responsibilities): front-to-back opaque rendering and culling, while keeping blending ordered.
- [Epic, Fortnite mobile optimization](https://dev.epicgames.com/documentation/fortnite/mobile-optimization-in-fortnite): LODs, instancing, streaming/HLODs, limited expensive lights, platform-specific material quality.
- [Arm and Nordeus, post-processing effects on mobile](https://developer.arm.com/community/arm-community-blogs/b/mobile-graphics-and-gaming-blog/posts/post-processing-effects-on-mobile-optimization-and-alternatives): lower-resolution bloom and combine expensive passes, while preserving the art direction.
- [Arm, Apex Construct mobile VR case study](https://developer.arm.com/community/arm-community-blogs/b/mobile-graphics-and-gaming-blog/posts/achieving-console-like-experiences-on-mobile-vr-with-apex-construct): simplified lighting shaders, mesh optimization, streaming and GPU profiling.
- [Android, CPU and GPU optimization tips](https://developer.android.com/games/optimize/optimization-tips): distinguish CPU work from GPU work, measure the actual device, use GPU captures and avoid unnecessary memory round trips.
- [Arm, adaptive performance](https://developer.arm.com/community/arm-community-blogs/b/mobile-graphics-and-gaming-blog/posts/how-to-use-adaptive-performance): adjust shadows and background detail rather than imposing indiscriminate visual reductions.

## Applied to Leaf C
1. Same authored R38 atmosphere, light colors, terrain pigment, contrast, saturation, tonemapping and quarter-resolution bloom on mobile and desktop. This replaces the unrelated legacy mobile lighting path.
2. Fix outline width in scene-raster pixels; filtered final grade and upscale combined in one native-present pass. Native HUD is unchanged. Quality and Balanced stay native. Performance bottom is 87.5%; Low-end bottom is 75%. Each profile begins at native and reduces only after sustained slow frames.
3. Environment sunlight is a cached compact shadow map on economical mobile profiles. Static caster geometry invalidates the cache when changed; the light matrix and texture are reused together and updated on motion or age. Animated characters retain continuously updated contact shadows. Balanced/Quality use the dynamic shadow pass; GPU instance transforms now also apply to shadow vertices.
4. Mobile shader specialization removes the unused legacy branch and compiles a dedicated terrain variant with the identical source equations and no water, spell, mapped-surface or outline branches. If the variant fails, the general shader remains available.
5. Terrain and water AABBs are conservatively tested against camera planes. Resident flora is partitioned into 16m spatial tiles without triangle/material deletion; only visible tiles draw into the scene. Out-of-view tiles remain eligible for near sunlight shadows. Opaque foreground is drawn before broad terrain to improve early depth rejection; transparent order is preserved.
6. Native HUD diagnostic now separates BUILD (CPU scene construction), SUB (GL submission wall time, including driver waits), HUD, SIM, SWAP and actual scene resolution. SUB is not a hardware GPU timer.
7. No game rules, spell mechanics, saves or world entities removed. This is a C renderer revision, not a claim that the entire game is now one-to-one with Lisp.

## Verification
Reproduce with the existing desktop software GLES benchmark:
```sh
TANUKI_BENCH_RESOLUTION_TIER=1 SDL_VIDEODRIVER=offscreen SDL_AUDIODRIVER=dummy LIBGL_ALWAYS_SOFTWARE=1 build/tanuki-native --mobile-benchmark --resolution 1600x720 --frames 40 --seed 12345678
```
The source-specialized terrain test compared to the general authored shader at the same size produced normalized mean absolute pixel error 0.000124 (0.0124%, including the changing diagnostics).
At 87.5% scene resolution in the opening scene, static vertex occurrences submitted to the scene decreased from 522,450 to 314,256 after spatial partitioning and culling (~40% less). The actual GPU unique vertex counts were 115,953 and 72,055. The stationary shadow cache was reused in 31 of 43 frames (including warmups). The software-rendered benchmark with restored color grade and shadows was about 9 FPS; this is a CPU/software GPU test, not a reliable physical phone FPS prediction.
