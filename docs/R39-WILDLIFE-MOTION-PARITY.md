# 0.122 — Wildlife motion, injury and threat responses

Native reference-world animals now follow the R39 `eco-move`, `eco-hit`, `eco-feed-kill` and direct citizen-warning rules more closely.

- Wildlife movement retains source state speeds, including young animals, stopping within 0.15 m; birds interpolate their ground-relative altitude. The source mobile cadence keeps nearby/critical motion at full rate and uses elapsed-time integration for less significant actors. Far animals use the original staggered ID interval, with a 1.8-second cap.
- Failed target handling, state-based movement, migration arrival, drinking/following goals and source single-sided lateral avoidance are aligned. Existing native solid-geometry collision and spell impulses remain enabled; exact source collider-circle resolution is not yet complete.
- Wildlife injury uses fractional source hearts, synchronized with the native four-health-units-per-heart convention. Successful hits raise fear (bounded to five), leave a spatial attack memory and direct alarm, and trigger an eight-second flee response. Fear decays by 0.12 per ecology turn; health regenerates or declines according to source needs.
- A predatory bite removes one of a citizen's three source injury hearts, not an arbitrary amount of normal combat HP. A direct victim flees for twelve seconds, and only nearby, same-town, outdoor people receive a five-second warning. Warnings do not relay. Injuries heal one heart on eligible 20-second life ticks; fatal bites update the same civic population/loss and memorial ledger. Only actual hunt contacts, not flank positions, can bite in reference worlds.
- Save v45 appends bounded, identity-checked wildlife experience and citizen injury records; the previous v44 prefix and earlier formats remain readable. Citizen injury state remains keyed by persistent resident identity, not the active actor slot.

## Controlled differential verification

`tests/export-r39-wildlife-motion.lisp` runs the original source and exports an independent fixture. The native test uses source reference-world assets.

| Source comparison | Matched |
|---|---:|
| Clear-terrain wildlife movement steps (position and bird altitude) | 180/180 |
| Fractional hit damage, survival, fear and flee timing | 84/84 |
| Consecutive citizen bites, local warning, recovery, death and civilian ledger | 6/6 |

The injury replay includes a save/load midway, and the mobile cadence threshold checks pass. All 100 non-audio regression suites passed and both desktop targets compiled.

## Remaining parity

These tests are controlled, not an end-to-end source simulation replay. Native collision shapes, magic impulses, dynamic wildlife IDs, all source event history text, and full player/animal contact trajectory details remain subject to further comparison. No new physical phone FPS claim.
