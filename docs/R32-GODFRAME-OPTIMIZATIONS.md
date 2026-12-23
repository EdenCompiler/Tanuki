# Tanuki R32 — Godframe-inspired Leaf optimization release

R28 baseline: `8da8e700f7de314a999e86e18633b2a7e9b1e51e`.
Common Lisp remains the game and engine implementation. No world or gameplay
content was removed. The existing resolution presets are unchanged;
the Android direct framebuffer path remains native-resolution. CPU simulation
is authoritative and the renderer retains its original CPU-prepared paths.

## Implementations

1. **Persistent GPU data:** retain mesh allocations, compare immutable packed
   instance streams and upload only small changed contiguous ranges. Large
   changes keep the old streaming/orphaning strategy.
2. **Hierarchical visibility:** conservative tile-parent frustum rejection
   for dense scenes, original flat traversal in smaller scenes. Keeps exact
   visibility order and matches the original culling.
3. **Render passes and presentation:** exact identity/light-matrix reuse of
   unchanged shadows; remove duplicate matrix inversion; alias the LDR output
   and UI target when single-sample, retaining MSAA where configured.
   Existing Android direct GPU presentation is preserved.
4. **Dense ECS read model:** typed immutable entity ID and position columns,
   packed radius queries, efficient nearest-property selection, and batched
   record updates. Authoritative velocity, health and arbitrary mod props
   remain in persistent entity records to preserve save/rewind/mod semantics.
5. **Simulation relevance:** peaceful midrange residents/wildlife integrate
   elapsed time at lower frequency; nearby and active threats keep full cadence.
   Existing distant aggregate civilization/ecology simulation is retained.
6. **Animation sharing:** exact shared passive gait poses and one-solve human
   leg IK; distant noncombat rigs share bounded phase/amplitude buckets.
   Grounding, orientation, equipment, active attacks and player control remain
   independent.
7. **GPU skinning:** reuse rest geometry and skin weights, supply joint/normal
   palettes for compatible wing and tail meshes. CPU-baked geometry remains
   available for collision, culling and unsupported-driver fallback. Shader
   compilation failure automatically uses original meshes; native packed draw
   dispatch splits only the runs requiring a skin palette.
8. **Compiled procedural assets:** deterministic recipe-local immutable
   geometry and texture caches, bounded retention, same-key recipe isolation.
   Existing baked mobile meshes still load from the stock byte-compatible pack.
9. **Asynchronous streaming:** bounded worker with at most eight queued,
   active or completed speculative payloads; visible cold misses fall back
   synchronously, never invisible stand-ins. Compact shared index templates
   and lazy tiles; independent portable packet reads. Physics terrain is
   never offloaded or approximated, and the worker stops on exit.
10. **Mobile bandwidth:** dirty uploads, fewer identical mesh copies,
    retained direct framebuffer output, shadow reuse, no forced increase
    in postprocessing intermediates; GLES fallback unchanged.

## Measured evidence

The host uses SBCL 2.5.2 and Mesa llvmpipe GLES/OpenGL. Results are controlled
host measurements, not physical Moto G24 or laptop FPS.

| Test | R28 / control | R32 / acceleration |
|---|---:|---:|
| 150-frame exploratory CPU-route allocated bytes/frame | 2.984 MB | 2.298 MB (23.0% reduction) |
| View median / p90 | 4 / 8 ms | 4 / 8 ms |
| Arena CPU allocation/frame | 0.653 MB | 0.657 MB |
| One changed float, persistent GPU instance stream | 12,288 B | 4 B |
| 1,452-batch visibility fixture, 200 passes | 24 ms | 4 ms |
| 512 troops ×12 warmed pose evaluations | 72 ms; 110.7 MB | 24 ms; 33.0 MB |
| Wing/tail GPU mesh uploads, 18 hawks +7 tanuki | 44; 10.70 MB | 24; 5.93 MB |
| 720-cell terrain tile construction, initial copied tile payload | 37.14 MiB | 0.053 MiB shared index layout |
| 5,000 nearest-property queries over 2,048 entities | 316 ms; 164.02 MB | 80 ms; 0.393 MB |
| 5,000 packed radius queries | 172 ms; 164.19 MB | 12 ms; 0.524 MB |

