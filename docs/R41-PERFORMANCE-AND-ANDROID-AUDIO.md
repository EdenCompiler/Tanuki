# R41 — Packed instance submission and Android audio

R40's triangle budgets and streaming remain unchanged. R41 uses C-style direct packing: count groups by mesh/material/surface, allocate exactly sized transform/tint buffers, write the existing 24-float ABI, and preserve immutable per-frame ownership and stable draw order. Desktop and mobile entity paths share this routine.

In host tests, 24 passes over 16,384 fixture parts dropped from 60 to 36 ms and 62.95 to 41.00 MB allocated (35%). In a second run, 92 to 40 ms. Actual opening-scene 49 entity batches and 376 instances matched exactly.

Retained scenery selection caches exact visible tile, distance tier and budget signatures, with invalidation on changed source/profile/visibility. 129 movement/profile/teleport comparisons passed. Across 800 stationary selections, 32 ms/8.09 MB became 8 ms/2.00 MB (75% lower selection work/allocation).

R40 and R41 Mesa software OpenGL headless opening renders were byte-for-byte identical at 640×360, Low-end and Balanced. The same 164,454 and 318,098 scene triangles were submitted. This was not an actual mobile FPS measurement.

R40's Android entry point never routed existing audio to a playback backend. R41 adds Android AAudio playback, existing PCM/cue providers, asynchronous workers, buffer writes, lifecycle pause/resume/close and diagnostics. Silent mock tests in SBCL/ECL verified title plan, rate conversion, partial-frame stereo pointer stride and actual mobile entry callbacks. No new scores or audio assets were made; physical device playback and FPS remain unverified.
