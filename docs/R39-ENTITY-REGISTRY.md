# R39 shared world-entity identity and dormant wildlife

0.152 closes the two functional gaps identified in 0.151.

## Shared identity

The canonical source world initializes with IDs 1–931 and the next ID 932. Native slots are storage, not logical IDs. Births, new enemies (including bosses), projectiles, conjured bodies, constructed city buildings, inventions, monuments, and dropped material or rewards consume one saved chronological allocator. Promoting a cold citizen, spawning an authored military reserve, rebuilding a preallocated civic lot, moving an existing body, and collecting a drop do not allocate another logical entity. The first body, tree and shrine-wisp identities are taken from the actual R39 initial source registry. The source reward order is mon/ink/heart, then material; random reward positions and chances use the source foe identity.

Loom weaves, the atmospheric vortex, visual particles, and civic flags are not source world entities: they retain their own handles without consuming a world ID, like the original Lisp implementation. The C simulation retains native slot/seed checks for internal safety. Save version 61 appends the identity maps and persistent predator target IDs. Pre-v61 saves cannot recover IDs that weren't previously recorded and migrate existing dynamic entities without changing citizen identity.

## Dormant wildlife

The predator candidate query now considers active and dormant residents in the same ranking; indoors residents and refugees are excluded. The wolf retains a citizen life ID instead of depending on the rendered actor index. Pursuit, direct and derived warnings, escape behavior, injury, recovery and fatal predation apply equally across residency storage. Streaming changes representation without breaking a hunt. Fatal predation reconciles civic population and memorials once.

## Verification

* `tests/export-r39-entity-registry.lisp` executes the original source for the initial ID table.
* `tests/export-r39-mixed-registry.lisp` executes original `world-add`, `life-new-person`, `eco-spawn`, and `kill-foe` for the mixed trace.
* `r39_entity_registry_test` checks 49 original static object/wisp IDs, mixed enemy, projectile, boulder, birth, wildlife, city and loot creation; chronological IDs, slot reuse and v61 checkpoint.
* `r39_dormant_wildlife_test` checks a distant hunt and bite, indoors exclusion, direct and non-relayed warnings, escape, saved target, promotion, later demotion and fatal predation/civic reconciliation.
* Existing source-driven living simulations, combat replay, architecture and civic regression suites remain part of the test run.

Native actor and simulation pools remain bounded for mobile performance. Source-equivalent behavior is verified for the exercised traces, not a proof of arbitrary-duration whole-world execution equivalence; larger populations and all mixed emergent histories still require differential replay.
