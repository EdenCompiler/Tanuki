# Spell postcards: exchange Glyphcraft with other players

No account, server, mod or network access is required. A spell code is plain
text that can be pasted into any message, forum, note or Discord chat.

## How to share

1. Write a spell in the mandala and open the Grimoire (Ctrl+K), or press K from
   the adventure. Select an archived spell, current page (Inscribe), or a pattern.
2. Press **Copy spell** (Ctrl+C).
3. Paste the copied text into a message, for example:
   `TQ1 ( REWRITE SELF IMPULSE 1 )`.

## How to import

1. Copy the other player's complete TQ1 code.
2. Open the Grimoire, click **Paste spell** (Ctrl+V).
3. Inspect the resulting mandala and edit or test it. To keep it, open Inscribe
   and give the page a new name; bind to a quick slot only if you want to.
   The previous mandala is available through the editor's undo history.

Copy and paste do not cast anything or grant ranks, damage, ink, glyph access,
or resources. Import uses the same checker and progression as ordinary magic;
unlearned words and fields are rejected. The archive and quick slots are not
changed on import. Codes use a version prefix, plain ASCII tokens and balanced
parentheses, limited to 8,192 characters, 256 tokens and 32 nested rings.
The parser never invokes a Lisp reader or evaluator. Mod-specific words need
to be installed and usable on both sides.

The codec is in `tanuki/spell-sharing.lisp`. UI actions are in the Grimoire
and outbox requests; the native GLFW clipboard transport belongs to Leaf's
windowing layer. Unit tests use an isolated clipboard adapter to verify full
request dispatch, locked-glyph rejection and exact round trips with numbers.

Verification: exact round-trip including decimals, rejected host-reader syntax and overlong/deep codes, real Grimoire UI request dispatch between independent demo worlds, resource and spellbook non-mutation, locked glyph rejection. Native GLFW clipboard symbols resolve; the headless test uses an isolated clipboard adapter rather than a desktop clipboard.
