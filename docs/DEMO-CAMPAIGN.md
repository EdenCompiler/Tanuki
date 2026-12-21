# The Lantern Accord
## Story demo for Tanuki and the Quoted Moon

Choose **Play Story Demo** on the title screen. The original full adventure is
still accessible through **New Game**; it is not required to complete the demo.

A shared trade lantern has vanished. Petalbrook (animal artisans) believes the
humans have taken it, while Sunreed (human caravans) fears magical sabotage.
Poko and Cho restore the three lanterns at the Lantern Court, recover a lost
village account, hear each keeper, defend the trade road from an ink incursion,
then return its stolen light. The encounter ends with a fragment of the
eight-headed Open Parenthesis, and the epilogue points toward the full adventure.

### Playable route (seven main objectives)
1. Meet Bunbuku at the Stone Circle.
2. Relight the Lantern Court using Glyphcraft. F1 opens the prepared program;
   1 quick-casts it; users may edit or draw their own program.
3. Use M, select invited Petalbrook, and travel. Pick up the glowing tale.
4. Talk to the fox keeper; receive testimony and the Sunreed invitation.
5. Speak with the human keeper before casting magic in his streets.
6. Walk through the trade gate to an actual two-wave arena. F/C/V attack,
   dodge and drum, or 2 casts STRIKE. Wear the Loose Parenthesis down, then 3 casts
   SEAL on its gaping mouth. Q heals, Z restores ink.
7. Return to Sunreed. The light is restored, trust improves, the epilogue plays,
   and a completion recap lets the player keep exploring or return to title.

Invitations unlock travel without marking a place as visited. Both keeper
targets follow the moving NPCs. The finale is a separate encounter: it never
sets the full adventure's victory flag. Failed attempts reset the encounter
and respawn Poko by Sunreed's gate. The existing save format stores the new
campaign flags; the demo writes an autosave at completion. The protected
painted trade lantern is a permanent world object after the accord.

### Code
* `tanuki/demo.lisp`: story, quest data, dialogue branches, encounter definition,
  chapter flags, supplies, reward and demo start/tick.
* `tanuki/game.lisp`, `step.lisp`: normal player/gameplay integration.
* `tanuki/menu.lisp`, `ui.lisp`: demo entry, native chapter cards and recap.
* `tanuki/chart.lisp`, `deeds.lisp`, `save.lisp`: fast travel and progression.
* `SEAL` is the editable alias of the original CLOSE verb; the engine's
  closing-parenthesis token had the same name as CLOSE, preventing that
  spell from parsing in the player-facing editor. Existing mod VM calls
  retain the old verb, while actual spellbook use uses SEAL.
* `bin/demo-driver.lisp`: scripted walkthrough with normal inputs, including
  a real gate-to-arena walking segment, actual casts, conversation, arena wave
  progression and completion. Local positions are cut between shots for speed;
  no quest flags or enemy health are injected.
* `bin/demo-capture.lisp`: native OpenGL video of the walkthrough.

This is the campaign-content milestone, not yet the itch.io release packaging
and hardware compatibility milestone. Launch from source with SBCL and CFFI,
using the existing `run.lisp` entrypoint.
