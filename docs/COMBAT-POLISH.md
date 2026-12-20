# The Painted Valley — **Ink and Motion**

A gameplay-first update. Painted Valley assets, progression, spell language, native OpenGL renderer and Leaf engine remain intact.

## Controls and feel

- WASD now accelerates and turns faster. Releasing the keys brakes on land; actual movement after collision and arena constraints drives the stride rather than the target velocity. Air steering is deliberately softer.
- F retains the right claw / left claw / tail-spin combo. Directional movement input chooses the intended facing; soft aim selects a nearby foe in that direction. Without movement input the usual close-enemy assistance stays available. Buffered attacks resolve their aim when the action actually starts.
- C rolls in the direction of movement (or the facing when stationary), with a fast tumble and clear braking/recovery. It is a grounded action with 0.33 seconds of invulnerability in a 0.50-second roll. A roll can cancel a slash **after** the slash's impact, not before. Hit-stop preserves timers and buffered input. V remains the belly drum.
- Right and left claw trails sweep in opposite directions and the finisher leaves a circular trail. They are visible even on misses. The strike pose peaks at the actual impact beat. Roll and tail-spin animation no longer unwinds through the wrong direction during recovery. Enemy impacts get body recoil; intercepted ink blobs burst into sparks.

## Enemy behavior

- A maximum of two ordinary melee/weaver/charger foes can be in attack wind-up or strike at once. Other nearby eligible foes circle the player until a slot opens. Boss and custom mod brains retain their own move logic.
- Lunges and charges test the actual moved ground segment against the player. A committed lunge can register contact once, not every frame. Shellback and boss bite impacts occur once at a specific strike phase and draw a shock ring where the hit occurs.
- Ranged foes retreat when crowded and alternate retreat and attack instead of retreating forever. Boss heads fire one blob per spit regardless of simulation frame rate.
- Stock melee, charge and ranged warnings now show strike rings or the aimed path as appropriate; custom mod telegraphs are unchanged. The effect data retains the existing :hit / :vfx schema.

All gameplay logic is Common Lisp. New functions are pure values or effect producers, with no graphics dependency. The renderer draws the same action and phase timers. 

## Layout and testing

- `tanuki/player.lisp` — locomotion, input buffering, dodge timing and speed profile.
- `tanuki/animation.lisp`, `tanuki/creatures.lisp` — pose timing and recoil.
- `tanuki/combat.lisp` — contact, pressure, spacing and aim.
- `tanuki/vfx.lisp`, `tanuki/game.lisp` — trails, warnings and dust.
- `tests/feel-tests.lisp` — regression tests for timing, direction, contact, pressure and animation.
- `sbcl --script bin/test.lisp` — run the engine and game test suites.
- `sbcl --script run.lisp` — play natively.
- `sbcl --script bin/shots.lisp shots/ combat-polish` — reproduce the scripted native sparring captures. The fixture isolates stock foes from the existing map encounters; the attacks, movement and abilities use real input and AI.

No save schema change or extra dependencies.
All 595 tests passed (105 engine + 490 game).
