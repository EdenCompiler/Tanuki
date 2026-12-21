# R17 mobile parallel engine

R17 moves exploration simulation, scene preparation and EGL rendering to
separate lanes. Game values and frame descriptions cross capacity-one mailboxes;
the Android activity remains the sole owner of touch input and OpenGL resources.
Simulation advances at fixed 30 Hz when its lane meets budget; stale visual
snapshots may be superseded but never count as presented frames. Menu transitions
stop and join workers before loading a new mode. Pause/saving joins workers and
uses their last authoritative state. Third-party mods retain sequential execution
until they explicitly support parallelism. Interrupted sessions and worker
errors fall back to the sequential path.

The developer meter shows R17-PAR when the new pipeline is active and includes
the 90th-percentile actual presentation interval. Combined CPU stage timings
can overlap and should not be added to draw time to infer FPS. A p90 of 33.3 ms
or lower is the target, subject to real-device verification.

On the same 2-core, 3072 MiB address-space native ECL/Mesa software-rendering
benchmark at 1600 × 720, R17 produced 180 ordered frames and retained the exact
12.933992 m movement route. Median actual presentation interval: 75.67 ms
(R16 86.24 ms), p90 113.87 ms (R16 122.62 ms), peak RSS 342.7 MiB. Independent
earlier pipeline run: median 71.09 ms. CPU-only pipeline preparation median
13.83 ms, but that is not a rendered FPS measurement. The software renderer
competes for the same two host CPU cores, unlike a dedicated mobile GPU.

Tests passed: immutable record copies, 250 Euler transforms, 30 ticks of
persistent indexes, 49 serpent parts, 3750 exact supports, map geometry,
nonblocking input, deterministic ordered frames, mode exit and worker-error
fallback. ARM64 APK is signed and compiled; the Android lifecycle itself and
30 FPS still require a physical phone. R16 is the current main commit
81e9c51aa725a49ba0d0351fb88c85ee5558ee83.
