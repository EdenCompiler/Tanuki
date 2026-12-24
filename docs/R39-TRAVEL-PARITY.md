# R39: Wayfarer travel parity

Source: original R39 `tanuki/traversal.lisp`, `player.lisp`, `terrain.lisp`,
`chart.lisp`, `gear.lisp`. Seven authored caches and their original hints.
Seekpath costs one ink, discovers uncollected marks at planar range <=90 and
charts each cache's surrounding cells, including repeated reveal calls.
Collect when grounded, known, unclaimed, within 1.8 m planar and 1 m vertically.
Reward: 12 mon, one ink pot up to 9, one praise, one glass shard, two ink
shards, two gear XP. All seven extend Tidewalk and Windstep from 16/14 to
22/20 seconds. The spell VM's normal transaction and rank gates apply.
Source terrain prevents wading below -1.2 and ordinary walking up authored
crags; tidewalk allows deep water and returns to the last dry bank when expired.
The native water/ice and other physics systems remain available.

The atlas and minimap show revealed unclaimed marks; nearby 3D markers are
bounded to seven caches. Glyphcraft journal entries include a direct Cast action
so touch users need no physical keyboard. Collection triggers autosave in
the regular play loop. Existing save layout v52 stays unchanged.

Tests: `tests/export-r39-travel.lisp` evaluates original source functions
and exports reveal masks, fog bitset hashes, collection rewards and durations.
`r39_travel_test` checks these outcomes, rank and ring restrictions, tide
shoreline, journal rows and save/load. Native render geometry and complete
movement traces are not pixel- or frame-identical to the source.
