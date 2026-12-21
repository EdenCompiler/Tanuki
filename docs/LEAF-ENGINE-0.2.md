# Leaf 0.2 engine update

Leaf core and Leaf-GL are now 0.2.0; Leaf Audio is 1.1.0. The game remains a
separate module consuming immutable frame packets.

## Rendering / UI / performance
- Mesh generation-aware caching: a procedural mesh that changes while retaining
  its public key invalidates dependent VAOs. Distinct same-key variants in one
  frame no longer corrupt each other's index buffers.
- Stream buffers reserve capacity geometrically and update only changed data.
  Unchanged UI skips tessellation and upload. Empty streams are safe.
- Visibility bounds reuse packed geometry; static tile merging respects mesh
  generations. Native post-process/UI quality profiles remain independent.
- Concave vector UI shapes use triangulation rather than a convex-only fan.
- Renderer stats report mesh/instance uploads, transferred bytes, visible
  instances and pass batches. The game performance meter shows transfer counts.
- Changed procedural texture specifications refresh their GPU textures.

## Physics / clock / geometry
- Swept-circle time-of-impact collision and tangent sliding eliminate end-point
  tunnelling; player movement and physical objects now use the solver.
- Slab ray/AABB intersection, degenerate capsule handling, robust coincident
  circle separation and exact spline endpoints.
- The fixed-step clock ignores backwards wall-clock time and retains the
  fractional remainder when catch-up must be capped.
- Arc-length resampling and optional equal-distance cross-section placement in
  flex sweeps (used by snake bodies and the Redactor's staff crown). Mesh
  validation detects malformed packed attributes.

## Animation / particles / textures
- Reusable looping or clamped motion channels with binary-search sampling,
  scalar/vector interpolation and shortest-arc quaternion rotation.
- Equal-distance ribbon sampling for curved magical effects.
- A small stratified procedural field antialiasing filter for high-frequency
  generated material textures.

## Compiler / mods / audio
- GLSL chunk includes detect cycles and excessive nesting before compilation.
- Mod source readers limit size and structural complexity, inspect vectors,
  reject cyclic forms, and detect duplicate dependency identifiers.
- New math/physics/animation utilities are exported to the modular mod API.
- Spatial sound has smooth distance falloff and stable close-range stereo pan.
- Linked dynamic peak limiter and optional dynamic score mastering; audio DSL
  rejects duplicate options. The legacy static ceiling remains the default.

## Validation
Run the CPU suites:
    sbcl --script bin/test.lisp

Run the native renderer smoke tests with the project's CFFI dependencies:
    sbcl --script bin/engine-upgrade-check.lisp

The renderer tests verify native GL output, independent same-key mesh variants,
hot-reload rebinding, stream capacity reuse, concave UI area, and zero uploads
for unchanged geometry. Software-rendered smoke tests are correctness checks,
not a benchmark on the player's actual hardware.
