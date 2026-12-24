# R47 animal contact and expression pass

The hero's four paws are independent immutable world-space contacts. The
walking cycle advances by actual displacement through creep/diagonal
trot/gallop phases. Swing destinations are latched at lift-off, with bounded
replanning on sharp direction changes. An unchanged stance anchor reuses the
same contact record and needs only a height query. The animation tracks
filtered fore/back and cross-slope terrain pitch, roll and support height, and
keeps the original two fixed-length segments per limb. The body sits lower
during locomotion so the short legs can reach ground contacts without
stretching. Non-attacking paws retain support during action wind-up.

The animation layer adds breathing/nose lifts, less synchronized blinks/ear
flicks, turn anticipation with counterbalanced tail, inertial secondary motion
and landing compression/rebound. Turn reversals damp more responsively;
takeoff blends promptly; the dodge begins with a small compression but keeps
its original action/iframe timings. The serpent shares the same movement
response, has phase-coherent idle/slither selection, shoulders attached to the
torso's rotation and arm anticipation with exact two-link constraints.
The optional :contact-rig NIL skips quadruped sole work for serpent.
No new meshes or textures, no change to magic/gear.

Reproduce:
    sbcl --script bin/r47-animal-motion-check.lisp
    LEAF_R47_RENDER=1 sbcl --script bin/r47-animal-motion-check.lisp

Run through actual player-step, not a detached animation generator. Four 300-step
flat/20%-slope walk/run fixtures at 60 Hz checked 1,658 planted contacts and
4,800 two-segment leg poses. There were no planted targets >1 cm from the
solved ankle; worst 7.44 mm and mean consecutive planted-foot slip no more
than 0.03 mm. The turn/jump/dodge 240-step route verified all states, 1.461 m
jump apex, 17 contact beats, monotonic contact serial and no sole sampling
while airborne/rolling. Serpent 90-step route verified 180 two-bone arm poses,
valid body sample keys, real model parts and no unnecessary paw casts. The
accompanying image is an unretouched rendered pose lineup from these steps.

Performance claims are measured logical terrain-height calls, not phone FPS:
6,548 calls over 300 walking frames and 7,196 over 300 running frames,
including player collision/floor queries. No physical Android device tested.
