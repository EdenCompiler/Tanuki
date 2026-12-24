# Tanuki 0.112 — Sustained mobile performance

## Physical-device evidence
0.111 reached about 20 FPS initially on the user's phone. Two later screenshots showed:
- 16 FPS, build 23 ms, submit 14 ms, GPU 74 ms, swap 40 ms; 117K triangles, 2.4 MB upload, 25/25 scenery and 25 terrain chunks settled, no uploads, cached shadows, 75% resolution.
- 12 FPS, build 13 ms, submit 6 ms, GPU 104 ms, swap 38 ms; 129K triangles, 2.8 MB upload, 25/25 scenery and 25 terrain chunks settled, no uploads, cached shadows, 75% resolution.
- Renderer string: Mali-G52 MC2.

Chunk streaming and triangle reduction helped on actual hardware. A further slowdown with lower CPU work and settled chunks suggests GPU view/content pressure, thermal/power throttling, or both. Screenshots alone cannot prove thermal throttling. The previous GPU query spanned CPU scene construction and its asynchronous result could refer to earlier frames; it is not appropriate to add GPU query time to CPU/swap times.

## Changes
1. **Adaptive work budget**: Performance scenery targets P0 45K, P1 33K, P2 24K, P3 17.5K submitted triangles. Low-end targets 28K, 22K, 17K, 13K. High-priority near chunk geometry remains visible. Existing chunk cache stays resident; culled far chunks do not trigger load/unload churn. Wider projected-error LOD at higher pressure. Shadow refresh is reduced and P3 uses cached, inexpensive opening contact shadows and dynamic character contact shadows rather than a refreshed sun-depth pass. Original gameplay, simulation, input, and collision remain unchanged.
2. **Thermal adaptation**: Use optional NDK Thermal APIs through dynamically resolved libandroid symbols (older API devices remain compatible). Read thermal status at most once a second, headroom at most once every ten seconds. Moderate/severe status raises the minimum budget pressure. A single slow/loading frame does not step down quality; sustained slow frames do. Restore one level at a time only after at least 15 seconds of cool, stable frame times. A 30 FPS ceiling in low-end/Performance avoids wasted power when the device can render faster. The existing scene-resolution controller never drops below 75%; HUD remains native. Balanced/Ultra are excluded. No clocks, thermal settings, or system restrictions are modified.
3. **Per-pass GPU diagnostics**: Non-blocking sampled GPU queries every fourth frame; independent shadow, opaque/sky/outline, transparent/resolve, and UI passes. Queries are issued after CPU mesh construction/stream preparation, not before it. Results belong to the most recent completed sample, not necessarily the displayed frame. A disjoint sample is discarded. No glFinish in the Android production loop. Query extension availability is checked.
4. **Mali-specific material candidate**: The canonical art equations and palette are retained, with precision reduction on normal/color varyings, bounded paint texture sampling instead of repeated procedural hash ALU, prefiltered cubic noise/micro-relief, two filtered shadow taps, and specialized low-quality branches. World positions, camera math, and shadow depth stay high precision. No baked replacement art. Desktop canonical material path remains available.
5. **Automatic on-device shader comparison**: While standing still with stable camera, pressure, resolution, thermal state and chunks settled, the game samples five completed solid-pass GPU measurements for each candidate shader, using the median and a 5% win threshold. The original shader is selected unless the alternative wins on the actual device. Moving or changing budget restarts calibration; absent GPU timing or shader compilation failure retains canonical rendering. The GPU name and AUTO/ECO/FULL show the state.

## Interpretation of the performance meter
- P0 through P3 is adaptive scenery pressure; higher means fewer expensive distant draws.
- THERM is Android thermal status, not degrees: -1 unavailable; 0 none; 1 light; 2 moderate; 3 severe; 4+ Critical/Emergency/Shutdown. Thermal headroom -1 means unavailable; 1.0 is severe-throttling threshold (device-specific).
- AUTO: shader calibration pending. ECO: economical candidate being tested or chosen. FULL: canonical material selected. The pass display uses latest completed sample.
- SH / SOLID / FX / UI are in milliseconds; GPU is their sum, with no CPU construction included. Swapping is separate wall time, not an additional GPU-rendering measurement.

## Validation
Seven native test programs passed: source shape catalogue, exact terrain oracle, mesh packing, actor pose, frame plan, native compiler, and adaptive governor. The latter checks isolated hitch rejection, sustained pressure, delayed recovery, thermal and opt-out. Both shader paths compiled and rendered the opening on a software GLES device. In that proxy the candidate had lower FPS than canonical, so the release performs a real device A/B rather than forcing it.
A 1600x720 / 75%-scene / seed 0 / 60-frame test compares fixed P0 and P3 (same device, stationary camera). See the accompanying benchmark results. Software GPU measurements do not predict Moto G24 FPS. The signed ARM64 APK preserves the 0.111 preview package and signing identity.

## Primary research
- [Android Dynamic Performance Framework](https://developer.android.com/games/optimize/adpf): adapting workload to thermal/power limits.
- [Android Thermal API](https://developer.android.com/games/optimize/adpf/thermal): headroom, thermal levels, gradual fidelity restoration and unsupported API handling.
- [Arm: GPU analysis using Mobile Studio](https://developer.arm.com/community/arm-community-blogs/b/mobile-graphics-and-gaming-blog/posts/accelerating-mali-gpu-analysis-using-arm-mobile-studio): varying precision, overdraw, early depth testing and separate vertex/fragment counters.
- [Arm: Mali Bifrost family performance counters](https://developer.arm.com/community/arm-community-blogs/b/mobile-graphics-and-gaming-blog/posts/mali-bifrost-family-performance-counters): tiler load, texture/cache, fragment shader pressure.
- [Arm: shader programs with Mali Offline Compiler](https://developer.arm.com/community/arm-community-blogs/b/mobile-graphics-and-gaming-blog/posts/accelerating-shader-programs-with-mali-offline-compiler-7): use lower precision where appropriate, assess GPU-specific instruction and register costs.

## Next physical-device measurement
Upgrade, stand still in The Hollow for 15–20 seconds until AUTO settles; take a screenshot, move for two minutes and take another. Share four meter rows (GPU pass results, thermal and pressure). If thermal remains 0 while GPU SOLID rises, focus on raster workload/scene coverage and shader cost; if thermal rises, adapt the sustained workload before raising resolution. If FX or UI dominates, prioritize that stage instead. Device validation is not complete until sustained frame rate and thermals are observed on real hardware.

### Fixed-pressure proxy results (final contact-cache build)
| 75% scene metric | P0 canonical | P3 canonical |
|---|---:|---:|
| FPS | 17.14 | 18.61 |
| Triangles in last frame, including any shadow pass | 259,752 | 192,241 |
| Streamed world scenery triangles | 39,769 / 45,000 | 17,039 / 17,500 |
| Draw calls | 109 | 90 |
| Upload bytes | 4,999,712 | 4,999,712 |
| Most recent solid-pass GPU sample, ms | 63.70 | 45.75 |
| Most recent summed query, ms | 71.42 | 51.08 |
| Shadow triangles last frame | 49,949 | 0 |

The reference contact-shadow VBO is cached on P3, so the stream does not grow compared to P0. This controlled software proxy has roughly 26% fewer triangles at the low-pressure budget. The last-frame triangle values include a shadow refresh in P0 and no shadow map in P3; sample query values are asynchronous single samples, not average timing. The physical GPU/thermal behavior remains unverified.
