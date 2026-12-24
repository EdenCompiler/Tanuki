# Tanuki C 0.117 — R39 research, history, and city project parity

The source oracle is the user-supplied R39 Lisp game, commit
`b51d466a7d8e13ed8ec464525c4c6b92e66ca2a6`. This iteration aligns the
native reference-world path with three independently executed source
functions. The asset-free procedural fallback remains available.

## Native changes

- Research uses the original worker eligibility (adult workshop resident,
  hunger below seven), preferred researcher, actual daily work phase and
  reserved materials. A logically completed invention remains valid if
  no safe physical prototype site exists, as in Lisp. Completed/rebuilt
  inventions and their inventor records persist. The history phase now
  runs research after the native life and civic phases instead of during
  early community processing.
- The original five-state civic snapshot is recorded at production time.
  Census history records only source-relevant shortage/famine/ruin and
  recovery transitions, threshold achievements, and cumulative birth,
  loss, departure, immigration and casualty milestones. Founder and
  player legends are selected in source order. Structured entries
  preserve original-second timestamps; generic HUD notes remain in the
  ordinary journal rather than duplicating structured history.
- City projects use actual resident hunger and stages for crew eligibility,
  deterministic work-shift selection, and the source district demand and
  project costs. Unaffordable projects exit before costly lot searches.
  Reference terrain, anchor filtering and candidate scoring now follow the
  source more closely. Exact terrain lot/collider selection is not yet
  fully equivalent.
- Save v43 appends small civic status and event timestamp arrays, preserving
  existing structure offsets. Version 42 saves migrate day-only histories
  to day-start timestamps and initialize current census status without
  fabricating historical seconds. The native renderer and mobile governor
  remain unchanged.

## Differential checks

```sh
sbcl --script tests/export-r39-research.lisp /path/to/Tanuki-main/ tests/fixtures/r39_research.h
sbcl --script tests/export-r39-history.lisp /path/to/Tanuki-main/ tests/fixtures/r39_history.h
sbcl --script tests/export-r39-city-projects.lisp /path/to/Tanuki-main/ tests/fixtures/r39_city_projects.h
make build/test-r39_research_test build/test-r39_history_test build/test-r39_city_projects_test
```

All three fixture exporters execute source functions rather than duplicating
native equations.

| Source fixture | Controlled inputs | Result |
|---|---|---|
| `history-research-step` | Six towns, 18 turns; constrained reserves, unavailable prototype yard, hungry researcher replacement | 108 town-turns, 1,836 exact values |
| `history-tick` | Six census snapshots, status transitions, founder/player milestones | 23 events, 92 exact kind/town/permanence/timestamp values |
| `city-growth-step` | Six already-funded projects, 14 turns; all district types | 84 town-turns, 672 exact values |

Combined **2,600 matched values**. The history test also verifies timestamp
round-tripping and v42 migration. The source no-yard fixture compares
logical research and effects, not invented prototype coordinates. The city
fixture deliberately supplies already-funded project sites; demand, crew,
progress, completion and archive entries match, not the whole procedural
lot planner.

## Remaining work

End-to-end parity still requires exact city lot and physical obstacle
placement, complete built-in civic structure growth, original road
construction, the detailed life and ecology simulation, original graphics
and UI/action-by-action comparisons. Individual controlled checks do not
claim equivalence of every intervening game subsystem. No physical-device
FPS result is claimed.

Regression validation: all 95 selected non-audio native suites passed; standard C and LLVM x86-64 native builds succeeded.
