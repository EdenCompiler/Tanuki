# Magic: Covenant and Margin

The Covenant makes lawful changes to the existing world. Margin Weavers
compose volumes of threads. Both are genuine programmable languages;
neither executes C, Lisp, or arbitrary host code. Write everything directly
in the workbench, or use the optional glyph palette and recipe catalogue.

## Covenant inscriptions (Mandala, ASL)

Write a name after **inscribe**, followed by one magical clause per line.
A name is optional. The page ends naturally at the end of the draft; no
braces, semicolons, or enclosing function are needed. Indentation is for
readability. Nested clauses close with **end**.

    inscribe Dawn
    radiance of nearest-lantern becomes 1

The language has a consistent grammar that reads like modifying the
world's written laws.

    inscribe Feather
    mass of nearest-foe falls by 2
    momentum of nearest-foe rises by 3

    inscribe FireLance
    remember strength as 1 + 1
    send fire with strength across 16

    inscribe Judgment
    when health of nearest-foe below 6
      health of nearest-foe falls by 5
    otherwise
      shelter 1
    end

### Writing and reading

- property **of** subject **becomes** value sets a clause.
- **rises by** and **falls by** add and subtract.
- **ask** radiance of nearest-lantern inspects a property.
- **say** count all-foes reports a computed expression.
- **remember** power **as** 3 + 2 names a value; **change** power **to** 4 updates it.
- Property phrases in expressions read real world data: health of current, wind of air.
- Comparisons: below, above, equals, differs, at-most, at-least; and/or with normal precedence.
- Parentheses group arithmetic; abs, sqrt, floor, round, min, max are supported.
- Aggregate queries: count all-foes, total health of all-foes, lowest health of all-foes, highest health of all-foes.
- **send** fire **with** power **across** range, **spread** water, **restore** 5, **shelter** 1.
- **walk** tidewalk / windstep / seekpath requires the corresponding learnt traversal.
- **summon** vortex or boulder uses expensive arcane power; **push** all east moves bodies.
- **close** nearest-gaping and **calm** nearest-wisp affect special targets.

### Deeper inscriptions

    inscribe Garden
    word tend
      radiance of all-lanterns becomes 1
    end
    invoke tend
    echo
      invoke tend
    end

Words may take up to two parameters, invoked with parentheses. They cannot
recurse and cannot reference words defined later on the page. Repeat N times,
while condition, for each all-foes, when/otherwise, word and echo are bounded
nested clauses, closed with end. Preview checks the world, rank, ink and
execution limits; a syntax check alone does not imply a spell can be cast.

    inscribe Barometer
    foresee breeze for wind of air as 3
    affirm breeze

A revision captures a specific clause; affirm commits it through the same
transactional safety rules as the old draft/commit. No new runtime effects
or rank exceptions have been granted by the notation change.

## Margin Loom (unchanged)

    warp 2 2 2
    thread wind
    form disc
    flow orbit 2
    hold 3
    bind

Natural thread borrows the atmosphere and is weaker/cheaper. Ink thread
manifests stronger, expensive fields. Combine with dye, shift, turn,
cast-off or cut. A bound wind field can be fed fire. Loom's syntax and
rules remain as in the previous release.

## Controls

F1 opens spell writing. Click the code pane to type directly. Ctrl+F
searches optional glyphs. Tab switches schools. Ctrl+T trials a draft on a
copy of the world; Ctrl+Q casts it. Ctrl+S saves a page; K opens the
grimoire. Ctrl+Z/Y undo and redo. Click the Recipes tab for optional examples.

Previous ASL1 spell codes, saved pages, mod spells and old seal Name { ... }
source still compile with the legacy grammar. Loom1 codes are unchanged.
For older examples see MAGIC-LEGACY-ASL.md and ASL-PARITY.md (legacy
reference); new built-in examples use inscriptions.
