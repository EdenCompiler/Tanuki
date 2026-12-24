# R39 living world registry and off-screen simulation

0.151 extends the existing resident, family, needs, social, ecology and navigation ports. It preserves the C game's existing interfaces and spell languages.

## Registry

The original source starts the living world at entity ID 932. Citizens born after initialization and newborn wildlife now use one monotonic living-entity allocator. The citizen profile serial remains distinct. Resident ordering uses the source entity identity for family selection, assignment to work sites, schedules, social meetings, removal, and refugee selection. Animal IDs and biological parent IDs persist independently of recycled actor slots. The source ecology tick processes a snapshot in entity order, including the source ID-based newborn sex, rather than actor array order.

Refugee quotas are handled after outgoing residents leave. A destination selects the oldest eligible refugee in the same culture regardless of which settlement contributed to the aggregate refugee supply. Family, name, appearance, social memory and identity survive; the immigrant no longer receives a slot-dependent positional offset. If no eligible refugee exists, an adult settler fills the vacancy. 

Residents outside the active actor budget retain their own routes, position, activity, relationships, work/home assignments, and door state. A staggered off-screen step performs street routing and transitions through doors; promoted residents inherit route state. Wildlife already moves independently of camera visibility, and now updates biological age using its saved birth clock. Save format v60 appends the new state, maintaining the v59 prefix reader; pre-v60 saves reconstruct approximate historical IDs without changing names.

## Evidence

- `tests/export-r39-living-replay.lisp` executes the original Common Lisp source to export interleaved resident/animal allocations.
- `tests/r39_living_replay_test.c` checks 24 interleaved living allocations, parent linkage, source sex, reused slots, refugee ordering, dormant movement, and a save/load checkpoint.
- Existing source fixtures cover 768 citizen profiles, 72 family/birth records, 102 housing assignments after destruction, 360 age/needs/pay cases, 600 resource regrowth cases, 120 animal condition cases, 60 breeding cases, 720 social encounters, 264 animal decisions, 180 wildlife motion cases, 1,680 resident destinations and 600 street routes.

## Explicit limits

The living ID allocator matches controlled living-only allocation order; nonliving entities (dynamic architecture, encounters, projectiles, loot and other world objects) still have their own native registries, so arbitrary cross-domain ID traces may diverge. Active wildlife still shares the bounded actor pool, while cold residents use a separate bounded census. Dormant residents route and socialize but are not yet included in every wildlife-predation or combat target query. Physical trajectories in mixed populated worlds and long-duration replay still require independent verification. This is not a claim of complete whole-world parity.
