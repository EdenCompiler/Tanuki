# Native physical laws (0.144)
The native Mandala language expands without importing Lisp syntax. Existing
absolute-unit clauses and ASL1 sharing remain compatible. New clauses use
the original R39 whole-value law bounds, costs, durations and baseline-relative
scaling. The spell editor palette and stock physical spell patterns expose them.

| Clause | Rank | Bounds | Ink | Duration |
|---|---:|---|---:|---|
| gravity-percent | 2 | 65–140 | 2 | 8 s |
| mass-percent | 3 | 60–160 | 3 | 6 s |
| friction-percent | 3 | 30–160 | 2 | 6 s |
| radial-momentum | 4 | -8–8 | 3 | impulse |
| lift-momentum | 3 | 0–6 | 3 | impulse |
| air-pressure | 4 | max(980, ambient-24) to min(1035, ambient+16) | 1 | local |
| humidity-percent | 4 | max(10, ambient-25) to min(95, ambient+20) | 1 | local |
| air-temperature | 4 | ambient ±6 | 1 | local |
| air-shear | 4 | 0 to min(20, ambient+8) | 1 | local |

Natural loose objects pay one less ink (minimum one). Gravity applies to self
or loose objects; lift applies to loose objects. Bosses and gaping foes cannot
be rewritten through these clauses. Same-value clauses cost no ink and do not
renew their timers. Invalid values roll back the entire cast. Multiple mass
or traction alterations use the original base, not the previously edited value.
Strict atmospheric clauses use existing 24-pace cells, decaying offsets and
natural vortex consumption. The native C engine still uses its own momentum
storage and integration; this is rule and language parity, not a claim of
identical character trajectories.

```
inscribe Featherfall
gravity-percent of self becomes 65
```

```
inscribe BorrowedStorm
remember moisture as ambient-humidity-percent of air
humidity-percent of air becomes min(95, moisture + 20)
air-pressure of air becomes max(980, round(ambient-pressure of air) - 20)
air-shear of air becomes min(20, round(ambient-shear of air) + 8)
```

The source fixture is exported by loading the uploaded R39 Lisp project and
calling its law validation and atmospheric bound functions. The native test
covers 148 source-derived cases plus rollback, repeated edits, natural vortex
formation, protected targets and older native syntax.
