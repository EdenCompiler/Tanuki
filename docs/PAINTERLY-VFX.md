# Painterly real-time spell rendering

Shared spell-volume and vortex rendering use code-generated, animated mesh surfaces. The style remains Tanuki's storybook illustration rather than a photographic simulation. Turbulent GPU vertex displacement, surface highlights, broken pigment and foam strokes, and small GPU-driven particle emitters provide moving detail without real-time volumetric fluid solvers. Each element retains its specific geometry and palette. The field size, collision model, lifespan and ink costs are authoritative gameplay state and are not changed by decorative geometry.

The approach draws on these professional references:

- [GPU Gems: Effective Water Simulation from Physical Models](https://developer.nvidia.com/gpugems/gpugems/part-i-natural-effects/chapter-1-effective-water-simulation-physical-models) — displace vertices using continuous wave functions, add finer surface detail independently.
- [GDC: Bleeding-Edge Effects on Mobile](https://gdcvault.com/play/1026744/Bleeding-Edge-Effects-on) — use approximations and flexible shaders, rather than expensive simulation for every effect.
- [Arm: Real-time 3D art best practices](https://support.arm.com/documentation/102471/0100/Additional-material-and-shader-best-practices) — limit transparent layers and particle overdraw, measure GPU workloads on target devices.

Vortex mesh groups are optional cache additions, allowing existing baked asset packs to generate only missing meshes without rebuilding the whole pack. OpenGL ES shader compilation is verified; physical-device frame rates require real Android testing.
