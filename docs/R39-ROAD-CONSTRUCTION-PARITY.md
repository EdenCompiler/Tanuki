# Tanuki C 0.118 — R39 road construction parity

Reference: the supplied R39 Lisp game, commit
`b51d466a7d8e13ed8ec464525c4c6b92e66ca2a6`. This update executes the
source road planner and construction step, exporting immutable input
geometry and a separate per-turn differential fixture.

## Native changes

- Imported 897 independently constructible source street, plaza and
  approach blueprints, plus 204 authored building/well/stall destination
  positions and their entrance links. The reference path selects projects
  from actual demand, connected segments and ordered upgrades, rather
  than a substitute procedural road arrangement.
- Source construction material costs and reserves, local straw
  replenishment, eligible worker priorities, shortage pauses, and the
  1/2/3-shift completion rules are installed. Completed sections alone
  affect terrain. A source-style first-stage milestone is recorded once
  per town and paving stage.
- Source city construction precedes road work; reference road crews work
  after the life update and before historical research. Procedural city
  links remain a native approximation for generated city lots.
- Reference roads use a bounded pointer-free 24 m height index, rebuilt
  only when the finished plan changes. Exact linear sampling is the
  fallback if a road crosses the index boundary or exceeds capacity.
  Crown shape, effective width and clipped ends follow the original
  sampler. This is a terrain hot-path optimization, not a resolution cut.

## Actual source comparison

```sh
sbcl --script tests/export-r39-roads.lisp /path/to/Tanuki-main/ Tanuki/r39_road_blueprints.h tests/fixtures/r39_roads.h
make build/test-r39_roads_test
./build/test-r39_roads_test
```

The exporter runs the source `civic-road-work-step` across 48 turns.
Six villages receive controlled inputs for growth, temporary shortage and
hall availability. The rest of the settlement simulation is held fixed.
The test matches stock, builder identity, work progress, paving stages,
current and latest finished road geometry, then independently checks
samples from the source `roadbed-height-offset` function.

- **288 village-turn rows**, 12 integer fields per row.
- **576 current/last road records**, stage and five geometry fields each.
- **1,152 terrain height samples**, tolerance 0.0001 m; road coordinates
  within 0.025 m. Zero mismatches.
- Mid-run save/reload, indexed vs linear sampling equivalence, and
  first-stage historical milestones verified.
- The sampled workload visited 1,101 indexed road candidates versus
  17,856 in the complete exact scan: about 94% fewer candidate visits.
  This is a measured algorithmic workload reduction, not a phone FPS
  measurement.

The road index is transient terrain data; serialized Game size and the
v43 save format are unchanged. Existing roads are retained and the index
is reconstructed on load. The renderer, chunk streaming and triangle
budgets remain intact.

## Remaining differences

The source can retain more than the native 96 finished road records per
town; the bounded native representation is deliberate for now. Authored
entrance geometry is exact on the verified starting lots; generated city
lot positions, their road links, long-running coupled city growth, and
physical road art still need independent validation. Individual life/AI
and ecology remain next areas. No real-device FPS result is claimed.

Regression validation: all 96 selected non-audio native suites passed.
Standard C and LLVM x86-64 native builds succeeded.
