# Leaf / Tanuki R28: measured performance architecture

Baseline: **EdenCompiler/Tanuki main, commit `7920199` (R27)**. The R27
Common Lisp engine and game remain the implementation; this is not the old
C port. Rendering resolution, geometry, collision, simulation cadence,
world scale, spells and authored content are unchanged.

## 1. Research and engineering decisions

| Technique | Primary reference | Application to Leaf |
| --- | --- | --- |
| Profile actual frame stages, then rerun the same route | [Godot engine: general optimization](https://docs.godotengine.org/en/stable/tutorials/performance/general_optimization.html), [CPU optimization](https://docs.godotengine.org/en/stable/tutorials/performance/cpu_optimization.html) | Baseline and modified scripted exploration/arena runs, allocation counts, p50/p90, SBCL sampling profiler. |
| Data locality, native numeric types and no transient boxing | [SBCL user manual: efficiency](https://sbcl.org/manual/index.html) | Packed single-float road-cell descriptors computed at grid construction; native arithmetic in the hot sampler; preserved generic compatibility path. |
| Spatial indexing and conservative broad phase | Teschner et al., [Optimized Spatial Hashing for Collision Detection of Deformable Objects, VMV 2003](https://cgl.ethz.ch/Downloads/Publications/Papers/2003/Tes03/Tes03.pdf); Le Grand, [GPU Gems 3, chapter 32](https://developer.nvidia.com/gpugems/gpugems3/part-v-physics-simulation/chapter-32-broad-phase-collision-detection-cuda) | Integer cell keys for the common coordinate range; exact closed AABB checks, canonical overlapping cell rather than allocating a dedup hash set; huge objects remain in spill list. |
| Persistent trie and structural sharing | Bagwell, [Ideal Hash Trees, 2001](https://lampwww.epfl.ch/papers/idealhashtrees.pdf) | Avoid copying an unchanged path; enumerate keys and values directly without intermediate alists. Immutable snapshot semantics and stable traversal order remain. |
| Draw-call batching and mobile workload reduction | [Arm game graphics: Game, Set and Batch](https://developer.arm.com/community/arm-community-blogs/b/mobile-graphics-and-gaming-blog/posts/game-set-and-batch), [Arm mobile graphics performance](https://developer.arm.com/community/arm-community-blogs/b/mobile-graphics-and-gaming-blog/posts/arm-mobile-studio-2023-5) | GPU processes a descriptor batch rather than CPU dispatching separate uniforms/draw per emitter; exact blending order and local instance ID. |
| Standard GPU instancing and shader-side per-instance indexing | [Khronos OpenGL ES 3.0 specification](https://registry.khronos.org/OpenGL/specs/es/3.0/es_spec_3.0.withchanges.pdf), [GLSL ES 3.00](https://registry.khronos.org/OpenGL/specs/es/3.0/GLSL_ES_Specification_3.00.pdf) | Reuse Leaf's shader DSL to generate both paths from one definition. No compute-shader extensions or GPU readback required. |
| Vertex cache / mesh fetch locality | [meshoptimizer project and algorithms](https://github.com/zeux/meshoptimizer) | Research for a future measured GPU geometry pass. Not applied here because reordering data used by CPU collision and transparency requires separate validation. |

The central finding was not simply "Lisp is slow". General numeric
dispatch and repeated geometric work were hot. In 1,106 samples of the
actual open-world simulation+view route, road-segment-rise accounted for
640 inclusive samples (57.9%) and support-part-depth 777 (70.3%, inclusive
and overlapping). Rebuilding those data paths is more useful than changing
the language or indiscriminately enabling unsafe compiler optimizations.

## 2. Implemented architecture

### 2.1 Packed road geometry

Each 24 m road cell retains its original authored segments for engineering,
collision, construction, and rendering queries. A separate immutable
packed numeric lookup is published at construction time. It contains
anchor, direction, squared length, half width, crown height, and staged
construction flag in 32 bytes per segment. The sampler skips out-of-stage
segments early, rejects points beyond the segment's width before taking a
square root, and applies the ruin/protected-floor mask once to the maximal
height rather than once per candidate.

The data ownership is local to the grid, not a global memoization table.
A civic road-plan change constructs a new grid, so a frame on another
thread may continue reading an old immutable snapshot without stale
heights. Nonstandard numeric inputs or manually supplied legacy grids use
the pre-existing calculation. Native ARM64 compiler configuration includes
the new numeric kernel; mobile's local-footprint R14 solver remains for
specialized contacts. No FMA/fast-math reassociation or approximation.

### 2.2 Leaf spatial indexing

The former query created a hash table of visited IDs every time. R28 uses
a mathematical observation: the intersection of two closed grid-cell
rectangles has exactly one minimum X/minimum Z cell. Only that cell may
emit a particular entry; no per-query visited table or duplicate IDs.
The common signed 14-bit x/z cells pack into an integer key; outlying
coordinates fall back to exact cons keys. Spill objects, masks, arbitrary
bounds, all insertion ordering, and huge-query linear fallback survive.

### 2.3 Immutable simulation and grouping

No-op persistent hash-trie updates retain identical nodes and maps instead
of rebuilding them. Direct key/value iteration avoids constructing an
entire temporary association list. Stable hash grouping replaces quadratic
association-list scans in the shared model/effects engine (the mobile R13
implementation is consolidated into the same core). Desktop's per-frame
world kind queries now partition each exact immutable entity snapshot once,
while R27's richer mobile lineage cache still applies on Android.

### 2.4 GPU particle submission with CPU dispatch fallback

Leaf already renders mesh instances, lighting, shadows, and particle
trajectories in shaders. R28 additionally moves *emitter selection* and
local particle-ID calculation onto the GPU. Up to 16 contiguous emitters
with identical blending modes become a single draw. Their descriptors
are a 5-vec4 uniform record (80 bytes), with cumulative particle counts,
kind, start, lifetime, origin, radius, speed, gravity, seed, and colors.
A bounded binary search in the vertex stage selects the record. The
fragment stage receives the emitter kind as a flat varying. Both the
original and new shaders are generated from one Lisp DSL definition;
all 18 particle styles retain the same exact formulas and local IDs.

The accelerated shader is optional: shader compile/link failure leaves
the legacy CPU emitter-by-emitter dispatch intact. Invalid descriptor
counts also fall back. Set `LEAF_CPU_PARTICLES=1` to force the original
path. On Linux with Mesa, the release's `./run-cpu.sh` additionally sets
`LIBGL_ALWAYS_SOFTWARE=1` to render using the CPU via Mesa software OpenGL.
The renderer is still OpenGL/GLES based: a machine without hardware GPU
needs a functioning software GL driver. Android itself still requires an
OpenGL ES 3.0 implementation (hardware or compatible driver); R28 has
not added a standalone pure Lisp software rasterizer.

Gameplay physics, collision, persistence, enemy and spell state remain
CPU authoritative. There is no GPU synchronization/readback in the
simulation. R27's bounded existing multi-threaded mobile lanes remain.

## 3. Performance evidence

Desktop host: SBCL 2.5.2, Debian Linux x86-64, Mesa llvmpipe (software),
same repository initial state, 60 Hz scripted input, 384-cell requested
world, 12 warm-up frames and 150 measured frames. These compare CPU frame
construction, *not actual physical device frame rate*.

| Metric | R27 | R28 | Change |
| --- | ---: | ---: | ---: |
| Open-world view median | 16.000 ms | 4.000 ms | 75% less / 4× faster |
| Open-world view p90 | 24.001 ms | 8.001 ms | 67% less |
| Open-world allocated bytes per frame | 8.309 MB | 2.984 MB | 64% less |
| Arena view median | 4.000 ms | 4.000 ms | unchanged within clock granularity |
| Arena allocation/frame | 0.663 MB | 0.653 MB | 1.5% less |

In an exact differential 60,000-point road-kernel exercise (stock roads,
curves, stages 1–3, degenerate segment), all 60,000 height samples were
bit-identical. 60 ms and 18.926 MB allocated became 12 ms and 0.983 MB;
5× faster in this microbenchmark, 94.8% less allocation. These times use
the host clock, not a phone. 3,502 broad-phase queries matched brute force
for negative coordinates, layers, spill bounds, and unbounded coordinate
keys. 409,600 unchanged map updates allocated 0 bytes by the SBCL counter.

64 mixed emitters, all 18 types, produce 29 ordered draw submissions rather
than 64 (54.7% fewer). Both OpenGL and GLES 3.2 Mesa contexts produced
**0 differing RGB channels out of 691,200** between accelerated and
legacy particle dispatch. This confirms semantic parity, not GPU speed
on a physical Mali or Adreno device.

Six actual 640×360 gameplay frames at ticks 0,60,120 in the open world and
Moon Arena were pixel-identical between the original checkout and R28.
Player positions, entity counts and batch counts also matched. Tests
use no image interpolation or synthetic rewriting.

## 4. Reproduce

With SBCL, CFFI and EGL/GL available, in repository root:

```sh
sbcl --script bin/r28-cpu-bench.lisp 150
LEAF_PROFILE=1 sbcl --script bin/r28-cpu-bench.lisp 150
sbcl --script bin/r28-optimization-check.lisp
sbcl --script bin/r28-particle-check.lisp
LEAF_TEST_GLES=1 sbcl --script bin/r28-particle-check.lisp
sbcl --script bin/r28-scene-parity.lisp r28
sbcl --script bin/performance-tests.lisp
sbcl --script bin/test.lisp
sbcl --script build-linux.lisp compress
```

The old and new route driver can also be used in separate R27/R28 source
checkouts with the same host and graphics configuration. Compare output
images and entity positions, not just timing.

Android: the precompile manifest must be regenerated and **both**
`libleaf_hot.so` and `libleaf_r12.so` rebuilt from matching R28 source;
do not mix an R27 compiled library with the new spatial-grid structure.
R28 updates package version and bundle cache marker, keeps the same
package identifier and existing save schema. See `docs/ANDROID.md` for
the original matching ECL 26.5.5 Android toolchain instructions.

## 5. Remaining performance priorities

1. Measure the actual Lenovo IdeaPad 3 15ALC6 / Moto G24 and Galaxy S23 FE,
   at the same native resolution and graphics mode. 30 fps means a
   sustained 33.3 ms frame budget, including driver waits and GPU time,
   not just the scene preparation budget.
2. Capture Arm Frame Advisor / Android GPU Inspector traces to distinguish
   GPU vertex processing, fragment shading, overdraw, memory bandwidth
   and synchronization. Use existing R27 task timing to avoid unnecessary
   lanes on two-core constrained devices.
3. If full-resolution frame time is GPU-limited, measure geometry index
   ordering, texture formats and opaque material batching before reducing
   quality. GPU culling/compute is not an automatic win if it demands
   readback or extra synchronization.
4. Profile spells, long-distance travel, active city growth and crowded
   scenes independently. Set performance regression thresholds per host
   and on physical devices. A desktop software rasterizer is not a
   substitute for an actual mobile GPU.

## 6. Regression and release status

- Existing renderer performance suite: 59/59 checks passed.
- Full repository suite, both unmodified R27 and modified R28: Leaf
  154/155, Tanuki 843/865. The exact 23 failing tests have the same names
  in both runs (legacy catalogue/menu/world fixtures); no new failed
  tests were introduced. The pre-existing failures were deliberately
  not hidden or changed merely to make the performance update look green.
- Linux standalone SBCL executable built and both regular and CPU fallback
  `--help` entry points ran successfully. Headless native gameplay
  rendering and actual OpenGL/GLES shader parity were exercised.
- Android ARM64 R28 was subsequently compiled with ECL 26.5.5 and NDK r27c.
  Six portable bytecode modules and both native Lisp AOT libraries were
  rebuilt; all strong ELF imports resolved against the packaged libraries
  and Android 26 stubs. The signed APK passed v2/v3 signature and ZIP
  verification. The mobile ECL/GLES host test reproduced all 60,000
  road-height samples, 3,502 spatial queries, and pixel-identical particle
  dispatch. On-device FPS and installation remain unverified.
- The delivered R28 preview uses the separate application ID
  `org.leaf.tanuki.r28app` to preserve R27 installations and saves.
  Its packaging manifest is `mobile/AndroidManifest-R28-preview.xml`.
  Rebuild with `mobile/recompile-r28-modules.lisp`, the two native
  compiler scripts, and `mobile/package-r28.py` using the verified R27
  APK runtime/assets and AAPT2-linked preview resource package.
  See `docs/ANDROID.md` for prerequisites. Never publish development
  signing keys, toolchains, or generated APKs in source control.
