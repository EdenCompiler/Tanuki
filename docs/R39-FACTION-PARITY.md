# Tanuki C 0.116 — R39 faction economy parity

Reference: the supplied R39 Lisp source at commit
`b51d466a7d8e13ed8ec464525c4c6b92e66ca2a6`. The native reference-world path now
runs these three faction phases in source order, after civic growth:
military inventory, artifact economy, then border state update.

## Changes

- The fictional village military roster is an aggregate, independent of the
  finite active-actor pool. The visible representation retains at most ten
  source-positioned defenders per inhabited village. Troop capacity, upkeep,
  recruitment, desertion, equipment counts and all six equipment routes follow
  the original ledger. Shipments arrive on the next faction turn.
- Parts and magic seals are credited in the next artifact turn. Manufacturing,
  charging, trade and operation follow the original rules, even when a human
  workbench has not yet been built. The distinct workbench milestone appears at
  the source village coordinates and can be operated through the interaction
  menu. Existing byte-size artifact fields retain their save offsets; an
  appended overflow ledger retains larger imported stocks.
- Border transitions, food pressure, truce cooldowns, aggregate losses and
  control use the original source equations, independent of the number of
  actors currently rendered. Source starting village reputation, aid food
  caps, and the neutral/truce choices are restored.
- Save format v42 appends faction shipment/workbench and stock fields.
  Legacy v40/v41 saves remain loadable; v41 initializes the new fields empty.
  Only reference worlds use these source rules, while the procedural fallback
  retains its previous behavior. The renderer's chunk and triangle budgets
  remain unchanged.

## Independent differential test

```sh
sbcl --script tests/export-r39-factions.lisp /path/to/Tanuki-main/ tests/fixtures/r39_factions.h
make build/test-r39_factions_test
./build/test-r39_factions_test
```

The exporter executes `military-economy-step`, `artifact-economy-step`, and
`border-war-step` from the original Lisp game. Inputs are controlled:
civic/research/life/road/city updates do not run between these faction phases.

| Scenario | Turns | Result |
|---|---:|---|
| Seed 00000000, founding villages | 16 | Exact |
| Seed 12345678, established villages and intact workbenches | 16 | Exact |
| Seed 87543210, shortages, closure, armistice | 16 | Exact |
| Seed 99999999, accumulated imported seals above 255 | 16 | Exact |

Each turn compares 18 town values in six towns, eight front values in
three fronts, and six shipment liabilities. **8,832 integer values matched
across 64 turns** (not counting additional mid-scenario save/reload checks).
Tests also verify the ten-per-village visible roster cap, faction state
round trips, the v41 migration, aid/truce behavior, and sixteen native full
economy turns with population identity invariants.

## Scope

This tests aggregate faction economics and border state, not exact combat,
NPC navigation, all positions/animations, all historical records, or
full integrated simulation behavior across days. A workbench uses existing
native model geometry; exact authored art and destructible workbench
colliders remain outstanding. Later city project, technology, and history
parity will need independent source comparisons. No physical Moto G24 FPS
measurement is claimed.

Regression validation: all 92 selected non-audio native suites passed. Standard C and LLVM x86-64 native builds succeeded.
