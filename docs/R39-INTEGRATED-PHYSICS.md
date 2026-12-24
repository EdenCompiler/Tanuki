# R39 integrated physics (C 0.148)

Compares against the supplied Tanuki Lisp snapshot, not an invented spell syntax.
Native Mandala and Loom remain unchanged as languages.

- Dynamic source room wall circles and closed door blockers participate in the
  same local swept path as terrain/scenery, props, foe movement, charges and
  player momentum. Built/live status and door state are evaluated at query time.
  History monuments and inventions and built civic plot blockers participate.
- Source projectile collision uses the original 2-D quadratic, including initial
  overlap and endpoint contact; material shots choose air, weave (11 samples),
  reachable bodies, foes, and civic collision with source precedence rules.
  Normal moonshots do not get swallowed by material carriers. LAY transports
  a short-lived shot and deposits at expiry instead of teleporting a patch.
- Ground doses: newest-first six-patch cap, 1.7 merge and 1.5 contact radii;
  source mixing order, expiry, ordinary foe pulses, ground-to-air consumption,
  and propagation of a finite deadline to grounded solids.
- Ordinary weaves run before ground transport, then atmospheric wind. Source
  fields do not automatically consume arbitrary matter inside the shape, do
  not continuously scar terrain, and atmospheric wind does not attack civilians
  or buildings. Physical immunity uses source poise and special phases.
- 18 source registry collision radii, shared with source damage/contact; source
  field damage capped, charge weakness and finite carrier effects.
- Save version 57 appends the ground-shot marker to preserve older saves.
- Controlled checks use the actual original Lisp functions: 200 projectile
  entries and 168 elemental mix/expiry combinations. Additional native
  integration checks cover closed/open/ruined/planned rooms, patch capacity,
  carrier precedence, boss immunity, and saved ground shots. The actual mobile scenery also has no stale blockers
  at 10,331 unbuilt wall-circle locations.

Remaining exactness audit: source city special structures and military-target
selection, historical destruction/economy consequences, static scenery
exclusion and ordering at all settlements, and full encounter replay (including
enemy attack phase ordering and moving-field civic impact). Existing native
3-D room/furniture collision and distinct native spell emitter settings are
retained. This does not assert end-to-end parity for every world state.
