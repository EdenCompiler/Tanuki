# Inkstorm — Illustrated magic VFX

A visual-only overhaul of Glyphcraft. Existing spells, ink costs, damage,
reaction discovery, progression, controls and save format are preserved.

## Visual vocabulary

- **Water / Monsoon**: animated scalloped splash sheets, turquoise curling
  strokes and ballistic, colored teardrops. Expanding brush circles trace
  the footprint without an opaque dome.
- **Rime**: six-fold frost sigil, growing blue faceted ice crystals, and
  tumbling six-point flakes. Ice has a persistent ground rune/crystal cage.
- **Shatter on ice**: a dedicated fracture painter scatters nine tumbling
  ice shards along parabolic paths. Radial flakes and streaks follow.
- **Steam**: a warm low ripple, smoke, water drops and curved rising wisps
  instead of a bright white sphere.
- **Kindle / Flare**: tapered flame tongues with hot cores, embers, dark
  vapor and curved brush marks. Burning foes keep their flame aura.
- **Surge / Chain / Tempest**: narrowed three-layer branching bolts with
  a violet/blue halo and thin bright center, impact sparks, and for
  Tempest an overhead rotating crest with a descending lightning strike.
- **Strike, Gust, Mend, Ward, Mirror and rune circles**: finer lance,
  swirling wind strokes, leafy/healing seals, more transparent protective
  shells, and ink-weighted circular geometry. These keep their established
  animation timing and mechanics.

## Readability

The 3D mandala is smaller and matches the spell's element. Fine broken
brush strokes replace heavy luminous circles, faceted punctuation replaces
oversized glowing balls, and a ground seal tracks the caster. The original
interactive spell editor and UI layout are unchanged. Elemental reaction
labels have shadows and shorter status callouts; RIME no longer duplicates
its own FROZEN label with the generic STUCK callout. Persistent WET/ICE
timers and enemy attack telegraphs remain visible.

## Native renderer and authoring API

- `leaf/fxgeo.lisp` adds six procedural meshes: brush circle, water crown,
  comet and vortex strokes, flame tongue and snow sigil. Their generation
  uses the existing parametric mesh and ribbon interfaces.
- `leaf-gl/shaders.lisp` adds particle shapes and movement for
  `:droplet`, `:iceflake`, `:flame`. Mod authors can use them in existing
  `make-emitter` / `spray` calls. Droplets and flakes alpha-blend; flames
  are emissive. All use the same GPU particle program and draw path.
- `tanuki/magic-art.lisp` contains pure age/size/seed driven spell painters.
  `elemental.lisp` registers the painters, including dedicated ice fracture.
  The game keeps the existing graphics-versus-logic separation.
- Up to four nearby recent spell events contribute temporary colored lights
  to the renderer's existing eight-light limit. These are visual only.
- World magic outside 85 paces is not submitted in the normal game view;
  simultaneous spell particles are scaled to the Performance/Balanced/
  Quality budget of 650/1100/1800. Geometry-based spell shapes and critical
  telegraphs survive the particle reduction. No extra rendering pass or
  external art assets are required.

## Verification

`sbcl --script bin/test.lisp` runs the regression suite, including shape
identity, mesh references, finite matrices, particle kinds/counts, spell
palette color, graphics quality budgets, and prior gameplay tests.
`sbcl --script bin/magic-art-shader-check.lisp` exercises the new particle
shader on a real headless OpenGL framebuffer and checks GL errors.

`bin/inkstorm-arena-capture.lisp` records real key input in Moon Rush.
`bin/inkstorm-mastery-capture.lisp` records a controlled adventure
encounter with stock enemies, genuine spell casts and earned mastery,
including Tempest, Ward and Mend. Both sample 60Hz simulation at 30fps;
no synthetic intermediate frames are inserted. The recording is an offline
native render, not a benchmark of a player's machine.
