# Native desktop glyphcraft
> Historical reference: the original C-style ASL syntax below still compiles; the current public surface is the inscription language in MAGIC.md.

The PC port preserves the Covenant's legal world edits and the Margin's illegal
fields. It has no Lisp interpreter. Loom keeps its original flat syntax.
Covenant Mandalas use the typed Arcane Seal Language (ASL).

## Shrine recipes

Lantern Court: stand within brush reach of the unlit lanterns, then cast one
edit per lantern or write `all-lanterns` to illuminate them together. Lighting,
blooming, calming and shoving prepared objects cost no Ink, like the original.

```
seal CourtLight {
    rewrite nearest-lantern.radiance = 1;
}
```

Stone Garden: push the nearest stone two paces along the ground, or cast once
on every stone in reach. Change `east` to `west`, `north`, or `south` to choose
another direction. Deep water, steep grades and obstructions block the move.

```
seal Garden {
    shove all east;
}
```

Reed Court: bloom each sprout. Quiet Bell: use `calm nearest-wisp;`. Calming
is a world edit, not damage, and a peaceful wisp remains alive. Use
`calm all-wisps;` to soothe the group within reach.

```
seal Reed {
    rewrite nearest-sprout.growth = 1;
}
```

## Moon Pool echoes

A pool can relay the enclosed instructions, using its position as the cast
origin. The player stays on shore and pays only the charges of any enclosed
paid words. Nest blocks to chain through different pools.

```
seal PoolAnswer {
    echo {
        rewrite all-lanterns.radiance = 1;
        rewrite all-sprouts.growth = 1;
    }
}
```

The Open Parenthesis can reuse exactly the same word from shore and from its
pool. Named words are local to the seal and may call earlier words. They
cannot recurse or call a name before it is defined.

```
seal Parenthesis {
    word restore {
        rewrite all-lanterns.radiance = 1;
        rewrite all-sprouts.growth = 1;
        calm all-wisps;
    }
    use restore;
    echo { use restore; }
}
```

Closing a worn-down Kakko head costs one Ink. Use
`close nearest-gaping;` in a seal or a standalone `seal` in Loom.

## Preview, draft and commit

A cast is atomic. Neither Ink nor the world changes if a later instruction
fails. Inspection and drafting cost no Ink. A draft captures one subject and
its old value; commit rejects the entire program if that value changed
between drafting and commitment.

```
seal Barometer {
    let old = read air.pressure;
    draft breeze for air.pressure = old - 4;
    commit breeze;
}
```

A novice may use a 1-Ink aimed neutral shot:

```
seal MoonBolt { emit ink 1 16; }
```

Fire and water unlock at rank 2, cold and charge at rank 4. Use `lay fire;`
or `lay water;` to place matter two paces ahead, then borrow it with Loom
(`dye wind fire` if it is inside the field). Dyes and steering need rank 2;
pure Ink needs rank 3.

## Borrowed storms

Pressure, humidity, temperature and wind edits affect a 24 m cell, not the
whole world. Modified air gradually relaxes and expires after 30 seconds.
At least 12 hPa below ambient pressure, 55% humidity, and 12 wind shear are
needed before heat and shear can build enough instability for a vortex.
Read `air.vorticity` (0–100) and `air.vortex-active` to inspect it. A natural
vortex consumes local instability and is capped below arcane strength.
Rank 5 can use `conjure vortex;` for 6 Ink. Both share a twelve-second
recovery in the adventure.

## Matter and momentum

Borrow nearby material by editing a movable prop rather than creating one.
Mass influences acceleration and contact impulses; sufficiently fast objects
can knock into each other or strike hostile creatures. Rank 5 can instead use
`conjure boulder;` for 6 Ink: a stronger projectile that launches from the
caster's facing direction, dissolves after eight seconds and is limited to
one at a time. It still collides with walls and can pick up elements.

Water mixed with cold produces ice that reduces traction, while fire mixed
with water or ice produces steam. Matter carried by a prop can transfer
through a physical collision without renewing its remaining duration.
Moving elemental projectiles meet intervening world geometry and objects
before affecting targets or fields behind them.

## Wayfarer

Open-world travel magic includes `travel seekpath;` (1 Ink), which reveals
nearby treasure marks, and rank-4 `travel tidewalk;` and `travel windstep;`
(2 Ink each). Tidewalk returns you to the recorded dry bank when it expires
over water. Windstep strengthens jumps and lets you glide by holding Space.
All seven original treasure caches yield Wayfarer mastery, adding six
seconds to both timed spells.

## Training and specialization

There are 18 named skill nodes in the two independent schools. Rank 3 unlocks
attunement. Earn one point per rank from 3 onward; each branch earns another at
4 and 10 matching, paid casts around living hostiles. A completed preview or
failed transaction does not award practice. Tier upgrades require their
previous node, rank, practice, and a point in that school. Creative and
isolated practice modes can exercise the trees without those rank gates.

Cast limits stay meaningful: an adventure seal may execute 1, 2, 2, 3, or
4 paid words at ranks 1–5. Costs and benefits are enforced by the runtime,
including repeated instructions, drafts and group writes. The native C game
still uses its own health and Ink scale; its arithmetic and feature set are
not yet interchangeable with every R9 Lisp glyph or save.


## General spell computation

ASL now ports practical cases from the R9 language fixtures without exposing
Lisp evaluation: pass numeric arguments to reusable words, loop over groups
(`each`), choose an inspected subject from within the loop, sum/min/max/count
over live properties, branch, evaluate short-circuit conditions, and update
numeric accumulators. For reference, `each` + `when` expresses a filter and
`each` + `set` expresses a numeric fold. Arbitrary heterogeneous lists,
first-class callable values, and unbounded recursive functions are not yet
translated one for one. See [the spell manual](MAGIC.md).
