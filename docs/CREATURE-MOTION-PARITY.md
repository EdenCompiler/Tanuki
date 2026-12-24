# Leaf Motion: creature and village animation (0.34)

Reference: clean Lisp `tanuki/creatures.lisp` (FOE-LOOK, FOE-ROOT,
FOE-GAIT), `bestiary-models.lisp`, `animal-rigs.lisp` and resident rhythms
from `population.lisp`. Leaf/motion.h is the shared native C curve/IK API.

## Runtime

`Tanuki/actor_pose.h/.c` defines two small procedural channel records
using the Leaf pose DSL: FoePose and ResidentPose. A transient ActorMotion
observes a creature's identity, health, actual movement, shield, attack
and recovery timers once per application update. It stores no gameplay
authority and is not serialized. Identity reuse, load and time rewind reset
its history. Hit-stop freezes the world-clock based channels.

The source windup, strike and recovery curves are adapted to the C combat
timeline, where the warning endpoint is the real hit. The contact ramp
ends at that endpoint and recovery uses the actual duration captured
from the simulation (including trial difficulty). Hit recoil, breath,
shield opening, spawn emergence and death shrink apply to the assembled
model with consistent normals. The anchored Kakko neck is excluded from
whole-body scaling to keep the connected boss anatomy.

Starter foes use source-specific behavior: Imp arms pull back and lunge,
Shellback has six planted/swing legs and hinge-opening armor, Spitter's
two stalk joints lean and recoil with its sac, Dash gallops and paws.
Large Mantis, Warden, Sentinel and Redactor rigs use the shared fixed-length
solver and distance-driven stance/recovery targets. Rival and punctuation
foe animations now read the same committed attack curve.

## Citizens

The existing civilization schedule controls idle poses at actual workplaces.
The resident layer distinguishes craftworker arm strokes, forager reach and
lean, merchants, caretakers, scribes and gate watch. A conversation uses
the existing typewriter state for voice, greeting and nods; head and arm
joints, hands and props are transformed together. Humanoid legs use
fixed-length IK and the source stride profile. Quadrupeds nod, have speech
tail follow-through, and reuse the shared gait. The serpent head uses source
blink and nod without changing its legless silhouette.

This work does not change attack damage, AI scheduling, settlements, saves,
or the player combo from v0.33. The animation system is still being expanded:
full source boss/citizen motion and mesh-by-mesh deformation parity are not
claimed.

## Tests

`make test` includes `actor_pose_test` with contact and recovery
timing, identical-time freeze, hit recoil, birth/death, identity reuse,
rewind, job/speech differences, and real rig geometry. The native
`combat-parity`, `combat-serpent`, and `resident-motion` gameplay
scenarios report live animation state counts. Resident-motion places the
player near a real scheduled worksite; ordinary interaction input opens
dialogue. No animation is inserted by the recorder.
