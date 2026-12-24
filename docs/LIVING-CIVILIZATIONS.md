# Chapter I — Living Civilizations

## Larger world
The terrain width is now 1,440 paces, rather than 960: 2.25 times the
square land area. The walkable radius expands from 462 to 702 paces.
Existing campaign landmarks and settlements stay where they were.

Two outer regions, Golden Basin and Ironwood Crags, contain Goldgrain and
Ironvale. There are six frontier settlements, three human and three animal,
144 distinct residents, 144 houses, and 12 productive farm plots. The existing
procedural village architecture, roads, palettes, resident profiles,
relationships and reputation systems still apply. The launcher's standard
terrain grid increases to 576 cells to preserve the old sample spacing.
Terrain site influence is now indexed instead of scanned per sample.

## Local economy
Every 20 live world seconds, the settlement simulation advances one turn,
whether the player is nearby or far away. Menus pause it; the Creative tools
can advance a turn explicitly. Training and competitive worlds are isolated.

| Settlement | Culture / specialization | Food source | Major exchange |
|---|---|---|---|
| Goldgrain | Human / Granary Assembly | Six grain farms | Grain to Sunreed and Whitepine; tools inbound |
| Sunreed | Human / Caravan Compact | Imports from Goldgrain | Textiles and trade |
| Whitepine | Human / Hearth Oath | Imports from Goldgrain | Timber and tools |
| Lotus Landing | Animal / Reed Covenant | Four rice and fishing plots | Food to Ironvale and Petalbrook |
| Ironvale | Animal / Forge League | Imports from Lotus Landing | Tools to the growers and artisans |
| Petalbrook | Animal / Lantern Guild | Two orchards + Lotus imports | Lanterns and fruit |

Every settlement keeps food, tools, population, hunger, displaced and lost
population totals. Living farm plots, seasons, labor and tools affect production.
Food is consumed according to population. Cargo is dispatched from the producer's
actual reserve, leaves its inventory immediately, and arrives the following
turn. Destinations can run out when a supplier's production or trade fails.
Other crafted goods continue to use the traditional market ledger. Purchases
of rice/grain decrement the shared stock; availability is capped by it.
Varying shortages raise food prices and suspended/ruined markets cannot trade.
Hunger first causes shortages, then famine; aggregate population decreases
through displacement and famine. NPC population representatives disappear
from normal routines/interactions as the number of surviving residents falls.
The ledger's displaced count is cumulative; refugees are not yet individually
navigating between distant settlements.

## Destruction
Claws and belly-drums hit local buildings. Projectiles and moving fields
use actual collision checks; arcane or fire fields damage structures within
their volume. Each house, hall, gate, well, stall, garden, field and lantern
has durability. Once destroyed, it displays procedural rubble and loses
its original static collider. Destroyed farms stop producing food. A destroyed
hall interrupts production/trade and destroys local food/tool reserves; cargo
already in transit remains in transit. Player-caused destruction damages
reputation (Creative is a separate unrestricted test world).
Fire and strong arcane fields also clear local plant/rock scenery in persistent
patches; their natural colliders are removed. Neither the terrain heightfield
nor protected main-story shrines/ruin masonry are arbitrarily excavated in this
version. This keeps quest-critical areas and authored dungeon floors stable.

## Player tools
- **F8** opens the Civilizations ledger from exploration, with one detail page
  per settlement showing reserves, production, consumption, trade, population
  and supplier dependencies.
- **Legacy developer sandbox (no longer exposed in Extras) → F7 Tools**: travel to a biome, open the ledger,
  raze the current settlement, or advance the economy a turn. These last two
  direct controls are sandbox-only. Normal gameplay uses damage and live time.
- Destruction, crop viability, convoy queues, food, hunger and population
  persist in the world flags/entity properties and normal saves. A new game
  starts with intact settlements; no changes are made to the user's existing
  save files automatically.

The economy is deterministic and offscreen. Tests cover supply failure, actual
fire-field destruction, crop loss, matching wreck collision, cleared vegetation,
population consequences and save/reload.
