# Hinged room doors and support (0.41)

Source reference: `tanuki/building-interiors.lisp`,
especially `room-door-parts`, `room-action`, and `room-player-step`.

## Shared door state

* A compact `RoomDoorState` per existing building stores its seed,
  current signed angle, opening direction and target. It is append-only
  in save version 8; versions 5–7 retain their existing prefix and load
  the new private state closed. The state is reset for destroyed or
  unbuilt structures. It contains no pointers.
* The door's hinge and free tip are computed by `room_door_segment`.
  Both animated plank/brace/knob geometry and collision use exactly that
  segment. Circular clearance is checked along a movement segment with
  smaller samples, so a fast movement cannot simply tunnel through.
* E at the entrance opens or closes the entrance. Doors swing away
  from the player who opens them, with a 1.5 radian travel. If the player
  blocks the swept closing trajectory the door reopens. Closing while
  standing in the threshold is rejected. Opening can stop against the
  player's collision body until there is clearance.
* Dynamic doors are emitted independently from the expensive static
  civic mesh cache. They retain real shadows and illustrated outlines.
  The upper-floor cutaway hides the ground-floor door.
* Interaction prompts are now emitted during the actual HUD pass;
  previously room hints were drawn too early in the scene-light pass.

## Indoor support

The original polygonal footprint, step/ramp threshold, furniture
clearance and E stairs travel are retained. A ceiling headroom clamp
prevents ordinary jumps from accidentally crossing the upper floor.
NPCs do not autonomously operate doors in this pass.

## Verification

`tests/room_doors_test.c` verifies closed doorway blockage, animated
opening, open passage, unsafe closing rejection, swept obstruction
reopening, save/load and v7 prefix compatibility, and headroom.
The `room-shop` and `room-human-shop` real input routes now start outside
with a closed door. They open it, walk inside, access the counter,
return outside and shut the door again. `upstairs` still reaches and
retains the second-floor support.
