# Moon Arena — challenge mode

Open **Practice → Arena Trials** from the title or pause menu. The original
**Moon Dojo** (best-of-three rival duels) remains available in Practice, now
sharing the rebuilt 3D arena and a readable incoming-attack indicator.

## Four challenges

| Challenge | Rules |
| --- | --- |
| Lantern Gauntlet | Five waves, from imps and shieldbacks to a summoner and a gaping parenthesis head. |
| Moon Rush | Three mixed waves; clear them in 90 seconds of active fighting and spellcasting. |
| Rival Circuit | Gama, Kon, Fukuro and Daruma in order, using their real existing rival AI. |
| Endless Ink | Procedurally patterned waves, capped at eight initial foes per wave. Every fifth wave has a parenthesis head; health increases as waves advance. |

The run starts with ten hearts, twelve ink, two rice balls and two ink pots.
Each cleared non-final wave grants at most three hearts and five ink, with a
brief intermission. Timer and combat stop during menus. During Glyphcraft,
enemies move at 35% speed rather than freezing outright. Rewind and fast
travel are disabled in scored runs. Enemies and the camera stay inside the
fighting ring. All established attacks, dodges, combat AI, spell evaluation,
hit reactions and VFX are used directly.

## Loadouts

* **Storm Scribe:** Strike, Chain, Gust, Mend, Seal.
* **Foxfire:** Strike, Kindle, Flare, Mark, Seal.
* **Moon Guard:** Strike, Snare, Shatter, Ward, Seal.

Every word is available in the mandala. F claws, V drums, C rolls; 1–5 cast
prepared spells. Q heals with rice, Z refills ink. SEAL (5) finishes a gaping
parenthesis head. Use sustained movement and the warning shapes instead of standing
in an attack's path.

## Progress and replay

Every completed wave awards 1,000 points; finite victories award additional
health/time bonuses. Bronze/Silver/Gold medals and personal best scores,
best wave, wins, attempts and fastest victories are stored locally in
settings, separately for each challenge and difficulty. Endless awards
medals after clearing 1/5/10 waves. The campaign's world, inventory,
reputation, progression and existing save slots are held separately. Return
from the arena to the same adventure. The title screen menu shows records.

## Architecture

* `tanuki/arena-trials.lisp`: declarative modes and spellbooks, isolated
  arena world, timed state machine, wave spawning, score/medals, records,
  combat during Glyphcraft, boundary and camera protection.
* `tanuki/state.lisp` and `save.lisp`: typed run state and local settings
  record persistence.
* `tanuki/rivals.lisp`: code-generated ring floor and moon inlay, galleries,
  ornamental gates and lantern pillars shared by trials and duels.
* `tanuki/game.lisp`, `step.lisp`, `menu.lisp`, `ui.lisp`, `ui-actions.lisp`:
  integration, entrance, pause, results, readable arena HUD.
* `bin/arena-driver.lisp`: real-input walkthrough; no injected enemy damage,
  flags or quest completion.
* `bin/arena-capture.lisp`: native capture of a complete Moon Rush run and a
  Rival Circuit fight.

This is a single-player challenge and personal-score mode. It does not
claim online leaderboards or multiplayer.
