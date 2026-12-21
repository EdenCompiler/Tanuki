# Civic roads (0.44)
The native port replaces a single settlement-wide road level with the
source Lisp village-roads and terrain roadbed model. Each village starts
with no built road sections; the blueprint is only a plan.

* Short independent sections and links to the doors of real buildings are
  selected by local demand, population and connection to existing work.
* Straw is gathered; stone, timber and tools come from local resource stocks.
  Each project reserves its materials before work. A resident is assigned
  a road-work destination; completion advances during working hours.
* Unfinished construction shows material piles and stakes rather than a road.
* Finished sections progress from straw to stone to regional paving.
  Petalbrook glyph paving, Sunreed terracotta, Whitepine frost stone,
  Lotus Landing boardwalk, Goldgrain cobble and Ironvale forge paving
  have different paint profiles and detailing.
* Stage-dependent width and raised cross-section (0.046 / 0.105 / 0.165 m)
  are shared by terrain support, the model, and map. Existing roads stay as
  physical infrastructure. The old town road level remains a summary for
  the railway availability system.
* Game save v11 persists the network, current projects and stock; terrain
  caches are rebuilt on load. The v5–v10 layouts remain readable.

`tests/civic_roads_test.c` verifies construction, physical support, upgraded
materials, mesh generation, and save/load. Real player routes use the normal
settlement-economy simulation with time advanced in 20-second turns and then
the regular locomotion and rendering path:

```
./build/tanuki --hidden --playtest --scenario road-growth --frames 150
./build/tanuki --hidden --playtest --scenario road-culture --frames 150
```
This is still a bounded regional construction simulation, not a complete
city planning or full traffic network.
