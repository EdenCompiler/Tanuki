# Matterweaving (0.42)

The C port now uses a shared material-body simulation inspired by the original
Lisp world-physics and physics-laws modules. It does not depend on a Lisp runtime.

* Leaf/physics.c: fixed-step prop motion, slope gravity, static friction,
  rolling/sliding, air drag, restitution and natural/arcane momentum ceilings.
* Tanuki/matter_props.c: source-inspired crate, barrel, hollow pot, rock,
  arcane rock and log geometry and deterministic physical prop placement.
  Rocks rotate in the travelled direction rather than merely translating.
* The world uses the same physical door leaves and room wall geometry for
  prop sweeps; closed doors block props. Timed physical law edits remain
  available to the spell runtime.
* Sandbox includes natural objects for creative experiments; the story
  reuses ordinary movable settlement slots to preserve quest capacity.
* Save v9 preserves prop orientation, with prior versions still readable.
  Mods and creative placement support crate, barrel and pot.

Run `make test` for deterministic material, slope, bounce, momentum and
door tests, and `make test-visual` with an available GL context for the
rendered UI/scenes. A real engine playtest is available with
`./build/tanuki --hidden --playtest --scenario matter-play --frames 180`.
The captured run moves the character, casts Lift and Push, and verifies
that a crate travelled 4.21 metres and lifted 0.61 metres.
