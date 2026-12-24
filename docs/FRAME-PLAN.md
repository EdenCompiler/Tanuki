# Leaf camera-aware character frame plan (0.39)

The Lisp engine's `leaf/frame.lisp` defines a renderer-neutral description
of draw subjects, while `leaf-gl/visibility.lisp` separates visible scene
objects from shadow casters. Native C already queues immutable render
commands and cached scenery buffers. This pass adds a render-only planner
for animated characters, without changing simulation, species or saves.

* `Leaf/frame_plan.h/.c`: stable subject IDs, camera-space projection,
  conservative sphere visibility, projected pixel diameter and a deterministic
  priority order. Active dialogue/training actors come first, then visible
  attackers, then screen prominence. Offscreen nearby actors can remain
  simplified shadow casters.
* Three geometry tiers are selected from the actual screen projection,
  independent of input creature array ordering. Per-slot history keyed by
  spawn identity adds 14% hysteresis around thresholds. The budget can
  conservatively reduce detail sooner for a crowded frame.
* Ink contours are reserved for prominent actors; expensive small animals
  are sampled more cheaply first. Each complete actor is submitted to the
  ink or plain pass, never split across the two. The low-end ink pass has
  a strict 170,000-vertex budget. Full-scene budget is a detail target,
  not a hard cull limit: visible actors must not disappear.
* `mesh_append_vertices` bulk appends a separate triangle range for an
  object that cannot fit the ink allocation; it does not add a new GL
  dependency to the CPU planner.
* Fox/wolf/deer detail now affects the same source torso, facial geometry,
  sculpted ear, limb, hooves/paws and tail sampling. The skeleton, pigment
  and contact positions are unchanged. Tiny rabbits and birds keep their
  source sculpts but use the cheaper sampling before a full-detail portrait
  would consume the contour budget.

## Verification
`tests/frame_plan_test.c` checks priority, camera visibility, hysteresis,
spawn identity, atomic ink routing and three-tier bounds. Native fox
geometry at the same pose is 12,372 / 26,160 / 53,256 vertices; the far tier
uses 77% fewer vertices than the full tier.

At the same 1280x720 Quotation Wood photo camera, seed and simulation time,
v0.38 queued 492,510 streamed vertices; v0.39 queues 288,570 (41.4% fewer).
Drawn triangles (including ink passes) change from 601,578 to 502,458.
All five visible woodland actors receive an ink pass, and the shadow-only
subject remains plain. This is a deterministic geometry comparison, not
a hardware FPS guarantee.

The engine still CPU-builds animated triangle ranges. Full GPU instanced
skinning, persistent instance-buffer caching and complete Lisp frame
protocol parity remain separate future work.
