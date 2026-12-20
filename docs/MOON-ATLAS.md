# Moon Atlas

The minimap has been rebuilt, not merely recolored. It is a circular, north-up cartographic view that follows Poko's fractional world position continuously. It uses the same generated terrain mesh as the 3D world and the same centerline function as the visible village trails.

## Controls and reading the map

- **B** (or click the range at the bottom-left of the minimap) cycles close, trail and wide views: 36, 60 and 96 paces from the center. Close is the default. The chosen range is saved as a preference.
- **M** (or click inside the map) opens the world chart; waystone travel still requires choosing a destination and then activating Travel.
- The large cream arrow is Poko's actual facing. N/E/S/W are fixed compass directions.
- A gold diamond marks the current quest when it is in range; a gold arrow points toward a more distant goal. The distance is shown beside the map.
- Gold house icons denote villages/waystones, violet shrine icons denote unrestored shrines, teal dots mark known residents, and red diamonds mark nearby charted hostile creatures or active events. Pink/ochre/blue/green footprints are actual village houses and stalls. Small engraved obstacle triangles use actual static collision locations.
- Roads are shown only on charted sections. Terrain outside explored cells has a subdued watercolor wash; hidden local landmarks remain hidden, and the existing world chart keeps its known village silhouettes.
- Settings still allow the minimap to be hidden. In Compact mode the separate top compass is only drawn when the map is off, so there is no duplicated navigation panel. Full HUD uses the same circle.

## Implementation

`tanuki/minimap.lisp` contains cartographic projection, actual heightfield triangle sampling, gradient fill, contour extraction, circle segment clipping, biome palette, roads, obstacles, landmark symbols, quest bearing, and compass.
`frontier-road-point` in `tanuki/frontier-data.lisp` is used by both `flora.lisp` and the atlas: this guarantees that the 3D road and the drawn road agree.
`leaf/frame.lisp` and `leaf-gl/font.lisp` add a native gradient triangle widget; interpolated colors are batched using the existing vector UI renderer. No external bitmap textures are necessary.
`tanuki/ui.lisp` and `ui-actions.lisp` contain the compact/full layout, range click target, corrected north-up chart transform, and familiar world map entry point. The fog bitset is read-only for minimap rendering; exploration, saves, travel eligibility and actual gameplay are unchanged.

## Verification

Seven new regression tests cover cardinal transforms, fractional coordinates, circle geometry, road clipping, terrain mesh sampling, range input/persistence, fog/discovery, and facing. Full release test results: 105/105 engine, 532/532 game, 637 total.
`bin/moon-atlas-capture.lisp` records native gameplay at 1280x720, including actual movement on a generated trail, the zoom key, additional biomes, and the journal chart. Teleports are used only to stage separate capture scenes.
