# R39 dynamic world start parity — Tanuki C 0.113

Source oracle: the supplied Tanuki Lisp archive, Git commit
`b51d466a7d8e13ed8ec464525c4c6b92e66ca2a6`. This pass executes that
source rather than inferring expected output from the C implementation.
It targets the shipping 360-cell / 10 m mobile and seeded world template.

## Changes

- Founding census, food, wood, tools, stone and military provisions follow the source seed-dependent civic formula.
- Original protected withered-tree positions are retained across seeds.
- The nine original shrine wisps begin non-hostile and use harmony for restoration. No extra invented ambient combat actors are spawned in the reference world. The procedural no-asset fallback is unchanged.
- Physical matter uses the authored placement ordering specific to the 10 m template; desktop retains its previous 5 m stock alignment.
- Wildlife follows the source's habitat and sex ordering, shoreline selection, radial search bounds and deterministic per-entity seed relocation. Source registry IDs drive relocation, not C actor slots.
- The renderer, chunk streaming, triangle caps, native math kernels, mobile governor and save format were not replaced. All changes are native C and occur during world initialization.

## Reproducible differential comparison

```sh
sbcl --script tests/export-r39-world-start.lisp /path/to/Tanuki-main/ tests/fixtures/r39_world_start.h
make build/test-r39_world_start_test
./build/test-r39_world_start_test
```

The included fixture was emitted by SBCL 2.5.2 running the source using
`*world-generation-cell-step* = 10f0` and
`*terrain-sampling-step* = 10f0`. The test matches each wildlife/prop/wisp/tree
one-to-one within 2.5 cm in XZ and verifies exact stock and habitat attributes.
Lisp entity Y represents offset above ground and C Y represents absolute
height, so Y is excluded. Separate reference terrain fixtures verify heights.

| Seed | Towns | Wildlife | World bodies | Wisps | Withered trees | Habitats |
|---|---:|---:|---:|---:|---:|---:|
| 00000000 | 6/6 | 120/120 | 18/18 | 9/9 | 22/22 | 10/10 |
| 12345678 | 6/6 | 120/120 | 18/18 | 9/9 | 22/22 | 10/10 |
| 87543210 | 6/6 | 120/120 | 18/18 | 9/9 | 22/22 | 10/10 |
| 99999999 | 6/6 | 120/120 | 18/18 | 9/9 | 22/22 | 10/10 |

Zero extra non-citizen actors in all four source-reference worlds.
No real-device FPS result is claimed for this build.

## Remaining work

This is an incremental parity milestone, not whole-game equivalence.
Named residents, planned settlement structures, economy/history,
encounters, quest data, menus, and full action and multi-day simulation
equivalence require further comparative checks. Already created saves
retain their persisted actors and positions; these initialization rules
apply to new worlds.

## Regression validation

Native standalone regression suites passed: 89. The default C build and LLVM x86-64 executable were built; the LLVM ARM64 Android object was emitted. Audio/composition and showcase exporters were not run.
