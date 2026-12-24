# R52 — On the Road

## Traveling together

Cho is available throughout the authored campaign, including the regional maps and dungeon interiors. Her four new personal conversations reflect recovered refuges, recovered archives, regional testimony and the charter; decisions are remembered. Cho retains optional route scouting and combat warnings, but never automatically solves puzzles or damages opponents.

Three regional contacts can join the Wanderer's expedition after their relationship reaches acquaintance (8 points of trust). Speak to them, listen to their personal stories and discuss the real conditions of their district.

| Traveler | Home | Specialty |
|---|---|---|
| Hana | Moonpetal Marches | One ink pot after reading each distinct dungeon archive |
| Yui | Whitepine Crown | One rice ball per visited district |
| Hina | Ironwood Reach | One repaired ward clasp per recovered refuge |

Only one additional traveler can join Cho at a time. Ask Cho → Traveling companions to talk, request earned field support, or let the traveler return home. They have collision-aware walking, visible poses, and stay with the player during travel and dungeon visits. Their home NPC is absent while traveling and restored by identity upon return. The same bond and conversation memories persist through save and reload. Support neither repeats nor replaces any shrine or quest requirements.

## People

All 27 authored district contacts now move between staggered local routines while near the player and stop when approached. Their local conversations acknowledge actual restoration and inquiry outcomes. Named characters appear in the People journal after meeting. Ordinary and important NPCs can remember an unkind answer; a single apology per topic can help repair the relationship without erasing the original memory. All existing quest dialogue and rewards remain separate.

## Android

The play controls now have a floating joystick, touch-first action groups, five real spell slots, contextual utility controls, and direct access to Cho, map, inventory and spell pages. Desktop keyboard shortcuts remain unchanged.

The mobile spell workbench uses large token and palette cells, categories and numeric operands, explicit cursor movement/editing, undo, safe diagnostic preview, and named archive actions. It calls the same Mandala and Loom compiler and VM as desktop: no separate simplified magic system. Existing four beginner examples per school remain the only built-in public examples.

## Checks

- `tests/r52-companions.lisp` exercises actual conversations, recruitment, movement, save, dungeon transfer, limited archive help, dismissal and reconciliation.
- `tests/r52-touch-spell-editor.lisp` creates Mandala and Loom spells through the actual pointer route, edits and saves them, previews safely and completes a paid lantern cast.
- `tests/r47-cho-companion.lisp` retains original Cho conversations and scouting behavior, with the new party entry.

These checks do not measure physical-phone performance.
