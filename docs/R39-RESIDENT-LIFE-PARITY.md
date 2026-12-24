# 0.119: R39 resident lives and ecology

This release continues the native C port of the supplied R39 Common Lisp source, rather than introducing a different simulation.

## Changes

- Reference-world resident needs now follow source civic status (stable, low, shortage, famine and ruined), 120-second days, the rest phase, 12-point hunger/fatigue limits, and work earnings capped at 500. Adult and child stage transitions use the source age boundaries. Elders no longer die just because 25 days have elapsed since retirement: the source only classifies them as elders.
- The same transition kernel is used for active and streamed-out residents. Child scale is 0.63 in reference worlds; aging no longer applies an additional elder scale. New adult settlers have a distinct unset birth date, while native child records retain the prior 90-day marker. Existing v43 save layout is unchanged.
- Workplaces are indexed once per civic turn, grouped by village and occupation, and ordered by original registry ID where authored IDs are available. This avoids each citizen scanning all buildings, and jobs with no source worksite no longer default to a hall. The original source selects a worksite by entity ID modulo the number of eligible workplaces.
- Reference ecology now advances on the civic 20-second tick after resident needs, rather than on a separate earlier frame timer. Habitats recharge their original fixed capacities. Ironvale's source weather symbol is distinct from the map's Ironwood Crags, even though both use default climate weights; its weather hash is now correct.
- Wildlife mate searches in source worlds iterate only the members of the same habitat through a temporary linked index, including newborns added during the reproduction phase. No persistent allocations, rendering changes, or new per-frame work.

## Differential verification

`tests/export-r39-lives.lisp` loads and executes the original Lisp game with the mobile reference grid. `tests/r39_lives_test.c` consumes the generated fixture. Run the generator with SBCL and an original R39 checkout, then `make build/test-r39_lives_test && build/test-r39_lives_test`.

| Controlled test | Matched |
|---|---:|
| Age stage, hunger, fatigue and savings | 360/360 cases (1,440 fields) |
| Authored initial worksite assignments | 30/30 IDs |
| Habitat food and water recharge | 600/600 pairs (1,200 values) |
| Wildlife feeding, drinking, health and mortality | 120/120 cases |
| Wildlife reproduction, cooldown, birth and parent links | 60/60 cases |

Verified a resident remains alive at day 200 and still retains identity and elder stage after a save roundtrip. All 97 non-audio regression suites passed; both desktop targets built.

## Boundaries

These are controlled source comparisons, not proof of whole-world one-to-one parity. Active and dormant native residents currently derive their activity from the schedule at the turn; the Lisp needs function consumes the last movement activity. Generated resident identity, household/parent ordering, source-wide entity allocation and exact animal offspring sex are not yet fully equivalent. Already-existing C saves can contain older inferred birth dates. Dynamic construction geometry, wildlife movement and the complete multi-system long-run replay still need differential coverage. Native actor/cold-storage limits remain in place. No phone benchmark was performed for this release.
