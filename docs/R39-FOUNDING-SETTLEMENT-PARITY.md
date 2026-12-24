# Tanuki C 0.114 — R39 founding settlement parity

The supplied R39 Lisp game (commit `b51d466a7d8e13ed8ec464525c4c6b92e66ca2a6`) was executed in SBCL. The original authored resident profiles and initial structures are compared against the C port, not a second copy of the C equations.

## Changes
- All 144 authored named resident profiles are now derived from the source identity seed, family-name salt, role, culture, species/body-form, temperament, spawn point, sociability, and movement speed. They do not reroll with the world seed. Only the actual founding population is instantiated.
- The six villages begin with their two original nearest home lots, preserving source lot identity, order, orientation, and household assignments. Three agricultural villages have their original first field. Each initial hall is planned, not invisibly prebuilt. A village without a completed hall is not incorrectly treated as destroyed.
- Named residents use the source 120-second daily activity cycle with registry-ID phase offsets, fatigue/hunger overrides and the sociability threshold. The native activity API represents both meals and social time as activity 2. Their walking speeds follow source anatomy, age and role.
- Added frog citizen species without renumbering existing species or changing persistent structure layouts. The frog uses the existing frog-folk rig as a visual approximation.
- Seeded reference shrine wisps use the same initial idle rules as zero-seed reference worlds.

## Reproduction

```sh
sbcl --script tests/export-r39-founders.lisp /path/to/Tanuki-main/ tests/fixtures/r39_founders.h
make build/test-r39_founders_test
./build/test-r39_founders_test
```

Expected results, independently exported from the 10m Lisp template:

| Verified | Per seed | Across four seeds |
|---|---:|---:|
| Named roster identity profiles | 144 | 576 |
| Daily activity category samples (5 second intervals) | 3,456 | 13,824 |
| Active founders with home assignments | 30 | 120 |
| Occupied houses | 12 | 48 |
| Initial farm locations | 3 | 12 |
| Planned halls | 6 | 24 |

Seeds: 00000000, 12345678, 87543210, 99999999. XZ positions are compared within 2.5 cm; speed/sociability within 0.0001. Test includes one economy tick (no premature village disbanding), then save/load. Starting-world R39 fixture from 0.113 is retained.

## Scope and compatibility

These are initialization and activity-category parity checks. They do not prove identical animation, detailed appearance, interior door routing, individual work/social destinations, births, migration, or prolonged economy and settlement evolution. The existing native mobile GPU budget, chunk renderer, triangle caps and cached assets are unchanged. Existing saves preserve their serialized records; new worlds use the updated rules. The no-reference-assets procedural fallback retains its legacy behavior.

Regression validation: all 90 selected non-audio native suites passed. Both standard C and x86-64 AOT native builds succeeded. Actual Moto G24 frame rate was not measured.
