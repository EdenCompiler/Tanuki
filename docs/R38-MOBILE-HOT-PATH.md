# Tanuki C 0.109 — retained mobile rendering
## Device evidence
Moto G24 screenshot of 0.108: 5 FPS, SIM 2 ms, BUILD 66 ms, SUB 13 ms, HUD 1 ms, SWAP 105 ms, RES 88%. The simulation is not the current bottleneck. Swap wall time includes GPU and compositor backpressure; it is not synonymous with GPU execution time.

## Research
- Dong & Peng, *Real-Time Large Crowd Rendering with Efficient Character and Instance Management on GPU* (2019), https://doi.org/10.1155/2019/1792304 — cache character geometry in GPU resources, separate transforms from immutable source meshes.
- Day et al., *A Dynamic Caching System for Rendering an Animated Crowd in Real-Time* (Eurographics 2009), https://diglib.eg.org/server/api/core/bitstreams/c66ca1da-10ec-4743-99fa-0dd66f434919/content — avoid reconstructing equivalent animated geometry, GPU geometry caching.
- NVIDIA GPU Gems 3, *Animated Crowd Rendering*, https://developer.nvidia.com/gpugems/gpugems3/part-i-geometry/chapter-2-animated-crowd-rendering — persistent mesh and instance data.
- Green, *Implementing Improved Perlin Noise*, GPU Gems 2, https://developer.nvidia.com/gpugems/gpugems2/part-iii-high-quality-rendering/chapter-26-implementing-improved-perlin-noise — packed texture lookups substitute repeated hash work. Leaf uses cubic value noise rather than Perlin.
- Arm, *Mali Performance 2: How to Correctly Handle Framebuffers*, https://developer.arm.com/community/arm-community-blogs/b/mobile-graphics-and-gaming-blog/posts/mali-performance-2-how-to-correctly-handle-framebuffers — transient depth discard and contiguous render passes.
- Arm/Tencent, *Tencent Mobile Renderer White Paper*, https://developer.arm.com/-/media/developer/Graphics%20and%20Multimedia/Tencent%20Whitepapers/Tencent%20Mobile%20Renderer%20White%20Paper.pdf — tile-local work and reduced external memory traffic.
- W4 Games/Arm, *Optimizing 3D Scenes in Godot on Arm GPUs, Part 2*, https://developer.arm.com/community/arm-community-blogs/b/mobile-graphics-and-gaming-blog/posts/optimizing-3d-scenes-in-godot-on-arm-gpus-part-2 — shader specialization and target hardware profiling.
- Android, *Frame Pacing library*, https://developer.android.com/games/sdk/frame-pacing/ — presentation queue backpressure and timing. This release does not bundle Swappy; hardware timer queries provide diagnostic data where supported.

## Implemented
### Retained geometry and animation
- Poko's body/face/ears/paws/tail are immutable GPU buffers. Each animated instance transmits a transform/tint. The original pose solver is used. Exact ground support evaluates unique source positions, rejects parts whose conservative transformed AABB is above the support plane, and applies the same vertical shift to CPU and GPU geometry. Dodge/roll retains the complete CPU fallback.
- Prepainted wildlife bodies, ears, wings and perched bird meshes can be rendered as GPU instances. If instancing is unsupported or a subsequent damage pigment modification is necessary, the original CPU path remains.
- Stationary shrine/puzzle-stone bodies, withered branches, sprouts, props and non-moving matter retain GPU geometry, invalidated by relevant changes. Swaying trunks and emissive attachments are independently animated.
- No simulation entities removed or animation solver disabled.

### Exact CPU hot-path work
- Ellipsoid generators calculate each row vertex once; cache sine/cosine samples and yaw products. All original expanded triangle records and ordering preserved. Sweep generators reuse angular samples.
- Opening road height uses conservative segment bounding boxes and minimum squared distance followed by one square root rather than one per segment. Terrain equation unchanged.
- Exact same-position terrain query cache for actor ground support, without approximate heights. Reused yaw sin/cos in articulated head transforms.
- New byte-equivalence test across 14 levels of ellipsoid detail.

### GPU pixel/bandwidth work
- Dedicated terrain shader samples a 512x512 packed RGBA lattice of four corner values. Keeps original cubic interpolation, analytic gradient, biome colors, lighting, paths, seasonal pigment and restoration. Corner values are code-generated from the original hash quantized to 8 bits with periodic wrapping. Visual approximation for far/high-frequency samples, not pixel-identical infinite procedural noise.
- Performance/Low-end fuse the authored tone curve, saturation, contrast, palette, vignette and shadow/highlight tint into original shaders. At native resolution scene can go straight to display; when scaling is required, only one inexpensive blit follows. Removes full-resolution color-grade/AA pass and bloom targets. Screen-space glow accumulation keeps additive magic readable without clipping to white. True linear HDR bloom and full post-processing remain in Balanced/Quality and photo mode. Fused transparency is not pixel-identical to HDR.
- Supported GLES3 or discard-extension devices explicitly discard transient depth after its final use, never shadow/color data sampled later.
- Optional asynchronous GL_EXT_disjoint_timer_query ring reports actual GPU command elapsed time without glFinish/waiting. GPU 0 means no valid sample yet or unsupported. BUILD/SUB/SWAP independent.
- Adaptive resolution policy unchanged: Performance 87.5%–100%, Low-end 75%–100%, Balanced/Quality 100%. No 50% raster.

## Benchmark
1600x720 fixed seed 12345678, same 87.5% scene size, SDL offscreen Mesa software rendering. Reproduce using environment TANUKI_BENCH_RESOLUTION_TIER=1, SDL_VIDEODRIVER=offscreen, SDL_AUDIODRIVER=dummy, LIBGL_ALWAYS_SOFTWARE=1 and run build/tanuki-native --mobile-benchmark --resolution 1600x720 --frames 40 --seed 12345678.
0.108 baseline 8.25 FPS / 13.89ms CPU scene build / 15,456,152 scene upload bytes.
0.109 candidate (same scene, fused display) 12.71 FPS / 4.65ms CPU scene build / 8,185,556 scene upload bytes: ~66.5% less CPU build time, ~47% less scene upload traffic. Actor profiler showed the fox from about 5.1ms to 0.85ms, crane from 1.1ms to 0.19ms. Software GPU results do not predict actual Moto G24 FPS.
Diagnostic overrides: LEAF_WORLD_PROFILE=1 traces scene sections; LEAF_PROCEDURAL_NOISE=1 keeps original terrain noise; LEAF_FULL_COMPOSITE=1 disables fused display shader; LEAF_FULL_POST_FILTER=1 selects old filter.
