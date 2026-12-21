# The Living Frontier

The playable terrain is **960 × 960 paces**, twice the old width and four times the square's area. The circular walkable boundary is now 462 paces from the centre instead of 222. The old Hollow and all five Margins keep their locations, puzzles, NPCs, and enemies. No loading screens separate the regions.

| Biome | Settlement | Coordinates | Landscape |
|---|---|---|---|
| Moonpetal Orchard | Petalbrook | (-310, -95) | Blossom groves, mixed woodland, petals |
| Amber Steppe | Sunreed | (320, 100) | Golden grass, red stone, dunes, dust |
| Whitepine Tundra | Whitepine | (-80, 330) | Snowy ridges, pines, frost and snowfall |
| Lotus Fen | Lotus Landing | (185, -310) | Willow groves, marsh and dry islands |

## Explore

All four settlements are marked on the map, even before discovery. Visit the center to unlock its waystone. Use **M**, select a discovered settlement, and press Enter to travel back. The terrain has raised trails and curved, terrain-conforming paths leading into these biomes. Each town has a small market, five solid exterior houses, lanterns, a lore scrap, three residents, and nearby wildlife.

Residents walk between homes, the market and gathering spaces according to the live world clock. Hares wander and run away on approach; birds circle overhead. Each frontier beacon triggers a local three-foe encounter when approached. Clear the raiders for coins, praise and ink; the beacon becomes available again after 90 live seconds. Leaving the encounter area causes the raiders to disperse. The world pauses during Glyphcraft as before. Villages are non-instanced outdoor settlements; homes have collidable exteriors, not enterable interiors.

## Implementation

- `tanuki/frontier-data.lisp`: region and settlement data.
- `tanuki/frontier.lisp`: procedural roof/gable meshes, village models, resident animation and schedules, wildlife behavior, event state, and mod registration.
- `tanuki/terrain.lisp`, `tanuki/flora.lisp`: extended terrain limits, village plateaus, roads, collision circles and 48-pace spatial rendering chunks.
- `tanuki/chart.lisp`, `tanuki/ui.lisp`: larger map, village pins, discovered waystones.
- `tanuki/weather.lisp`: four regional climates.
- `tests/world-tests.lisp`: frontier regression and original campaign tests.

The native renderer is still a separate Leaf/OpenGL module, and all meshes and materials are generated in code. Stock terrain/scenery templates share immutable data; modded worlds rebuild their data independently. Use `sbcl --script run.lisp` to play and `sbcl --script bin/test.lisp` to run the tests.

**Verified:** 105 Leaf tests and 497 game tests passed. All four outer approach routes stayed above the wading limit.
