# 0.146 — programmable Loom and native ink-blot recovery

Physics changes are paused. The two native spell languages retain their own
surface forms; the uploaded Lisp project is the semantic oracle, not an
imported parser.

## Margin Loom

Existing flat LOOM1 pages are unchanged. Start a programmable page with WEAVE:

    weave WindPattern
    define size(n) as n + 1
    for each n from range(1,3)
      warp (2,size(n),2)
      thread wind
      form disc
      flow repel (n)
      hold 2
      bind
    end

The shared typed VM exposes numeric expressions, list and reference values,
functions, lexical closures, recursion, loops, prepared pages and persistent
archive imports to Loom. Its effect instructions remain Loom-only, not
unrestricted Mandala rewrites. Dynamic operands preserve the existing
integer, rank, reach, Ink and field-capacity limits. Flat typed operands
are still accepted in a WEAVE page, and parentheses with comma-separated
expressions support dynamic geometry, force, lifetime, motion and heading.

    weave IndependentFields
    warp 1 1 2
    bind
    remember first-field as last-field()
    warp 3 1 2
    bind
    remember second-field as last-field()
    shift (4,0) on first-field
    cut on second-field
    when value-of(first-field,field-radius) equals 1
      turn (45) on first-field
    end

Field references carry a transaction-local generation, so deleted/reused
slots cannot accidentally redirect effects. nearest-field() and
last-field() return field references. value-of reads field-radius,
field-height, field-power, field-life, field-speed, field-yaw, field-element,
field-energy, field-shape and field-flow. field-count of air reads active
ordinary fields. Imports use named Loom definition pages in the existing archive.

## Recoverable ink blots

The original source VM supports retry, skip-as-nothing and substitute-a-value,
plus structural close-ring/drop-stray repairs. The native VM exposes those
restarts without importing Lisp syntax:

- R / Retry re-executes the failed operation.
- S / Skip returns nothing in an expression, or skips a failed effect.
- U / Substitute supplies a selected number; left/right or +/- changes it.
- B / Self supplies a world reference to the caster, the original default
  suggestion.
- Escape / Dismiss discards staged changes.
- Structural repair closes missing END/parentheses or removes stray ENDs;
  it never silently inserts BIND or executes an edited spell.

The editor offers repairs and asks the player to cast the corrected page
again. On a runtime blot, desktop/mobile show a blocking restart panel.
Nested function/collection errors are recovered at the actual dynamic
expression operation; sequential repairs preserve earlier decisions.
The C design deliberately stages all effects in its existing atomic
transaction, then deterministically replays the unchanged baseline with
recorded restart decisions. No Ink, effects or achievements are committed
twice; dismissal rolls the cast back, rather than retaining the partial
effects already applied by the incremental Lisp interpreter. Fuel,
rank, target validity and collection bounds are not bypassed by restarts.
There are at most 32 recovery attempts. Direct ordinary C spell_cast remains
strict and atomic for existing callers.

## Validation

The exporter executes the actual uploaded R39 VM's retry/skip/substitute
operations (including nested calls and repeated faults), and its typed
Loom compiler for 30 energy/shape/flow combinations. Tests compare five
source restart results, all 30 source-derived field specifications,
and additional native cases including stable field references, stale
slot rejection, explicit target operations, archive imports, rollback,
structural repair, and backward-compatible flat Loom/ASL scripts.

This is the native functional equivalent of the two requested language
subsystems, not a replacement with the original Lisp interpreter. Native
resource caps, syntax and atomic recovery policy remain intentional
differences.
