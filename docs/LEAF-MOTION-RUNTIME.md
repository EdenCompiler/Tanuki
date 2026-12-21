# Leaf Motion — native procedural and skeletal animation

The C game no longer needs each model to invent its own attack envelopes.
This module is a port of the supplied Lisp reference's `leaf/motion.lisp`,
`tanuki/animation.lisp`, and quadruped gait portion of
`tanuki/animal-rigs.lisp`. It runs in standard C11.

## Engine API (Leaf/motion.h)

- Immutable scalar, vector and quaternion tracks with validated ordered keys,
  binary-search sampling, endpoint clamp or explicit-period wrap, negative time,
  linear and smooth interpolation, and shortest-arc quaternion SLERP.
- A sparse `LeafRigClip` binds translation, scale and rotation channels to a
  `Skeleton`. Rest values fill untouched channels. `leaf_rig_crossfade` mixes
  two independently timed clips with optional per-bone masks. Validate assets
  once on loading; sampling uses no heap allocations.
- `LEAF_POSE_TYPE` generates a compact, readable float record, its default
  initializer, and a function that blends every declared channel. This is
  the C DSL counterpart of Lisp's `define-pose`.
- `leaf_motion_window`, `leaf_motion_blip`, `leaf_secondary_wave`,
  `leaf_contact_phase` and `leaf_stride_target` provide continuous motion
  curves and contact/swing timing.
- `leaf_solve_two_bone` returns both solved joints, with exact segment lengths
  and deterministic fallback for impossible or collinear targets.

Example:
```c
#define MY_POSE(X) X(look,0) X(breath,0) X(size,1)
LEAF_POSE_TYPE(MyPose, MY_POSE)
MyPose a = MyPose_rest();
MyPose b = a; b.look = .5f;
MyPose mixed = MyPose_blend(a,b,.3f);

static const LeafMotionKey keys[] = {
    LEAF_SCALAR_KEY(0,0), LEAF_SCALAR_KEY(.24f,1),
    LEAF_SCALAR_KEY(.4f,0)
};
static const LeafMotionTrack curve = {keys,3,LEAF_SCALAR,false,true};
// Validate once, then sample independently of the renderer.
float amount = leaf_track_sample(&curve,.12f).scalar;
```

## Game integration (Tanuki/poses.h and poses.c)

The original 41-channel TPOSE is a compact C record, separate from the
gameplay physics, model geometry, and renderer. Locomotion uses travelled
distance, speed, airborne/vertical velocity, landing, rest and contact gait.
The source's exact procedural expressions produce cast, glide, right claw,
left claw, tail-spin, drum, roll and hurt targets. They are layered through
the original smooth action envelopes, with special handling of the full
spin angle so a recovery cannot unwind a turn. Dialogue adds the source
greeting/nod/readiness layer.

The Poko model reads the pose for body squash/lunge, head look and blink,
ear flick, wag/curl, gourd sway, leaf elevation/spin/emission, gestures and
roll. The actual fixed-length paw solution remains authoritative on the
terrain. Source contact gait and turn/acceleration lean use persistent
world-space paw anchors. Serpent reads shared expressive channels, adapts
them to its legless serpent-tail locomotion, and
keeps terrain-conforming tail support. Quadruped wildlife and resident leg
targets use the same source stride and solve functions. No model-specific
Lisp runtime is needed.

The pose runtime uses normalized time from the existing v0.32 combat
state, so contact and VFX remain synchronized through hit-stop and buffered
combos. This pass preserves the C model geometry and gameplay rules;
rendered anatomical equivalence and every NPC/enemy animation are still
ongoing parity work. The generic skeletal channel API is usable by future
Leaf rig assets; current hero meshes use the procedural channel rig.

## Verification

Run `make test` (includes `motion_runtime_test` with 505 pose samples,
all channels checked for finite values, direction symmetry, source
contact values, looping/smooth scalar tracks, actual quaternion SLERP,
sparse skeletal clips and masked crossfade, exact lengths for constrained
and degenerate IK). The live motion and combat routes from the native game
exercise the visible poses instead of a prerecorded animation.
