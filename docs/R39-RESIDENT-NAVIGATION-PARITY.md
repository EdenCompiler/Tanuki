# 0.123 — Resident navigation and environmental circle collision

R39 uses stable local destinations, a rectilinear street graph, and ordered circle collision rather than moving directly to a generic village-center waypoint.

- Ported the source orthogonal street route, preserving nearest-lane and crossing tie rules, same-lane shortcuts and adjacent duplicate elimination. Local-to-world conversion follows the source arithmetic order to preserve tie-sensitive route choices. Native residents cache the maximum five waypoints and consume the current one at the source 0.30 m threshold; a changed target or accumulated blockage rebuilds the route.
- Ported the original home, work, social, meal and guard local destinations, including named heritage work spots and authored farm assignments. Living building/worksite/road overrides still take priority. Social approaches use the source 0.9 m spacing, while meal activity no longer triggers the social approach.
- Reference-world NPCs use the original close/mid/far motion cadence and source command speed in ordinary grounded travel. Critical fleeing remains full-rate; native magic impulses, timed body overrides, doors and raised room floor collision remain active. The renderer and terrain chunk system are unchanged.
- Added a pure ordered circle penetration solver and integrated indexed reference scenery contact for source citizen movement. Candidate queries rerun after each push and retain source ordinal order; abundant overlapping candidates fall back to an exact bounded scan rather than losing hits.
- Save v46 appends stable-ID route caches; older v45 and prior prefixes remain readable. Slots recycled for different citizens invalidate old route state.

## Verification

`tests/export-r39-navigation.lisp` runs the original R39 `resident-target-local`, `resident-route`, and `resolve-circles` functions. `tests/r39_navigation_test.c` consumes a source-generated fixture.

| Comparison | Matched |
|---|---:|
| Scheduled local destinations, six cultures and 56 identities per culture | 1,680/1,680 |
| Source orthogonal street waypoint lists | 600/600 |
| Ordered sequential disc collision | 200/200 |

Route cursor consumption, save/load and mobile cadence threshold checks also passed. Integrated game-loop smoke moved a resident 1.31 m in 45 fixed steps. All 101 non-audio regression suites passed and both native desktop targets compiled.

## Remaining differences

These are controlled destination/route/collision comparisons, not a full character trajectory replay through every building. Native room shells and colliders remain approximations, dynamic city lots have native IDs, far movement does not reproduce every source substep or social separation, and native combat/magic response still cooperates with the existing physics system. No on-device FPS is claimed.
