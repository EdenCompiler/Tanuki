# Arcane Seal Language and Loom

The two schools compile to bounded instruction arrays in native C; the runtime
does not execute arbitrary machine code or Lisp. Compilation and casting are
separate. Casting is transactional: a failed expression, restriction, range,
Ink payment or field placement leaves the previous world and Ink untouched.

## Covenant Scribes — Arcane Seal Language (ASL)

A seal consists of named blocks, explicit statements and semicolons. It does not
use S-expressions or Lisp evaluation. Parentheses only group mathematical
expressions. Examples:

```
seal ObserveAndBend {
    let original = read air.wind;
    let boost = 2 + 2 * 2;
    when air.wind < 12 {
        rewrite air.wind = original + boost;
    }
    inspect air.wind;
}
```

```
seal Healing {
    when self.health < 80 {
        mend 5;
    }
}
```

```
seal FlameLance {
    emit fire 2 16;
}
```

Expressions: numerals, previously assigned locals, `read subject.property`,
`+`, `-`, `*`, `/`, grouping parentheses. Put spaces around operators;
hyphens appear in identifiers such as nearest-foe. Conditions:
`< > == <= >= !=`. Statements:

- `let name = expression;` (bounded local variables)
- `inspect subject.property;`
- `rewrite subject.property = expression;` (`+=`, `-=` also supported)
- `when subject.property comparison expression { ... }`
- `emit ink|fire|water|cold|charge POWER SPEED;` (aimed projectile)
- `mend EXPRESSION;` and `ward EXPRESSION;`
- `draft name for subject.property = expression;` and `commit name;`
- `word name { ... }` and `use name;` to reuse a bounded local subprogram
- `echo { ... }` to relay the enclosed code through a Moon Pool
- `shove [all] east|west|north|south;`, `calm nearest-wisp|all-wisps;`
- `lay fire|water|cold|charge;` to place existing material into the world ahead
- `travel tidewalk|windstep|seekpath;` in the open world
- `conjure vortex;` and `conjure boulder;` for rank-5 arcane constructs (6 Ink each)
- `close nearest-gaping;` to seal a boss head

Subjects include self, nearest-foe, all-foes, air, nearest-object, nearest-lantern,
nearest-sprout, all-lanterns, all-sprouts and all-objects.
Air fields are wind, temperature, humidity, gravity. Bodies support mass,
friction and momentum. Health is editable through costly bounded direct magic.
Ink can be inspected but not generated through rewriting. Lantern radiance and sprout growth are editable, like supported body and environmental properties.
Not every property applies to every target. Inspect-only values reject writes.
Bounded repeats use `repeat N { ... }`. Spell codes use ASL1/LOOM1 checksummed
clipboard text; raw source may also be pasted.

### Programmable groups and calculations

Use a subject group to build your own filter or fold. The engine snapshots the
group in deterministic order within brush reach. `current` selects the subject
of the innermost `each` and can be inspected, drafted, or rewritten like any
other subject. This example counts the health of weak foes without spending Ink:

```
seal Tally {
    let sum = 0;
    each all-foes {
        when (read current.health < 30 && read current.range-to <= 8) {
            set sum = sum + read current.health;
        }
    }
    report sum;
}
```

- `count all-foes`, `total all-foes.health`, `lowest all-foes.health`, and
  `highest all-foes.health` are read-only expressions. `weakest-foe` and
  `strongest-foe` are single target selectors.
- `when (expression) { ... } else { ... }` uses numeric truth (zero is false).
  Comparisons produce 0 or 1. `&&` and `||` short-circuit and preserve the
  last evaluated value. The older `when air.wind < 12` shorthand still works.
- `while (condition) { ... }` permits at most twelve iterations; `set`
  updates locals previously introduced by `let`.
- `abs(x)`, `sqrt(x)`, `floor(x)`, `round(x)`, `min(a, b)`, `max(a, b)`,
  and the remainder operator `%` work on numbers. `report x;` displays a result.
- `word name (a, b) { ... }` accepts up to two numeric arguments.
  Invoke it with `use name (expression, expression);`. Call earlier definitions
  only; zero-argument words and the earlier syntax still work.
- A magic cast supports up to twelve subjects per group; empty `each` is
  a no-op, empty `count` and `total` are zero. Bounds and invalid arithmetic
  fail the entire cast, including earlier Ink spending and world changes.

## Margin Weavers — original Loom syntax

```
warp DISTANCE RADIUS HEIGHT
thread wind|ink
form disc|ring|beam
flow attract|repel|orbit|jet|updraft POWER
hold SECONDS
slide SPEED
bind
```

Only `warp` and `bind` are required. Defaults match the original basic
weave. A new field is constrained by rank, reach, duration and at most three
active fields. Borrowed wind is limited by atmospheric wind and costs less;
arcane ink supplies its own force. Stationary natural fields move targets without
doing direct contact damage; moving natural fields and arcane fields hit once
per hostile until recast. Elemental damage is separate. Launches stop at walls.
Other instructions:

- `dye wind fire|water|cold|charge`: transfer existing elemental matter.
- `dye ink fire|water|cold|charge`: supply matter using Ink.
- `shift DISTANCE ANGLE`: reposition nearest field.
- `turn ANGLE`: rotate nearest field.
- `cast-off SPEED ANGLE`: launch nearest field.
- `cut`: release nearest field.
- `seal`: close the nearest gaping Kakko head for one Ink.

Rank-5 creative example:
```
warp 3 3 3
thread ink
form disc
flow orbit 3
hold 5
bind
dye ink fire
```

A natural tornado can also become a fire tornado if a fire projectile touches
the field. The field applies orbital force and heat damage; it isn't just a
particle effect. Fire mixed with water produces steam. Creative and Training
allow testing without ordinary Ink expenditure. In a normal world unlawful
weaves witnessed near towns reduce trust and raise suspicion.

A separate school specialization choice unlocks at rank 3. Changing discipline
is allowed at any time. Both keep independent practice counts.

More examples and the adventure balance rules: [Native glyphcraft and R9 shrine recipes](ASL-PARITY.md).
