# Building forms and walkable rooms

The native building model follows the six culture palettes and the seeded
roof/floor plan of the Lisp reference. `Tanuki/room_plan.h` describes a shared
plan for the model, camera and walking collision. Circular Petalbrook forms
use a six- or eight-sided elliptical outline. The other styles use rectangular
rooms. Halls always have an upper floor, and some houses and shops have a
second floor. A round building carries a separate smaller turret rather than
intersecting a full roof with the upper room. Lotus Landing uses stilts and a
raised entrance deck.

Approach the stairs and press **E** to move between floors. Upstairs has its
own furniture, landing and support level. The room camera stays inside the
matching outline and widens its field of view. A wall cannot be passed by
walking off the upper platform. The doorway gaps, platform heights and
polygon footprint are shared by rendering and hero collision. Door leaf
opening/closing and furniture collisions are not yet ported; the doorways
are open and furniture is visual.

`make build/test-scenery_test && ./build/test-scenery_test` checks the
culture/role meshes, stair travel, floor support and wall constraints.
The PC renderer's `--playtest --scenario upstairs --frames 48 --capture file.ppm`
actually uses the in-game stairs and verifies that the player remains upstairs.
