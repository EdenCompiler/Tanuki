# Ink and Motion

The animation overhaul is grounded in Leaf's procedural rig system, rather
than importing canned character animations. Physics, the fixed-timestep
simulation and input timings are unchanged.

## Poko

- Four independent terrain-sampled paw targets. During a stance, a paw stays
  at its world-space contact point while the character moves. Swing phases
  arc upward and forward; turn and reach limits release unreachable contacts.
- Gait advances with **realized displacement**, not requested speed or wall
  clock. The pace and support fraction blend between trot and sprint. Stops
  settle onto the terrain and collision-blocked motion stops stepping.
- Fixed-length analytic two-link IK produces the hip, knee and reachable
  ankle. This prevents stretch and preserves continuous limb connections.
  Airborne, roll and combat poses blend with the contact system rather than
  trying to plant a foot in mid-air.
- Acceleration/deceleration and turning add filtered weight shift, banking,
  ear and tail follow-through. Idle breathing, ear flicks, yawning, jumps,
  landings and gliding remain integrated with the rig.
- Claw attacks have a stronger wind-up and follow-through, with a short
  luminous stroke anchored to the **same solved wrist** as the visible claw.
  Right, left and tail-spin keep the existing combat timing and hit windows.
- Belly drum and casting use solved forepaw targets in front of the chest:
  alternating drum contacts and the two-paw casting gesture. Hind paws
  support the rear-up; dodges use the tucked articulated pose.
- Footstep sound and running dust derive from actual contact events rather
  than a separate distance counter, with a short coalescing window.

## Residents and dialogue

- Human and upright animal residents use distance-driven walk cycles, blink,
  nod and animate distinct arm/forearm gestures when their text is revealing.
  Listening and speaking are separate states; the player turns toward the
  speaker and gives a greeting/nod. The conversation camera evaluates nearby scenery footprints and chooses an unobstructed short shoulder view.
- Ground-walking animal rigs use travel distance for the gait and respond
  with head and tail gestures. Serpentine residents retain their continuous
  slithering mesh, and nod/tongue-flick during conversations.
- Dialogue uses the actual typewriter completion state. These are expressive
  procedural mouth/gesture cues, not phoneme-accurate speech animation.

## Internal engine

`leaf/motion.lisp` adds reusable `solve-two-bone-ik` and `gait-sample`:

```lisp
(multiple-value-bind (knee ankle clamped)
    (leaf:solve-two-bone-ik hip target pole upper-length lower-length)
  ;; knee and ankle preserve both requested segment lengths. CLAMPED tells
  ;; an animation controller when to release or replant an unreachable target.
  ...)
```

`tanuki/motion.lisp` manages immutable paw contacts and inertial state;
`tanuki/animation.lisp` builds scene-aware poses and solves the four leg
chains; `tanuki/models.lisp` renders the solved joints through the existing
model DSL. The public `tanuki-model` pose-only signature remains compatible
with gallery, workshop and cinematic code, with an optional live contact
target argument. Contact state is transient and reinitializes on load/teleport.

## Verification

```sh
sbcl --script bin/test.lisp
sbcl --script bin/motion-showcase.lisp
```

The showcase runs actual 60 Hz game inputs and optionally writes rendered
RGB frames at 30 FPS. It uses a close presentation camera to show the small
character's paws and gestures; dialogue uses the existing social camera.
It exercises acceleration, turning, sprint, leap/landing, sit/yawn, claw
combo, drum, dodge, cast and real NPC dialogue. It is not a live FPS benchmark.
