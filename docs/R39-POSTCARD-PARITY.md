# 0.141 — Original Glyphcraft postcards

Source: the supplied Tanuki Lisp R39 archive (commit b51d466a7d8e13ed8ec464525c4c6b92e66ca2a6), `spell-sharing.lisp`, `school-dsl.lisp`, `glyph.lisp`, and `world-script.lisp`.

- Safe ASCII TQ1 validation, 8192-byte transport, 256 tokens, 32 nested rings; no Lisp reader or host evaluation. The native editor still holds at most 2047 bytes, so overlong valid source pages are rejected rather than truncated.
- Source parentheses can be entered or pasted unchanged. For supported Covenant forms, native lowering preserves lexical numeric locals, SEQ, IF, WHEN, scalar READ/SAY, arithmetic/comparisons and single EACH over an entity group. Flat Margin programs compile directly. Source rank and read-only property checks block incorrect writes.
- Native copy/paste now accepts original TQ1, exports imported source plus compatible default slots and flat Loom programs as TQ1. ASL1/LOOM1 remain supported for C-only pages. Invalid or locked codes do not change the editor, book, inventory or world. NativeActivity uses Android's own clipboard on explicitly selected Copy/Paste; desktop uses SDL.
- 26 source lexical outcomes, 55 actual original grimoire diagnostics, and 44 permitted VM effect comparisons. Additional depth/token limit and flat Loom checks.
- Remaining: source closures, general lists, arbitrary entity-ref bindings, INSPECT full records, DRAFT/COMMIT source syntax, richer operators, full source diagnostics, and source pages longer than native storage. Unsupported source is rejected visibly rather than silently changed. Android clipboard is built but not physically device-tested.

Reproduce the oracle: `sbcl --script tests/export-r39-postcards.lisp /path/to/Tanuki-main/ tests/fixtures/r39_postcards.h`.
