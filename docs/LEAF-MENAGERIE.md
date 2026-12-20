# Leaf Menagerie — resident anatomy and animal locomotion

Each of the two animal settlements contains 24 distinct people:
14 upright animals, six four-legged residents (fox, tanuki and otter),
and four snakes. The human settlements are unchanged. All 96 people retain
their existing names, home lots, occupations, personalities, relationships,
quests and daily routes. Start a new game for the updated population.

## Authored rigs

* Upright animals now have outward-facing shoulder pivots, upper sleeves,
  elbows, forearms, articulated wrists, paws and thumbs. The old inward
  shoulder rotation made the sleeves disappear inside the clothes.
  Hips, knees, shins, and ankles are connected rather than floating under
  the robe. Hand-held work props follow the wrist.
* Quadrupeds have a closed implicit torso, species-specific head and ears,
  four jointed limbs, diagonal trot timing with planted stance and lifted
  swing, a hinged tail, and a small harness and saddle bags.
* Serpentine residents have a closed variable-radius swept body that changes
  shape through 32 shared poses and one resting pose. The traveling wave is
  tapered at the neck and tip, so the collar and head stay attached.
  Each shared mesh receives the resident's seeded color and clothing accents.
  This is a baked procedural pose atlas; it does not generate a fresh mesh
  every render frame.

## Code map

* `tanuki/frontier-data.lisp`: deterministic species and body-form assignment.
* `tanuki/population.lisp`: form, appearance, and form-dependent walking speed.
* `tanuki/cultures.lisp`: upright rig and wrist attachments.
* `tanuki/animal-rigs.lisp`: reusable gait function, four-legged rig,
  snake surface/pose atlas, and form dispatch.
* `tanuki/frontier.lisp`: mesh registration and actual NPC rendering.
* `tanuki/ui.lisp`: body form shown in Residents journal.
* `tests/world-tests.lisp`: population distribution, arm placement, gait,
  mesh topology, and snake deformation tests.
* `bin/menagerie-capture.lisp`: native OpenGL model and gameplay capture.

Locomotion shares existing village steering and ground sampling. The
serpentine surface is animated in model space, not a terrain-conforming
physics simulation. Characters still have the existing dialogue, work,
meal and social activity systems; animal body types are not combat classes.
