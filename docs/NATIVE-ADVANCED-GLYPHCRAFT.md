# Native advanced Glyphcraft — 0.142

The C-port Mandala/ASL and Margin Loom are the only public languages. No TQ1 or Lisp-form parser, no host Lisp evaluation. The previous 0.141 experiment is retained only in Git history. ASL1/LOOM1 sharing and native Android clipboard are unchanged.

## Mandala

Stable reference binding (instead of a Lisp LET containing a world reference):

```
inscribe LanternWitness
bind lantern to nearest-lantern
when radiance of lantern equals 0
    radiance of lantern becomes 1
end
ask radiance of lantern
```

A name captures the selected entity once, not the next one after a property changes. References expire when their target dies, disappears, leaves brush reach, or the iteration ends. The existing `foresee ... as ...` / `affirm` revision system accepts named references and refuses stale revisions atomically.

Named iteration, filtered selection, and ordered iteration (native equivalents of source EACH, FILTER and SORT-BY):

```
inscribe Priorities
for each foe in all-foes ordered by vigor descending where vigor of foe above 3
    say vigor of foe
end
```

`ordered by` unlocks at rank 4; ascending is default. Equal keys retain their original order. Nested named loops retain outer bindings. Native bytecode limits remain: 12 named references, 12 subjects per group, bounded nesting and execution fuel. Existing expressions, numeric memories, defined words, and transactional casting stay intact.

## Margin Loom

A bounded, typed multi-warp repeat is native Loom syntax:

```
repeat 2
    warp 1 1 2
    thread wind
    form disc
    flow repel 1
    hold 1
    bind
end
```

Each repeat must contain complete bound statements, supports 1–12 repetitions and up to four nested repeats, with an independent expansion budget and existing instruction/active field/ink limits. No unrestricted recursion or unbounded expansion.

The functional regression exercises stable targeting, stale revision rejection, filtered and sorted iteration, reference scope, Loom expansion and ASL1 integrity. More advanced first-class collection values and general callable-value constructs remain to implement in native syntax. Existing C language is not replaced.
