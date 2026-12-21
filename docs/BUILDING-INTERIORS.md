# Enterable settlements

Every one of the 144 residential/commercial parcels and all six town halls
uses ROOM-SPEC and ROOM-LAYOUT to produce an actual furnished interior,
including future construction sites once built. Outdoor stalls and wells are
open-air structures rather than fake enclosed buildings.

The plan supplies a rectangular or polygon outline, a measured entrance,
floor levels, upper-storey dimensions, and semantic furniture slots.
Ground-floor shells have real jambs, lintels, a doorway and windows. The
hinged door is independently rendered and closed doors block the movement
solver. Enter toggles it when standing at the entrance. Physical wall
segments and the same blueprint dimensions replace the former solid disc
collider. A camera stays below the ceiling inside the actual world; there
is no loading into a duplicate scene. Raised floors use the actual floor
height, and built furniture has collision appropriate to the current floor.

Upper storeys have a furnished room and a stair access prompt. Selecting
the stairs moves the character to the other floor in the same building
and retains the correct floor support and camera; the stair interaction
is deliberately not a full continuous multistorey rigid-body simulation.
The current floor and open door state survive saving.

Different functions are readable both outside and inside:
- Homes/cottages: beds, tables, stools, shelves, storage chests; rest at the bed.
- Stores: green hanging coin/bag sign, striped awning, display counter, goods
  shelves; actual village trade menu uses local stock and reputation.
- Workshops: crossed-tool sign, workbench, anvil and craft access.
- Storehouses: gold crate marker, sacks and stacked crates; inspect real stocks.
- Town halls: distinctive banner, council table, seats, village ledger.
The minimap distinguishes these roles. Existing culture-specific shapes and
procedural material library remain in use.

Growth now counts only residences toward available beds; more prosperous
villages construct shops, workshops and storehouses. Destruction removes
the actual walls and door, and unbuilt parcels remain non-solid/invisible.
Room geometry is cached and furnished parts render only near the player.
