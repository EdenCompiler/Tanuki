# Native advanced spell VM — 0.145

This pass ports the programming capabilities of the uploaded R39 source into
the existing C Mandala grammar. It does not import the Lisp/TQ1 grammar or run
host-language code. Existing ASL1 and LOOM1 sources remain compatible.

## Values, functions, and closures

```
inscribe Example
define factorial(n) as if-value(n below 2, 1, n * factorial(n - 1))
remember offset as 7
remember add-offset as lambda(x, x + offset)
change offset to 99
say call(add-offset, factorial(4))
```

Named functions can return numbers, lists, references, callable values or
prepared pages. Named recursion uses the existing bounded VM. Anonymous
`lambda0`, `lambda`, `lambda2`, `lambda3` retain lexical captures by value,
including captures of outer parameters and transitive nested captures.
`function-value(name)` obtains a callable; `call(f,...)` invokes it.

## Collections and world references

```
inscribe Relight
remember unlit as filter(lambda(x, not(value-of(x,radiance))), subjects(all-lanterns))
for each ref from unlit
  choose lamp from ref
  radiance of lamp becomes 1
end
```

Lists: list, range, length, first, last, nth (zero-based), rest, take, drop,
reverse, append, cons, empty, member, sum. Higher-order operations: map,
filter, find, any, all, fold, sort-by (stable), plus direct group functions
any-of, all-of, count-if, sum-of, fold-of. Lists may contain lists, world
references, functions or pages. Subject values retain identity and reach checks,
and can be inspected using value-of, is-kind, and has-field.
Numeric predicates not, even, odd, zero and lazy if-value compose with existing
comparison and short-circuit logic. Dynamic repeat accepts up to 20 iterations;
while accepts up to 30; all loops retain execution fuel limits.

## Prepared effect pages

```
inscribe Prepared
word illuminate(ref)
  choose lamp from ref
  radiance of lamp becomes 1
end
remember page as page-value(effect-value(illuminate), subject(nearest-lantern))
perform page
```

Pages capture arguments, and can be stored, passed and executed inside the
native echo block. Paid effects remain transactional and obey Ink/rank limits;
recursion/iteration cannot evade the budget.

## Reusable definitions

Cast or save a native definition page named Math in the archive:

```
inscribe Math
define twice(n) as n * 2
```

Then use it in any spell:

```
inscribe Calculation
import Math
say twice(4)
```

An import may contain only declarations; top-level effects are rejected.
Imports can nest to depth four; duplicate dependencies are deduplicated and
cycles rejected. The existing archive and save format persist library pages.
Export/import dependent pages separately when sharing an ASL1 spell. No host
paths, external code, or Lisp evaluation are used.

## Verification and limits

The fixture is exported by executing the real R39 Lisp VM (FN/CALL, recursion,
MAP/FILTER/FIND/ANY/ALL/FOLD/SORT-BY, nested closures and list operations).
136 source-oracle comparisons pass, along with integration checks for stable
references, loops, prepared pages, rank gates, save/reload, and rejection of
invalid programs. Lists allow up to 200 items, source world groups remain
bounded to 12, call depth 24, callable declarations 8, and dedicated
function fuel 600. The C port still has tighter native numeric/source and world
group bounds than Lisp; it has not imported the original Lisp error-restart
editor or every source VM special form. Loom remains its separate native
spatial language, with its existing repeat blocks.
