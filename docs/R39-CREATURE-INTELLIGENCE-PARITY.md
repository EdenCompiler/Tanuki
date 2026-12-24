# 0.121 — Source social and wildlife intelligence

This release ports the R39 `creature-intelligence.lisp` social meeting and `ecosystem.lisp` wildlife decision rules into the native reference-world runtime.

## Implementation

- NPC social meetings use the original civic 20-second cadence, not the old two-second all-pairs reinforcement. Each resident chooses the first eligible nearby person in source identity order; reciprocal contact moves to the front, caps score at ten, and retains at most five contacts. Friends are chosen in that list order, not by highest score. The merged census includes dormant residents, with the same stable contact IDs and household rules. A dormant friend can still be counted and approached.
- Native residents retain a compact last movement activity (home, work, social or meal). Needs and social decisions consume it, instead of confusing meals with social behavior or recomputing activity after hunger changes. Offstage residents estimate movement activity at the civic tick, since their full movement is not simulated.
- Wildlife gets the original registry ID for initially authored animals, deterministic decision ordering, source wander and night phases, offset drinking and foraging goals. A single distance-filtered candidate list feeds local danger selection, nearest alarms, kin leaders, parent following, prey scoring, shared wolf prey and flanking.
- Wildlife retains food/water spatial memories on successful feeding/drinking. The reference decision path reads attack/danger/alarm/hunt-site memories and separates group and pack decisions. Closed-room citizens cannot be selected or hit by outdoor predators.
- The additional activity and wildlife-ID fields fit existing struct padding. `ResidentMind` remains 180 bytes and `WildlifeMind` remains 168 bytes; the v44 save layout is unchanged. No new per-frame global census sweep was introduced; source social updates run on the civic clock.

## Source differential verification

`tests/export-r39-intelligence.lisp` executes the original R39 code; `tests/r39_intelligence_test.c` consumes the generated fixture.

| Controlled comparison | Matched |
|---|---:|
| Resident bounded social contacts, ordering, strength and active friend selection | 720/720 |
| Independent wildlife behavior, goal and state | 180/180 |
| Group wildlife behavior, local alarms, parent following, shared hunts and flanking | 84/84 |

The social test runs 24 consecutive rounds and moves one resident to dormant storage mid-replay. 698 active friend queries also matched. All 99 non-audio regression suites passed; the affected social, wildlife and new differential suites were rerun after the final adjustments. Native headless and Linux desktop targets compiled.

## Boundaries

This is controlled behavioral parity, not the complete world replay. Dynamic animal IDs remain synthetic, offstage movement is approximated, and source direct injury/fear recovery, citizen alarm timing, wildlife hit handling, full route collision and movement trajectories still need further comparison. Initial wildlife registry IDs are exact; older pre-0.121 saves may not contain them. Physical phone performance has not been measured.
