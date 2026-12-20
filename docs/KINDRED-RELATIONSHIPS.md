# Kindred — friendships, favors and faction consequences

Talk to one of the 96 generated villagers with ENTER. The existing greeting,
lore hand-ins, quest consequences and shop remain intact. After their first
conversation, a social folio offers five choices. Use arrows and ENTER,
number keys 1–5, or click a choice.

* **Get to know them:** a personal conversation reflecting their temperament.
  Once per 120 seconds of adventure time; a friendly resident can share up to
  two hearts or ink when Poko is low. Time in a dialogue or pause does not
  advance the social day.
* **Ask how to help:** accept a real task. Market/garden residents need food,
  guild hall residents need ink, workshop residents need repair money, and
  gate/courier residents ask you to clear a new raid at their village beacon.
  Return to the same resident to fulfill the favor. A favor gives friendship,
  +6 village trust and 7 mon. Two stable local contacts hear of the help.
* **Give a thoughtful gift:** actually spends the rice/ink/mon displayed.
  Once per resident per social day. A gift is refused if the bag lacks it.
* **Discuss the two peoples:** the four villages remember distinct harms.
  Choose reconciliation, separation, or dismissal. The person remembers
  that choice; it cannot be repeated for reputation farming.
* **Say goodbye / trade:** retains existing trade permissions and discounts.

## Personal bonds versus village reputation

Every resident has an individual bond (-50 to 100), separate from the existing
four village reputations. Humans and cautious personalities tend to begin more
guarded. Listening, favors and gifts raise friendship; threatening them or
casting near fearful human witnesses lowers it. Friends (25+) stop and turn to
greet Poko even in a wary village; unfriendly residents (-12 or less) avoid him.
Friend and Confidant (50+) milestones each award supplies once. Daily friendly
conversation can provide modest recovery, not infinite healing.

The other people have deterministic connections: a neighbor and a coworker.
Gossip about completed favors improves those contacts' individual bonds a
little. Other NPCs' personalities, appearances and daily schedules are preserved.

Each explicit stance has visible consequences:
- **Bridge:** local reputation +3, paired village +2, accord +1.
- **Stand apart:** local +5, paired village -6, accord -1. Wary/bold residents
  appreciate it; others dislike blame. These changes affect existing trade
  prices/availability and public-magic acceptance.
- **Dismiss:** local -4, personal -8, accord -1.

Petalbrook/Sunreed and Lotus Landing/Whitepine are paired across the two
cultures. Other villages do not lose reputation when a local action occurs.
The Reputation journal shows the actual standings and signed accord.
The Residents journal prioritizes accepted favors and friends, with bond,
remembered choices, activity and contacts. Gold exclamation markers on
the map follow residents with an active favor. Dialogue results save when
Poko returns to the open world, so the confirmation doesn't cover the dialogue.

The main demo plot and its authored ending are unchanged. The new relationship
system applies to optional social gameplay in the open world.

## Implementation

- `tanuki/relationships.lisp`: pure world operations, social memory,
  deterministic links, menu/choice state, conversation camera.
- `game.lisp`, `ui.lisp`, `ui-actions.lisp`: ordinary interactive dialogue,
  keyboard and pointer input, illustrated choice panel, journal.
- `frontier.lisp`, `reputation.lisp`, `minimap.lisp`: personal NPC behaviors,
  local witnesses, existing reputation consequences, moving favor markers.
- `tests/relationship-tests.lisp`: bond, limits, true costs, favors, cross-faction
  effects, persistence, keyboard/pointer and layout tests.
- `bin/kindred-capture.lisp`: native game recording with a staged position and
  three rice balls in the bag; actual dialogue inputs earn every bond and
  faction change. No friendship or reputation is injected.

All relationship data uses serializable world flags; no new save migration
is necessary. Run with `sbcl --script run.lisp`.
