# World Script — the First Sentence

The Moon Scribe wrote the Hollow in a single sentence, enclosed by an
opening and a closing parenthesis. The closing parenthesis is missing,
and the Redactor has erased the shared covenant's pigments. Poko learns
to read the surviving clauses rather than gaining arbitrary authority
over reality. A witness is a person and a historical truth, not a
mutable variable. The demo still ends at the repaired Covenant, not
at the end of the full story.

## Writing magic inside the game

Open the mandala (E). Use F1–F5 to load a quick page, search for glyphs,
and use the parenthesis editor. Space casts, Ctrl+T runs a real dry-run
on an isolated copy; Ctrl+K opens the grimoire's programming Patterns
and archive; Ctrl+S keeps a custom function. Shift+F1–F5 binds the
current source to a quick key. Source is still Lisp-like data.

```lisp
(inspect self)                    ; actual visible fields of Poko
(read self ink-level)             ; numeric value, no effects or cost
(rewrite nearest-lantern radiance 1)
(rewrite self impulse 1)         ; aimed, missable bolt
```

A subject is a world reference. A field is a typed capability, not an
arbitrary property key. The field names can themselves be passed to
functions. INSPECT returns a first-class inscription, FIELDS returns
the readable field capabilities, and EDITABLE? tests permissions.

REWRITE is the convenience operation; its two-stage form is:

```lisp
(let x nearest-lantern
  (let revision (draft x radiance 1)
    (commit revision)))
```

DRAFT reads and captures the old value without spending ink or changing
the world. COMMIT checks the same subject, field, current value, range,
rank and action authorization at execution time. If the old value has
changed, the revision is stale and becomes an ink blot without spending.
A draft may be stored in a binding or passed to a function. It is not an
arbitrary effect list. READ, queries, and conditionals can choose what
changes or make no changes at all. Every executed paid operation still
counts against the rank budget and ink; a branch not taken costs no ink.

Examples used by the grimoire:

```lisp
;; Apprentice: iteration over actual nearby sprouts.
(each x all-sprouts
  (when (= (read x growth) 0)
    (rewrite x growth 1)))

;; Scribe: a direct bounded rewrite costs five ink.
(let x nearest-foe
  (when (= (read x guard-state) 1)
    (commit (draft x vigor (max 0 (- (read x vigor) 2))))))

;; Scribe: observe the existing world state and choose a reaction.
(let x nearest-foe
  (if (= (read x wetness) 1)
      (rewrite x heat 1)
      (rewrite x wetness 1)))

;; Master: return a historical value, never grant yourself pigments.
(say (read self pigments))
```

Closing parentheses are meaningful syntax. An unfinished sentence is an
ink blot. The VM uses a bounded continuation interpreter; loops,
recursion and higher-order functions share the finite fuel and paid
operation budget. A spell may do legal changes before encountering a
blot, but each failing COMMIT is atomic. Combat cannot be frozen or
rewound. Larger programs execute more steps while threats approach.

## The Scribe's field schema

| Field | Subject | Rank | Semantics |
| --- | --- | --- | --- |
| RADIANCE | lantern | 1 | 0 dark / 1 lit; restore light |
| IMPULSE | self | 1 | emit aimed moonbolt; 1 ink |
| HARMONY | wisp | 1 | restore calm, learned shrine required |
| GROWTH | sprout/tree | 2 | restore life and local color |
| PULSE | self | 2 | close moon ring, 2 ink |
| MENDING | self | 2 | bounded healing, 3–4 ink |
| VIGOR | self or foe | read 1 | actual hearts, edit self at 2 or foe at 3 |
| PROTECTION | self | 3 | short one-contact ward, 4 ink |
| WETNESS / HEAT | foe | 3 | soak / ignite; reactions can consume statuses |
| ROOTING / SIGNATURE | foe | 3 | temporary control / mark |
| FROST-STATE / FRACTURE / CONDUCTION | foe | 4 | freeze, shatter, conduct |
| REFLECTION | self | 5 | one reflected contact, 5 ink |
| GUARD-STATE / WINDUP-STATE | foe | 1 | read-only shield and attack state |
| INK-LEVEL / HEART-LIMIT | self | 1 | read-only resource / max heart count |
| RANGE-TO / COLOR-STATE | reachable thing | 1 | read-only distance / restored territory |
| PIGMENTS | self | 1 | read-only covenant witness count |

Most writable fields accept value 1, meaning apply the original lawful
clause, not overwrite arbitrary data. Native operations still impose
their own condition and effects; for example, HEAT on soaked ink makes
steam instead of persistent fire. VIGOR takes a desired whole heart
value. It constrains the requested delta before emission and after damage
bonuses; a boss's phase guard can prevent the full damage. Health cannot
be set to 0 at will, and one cannot write a larger health capacity.
Unknown fields, stale revisions, wrong kinds, invalid values, missing
knowledge, or out-of-range subjects produce readable errors. No operation
can edit plot flags, resources, rank, enemy existence, or historical
witnesses. Trial and real execution use the same checking and effect path.

## Progression and balance

Rank 1: four ink and one paid glyph per cast; basic variables,
conditionals and arithmetic. Rank 2: five ink, two paid glyphs, loops
and plant/restoration clauses. Rank 3: six ink, function definitions,
closures, quoted code and precise hostile VIGOR edits. Rank 4:
seven ink, higher-order queries and elemental reactions. Rank 5:
eight ink, four paid operations and advanced fields. Shrine knowledge
remains required for the underlying actions. Rank changes occur at
authored adventure milestones, not repetitive casting.

Aimed impulses are weaker than expensive sure-hit revisions but much
cheaper. Real-time windup, interruption, brush recovery, ink regeneration,
range and enemy tactical behavior are retained. The basic commands
compile to the same canonical native effect as compatibility shorthand;
mastery and equipment cannot evade the existing rank caps. VM evaluation
in earned mode uses 24 steps/sec at normal speed to compensate for
the three-argument source form, with windup and recovery unchanged.

## Engine implementation

- `glyph.lisp`: immutable field, inscription and revision values; shared
  VM native-action boundary, with canonical action identity and exact delta.
- `world-script.lisp`: typed field schema, readers, checked transitions,
  immutable revision validation, compiler diagnostics, native registry mod
  and playable programming patterns.
- `magic-progression.lisp`: rank/grammar capabilities, learned quick source.
- `world.lisp` and existing combat/elemental modules: all actual mutation
  goes through ordinary immutable effect application.
- `analysis.lisp` / `game.lisp`: normal parser and checker plus literal
  field diagnostics, copy-world trial and real callback.
- `tests/world-script-tests.lisp`: real interpreter and game-level regression
  tests, not a second implementation.

New games use World Script as the primary language; old short training,
arena challenges and mods can still use native shorthand. The internal
engine and content remain procedural Common Lisp.
