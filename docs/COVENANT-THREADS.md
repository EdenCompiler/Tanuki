# Covenant Threads — worldbuilding update

The valley's human and animal cultures now tell a connected story through physical
places as well as dialogue. The opening chapter remains a bounded playable demo;
the eight new sites are optional discoveries, not extra mandatory objectives.

## Research and application

- [Adrian Bauer (D-Pad Studio), Level Design — Environment Stories](https://www.gamedeveloper.com/design/level-design---environment-stories):
  places have a purpose, a past and a relationship to neighboring places. Pair
  everyday village work with tangible evidence of the broken Covenant in the wild.
- [Ubisoft, Assassin's Creed Origins — Building Living Worlds Through Artificial Intelligence](https://news.ubisoft.com/en-us/article/1fBJdvSr4f7pMNH3EQ8Z2Y/assassins-creed-origins-building-living-worlds-through-artificial-intelligence):
  characters convey history through behavior and routines; distant simulation
  should be cheaper. A resident actually walks to each workshop, turns to face
  the bench and works there during the work shift.
- [Ubisoft Massive, The Division 2 — Why Massive Chose Washington DC](https://news.ubisoft.com/en-us/article/2V0Yy0NmJsEnp36V4RiVmd/the-division-2-why-massive-chose-washington-dc):
  visible changes to a familiar place can show how conflict affected its
  everyday function. Burnt grain, scraped names and abandoned objects record
  the failed pact, and returned pigments alter the scenes.

## Four regional stories

| Region | Roadside discovery | Living village craft |
| --- | --- | --- |
| Petalbrook | Split Spring: fence, cut stump and shared water | Lantern Guild's Workbench: shared craftsmanship |
| Whitepine | Watchkeeper's Empty Seat: an abandoned partnership | Two-Handed Observatory: shared optics and medicine |
| Sunreed | Two Cups at the Road Mark: remnants of a water oath | Caravan Compact Repair Yard: trade and repair |
| Lotus Landing | Two Paper Boats: folded notes from both peoples | Reed Archive: paper, records and signatures |

Approach a site and press Enter at the contextual prompt. The Lore journal keeps
observations and the map marks discovered sites. Revisiting after restoration
records a changed observation; paired sites also affect resident dialogue.
Market stock is read from the existing ledger and supplies visible at each
workbench are illustrative, not collectible. The current campaign pigment and
reputation determine the repaired scene. No free ink, equipment or reputation
is awarded for inspecting a landmark.

## Engine integration

`tanuki/heritage-data.lisp` holds the small authored data registry, while
`tanuki/heritage.lisp` defines inspection, procedural models and view behavior.
The population schedule uses safe authored worker positions. Sites share the
existing scene cache, physics, terrain and local view-distance rules. Terrain
preparation and vegetation exclusion provide space around each site without
changing the dungeon floor fix. Existing saves receive missing landmarks only
on load; there is no mandatory quest or world-state reset.

Tests cover unique placements, site clearance, worker destinations, discovery,
restoration and the marker journal. A real input-driven route from the title
screen visits the Split Spring, restores Petalbrook and observes the Potter
at the workbench. The normal campaign was also played through to its ending.
