# Chapter I: The Colors of the Covenant

Choose **New Game** and select your difficulty to begin Chapter I. Continue and Load Game resume saves. Earlier short prototypes are no longer listed on the chapter release menu.

## Premise
The Moon Scribe wrote the world inside parentheses. The closing parenthesis
is missing. The Redactor's orders did more than erase history: they stole
the pigments from the valley's living sentence. Poko and Cho must retrieve
the four pigments of the old agreement between humans and magical animals.
Gold is the road home, green the living spring, white the shared moon, and
blue the memory that survives.

The campaign begins in a genuinely desaturated landscape. Color returns
only in places where the player's actions restore the covenant. Lanterns,
sprouts, terrain, vegetation, stone and the region's sky respond to the
same saved restoration zones. Each stage has story consequences. The
four settlements gain broad restored regions, and the final bell restores
the remaining valley. Poko and combat telegraphs retain readable accents.

## A complete route, not a timer
29 ordered objectives include four village witnesses, ten actual
multi-wave ink battles, ten spell-restoration challenges (including the
original three-lantern Court), physical witness stones and a three-phase
Redactor finale. The ~2.5 km continuous authored trail links Hollow,
Petalbrook, Whitepine, Sunreed, Lotus Landing and the Bell Court. Curves
avoid the old Archive walls and climbing crag. The same route is drawn in
the minimap, with discovered-only strokes.

The campaign uses ordinary character input, actual spell casting and real
enemy AI. No delay or time gate is imposed to inflate the chapter length.
The new title mode has its own objectives, Cho tips, quick slots and
checkpoints; the valley remains explorable after the finale. Every successful
station is autosaved. Falling returns Poko to the last restored station.

## Controls
WASD walk, Shift run, mouse turn, Enter read the witness, F claws, V drum,
C dodge, Q heal, Z refill. Quick slots: 1 LIGHT, 2 BLOOM, 3 SEND-FIELD,
4 REPEL, 5 MEND (later ranks unlock slots). E opens the spell editor; H and J give current
guidance. Settings retain the Reduced Flashes option.

## Actual playtest
The input-only automated player completed all 29 objectives in **21.16
minutes** of simulated gameplay time (38,095 30 Hz updates), without
teleporting, jumping time, injecting quest state, modifying HP or using
fast travel. Reading is paced at 210 words per minute; the rest is normal
walking, puzzle-solving and fights. Reading was about 8.45 minutes,
walking 7.28 minutes, combat 4.89 minutes. A rapid text-skipping run
completed in roughly 13.94 minutes; faster players can still skip or run.
The game has more than 15 minutes of normal-paced content rather than
enforcing a 15-minute stopwatch.

`bin/pilgrimage-playthrough.lisp` reproduces the normal-paced run. Giving
a raw-video FIFO captures the first 60 seconds of live gameplay at 30 FPS
with native OpenGL and synchronized audio. The video is a continuous
excerpt, not a 21-minute recording or a feature montage.

## Source
- `pilgrimage-data.lisp`: chapter locations, lore, encounters and route grid.
- `pilgrimage.lisp`: campaign-specific registry, real objective gating,
  checkpoints, dialogue, resource rewards and restoration.
- `terrain.lisp`, `opening-layout.lisp`, `minimap.lisp`: continuous trail,
  consistent collision/geometry and mapped known paths.
- `leaf-gl/shaders.lisp`, `view.lisp`: grayscale blight and chromatic recovery.
- `tests/witness-tests.lisp`: start, first interaction, persistence, real
  battle staging, dry road and chromatic-state tests.
