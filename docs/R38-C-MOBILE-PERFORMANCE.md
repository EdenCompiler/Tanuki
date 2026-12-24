# C 0.107 — mobile rendering performance
The reported 0.106 Android frame had 2 ms simulation, 191 ms render, 72 ms buffer swap, and 385 KiB HUD upload. This release targets render work, not game rules. It does not claim complete Lisp parity or physical device FPS.

## Changes
- Complete-vertex lossless index packing for static meshes (positions, normals, colors and all material/illustration channels). A 16-bit index is preferred, otherwise 32-bit indices when supported, and the original array path remains.
- GLES instancing for reusable illustrated rigid folk body parts, with feature detection and the CPU mesh-generation fallback. Static lantern bodies also remain resident on GPU; flame size and emission still update.
- Three rotating dynamic stream buffers and one combined ordered geometry upload, separate from instance data.
- Exact terrain support height sample cache and bulk mesh append, preserving the pose correction and triangle order.
- Ordered retained HUD chunks: unchanged geometry remains resident, only dirty chunks are transferred. Original full-resolution HUD is always composited after scene resolution.
- On sustained Android frame time above 46 ms, scene resolution steps down through 87.5%, 75%, 62.5%, 50%. After sustained frame cost below 25 ms it recovers slowly. Ultra stays native. The setting affects rendering only; no objects, terrain, AI or spell mechanics are removed.
- Mobile non-Ultra direct rendering avoids expensive shadow-map/post-processing passes; existing contact shadows remain. Ultra retains the original render path.

## Reproducible software-renderer benchmark
Run from project root:
```sh
SDL_VIDEODRIVER=offscreen SDL_AUDIODRIVER=dummy LIBGL_ALWAYS_SOFTWARE=1 build/tanuki-native --mobile-benchmark --resolution 1600x720 --frames 40 --seed 12345678
```
Set TANUKI_BENCH_RESOLUTION_TIER=4 to test half-resolution scene with native UI. This is a desktop Mesa software context, not a Moto G24 emulator or actual mobile GPU. CPU and GPU work may overlap on hardware, so the FPS numbers do not predict phone performance.

Same opening scene, native geometry:
- Baseline 0.106: 431,497 submitted triangles, 392,736 HUD bytes per sampled frame (383.5 KiB), 465,981 dynamic vertices.
- 0.107: 431,497 submitted triangles, 49,152 HUD bytes (48 KiB), 316,161 dynamic vertices, 31 rigid instances (116,988 expanded vertices avoided). The referenced 530,430 static vertex occurrences are represented by 117,503 actual unique vertices in the indexed buffers. The final scene stream is 16.4 MB instead of 24.2 MB.
- No game simulation change in this performance pass. The prior R38 differential parity documentation remains the source of known gaps.
