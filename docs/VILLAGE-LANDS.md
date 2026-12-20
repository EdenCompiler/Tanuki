# Village Lands

## New settlements

Each of the four frontier settlements (Petalbrook, Sunreed, Whitepine and Lotus Landing) is now generated as a walkable neighborhood rather than five isolated houses.

- 24 homes per settlement (96 total), with deterministic size/lot variation and home, workshop and storehouse details.
- 12 residents per settlement (48 total in this historical release; the Population update expands to 24 each). Keepers, couriers and foragers retain their original dialogue, shops, quests and reputation rules. Additional residents have distinct roles, homes and street-lane schedules; a first greeting gives modest local trust. All new residents begin at separate positions.
- Nine connected road/plaza ribbons, a gate aligned to the incoming trade trail, a central market square with six stalls, street lanterns, a well, a communal hall, and four small gardens per settlement.
- Region-specific architecture remains: round orchard cottages, adobe steppe homes, snowy timber gables, raised fen houses. Street geometry, town placement, collision footprints and the minimap share the same deterministic network.
- Settlements occupy raised, walkable terrain with a wider discovery/reputation radius. Existing wildlife, local raids, quests and travel rules remain. The photograph camera can now pull back to 86 paces to view larger settlements.

The world is still generated from Lisp code. Start a new adventure to enjoy the expanded settlements; old save worlds retain their original placed entities. No save migration is required by this release.

## Smooth cartography

The world overview is now drawn with 15,488 gradient triangles sampled from the real heightfield, plus vector elevation contours, softly interpolated biome colors and fog, and actual roads. Village names and known landmarks use vector symbols. The minimap uses 1,656 smooth triangles, terrain-projected roads/structures and a more finely tessellated circular rim. Pin visibility remains tied to the original exploration bitset; no hidden locations are made visible by the fog feather. The field and overview map use the same coordinates.

Leaf now composites the world and UI through an independent four-sample RGBA8 framebuffer and resolves it to the final image. This anti-aliases UI silhouettes even if the 3D scene uses a single sample. Vector discs have twice the previous angular tessellation. The native test `bin/ui-aa-check.lisp` renders a white disk on black with a 1-sample scene and checks for intermediate coverage pixels in the 4× UI target.

## Validation

- Engine: 105/105; game: 537/537 (642 total).
- Native UI anti-alias test: 104 partially covered edge pixels, 1,904 opaque pixels, OpenGL error 0x0.
- New tests verify expanded house/resident counts, independently addressed resident starts, non-overlapping lots, road topology, native model parts, ongoing trust/social play, interpolated fog and gradient map.
- `bin/village-lands-capture.lisp` records actual keyboard-driven village travel, zoom, photo-mode overview, and world map. Scene cuts stage different settlements; movement is the game's simulation.

## Source modules
`frontier-data.lisp` defines deterministic lot/street/route generation. `frontier.lisp` installs buildings and resident schedules, and `flora.lisp` emits terrain-following street meshes/colliders. `terrain.lisp` makes the walkable village base. `minimap.lisp` consumes shared network data, renders gradients and contour segments, and reads fog. `leaf-gl/gpu.lisp` and `leaf-gl/renderer.lisp` provide the multisampled post-composite UI target.
