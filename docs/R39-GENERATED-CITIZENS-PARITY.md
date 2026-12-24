# 0.120 — Generated citizens, family and housing

The R39 Lisp source uses an independent global citizen serial beginning at 24. Each newly generated person receives a pure culture-dependent profile from that serial. The old C path instead rerolled the seed from the game seed, native actor slot and internal life counter. This caused different people, occupations, social traits and parents despite similar population totals.

## Implementation

- Native reference-world citizens now have an independent persisted source serial, original salted seed, stable culture/name, occupation, animal species and body form, personality, sociability and walking speed. Recycled actor slots and relocation do not change identity. The native life ID remains separate for memorials and saved references.
- Both active and dormant citizens use the same generation function. Parent selection follows source entity ordering: all eligible adults, including homeless ones, followed by the first qualifying partner in the same household. Children can exist without a parent. Parent references use stable seeds.
- Source birth/retirement dates and child maturation are independent: born residents mature at six days and become elders after 90; adult immigrant settlers have a retirement date but no birth date.
- Households use the merged census ordered independently from active/dormant storage, preserve valid residences up to four occupants, and prefer a parent's available home before selecting another. The native lookup uses original authored building IDs. The 72 authored home birth entrances are exported directly from the source `room-world`.
- Save v44 appends one aligned source serial. The prior v43 prefix remains loadable and the next serial is reconstructed from recorded births and settlers. Old generated profiles retain their existing identities rather than being renamed retroactively.

## Differential validation

`tests/export-r39-citizens.lisp` executes the supplied R39 source and exports `tests/fixtures/r39_citizens.h` and `Tanuki/r39_home_doors.h`. The native differential suite loads the original reference assets.

| Controlled comparison | Matched |
|---|---:|
| Generated profiles: 128 per culture | 768/768 |
| Consecutive births/settlers: parents, partner, assigned residence, stage and dates | 72/72 |
| Authored birth/arrival entrance positions | 72/72 |
| Rehousing after six residences destroyed | 102/102 |

Active and cold versions of the same next birth matched identity, parents, residence, maturity at six days and elder stage at 90 days. A v44 roundtrip and a synthetic v43 prefix migration passed. All 98 non-audio regression suites passed and both desktop targets compiled.

## Boundaries

This is not full-world parity. Source-wide entity IDs are still distinct from native actor IDs; generated source ordering is reconstructed from serials, not the full mixed world entity allocator. Native appearances and dynamic city geometry are still approximations, and migration/long-run simulation still needs broader source replays. Existing v43 identities are retained rather than reissued; new profiles use source rules. Mobile actor streaming and the renderer are unchanged; no physical phone benchmark is claimed.
