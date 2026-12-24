# 0.124 — Source architecture + touch-first Android

## Architecture

Reference worlds now use source room blueprints with authored cottage distinctions, the original hall seed and nonuniform hall scale, exact floor/ceiling heights, doorway dimensions, polygon footprints and scaled furniture coordinates. Initial and newly constructed reference buildings take the new plan; older saved native structures retain their existing dimensions and continue to load. The source room tag fits former Building padding (48 bytes unchanged).

The same plan controls native shell meshes, furniture, stair locations, resident entrances, floor support and collision. Source furniture uses ordered circles for its clearance, retaining native safe escape and animated door handling. Exact source wall-circle groups and door-circle positions are also generated for comparison; the runtime retains its existing swept wall/door tests rather than claiming identical source wall traversal.

`tests/export-r39-rooms.lisp` executes the original source; `tests/r39_rooms_test.c` compares:

- 150/150 physical room plans, including 6 halls;
- 300/300 ground/upper furniture slot layouts;
- 150/150 wall circle counts with first/middle/final coordinates;
- 150/150 complete five-circle door groups;
- 18/18 in-game initially built homes and authored planned hall plans.

## Mobile UI

The Android build has a dedicated touch-first HUD, not the PC keyboard strip. Circular icons and consistent outlines mark claw, cast, drum, dodge, jump and context interaction. A floating movement pad supports sprint; camera drag uses two axes; simultaneous pointers can move, look and perform independent actions. Spell slots, satchel, journal, grimoire, drawing, map, pause, hint, consumables and menu back are direct touch targets. Desktop remains keyboard-oriented.

Rendering and pointer routing share one aspect-aware target layout. The standalone `mobile_touch_test` exercises five display geometries, multiple simultaneous pointers and fixed-step input transfer. A 1600x720 mobile HUD capture was rendered with a desktop software-backed graphics driver for visual inspection, not a phone FPS benchmark.

## Release verification

All 102 non-audio core regression suites passed, plus the dedicated mobile-touch suite (103 total). Both desktop targets compiled. The ARM64 APK was compiled with Android NDK r27c and SDK 35, signed with a local preview key and verified with apksigner and 16 KiB zip alignment. Package `org.leaf.tanuki.touchpreview124` is distinct so an older installation and its private saves are not overwritten. It does not share the prior APK signing key; this is not a production signing identity.

Real phone installation, touch feel and FPS still need user validation. The screenshot is an actual native mobile-HUD render on desktop, not a simulated Moto G24 measurement.

Remaining parity: dynamic architecture placement, complete facade mesh/visual fidelity, all indoor navigation trajectories and integrated long-run game replay.
