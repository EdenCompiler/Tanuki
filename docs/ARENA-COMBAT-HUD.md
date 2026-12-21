# Moon Arena: combat HUD

The player interface for Moon Dojo and Arena Trials now uses a shared, dedicated
combat layout instead of the exploration HUD. It retains the game's illustrated
paper, ink and hand-drawn geometry. The main view is deliberately unobstructed.

- **Player:** segmented real health and fractional ink gauges, exact values,
  critical health label, and remaining active Ward/Mirror time.
- **Match:** the current wave and actual enemies remaining, completed-wave seals,
  elapsed time or countdown with urgency gauge, and the real score. Duels show
  the round and wins for each side.
- **Opponent:** nearest live enemy (or the actual duel rival), HP and current
  combat status. Nearby attack windups and useful openings have one concise cue.
- **Spell dock:** number key, distinct elemental glyph, spell name and actual
  cost for recognized single-target stock spells, plus readiness. Low ink,
  missing targets, countdown and recovery are displayed with text as well as
  color. Unknown/custom programs are marked custom; their execution cost is
  not guessed or simulated by the HUD.
- **Supplies and controls:** arena trials show Q rice and Z ink-pot counts.
  Click the visible spell cards, supply buttons or E/Esc controls, or use the
  existing keyboard controls. Clicks use the same game actions and phase locks.
- **Casting:** health, match and opponent information remain visible while
  drawing or executing a spell; the lower editor keeps its own space.

The module is `tanuki/arena-hud.lisp`; `ui.lisp` routes the correct games and
`ui-actions.lisp` shares its hit regions. No enemy behavior, ink costs, trial
scoring, or campaign saves were changed. The public demo enables Moon Dojo in Training and Arena Trials under Extras.
`bin/arena-hud-playthrough.lisp` uses the Arena Trials through
the actual menu and real game-step input for its gameplay recording.

Native screenshots: [Moon Rush](arena-hud-rush.jpg) and [public Moon Dojo](arena-hud-dojo.jpg).
See [regression and gameplay checks](arena-hud-results.txt).
