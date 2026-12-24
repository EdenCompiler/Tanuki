# Tanuki C 0.115 — R39 civic ledger parity

The supplied Lisp R39 source, commit `b51d466a7d8e13ed8ec464525c4c6b92e66ca2a6`, is the executable reference. The native reference-world path now runs the source civic phase order; the no-reference procedural fallback retains its prior simulation.

## Native changes

- All six villages produce and consume before trade. The source founding economy continues after population 18 instead of switching to an established-town multiplier.
- The ten civic routes debit source stocks in original order and settle in exactly the next 20-second civic turn. The ledger is persisted by route, so saving does not duplicate or discard current cargo. The prior physical market/military caravans remain independent.
- Growth evaluates health and food after exports, earns original wood and stone, pays construction costs, and increases population only on each even eligible growth turn with an available bed. Each sixth eligible turn records a birth rather than a settler. Healthy civic resource generation no longer gets counted a second time by automatic resource-patch harvest.
- The first planned market stall is a distinct construction milestone, with a lightweight cached visual. Its exact art/collider and later workbench, garden, gate and lantern stages are still unfinished.
- Hall destruction closes supply and evacuates residents at the source civic rate. One waiting refugee per origin is resettled per turn into the first supplied same-culture village with a free bed. Existing saved physical refugee groups continue their journeys.
- Save format v41 appends a small route/stall ledger without reordering the previous v40 state. Old v40 saves remain loadable and initialize the new ledger empty. The renderer retains chunk/triangle budgets and native kernels.

## Independently executed oracle

```sh
sbcl --script tests/export-r39-civic-turns.lisp /path/to/Tanuki-main/ tests/fixtures/r39_civic_turns.h
make build/test-r39_civic_turns_test
./build/test-r39_civic_turns_test
```

The exporter invokes the original Lisp `civic-tick` with only its **later**
military, artifact, border, city-project, life, road and history phases frozen.
Production, consumption, cargo receipt/dispatch, civic growth, and refugee
resettlement are the actual source functions, not a reimplementation.

| Seed | Starting season | Scenario | Native vs source |
|---|---|---|---|
| 00000000 | Spring | Normal | 8 turns exact |
| 12345678 | Autumn | Normal | 8 turns exact |
| 87543210 | Winter | Normal | 8 turns exact |
| 99999999 | Summer | Forge March closes tool route | 8 turns exact |
| 31415926 | Spring | Whitepine hall closed | 8 turns exact |

Each turn compares all six towns across twenty census, production, cargo,
resource, displacement and construction values, and all ten route liabilities.
Across five scenarios that is **240 town rows, 400 route rows and 5,200 integer
values**, with zero mismatches. Each scenario includes a save/reload of
outstanding cargo and checks debit = delivery + loss + pending.

The actual game economy entry point was also exercised through sixteen turns
with native downstream systems enabled and checked for population identity
and cargo conservation. A hall-destruction entry test and v40 migration test
are included. The sixteen-turn integration check is an invariant test, not a
claim that all downstream phases match the Lisp simulation.

## Remaining work

Complete end-to-end civilization equivalence still requires source-exact
military/artifact/border/history, city projects, multi-day individual life
and resource/technology behavior, later planned structures, and visual
validation on real hardware. No real-device FPS result is claimed.

Regression validation: all 91 selected non-audio native suites passed; both standard C and LLVM x86-64 builds succeeded.
