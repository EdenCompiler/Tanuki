# Open Weaving — the natural and arcane branches of Glyphcraft

A spell is a program, not a named attack. Build a temporary field out of
independent choices: energy source, vector behavior, contact geometry,
position, strength, size, duration, and transported material.

```lisp
(BORROW-FIELD attract disc 3 3 2 2)
(MANIFEST-FIELD jet beam 4 4 6 3)
```
Arguments: **mode, shape, distance ahead of the brush, size, power, seconds**.
The returned integer is a field handle for use in LET expressions.

- Modes: ATTRACT, REPEL, ORBIT, JET, UPDRAFT. Updraft lifts loose bodies through their real vertical momentum; the other modes apply horizontal forces to player, movable objects and ordinary enemies.
- Shapes: DISC (filled radius), RING (annulus, open center), BEAM (directional strip with half-length size).
- BORROW-FIELD redirects local air; strengths are limited by local wind, rank and natural drag. It costs 1–3 ink, deals no direct pure-ink damage, and makes collisions or carried elements do the work. Available at rank 1; ring and beam at rank 3.
- MANIFEST-FIELD supplies the entire force from ink; rank 3+, no weather prerequisite, 5–8 ink based on size, strength and duration, stronger force and bounded contact damage.
- FIELD-STATE returns (actual-power size time-left material-code). NEAREST-FIELD returns an ID or 0.
- MOVE-FIELD and TURN-FIELD reposition/rotate within casting reach without renewing the lifetime. RELEASE-FIELD ends it; no refunds.
- THROW can strike a field instead of a foe, mixing finite doses. FEED-FIELD transfers a matching existing ground/body dose within the geometry for 1 ink. INK-FIELD directly creates a paid dose for 3–4 ink at rank 4. Fire and water create steam, cold and water create ice, charge and water create conductive material.
- At most three fields coexist. Natural effects respect drag, mass and gravity. Pure-ink effects do not bypass shields or boss displacement resistance. Rank, ink, cast budget, range and recovery are checked by the same VM as other magic. Creative removes the ink constraint but keeps finite geometry/lifetimes to protect performance.

## Player-authored examples

A gathering force, then fire transported by a real elemental projectile:
```lisp
(SEQ (BORROW-FIELD orbit disc 3 3 3 4)
     (THROW fire))
```

A pure-ink repulsion ring, no environmental prerequisites:
```lisp
(MANIFEST-FIELD repel ring 0 4 5 3)
```

A directional arcane beam, from the captured aim with no locked target:
```lisp
(MANIFEST-FIELD jet beam 4 4 6 3)
```

A physical rising column lifts nearby loose matter; release it and gravity takes over:
```lisp
(LET f (BORROW-FIELD updraft disc 4 3 3 3)
  (FIELD-STATE f))
```

These are just combinations of the same primitives. Players can vary angles,
sizes, source and materials via expressions, conditionals, numeric arithmetic
and LET. Save and share their scripts as ordinary Grimoire pages.

## Field-first progression and moving spells

The new default campaign slot 3 is a cheap moving pulse:
```lisp
(SEND-FIELD natural jet disc 1 1 1 8)
```
SEND-FIELD takes source, mode, shape, size, power, seconds and speed, and builds and launches in one paid operation. NATURAL uses available air. PURE-INK supplies the force directly. Moving fields travel along captured aim, dissipate against scenery, fade with their original lifetime, and contact an enemy at most once for direct moving-field damage. No homing. LAUNCH-FIELD can launch a previously-created field using its ID, speed and angle. TURN-FIELD and MOVE-FIELD change an existing field without extending its timer.

Rank 1 starts with small natural discs and the Wind Needle. Rank 2 adds movement and material feeding. Rank 3 opens ring/beam geometry and restricted pure ink. Rank 4–5 extend the permissible power, size and timing. The Grimoire prioritizes field-composition recipes; ordinary READ/REWRITE glyphs remain available for existing-world interactions such as lantern and sprout puzzles. Pure-ink fields remain 5–8 ink, while a small natural pulse costs one ink. The Sandbox now starts with field examples, and the arena's Weave Architect loadout demonstrates these rules alongside the legacy combat techniques.

## The Covenant's decree

In the story, field composition is the outlawed Margin Weaver school, not a
free public service. A resident who sees a field can report it; pure ink
raises suspicion faster. The licensed Covenant Scribes edit existing world
properties. See [The Two Schools](THE-TWO-SCHOOLS.md) for lore and the actual
trust, witness, and trade rules. Practice away from villages or in the
Creative Sandbox; help communities to restore trust.
