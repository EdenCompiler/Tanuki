# R16 mobile engine performance

R15 real-device report: 8 FPS, CPU preparation 99 ms (simulation 43 ms, view 56 ms),
drawing 29 ms. Native-resolution direct framebuffer active. 30 FPS is not yet verified.

R16 changes:
- Immutable persistent entity-kind indexes across snapshots and combat candidate ordering.
  Empty combat updates skip the foe loop. Rooms, camera and map query relevant kinds.
- Native record-copy helpers copy only changed slots and retain the original value.
- Native model DSL composes Euler transforms and scaling directly, skips allocation for
  hidden joints, and keeps connected creature rigs and exact terrain support.
- Minimap geography cached separately from live map pins; obstacle queries use spatial
  broadphase. Full native-resolution UI and scene are retained.
- AOT movement, physics, relationships with combat, shader uniform and scene paths.
- Actual user timing meter separates movement, foes, entity preparation, player rigs and HUD.

Tests: 250 model transforms match the portable Euler hierarchy, 49 serpent parts
match, persistent index checks across 30 ticks, 3750 exact terrain support samples,
native ECL/Mesa GLES actual touch-driven 180-frame route. The R16 candidate measured
86.24 ms median (122.62 ms p90) on a two-core, 3 GiB constrained software-rendering host.
R15's equivalent route was 94.99 ms median; simulation 9.45 -> 7.76 ms, view 13.68 -> 12.51 ms. Mesa is not an ARM mobile GPU,
so this result does not establish a real phone FPS. The official Android emulator
was unavailable on this host (no hardware virtualization or GPU). The next target is
sustained 30 FPS on real low-end Android at native resolution.