Terrain memory numbers exclude the unchanged authoritative source mesh, and
visible tile payloads are generated later. Animation sharing deliberately
allows tiny variations only for distant passive characters (max checked
joint deviation 10.8 mm); active and close characters remain exact.
The actual 13-frame world route checked exact ordered visibility, but its
smaller scene did not establish a speed gain from hierarchical culling, hence
the adaptive threshold. Six matched gameplay frame captures from R28 and
R32 were pixel-identical at 640×360 and matched entity count, batch count
and player positions. Script-generated frames are unretouched. 2,857 ECS
checks passed in SBCL and ECL portable modules, 2,400 visibility comparisons
passed, and 32 skin pose samples tested 89,150 vertices. GLES and mobile
shader CPU/GPU outputs were pixel-identical. See
[simulation details](R30-SIMULATION.md) and `docs/r32-evidence/`.

Real physical-device performance remains to measure, including thermal
throttling, memory pressure, and complete frame intervals. No FPS guarantee.

## Reproduce

At repository root with SBCL, CFFI, OpenGL/GLES:

```sh
sbcl --script bin/r29-render-check.lisp
sbcl --script bin/r30-simulation-check.lisp
sbcl --script bin/r31-animation-check.lisp
LEAF_TEST_GLES=1 LEAF_TEST_MOBILE_SHADERS=1 sbcl --script bin/r31-animation-check.lisp
sbcl --script bin/r32-streaming-check.lisp
sbcl --script bin/r28-cpu-bench.lisp 150
sbcl --script bin/r28-scene-parity.lisp r32
sbcl --script bin/test.lisp
sbcl --script build-linux.lisp compress
```

Android: use the verified R28 portable bundle and asset pack with ECL 26.5.5,
NDK r27c, and API26 ARM64 compiler. `mobile/prepare-r32-recompile.py` identifies
the changed portable module sources against R28; `mobile/recompile-r32-modules.lisp`
recompiles them in exact manifest order. Rebuild both native libraries with
`mobile/compile-native-hot.lisp` and `mobile/compile-native-runtime.lisp`.
Link resources with `mobile/AndroidManifest-R32-preview.xml`, assemble with
`mobile/package-r32.py`, zipalign and sign with the existing R28 preview key
(no signing material in the repository). The package ID stays
`org.leaf.tanuki.r28app` so an existing R28 installation can update without
replacing its saves. As before, a functioning GLES3 driver is required on
Android; Linux can use software OpenGL with `run-cpu.sh`.

Primary references: [Arm mobile GPU performance](https://developer.arm.com/community/arm-community-blogs/b/mobile-graphics-and-gaming-blog/posts/finding-and-fixing-hidden-performance-problems-in-mobile-games-with-arm-performance-studio),
[Godot hierarchical visibility](https://docs.godotengine.org/en/stable/tutorials/3d/visibility_ranges.html),
[Unreal animation sharing](https://dev.epicgames.com/documentation/unreal-engine/animation-sharing-plugin-in-unreal-engine),
[Unreal significance-based scheduling](https://dev.epicgames.com/documentation/unreal-engine/significance-manager-in-unreal-engine),
[Khronos OpenGL ES 3.0](https://registry.khronos.org/OpenGL/specs/es/3.0/es_spec_3.0.withchanges.pdf),
[SBCL efficiency](https://sbcl.org/manual/index.html).

## Release checks

- Full SBCL suites: R28 and final R32 both Leaf 154/155 and Tanuki 843/865.
  The exact same 23 pre-existing test names failed. No additional failures.
- 21 changed portable bytecode modules recompiled and loaded in ECL 26.5.5;
  both native ARM64 ECL AOT libraries regenerated. All 215 hot and 370 runtime
  strong imports resolved against the shipped runtime and API26 stub exports;
  both libraries use 16KB-aligned ELF load segments.
- Mobile ECL/GLES generated-world smoke with real touch input rendered 32
  frames without GL errors and opened the actual spell editor. Packet streaming
  test independently checked 62 exact visible tiles with nine background
  payloads consumed and zero worker errors.
- Signed Android APK passed v2/v3 signature, 16KB zip alignment and ZIP
  integrity. Same preview certificate and package identity as R28.
- Linux standalone executable built, regular and CPU-fallback help entry
  points ran. Physical phone installation/FPS not verified.
- Existing renderer performance suite: 59/59 checks passed.
