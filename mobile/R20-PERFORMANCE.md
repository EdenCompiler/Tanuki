# R20: exploration stability and mobile rendering

The owner reported 12 FPS on a phone and a freeze after walking away from the starting area. Physical 30 FPS and the reported freeze are not yet verified as resolved.

## Changes

- Retain recently visited scenery packets for 90 scene epochs with an oldest-first 400-batch soft cap (never evict the current visible set). Remove expired packed CPU/GPU resources and expose packet cache-miss counters.
- Bound simulation lead over the presented scene to three commands. Slow chunk preparation cannot leave the player arbitrarily far ahead of the visible frame. The Android looper reports a slow scene after two seconds.
- Replace the render-error branch that parked the looper until destruction with a bounded EGL recovery/retry. Preserve the simulation snapshot and handle window recreation from the lifecycle pump with a one-second backoff.
- Ahead-of-time compile the existing creature, village, and witness model DSLs. Reuse exact local terrain samplers for support bounds and vertex scans; apply a vertical correction directly to all homogeneous matrix columns.
- Keep original screen resolution, terrain collision, animation geometry, and native grading.

## Verification

- A 900-frame ordered touch route on ECL 26.5.5/Mesa GLES 3.2, limited to two host CPU cores and 3 GiB virtual address space, traveled beyond 100 world units from the origin, ending 77.44717 units from the start. All 900 frames completed with no GL errors. This is not ARM-phone emulation or physical-device FPS.
- An injected EGL creation error retried only after the deadline and recovered. The test is a host lifecycle fixture, not a real Android context-loss test.
- 294 model-part support depths matched R19 exactly; 3,750 terrain/road support samples still matched.
- Reproduction: `python mobile/benchmark-low-end.py --travel --frames 900 ...` with prepared ECL, stock native library, current native library and game asset HOME. The script identifies host measurements as surrogate results.
- Native ARM64 library and signed Android package verified, with the same app package and signing key as R19.
