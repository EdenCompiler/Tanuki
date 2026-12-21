# Live interiors and cultural windows (0.40)

Source reference: `tanuki/building-interiors.lisp` and the original
architect facade/room plan. Earlier C interiors had decorative opaque
windows pasted onto a solid wall, furniture geometry generated separately
from collision, and only the outside proximity-based service menus.

## Leaf geometry

`mesh_revolve_profile` in Leaf/organic accepts a radial cross section
that doubles back inward. It generates both outer and inner walls,
closes the axis endpoints and preserves lip normals, so bowls, lamps
and ceramic jars can have a true cavity. The shop jars now use this
cached mesh, rather than stacked primitive cylinders.

The existing Leaf grammar/extrusion API (`geo_wall_panel`,
`geo_opening_frame` and `geo_opening_insert`) now constructs the actual
facade apertures of houses and civic buildings. Both faces of the wall
have inset frames, sills and mullions. Petalbrook uses rounded and arched
paper windows; human settlements use framed rectangular glazed panes;
Lotus Landing uses wide arches. The panes are thin, closed, material-
shaded inserts, not alpha-transmissive glass. Collision at the wall
remains intact; windows cannot be walked through.

## Room interaction

`Tanuki/room_contents.c` is the native shared semantic plan for furniture
and local service locations. The mesh builder and movement collision use
the same bed, table, bench, shelf, counter, hearth, partition, workbench,
anvil, crate and sack coordinates. Rounded rectangular clearances do
not consume the entire central aisle. Both ground and upstairs floors use
the appropriate plan. Existing overlapping spawns can escape.

Rest, trade, workshop, ledger and supplies actions are available at their
actual room service spot, with the HUD hint. Existing village reputation
and market restrictions are retained. The indoor camera rejects shelves
and partitions across its line of sight; Cho flies to one shoulder
instead of blocking the view. The ceiling lantern adds a real local light.
The original floor support and stairs interactions remain intact.

## Testing

`tests/room_contents_test.c`: 46 room configurations across all six
cultures, 352 watertight generated apertures, furniture collision/service
agreement and one watertight hollow ceramic vessel. Run
`--playtest --scenario room-shop` or `room-human-shop` to walk through
an existing shop's entrance and open the actual market service using
normal input. `--scenario upstairs` verifies a real second-floor visit.

Door leaves are still open passages, as before; interactive hinged door
state and optically transparent glass are not implemented in this pass.

Update 0.41: hinged doors are now implemented; see HINGED-ROOMS.md.
