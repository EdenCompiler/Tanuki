# The Bell That Remembers
## A second compact, playable adventure demo

On the title screen choose **Play Bell Demo**. The original Lantern Accord
story demo remains available under Play Story Demo. This is a self-contained
chapter with an ending and replay support, not a declaration of full release.

### Story
The Moon Scribe created the valley, but humans and magical animals once
helped each other build the roads and bells. An old covenant promised that
no traveler should lose their name or home because of their species.

After a tragic granary fire a frightened ruler ordered a record-keeper,
the Redactor, to remove the covenant. The guardian outlived the ruler
and began treating memory itself as a threat. A broken bell near the
Stone Circle retains the echo of a forgotten witness.

Poko and Cho can recover those memories without revealing the original
campaign's secret of the Moon Scribe's closing parenthesis. The episode develops
the human/animal mistrust already established in the Lantern Accord.

### Playable episode
1. Listen to the broken bell at the Stone Circle. The witness grants a
   modest set of supplies and fills empty quick slots with combat spells.
2. Walk to the Stone of Names and read the first historical inscription.
3. Defeat the Erasers in a two-wave ink ring using ordinary combat.
4. Read the broken covenant beyond the ring. The witness supplies a
   limited recovery before the next encounter.
5. Enter the Bell Court, dispatch a raider wave and fight the new Redactor.
   It changes attacks at 60% and 25% health: a sweep and curse give way
   to volleys and ground shock, then charges. It has a generated robe,
   articulated limbs, cracked mask and orbiting torn pages.
6. Walk to the restored bell and choose to preserve the names in public
   or grant the witness rest. Both retain the lore record, restore the
   shrine and award meaningful, different one-time rewards.

The Gold objective marker follows these stages; the story steps stay in
the journal. Three genuine lore fragments are saved in the Lore pages.
The episode is also available as an optional excursion in the original
adventure, not just when launched through the title menu. Demo completion
offers return to title or continued exploration.

### Controls
WASD move, mouse or arrows orbit camera, Enter interact, F claws, C roll,
V belly drum, Q rice, Z ink refill. Quick slots 1–4 are STRIKE nearest,
STRIKE group, WARD and MEND if those slots were empty.

### Implementation
- tanuki/witness.lisp: chapter markers, lore, quests, dialogue, ending choice
  and demo entry. Existing ink ring VM handles combat and reward progression.
- tanuki/bestiary-models.lisp and bestiary.lisp: actual new Redactor rig,
  phase patterns and combat brain.
- tanuki/game.lisp, view.lisp, menu.lisp and ui.lisp: tracking, native
  interactions, model rendering, demo entry and completion.
- tests/witness-tests.lisp: real demo entry, encounter gating, lore and
  ending rewards/save, plus existing boss and world spacing regressions.
- bin/witness-playthrough.lisp: uninterrupted input-driven traversal from
  the actual title screen to chapter completion. No teleporting, direct
  quest state injection, time cuts or modified enemy health. Native audio
  and every second 60 Hz simulation update recorded at 30 FPS.

The game remains a demo. The source archive includes both playable episodes
and the previous exploration/simulation systems.
