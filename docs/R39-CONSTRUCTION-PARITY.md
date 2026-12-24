# R39 civic construction parity (0.126)

The original Common Lisp `civic-growth-step` chooses authored plots by village distance and construction category. The C runtime now uses the actual original 327-entity catalogue instead of selecting approximate reserved house positions. House identity, cottage flag, farm position, scale, orientation and hall identity are retained. Construction spends the original 5 wood, 3 stone and 1 tool, and the original even-age population growth rule shares the actual housing capacity.

Stalls, gardens, the gate, lanterns and human artifact workbenches now have independently completed blueprint identities rather than being inferred from road level. A 28-bit-per-village mask persists completion without increasing the housing pool. Save v47 accepts v46 and earlier supported versions, migrating the previous stall and bench states. Roads follow the completed original stall positions. New street props are constructed in the cached civic mesh only when their authored blueprint is complete and in render range; their C geometry is an approximation of the Lisp artwork, not an exact mesh port.

The existing 144 physical building-slot pool remains a limit for dense late-game growth; active city projects and built lots cannot be overwritten. Source authored props do not require those slots. Exact long-run city capacity, decoration collision and a full integrated gameplay replay are still outstanding.

## Reproducible source test
`tests/export-r39-construction.lisp` executes the original Lisp world and its growth step, with controlled resource stocks and graduated population, exporting both blueprint coordinates and expected turn results. `tests/r39_construction_test.c` runs all 228 comparisons across all six settlements, checks completed entity identities and room dimensions, and round-trips a save in the middle of the sequence. The normal civic ledger tests still exercise production and dispatch separately.
