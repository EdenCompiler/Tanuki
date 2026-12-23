# Tanuki and the Quoted Moon

**R32 — Leaf performance:** adaptive GPU uploads and visibility, dense ECS queries, crowd poses, GPU skinning, bounded asynchronous world streaming and deterministic asset caches. See [Godframe-inspired optimization release](docs/R32-GODFRAME-OPTIMIZATIONS.md).

**The Living World:** the public New Game is a finite-ink free-play sandbox, with autonomous border conflict, six patron religions, real offerings, optional exploration and larger district-based houses. See [The Living World](docs/THE-LIVING-WORLD.md).

**Rail and Rune:** industrial human towns, continuous railways and station travel; enchanted fantasy animal villages. Leaf 0.6 adds precise reusable gears, modeled masonry and fluted architectural parts. See [Rail and Rune](docs/RAIL-AND-RUNE.md) and [Leaf 0.6](docs/LEAF-ENGINE-0.6.md).

**The sealed councils:** Firstborn-dominated animal governments defend their licensed mandala monopoly. Human assemblies exchange mechanical parts for prewritten artifact charges and operate gear-driven workshops without casting magic. See [Firstborn and Handborn](docs/FIRSTBORN-AND-HANDBORN.md).

**Firstborn and Handborn:** the First Speaking awakened animals in their old shapes; the Shape Accord created inherited tool-bearing forms. Discover four historical pages and lineage-specific village dialogue. See [Firstborn and Handborn](docs/FIRSTBORN-AND-HANDBORN.md).

**Playable races and settlement armies:** Tanuki is the default hero; the humanoid-upper-body Serpent is selectable in a shared 3D character room before each playable mode. Weapons, armor, food-dependent garrisons and real defenders are tied to the economy. See [Races and Armies](docs/RACES-AND-ARMIES.md).

**Living Civilizations:** a 1,440-pace world, six trade-dependent settlements, persistent destructible buildings/farms/vegetation, food/tool cargo and famine simulation. F8 opens the civilization ledger; Creative F7 exposes sandbox demolition and economic time advance. See [Living Civilizations](docs/LIVING-CIVILIZATIONS.md).

**Leaf 0.5 system architecture:** indexed world scenery, spatial broadphase for static collision/projectiles/AI/fields, screen-coverage LOD utilities, and a phase-by-phase renderer profiler. See [Leaf Engine 0.5](docs/LEAF-ENGINE-0.5.md).

**Leaf 0.4 modelling and motion:** Three.js-inspired skeleton resources, local TRS animation clips, masked pose blending, sockets, and relative morph deformation. Used by the continuous tanuki tail and bird wings. See [Leaf Engine 0.4](docs/LEAF-ENGINE-0.4.md).

**Leaf 0.3 graphics:** weather-driven procedural cloud cover, path-integrated height fog, wind-directed water highlights, stable fading shadows and optional split-tone post-processing. All four renderer profiles are supported; no new asset dependencies. See [Leaf Engine 0.3](docs/LEAF-ENGINE-0.3.md).

**Português (Brasil):** Settings → Language switches the menus, HUD, main story demo dialogue, objectives and core training to Brazilian Portuguese, with native accented font glyphs. See [PT-BR localization](docs/PT-BR.md).

**Extras & Ecology:** Training replaces Practice; Extras contains Arena Trials, Waves: Ink Siege and Creative Sandbox. K opens the session-local Grimoire from active play, and procedural habitats use seeded groves, clear roads and spacing. The source cache supports safe incremental compilation. See [Extras & Ecology](docs/EXTRAS-AND-ECOLOGY.md).

**Selectable HUD layouts:** Settings → HUD layout offers Automatic, Exploration, Combat, and Programmer across every playable session. Programmer exposes real spell source, VM state and atmospheric/physics data. See [HUD layouts](docs/HUD-LAYOUTS.md).

**Moon Arena combat HUD:** illustrated health/ink, wave and round status, opponent information, responsive spell cards with real costs and target status, and clickable supplies. See [Combat HUD](docs/ARENA-COMBAT-HUD.md).

**Creative Sandbox:** a separate open-world spell laboratory with infinite ink, all glyphs, invulnerability, free flight, live diagnostics, entity spawning, and real atmospheric controls. Open Extras → Creative Sandbox from the title screen; F3 toggles debug, F6 flight, and F7 tools. See [Creative mode](docs/CREATIVE.md).

**The Colors of the Covenant:** Chapter I now contains 29 connected objectives, ten multi-wave battles, ten spell-restoration challenges, four village regions, a colorless world that visibly recovers, and a verified 21-minute normal-paced playthrough. Choose New Game, then difficulty. See [campaign and controls](docs/COLORS-OF-THE-COVENANT.md).

**First Light:** focused demo quest tracking, real combat warning cues, map paths, and a persistent Reduced Flashes option. See [design research and implementation](docs/FIRST-LIGHT-POLISH.md).

 **The Bell That Remembers:** a second complete lore/action demo, three historical records, two real ink-ring battles, the three-phase Redactor, and two endings. Historical prototype (not in the Chapter I title menu). See [The Bell That Remembers](docs/BELL-THAT-REMEMBERS.md).

 **The Four Seasons:** continuous seasonal palettes and weather, seasonal harvests and market supply, moving trade caravans, road ambushes and repair encounters, with actual arrival cargo affecting village ledgers. See [The Four Seasons](docs/FOUR-SEASONS.md).

 **Ink Illumination:** native procedural ink seals, translucent elemental surface shaders, two GPU particle kinds, revised energy ribbons, water caustics and shader-painted ward/mirror magic. See [Ink Illumination](docs/INK-ILLUMINATION.md).

 **Moonwright’s Grimoire:** sixteen named custom spells, six editable spell patterns, a safe trial preview, quick-slot binding and three independently progressing casting disciplines. See [Moonwright’s Grimoire](docs/MOONWRIGHT-GRIMOIRE.md).

 **The Four Roads:** four independent village markets, regional export and import pricing, finite stock and merchant funds, local deliveries, reputation-sensitive trading, eight new deposits and culture-specific stall goods. See [The Four Roads](docs/REGIONAL-MARKETS.md).

 **Scribe’s Satchel:** collectible materials, renewable gathering, five mastery ranks, nine craftable equipment items, recipe ingredients, persistent loadouts and an illustrated four-tab inventory. See [Scribe’s Satchel](docs/SCRIBES-SATCHEL.md).

**Ink and Motion:** world-space paw planting, terrain-aware two-link IK, banked turns, articulated paw contacts, wrist-linked attack trails, and text-synchronized resident expressions. See [Ink and Motion](docs/INK-AND-MOTION.md).

**Living Margins:** four new monsters, seven original articulated rigs, new attacks and weaknesses, and three HP-driven phases for each dungeon guardian. Regional raids and the Lantern Gauntlet now feature the expanded bestiary. See [Living Margins](docs/LIVING-MARGINS.md).

**The Buried Margins:** three optional explorable open-world ruins with genuine masonry collision, concealed caches, locked chambers, distinct guardian encounters, relic rewards and persistent exploration. Find the square ruin icons on the map or in Objectives. See [Buried Margins](docs/BURIED-MARGINS.md).

**LeafScore audio compiler:** independent Common Lisp composition DSL, expressive instruments, polyphonic scores, tempo, automation, buses, stereo rendering, WAV24, stems and MIDI. The game soundtrack now compiles through LeafScore into 44.1kHz stereo. See [LeafScore](docs/LEAFSCORE-AUDIO-COMPILER.md).

**Moon Chorus:** ten original biome themes, adaptive battle/arena scores, environmental ambience and event-driven procedural spell, combat and movement audio. Independent volume sliders in Settings → Audio. See [sound and music](docs/MOON-CHORUS-AUDIO.md).

**Inkvoice:** RPG-style NPC typewriter dialogue, natural punctuation pauses, four configurable reading speeds and one-press reveal / next-press advance. See [dialogue pacing](docs/INKVOICE-DIALOGUE.md).

**Kindred:** personal friendships with all 96 residents, branching conversations, gifts and favors, local connections and consequential animal/human faction choices. See [relationships](docs/KINDRED-RELATIONSHIPS.md).

**Wayfarer:** walk over deep water with TIDEWALK (G), leap and glide using WINDSTEP (R), and reveal hidden treasures using SEEKPATH (T). Seven optional discoveries in the Hollow and four outer biomes earn ink, praise and mastery. See [Wayfarer traversal](docs/WAYFARER-TRAVERSAL.md).

**Moon Arena:** four standalone combat trials, three spell loadouts, wave and timed challenges, medals and personal records, and a completely rebuilt ceremonial dojo. See [Arena Trials](docs/MOON-ARENA.md).

**Cinematic opening — The Night the Lantern Vanished:** a new 33-second in-engine film, with animated traders, a stolen moon lantern, Poko and Cho, an original procedural score, and seamless handoff to gameplay. Choose **New Game**. See [cinematic opening](docs/CINEMATIC-OPENING.md).

**Story demo — The Lantern Accord:** the original historical prototype (not exposed in the Chapter I menu). Seven guided objectives, a magic tutorial puzzle, animal/human village diplomacy, a real multi-wave boss encounter, a complete epilogue and replayable exploration. See [Demo campaign](docs/DEMO-CAMPAIGN.md).

**Leaf Menagerie:** upright animal shoulders, elbows, paws and legs corrected; 12 four-legged fox/tanuki/otter residents and 8 slithering snake residents with separate locomotion rigs. All retain generated names, occupations and daily routines. See [Animal anatomy and locomotion](docs/LEAF-MENAGERIE.md).

**Leaf Population:** 96 unique named residents with persistent seeded appearance, personality, job, home and routine. Distinct culture palettes, connected head meshes, accessories, routed and offscreen schedules, personalized dialogue and Residents journal. See [Population generation](docs/LEAF-POPULATION.md).

**Leaf Architect:** professional-inspired bounded shape grammar and scoped modular modelling; 96 seeded houses across four distinct architectural cultures, real apertures, solid roofs and stairs, generated footprints and cultural customs. See [Architect workflow](docs/LEAF-ARCHITECT.md).

**Leaf Organic:** connected branching solids, shared-edge marching tetrahedra, variable profile sweeps and compact CPU skin bindings. New sculpted wildlife, connected human faces/hands, bendable bird wings and garden trees use the tools. See [Organic modelling API](docs/LEAF-ORGANIC.md).

**Leaf Sculptor:** real carved relief, smoothly interpolated shape sections, free-form cubic cages, radial detail and seam-safe displacement. Handcrafted-style plaques, botanical gates, fluted lanterns and geometric roof courses demonstrate the new capabilities. See [Sculptor modelling API](docs/LEAF-SCULPTOR.md).

**Leaf Foundry:** multi-hole solid modelling, curved Bézier shells, Loop subdivision, crease-aware normals, mesh repair, topology diagnostics and OBJ export. New village geometry demonstrates the tools in-game. See [Leaf Foundry](docs/LEAF-FOUNDRY.md).

**Village Lands:** four expanded settlements with 96 homes, originally 48 residents (now 96), streets and civic features, plus smoothly shaded relief maps and native 4× UI anti-aliasing. See [Village Lands](docs/VILLAGE-LANDS.md).

**Between Two Worlds:** human and animal villages, culturally distinct architecture and residents, independent reputations, trust-based trading, consequences for public magic, and a reputation journal. See [cultures and reputation](docs/BETWEEN-TWO-WORLDS.md).

**The Living Frontier:** a 960 × 960 continuous valley, four outer biomes, four villages, live residents and wildlife, repeatable frontier events, and village waystones. See [Living Frontier](docs/LIVING-FRONTIER.md).

**Ink and Motion:** directional claws, grounded dodge recovery, coordinated attackers, swept contact, clearer warnings and more readable impacts. See [combat polish](docs/COMBAT-POLISH.md).

**The Painted Valley:** storybook terrain, regional palettes, illustrated creatures, ornamented shrines, softer lighting and colored spell strokes. See [visual overhaul](docs/PAINTED-VALLEY.md).

**Storybook character:** one smooth torso, painted expressions, rounded paws and an illustration-style cel material. See [model notes](docs/TANUKI-MODEL-REVISION.md).

A 3D Common Lisp adventure about **Glyphcraft**: you are **Poko**, a young tanuki whose magic is *code*.
Spells are s-expressions drawn as nested rings; a leaf **quotes**, the moon **unquotes**; when a
spell fails it becomes an **ink blot** that offers Lisp-style **restarts**. Heal the valley by
writing programs, and defend it with claws, belly-drum and spells that bite.

The Moon Scribe wrote the Hollow as one long sentence and enclosed it in parentheses. The closing parenthesis, `)`,
went missing, the sentence stayed open, and **Yamata-no-Kakko** (an eight-headed open parenthesis)
crawled out of the gap. Poko, a moth called **Cho**, a teapot called **Bunbuku** and a plum
spirit called **Ume** have to close the sentence.

It is built on **Leaf**, a small engine written for this project as a stack of macro DSLs that
compile down to type-declared, allocation-free SBCL code. Engine, renderer and game are three
separate systems that talk through plain data.

```
sbcl --script run.lisp                 # play from source: no build step (needs a display + OpenGL 3.3)
sbcl --script bin/test.lisp            # engine + game regression tests, no GPU needed
sbcl --script bin/shots.lisp shots/    # render gameplay screenshots, the far regions, the duels and spell effects, the spell workbench, the animation sheet, the bestiary and the effect gallery
sbcl --script build-linux.lisp         # standalone executable for Linux   -> dist/linux/
sbcl --script build-windows.lisp       # standalone executable for Windows -> dist\windows\
```

Screenshots from `bin/shots.lisp` are in `docs/`: [the title screen](docs/30-title.jpg),
[the pause menu](docs/35-pause.jpg) and the three doors behind them: [Practice](docs/142-practice.jpg), [Extras](docs/143-extras.jpg) and [Settings](docs/33-options.jpg) ([on the title](docs/145-settings-title.jpg)), [the world map](docs/39-world-map.jpg), [the ledger](docs/38-ledger.jpg),
[the animation sheet](docs/animation-sheet.jpg), [an ink-ring fight](docs/12-ink-ring-fight.jpg),
[the Serpent's den](docs/17-boss-den.jpg), [the bestiary](docs/22-bestiary-foes.jpg),
[Leaf's shape catalogue](docs/27-shapes.jpg).
The tutorial: [the lesson list](docs/42-lessons.jpg), [lesson 1](docs/44-coach-walk.jpg),
[the scarecrow's guard](docs/51-coach-guard.jpg), [drawing a recipe](docs/54-coach-recipe-half.jpg),
[a mistake pointed out](docs/55-coach-recipe-wrong.jpg), [a finished lesson](docs/56-lesson-done.jpg),
[the spellbook](docs/58-spellbook.jpg), [the field guide with counts](docs/59-journal-foes.jpg).
Learning spells: [Cho gives an idea](docs/130-cho-clue.jpg), [then the shape of the spell](docs/131-cho-shape.jpg), [then the guide](docs/132-guide-explore.jpg) ([in the mandala](docs/133-guide-draw.jpg), [half drawn](docs/134-guide-half.jpg), [with a marker for where to stand](docs/135-guide-marker.jpg)), [the ten lessons](docs/136-primer-lessons.jpg), [a Primer lesson](docs/137-lesson-echo.jpg), [the offer after lesson six](docs/138-offer-primer.jpg).
The bigger world: [the Comma Marsh](docs/60-comma-marsh.jpg), [the Ellipsis Dunes](docs/61-ellipsis-dunes.jpg),
[the Footnote Peaks](docs/62-footnote-peaks.jpg), [the Quotation Wood](docs/63-quotation-wood.jpg),
[the Asterisk Barrens](docs/64-asterisk-barrens.jpg), [gliding off the peaks](docs/65-glide.jpg),
[the chart of all six regions](docs/66-world-map-far.jpg), [the marks of the margins](docs/22-bestiary-margin-foes.jpg).
The Moon Dojo: [the hall of rivals](docs/67-duel-hall.jpg), [the count-in](docs/68-duel-count-in.jpg), [a slam's warning](docs/69-duel-slam-warning.jpg),
[Fukuro's rain](docs/70-duel-fukuro-rain.jpg), [Daruma](docs/71-duel-daruma.jpg), [the knock-out](docs/72-duel-ko.jpg), [the results](docs/73-duel-results.jpg),
[the four rivals](docs/77-rivals.jpg). The new spells: [chain](docs/74-spell-chain.jpg), [flare](docs/75-spell-flare.jpg), [quake](docs/76-spell-quake.jpg).
The Model Workshop: [the tanuki on the studio stage](docs/107-workshop-tanuki.jpg), [a mod's teapot in celadon, with its box](docs/108-workshop-teapot.jpg),
[a whole tea set at dusk](docs/109-workshop-tea-set.jpg), [the straw hat by moonlight](docs/110-workshop-kasa.jpg), [a mod that would not load](docs/111-workshop-problem.jpg).
The spell workbench: [an empty page](docs/78-workbench-empty.jpg), [searching](docs/79-workbench-search.jpg), [a spell with its trial cast](docs/80-workbench-spell.jpg),
[a word of one's own](docs/81-workbench-word.jpg), [keeping it](docs/82-workbench-keep.jpg), [the checker at work](docs/83-workbench-errors.jpg), [the controls](docs/84-controls.jpg).

Requirements: SBCL (developed on 2.2.9), CFFI (Quicklisp or your distro), and for rendering
`libGL`, `libGLFW 3.x` (window) or `libEGL` (headless screenshots).

### Running and building

**`run.lisp`** loads the game from source and plays it: `sbcl --script run.lisp [--mods FOLDER] [--no-mods]`.
ASDF caches compiled code. `load.lisp` now compares stable byte fingerprints per source file and invalidates only stale modules, including when an update has older timestamps. ASDF recompiles the affected dependents.

**`build-linux.lisp`** and **`build-windows.lisp`** save the compiled game as a standalone executable
(`dist/linux/tanuki`, `dist/windows/tanuki.exe`, around 50 MB; add the argument `compress` to shrink it
if your SBCL has core compression). Each also copies `mods/` and this README next to it. The program
needs no Lisp installed and reads mods from the `mods/` folder beside it (`--mods FOLDER` and
`--no-mods` override that, `--help` lists the options).

* An SBCL executable is the running Lisp image on disk, so it cannot be cross-compiled: build on the
  platform you are building for. Both scripts say so and stop if you run them on the wrong one.
* **Linux** needs `libglfw.so.3` and an OpenGL 3.3 driver on the player's machine
  (`apt install libglfw3 libgl1`).
* **Windows** needs `glfw3.dll` (64-bit GLFW 3.3+, from glfw.org) next to `tanuki.exe`: put it in the
  project folder, `libs\` or `libs\windows\` and the build copies it. OpenGL comes from the graphics
  driver. Windows' `opengl32.dll` only exports OpenGL 1.1, so on Windows `leaf-gl/ffi.lisp` finds every
  newer function through `glfwGetProcAddress` the first time it is called. **The Windows build has not
  been run on Windows**: its pieces were checked on Linux (the lookup path was forced on with the
  `:leaf-gl-proc-loader` feature and rendered identically), but expect to fix small things.
* Shared steps (force-compiling, collecting files, saving the image) live in `build-common.lisp`;
  the game's entry point is `tanuki:executable-main` in `tanuki/play.lisp`.

## Playing

| Where | Keys |
|---|---|
| Walking | `WASD` move · `Shift` run · `Space` jump (then hold `Space` in the air to glide, once you have the leaf) · arrow keys turn the camera |
| Fighting | `F` claws (press again for a three-hit combo: right claw, left claw, tail-spin) · `V` belly drum (stuns, breaks shields) · `C` roll (dodge) |
| Everyone else | `Enter` talk, buy · `J` journal (objectives, lore, foes, ledger, map) · `H` ask Cho what to do next |
| The bag | `Q` eat a rice ball (all hearts back) · `Z` tip a pot of ink over the brush (full again) |
| The map | `M` open the map · `Up/Down` pick a waystone · `Enter` travel there · `M` or `Esc` close |
| Photo mode | `P` (or *Extras → Photo Mode* in the pause menu): arrows orbit · `W S` zoom · `R F` aim up and down · `Z X` lens · `Tab` filter · `T` sky · `V` pose · `H` hide the panel · `Enter` or `Space` take the picture · `Esc` or `P` leave |
| Menu | `Esc` pauses the world and opens the menu (and goes back one screen inside it) · `Up/Down` · `Enter` · `Left/Right` change a setting |
| Spells | `E` open the mandala · `Backspace` rewind the last spell |
| Spellbook | `1`–`5` cast the spell kept in that slot at once · `F1`–`F5` open the mandala with it drawn · in the mandala, `F1`–`F5` call a slot back and `Shift`+`F1`–`F5` keep the spell on the page in that slot |
| Workbench (time stands still) | **just type** to search the palette · `Up/Down` pick · `Enter` write it · `[` new ring · `]` leave the ring · `Left/Right` move the cursor · `Ctrl+Z/Y` undo/redo · `Ctrl+T` trial cast · `Ctrl+S` keep a word · `Space` cast · `Esc` clear the search, then close. All of it is under [The workbench](#the-workbench-the-spell-editor) |
| Casting | `M` normal → *moon-time* (slow) → paused · `N` single-step · `Backspace` rewind the world · `Esc` let go |
| Ink blot | `R` retry · `S` skip · `U` substitute the suggestion |

A verb written where a value goes opens its own ring, so `Enter` on `light` inside `seq` gives
`(seq (light …)`; at the head of a ring, or where a function is wanted (`(map light …)`), it is written bare.
Draw `(light nearest-lantern)` at the Lantern Court to begin. Restoring shrines unlocks new words,
shown in the palette: the Moon Pool teaches functions, lists and arithmetic, the Open Parenthesis the higher-order words.

A spell has limited **moonlight** (VM steps); words only reach things within 14 paces. Both
limits are puzzle material: `(map light all-lanterns)` is cheaper than writing `light` three
times, and a `leaf` carried by `echo` lets the Moon Pool cast your spell from across the water.

### The menus

The game opens on a **title screen** over the valley turning slowly, with seven rows: **Continue · New Game · Load Game · Practice · Extras · Settings · Quit**.
`Esc` in the game pauses the world (the world clock stands still) and opens the pause menu, with eight: **Resume · Save Game · Load Game · Practice · Extras · Settings · Return to Title · Quit**.
Quitting or leaving a game asks first. The things you do to the game itself are on the first screen, and everything else is behind three **doors** (marked `>`):

| Door | Holds | Only in the pause menu |
|---|---|---|
| **Practice** | *Training Grove* (the lessons) and *Moon Dojo* (the duels) | |
| **Extras** | *Workshop* and *Mods* | *Wardrobe*, *Photo Mode* (they need an adventure) |
| **Settings** | three groups: **GAME** (difficulty, screen shake), **DISPLAY** (mini-map, weather) and **HELP** (hints, and *Controls*, a page of every key in six groups) | |

`Esc` goes back one screen to the same row you left, so *Extras → Mods → Esc → Esc* is the pause menu with *Extras* chosen. The pause menus of the training grove and
the dojo have the same *Settings* door, and the lesson list stands in groups too: **CORE LESSONS**, **THE PRIMER** and, after them, lessons that mods add.
*New Game* asks for a **difficulty**: *gentle* (foes have 0.75× the hit points and hit for half; ink refills 1.5× faster), *normal*, or *fierce* (1.5× hit points, 1.5× damage,
ink at 0.7×, coins at 1.3×). In *Settings* the difficulty row changes the adventure you are in; on the title screen it is the difficulty a new game starts on (the New Game
cursor rests on it), and it is remembered in `settings.txt` with the other settings. A row can carry a **caption** (`:section` in `make-menu-row`) that starts a group, and the layout
makes room for it (`rows-height`).

![Settings, in three groups](docs/33-options.jpg)

Every menu is laid out by one pure function, `menu-layout`, so the heading, the rows, the hint under them and the line of keys along the bottom can
never run into one another: the rows take the widest spacing at which they all fit (the title, pause, Practice, Extras and Settings screens show every row without
scrolling), and only a list too long even for the narrowest spacing scrolls, with a scrollbar beside it. A row that `Left` and `Right` can change
shows its value between arrows when it is chosen (`< On >`), and the key line says only what is true: the title screen has nothing to go back to, the
pause menu's `Esc` resumes, everywhere else it goes back.

![the pause menu with every row on the panel](docs/35-pause.jpg)

### The HUD

Top-left are the **hearts** (they flash white for half a second when you are hit, and beat slowly when only one or two are left), the **ink**, mon and
praise, the shrines restored and the lore found, and the rice and ink pots in the bag. Top-centre, a chip hugging the words of the **objective** sits over the **compass**,
both centred on the screen. Above the mini-map are the region and the moon. A **toast** (a message from the game) is a panel just wide enough for its words:
it rises a little as it appears and fades out in its last half second, so a short message is not a slab and a long one is not cut off. It sits above the spell slots, and above the mandala's slot tabs while a spell is being drawn.
When Cho's guide is on (see [Cho's ladder](#chos-ladder-and-the-primer-help-with-spells)) its panel takes the place of the objective and the compass.

![the heads-up display: hearts, ink, objective, compass and mini-map](docs/37-minimap.jpg)

**Saving.** Three slots plus an **autosave**, which is written when the story moves on (a shrine restored, an ink
ring cleared, the ending) and never in the middle of a fight. *Continue* loads the newest of them. A save is one line of
readable Lisp (`(:tanuki-save 1 :header … :time … :solved … :player … :rig … :world …)`) in
`$XDG_DATA_HOME/tanuki/` (`~/.local/share/tanuki/`; the equivalent folder on Windows) next to `settings.txt`.
Reading one never evaluates anything (`*read-eval*` is off and the package is fixed), and a damaged or missing file
is reported on screen rather than ending the game.

The game itself never touches the disk. It leaves **requests** in an outbox (`(:save 2)`, `(:load :auto)`,
`(:settings)`, `(:scan)`, `(:watch-mods)`), and `perform-requests` in `save.lisp`, called by `play.lisp` around the pure `game-step`,
carries them out. That keeps `game-step` a function from a game and an input to a game, which is why the menus and
the whole save/load cycle are tested without a window or a file (and, with a temporary folder, with one).

### The Training Grove (the tutorial)

The tutorial is not a page of instructions: it is a place to play in. *Practice → Training Grove* (on the title screen and in the pause menu) puts the tanuki on a fresh patch of the valley with a **coach** at the top of the screen. The first
time you choose *New Game* with no saves, the game asks whether you want the lessons first, and remembers your answer in
`settings.txt`.

There are ten lessons, played in order (*Play All Lessons*) or one at a time. The first six are the core; the last four are the **Primer**, optional, and
teach the ideas behind the shrines' puzzles (see [Cho's ladder and the Primer](#chos-ladder-and-the-primer-help-with-spells)):

| Lesson | What you do |
|---|---|
| 1. First Steps | turn the camera, walk to a glowing marker, run, jump, talk to Bunbuku |
| 2. Claws and Belly Drum | approach a **scarecrow**, claw it, string a three-hit combo, roll, watch its guard come up and bounce your claws, break the guard with the belly drum, strike it while it is dazed |
| 3. Glyphcraft | stand in range, open the mandala, draw `(light nearest-lantern)` word by word, cast it, rewind it, cast it again, make an ink blot on purpose and skip the broken ring, send a `strike` through the scarecrow's shield, join two spells with `seq` |
| 4. Satchel, Journal and Map | eat a rice ball when hurt, tip ink over a dry brush, ask Cho for a hint, open the journal, find the map, use the pause menu |
| 5. The Spellbook | draw a spell, keep it in slot 1 with `Shift+F1`, put the mandala away, cast it with `1` |
| 6. The Workbench | search the palette by typing, move the cursor, undo and redo, trial-cast a page without casting it, build a word of your own with names you make up, keep it with `Ctrl+S`, and use it in a spell |
| 7. Many at Once *(Primer)* | `map` one word over every lantern, `repeat` a push three times, and push stones west to plinths: how to do a thing to many things |
| 8. Holding a Spell *(Primer)* | cast beyond your reach and see nothing happen, let a blotted spell go with `Esc`, wrap a spell in `leaf` and `echo` it from the moon pool so it is cast from there, then do both together |
| 9. Names and Numbers *(Primer)* | `say` a sum, nest rings, name a value with `let`, count things, and choose with `if` |
| 10. A Word of Your Own *(Primer)* | `defword` a verb that tends everything near the caster, use it where you stand, then across a pool, then on the whole garden |

**A step is finished only when the game sees you do it.** Every step carries one pure test, `(game mark) → boolean`,
where the *mark* is the game as it was when the step began (an immutable value, so "the rice count went down" or "the
scarecrow was hit since then" is just a comparison). The coach asks the test after every frame, waits a moment so the
result can be seen, says something kind, and moves on. Nothing completes by waiting. A step that draws a spell shows the
**recipe** as a line of words, colours the ones you have got right, points the palette at the next one and says
*BACKSPACE takes back what does not belong* when a word is wrong. Steps that need somewhere to be show a glowing
beam and, when it is off screen, an arrow at the edge.

The grove is built the way the valley is: lessons set their **practice things** (lanterns, the scarecrow) out with the same effects a shrine uses, and
remove them when the lesson ends. The **scarecrow** is a real foe (it has a brain, a shield and a stun like any other) that
mends itself and cannot be killed, and it never appears in the field guide. Nothing that happens in the grove is saved,
autosaved, or counted towards a deed. *Skip This Step*, *Skip This Lesson* and *Leave the Grove* are in the pause
menu; leaving gives back the game you left, exactly as it was. Finishing the sixth lesson offers *On to the Primer* or *Begin the Adventure*; *Play All
Lessons* stops there too, and the Primer is played when you ask for it.

### Cho's ladder and the Primer (help with spells)

The shrines' puzzles are where the language is learned, so being stuck at one has a gentle way out that never hands over the answer before you have asked
for it. Stand near a shrine that is still waiting (within 34 paces, with the shrines it needs restored) and press **`H`**; Cho climbs **one rung per press**:

1. **The idea.** One or more sentences of the shrine's own (`:clues`, the gentlest first), and, on the first rung, which training lessons are for just this.
2. **The shape.** The spell with its names kept and its blanks left: the Stone Garden's answer is `(repeat _ (shove _))`. The skeleton is *derived* from the
   answer (every ring keeps the verb it starts with, every other word or number becomes `_`), so it can never disagree with it.
3. **The answer.** The **guide** comes on: a panel at the top says which play this is (`1/3`), the page shows the spell, the palette glows at the next word
   to type, and a **marker** stands where the play is to be cast from (it goes when you are within two paces; off screen it becomes an arrow at the edge).
   A shrine with several plays (the Reed Court has four, the Quiet Bell four) is taken play by play, and the count only goes up when the spell that was cast is the
   one asked for. Rewinding a cast takes the count back with it.

The shrine's own hint panel says *Stuck? H asks Cho (n/N)* so the key can be found. Nothing is stored but two counters in the world's flags, `(:cho shrine)` (rungs asked
for) and `(:guided shrine)` (plays cast), so a save keeps your place; everything else (the rungs, the skeleton, the guide's page) is computed from the shrine.
No shrine is ever helped in the Training Grove, in a duel, or once it is restored.

![Cho gives the idea](docs/130-cho-clue.jpg)
![the shape of the spell](docs/131-cho-shape.jpg)
![the guide, half way through a spell](docs/134-guide-half.jpg)

The **Primer** is four more lessons (7–10) on exactly the things the shrines ask for, and each knows which shrines it prepares (`:for`): *Many at Once* for the Lantern
Court, Stone Garden, Reed Court and Quiet Bell; *Holding a Spell* (reach, `leaf` and `echo`) for the Moon Pool and Quote Grove; *Names and Numbers* for the arithmetic
and `if`; *A Word of Your Own* (`defword`) for the Open Parenthesis and Mirage Garden. A Primer lesson is *offered*, never played unasked: *Play All Lessons* ends at
lesson six, the card after it has *On to the Primer*, and the lesson list and Cho's first rung name the lesson that fits. Practice things for them are rolled in with the
same effects as before (`roll-in` puts a stone and its plinth at once).

![a Primer lesson: the moon pool](docs/137-lesson-echo.jpg)

(Writing the ladder's tests means checking that **every answer actually solves its shrine, using only the words its prerequisites unlock**, and that turned up
two old progression bugs, both fixed: the Reed Court's puzzle needed `west`/`north`/`south`, which only the Reed Court itself granted, so it could not be won
the first time round; the three directions are now taught by the **Stone Garden**. And the Quiet Bell needed the Moon Pool's words without requiring the Moon Pool; it does now.)

### The spellbook

Five slots keep your favourite spells, written as plain lists of tokens in a world flag, so they are saved with the game
and are not undone when the moon turns back. In the valley `1`–`5` casts a slot without opening the mandala (the strip along the bottom
of the screen lists them); `F1`–`F5` opens the mandala with that spell already drawn. In the mandala `Shift+F1`–`F5` keeps
the spell on the page (an empty page clears the slot) and a plain `F1`–`F5` calls a slot back. Two deeds belong to it:
*Spell-keeper* and *Quick Draw*. All of it is in `spellbook.lisp`: pure functions `world → world`.

### The workbench (the spell editor)

`E` opens the mandala as a **workbench**: the page is edited as a tree of rings, not appended to word by word. It is shown
twice and always agrees with itself: as the glowing mandala above the tanuki, and as indented code in the **page** pane
(the cursor is a caret in the code and a bright ring or word in the mandala). Time stands still while you write.

* **The page is always whole.** `[` writes an *empty ring* at the cursor, closing bracket included, so there is no way to leave
  one open; `]` steps out of the ring you are in. (The Open Parenthesis curse is something the *world* suffers from, not the editor.)
* **The palette always listens.** Type letters and it narrows: exact name, then prefix, word part (`nearest-lantern` is found by
  `lan`), substring, and last what the doc line says. `Tab`/`Shift+Tab` (or `PageUp`/`PageDown`) go through the tabs
  *All, Forms, Verbs, Nouns, Mine*. Names in reach (the parameters of the `fn` you are inside, a `let`'s variable, your
  own `defword`s) come first. `Enter` writes the selected entry; `Shift+Enter` writes a verb bare, `Ctrl+Enter` writes what you typed as it is.
* **Numbers and names are free.** Type `42`, `-3` or `0.5` and `Enter` writes the number. Type a name that no word has and it is
  offered as a new name; in the places that *bind* (after `let`, `defword`, `each`, inside the parameter ring of `fn`) it is the first choice.
* **Moving.** `Left/Right` step over one token, `Ctrl+Left/Right` over a whole ring, `Ctrl+Up/Down` out of and into a ring,
  `Home/End` to the ends.
* **Editing.** `Backspace`/`Delete` erase (a whole ring when the cursor is on its bracket), `Shift+Delete` clears the page,
  `Ctrl+C/X/V` copy, cut and paste *rings*, `Ctrl+D` duplicates the ring, `Ctrl+W` wraps it in a new ring, `Ctrl+U` unwraps it,
  `Alt+Left/Right` swaps it with its neighbour, and `Ctrl+Z`/`Ctrl+Y` undo and redo (120 steps).
* **The checker** reads the page after every change and underlines what is wrong: a word the moon does not know, a word you have
  not earned yet (it names the shrine that teaches it), a word given the wrong number of things, a verb where a value goes, a
  `fn` with no body. The line under the code pane says why. Warnings and notes are told apart from errors; none of them stops you casting.
* **Trial cast, `Ctrl+T`.** Casts the page on a *copy* of the world and tells you what it would do: what it comes to, how much
  moonlight it used, its effects and ink, anything it `say`s, or the blot it would make. Nothing is spent and nothing happens. (A
  trial is a pure value: the world is immutable, so there is nothing to undo.)
* **Your own words.** `Ctrl+S` keeps the page as a word if it is a `(defword name (params) body …)` ring, or, with a name typed in the
  search box, keeps the whole page as that word with no parameters. Kept words appear under *Mine*, are saved with the game and can
  be used in every later spell (up to thirty; `Ctrl+Delete` forgets the selected one).
* `Space` casts. `Esc` clears the search, then closes the workbench. The spellbook (`F1`–`F5`, `Shift+F1`–`F5`) works as before, and
  loading a slot is undoable.

In the training grove the palette offers every word, so each lesson can be done without having earned it. The editor, the
checker and the library are three pure modules (`editor.lisp`, `analysis.lisp`, `library.lisp`): every key is a function
`editor → editor`, the checker is `tokens → diagnostics`, and the library is a list in a world flag.

### Map and travel

Walking **charts** the world: the 480-pace terrain is an 80×80 grid of cells (six paces each), and the cells near the tanuki are
marked as seen in a bitset kept in the world flags (so it is saved, and rewound or restored like everything else).
The **mini-map** (bottom right) shows the charted ground, coloured by region (green marsh, gold dunes, white peaks...), the tanuki, shrines, rings, villagers and every living foe; `M` opens the full map, listing the **waystones**: the stone circle where you wake and every shrine you have
restored. `Enter` on one travels there, unless an ink ring is sealed around you.

### The Margins (chapter two)

Close the Open Parenthesis and Bunbuku tells you what the Moon Scribe left on the page: *the white around the edges*. The
valley was only the middle of it. The world is **480 paces across** (four times the area it was). The Hollow is ringed by
a lip of rock with passes through it, and beyond the lip lie **five far regions**, each with its own ground, haze,
plants and drifting specks, its own people, shrine and rings of ink (they are there from the first minute; the leaf and
Cho's compass are what make them easy to reach):

| Region | Where | What it is like |
|---|---|---|
| **The Hollow** | the middle | the original valley, unchanged |
| **The Comma Marsh** | west-south-west | sunk, wet and green: reeds, willows, mushrooms, fireflies, pools between the mud; the Reed Court. **Gama** lives here |
| **The Ellipsis Dunes** | east | long gold dunes of sand, cactus and sandstone; the Mirage Garden. **Kon** keeps a shop |
| **The Footnote Peaks** | north | a snowy plateau eleven paces up, with spires and ice; the Quiet Bell. **Daruma** waits with one eye painted |
| **The Quotation Wood** | north-west | tall trees that repeat each other; the Quote Grove. **Fukuro** lectures |
| **The Asterisk Barrens** | south-east | grey, cracked ground and a growing star: the den of the **Great Asterisk** |

* **The leaf.** Restore the Moon Pool and Bunbuku hands over a leaf: **jump, then hold `Space` in the air** to glide
  (you sink slowly and sail at eleven paces a second). Jump off the Footnote Peaks and the whole Quotation Wood is
  laid out below you. The deed *Leaf-glider* counts the seconds you spend gliding.
* **The compass.** A strip at the top of the screen points at the place the current objective names (every quest can
  say `:at` where), with the distance. The mini-map names the region you stand in and the phase of the moon.
* **The moon.** The moon goes round over 640 seconds of play: the HUD names its phase and the ink flows faster under a
  bright one (full moon: all of it; new moon: seven tenths). The spell noun `phase` reads it (0 full ... 4 new).
* **Four courts, four lessons.** Four of the regions have a shrine whose puzzle teaches something. The **Reed Court**:
  four stones and four plinths, and the `west`, `north` and `south` the Stone Garden taught, to push them every way, not just east. The **Mirage
  Garden**: three oases too far apart to reach at once, and `beckon`, which pulls a foe six paces toward you (heavy
  foes will not budge). The **Quiet Bell**: one spell for a whole terrace of stones, lanterns, sprouts and wisps, and
  the noun `phase`. The **Quote Grove**: the far lanterns lie beyond *two* pools, so a leaf must be echoed twice,
  pool relaying to pool: `(echo (leaf (echo (leaf ...))))`. Courts open one another (Reed Court after the Stone Garden,
  Mirage Garden after the Moon Pool, Quiet Bell after the Reed Court and the Moon Pool, Quote Grove after the Mirage Garden and the Quiet Bell), and a shrine now
  has a **reach**: how far its restoring colour spreads.
* **New marks.** The margins have their own foes: the **Comma** (a quick hopper that arrives in packs), the **Tilde**
  (never walks straight at you: wait for its lunge or snare it), the **Dagger** (flies point first in a straight line,
  faster than a Dash; sidestep, or `beckon` it) and the **Great Asterisk** (a poised summoner that calls commas out of
  its margins; it ends the chapter). Eight ink rings guard the regions.
* **Notes in the margins.** Fourteen new scraps of lore and twelve more withered trees lie out there, plus six new
  deeds (*Far Traveller*, *Leaf-glider*, *Margin-keeper*, *Margin Walker*, *Footnote Collector*, *A Footnote Closed*) and
  new objectives for Cho to hint at, each with a point on the compass.
* **Old saves still load.** A save from before the Margins has its chart laid onto the bigger grid, and every new
  person, ring, stone and scrap is added where the old valley had none (`migrate-world`), so what you had done is kept.

The whole of chapter two is **a mod**, `tanuki/margins.lisp` (plus `margin-creatures.lisp` for the models): five
`add-region` calls, four `add-shrine` calls, `add-npc`, `add-foe`, `add-encounter`, `add-quest` and the rest. It uses
only what any mod can use, so it is also a worked example, next to `mods/lantern-moth` (a small addition) and
`mods/salt-flats` (a whole new region, in thirty lines).

### The bag, deeds and the ledger

Rice balls and pots of ink are bought at Bunbuku's but kept in the **bag** (nine of each; a full bag refuses the
sale). Eat them when you need them with `Q` and `Z`; neither is used up when it would do nothing.

**Deeds** are achievements: nineteen in the base game (*First Blot*, *Ring-breaker*, *Cartographer*, *The Moon Turns
Back*, *Imp-bane*, *Naturalist*, *Spell-keeper*, *Not a Hair Out of Place* …). Each is a pure test `(registry world solved) → boolean`; the first time one holds
the game shows a toast and pays a little praise, and the **ledger** tab of the journal lists them with counters for
time played, foes defeated, spells cast, claw swings, belly drums, rewinds, falls, rings, shrines, trees and lore.
The **foes** tab is a **bestiary**: every kind you have beaten shows how many times, e.g. *Ink Imp (x7)*, and the counts
(a world flag per kind, `defeated-count`) feed *Imp-bane* (twenty imps) and *Naturalist* (one of every kind).

### Combat

Everything an enemy does is a **brain**: a pure function `(entity player-pos time dt terrain colliders) → effects`.
Foes are small state machines (`emerge → chase → windup → strike → recover`, plus `stunned`,
`gaping`, `dying`), and every one telegraphs its blow, so fights are about reading the wind-up.

| Foe | Behaviour | How to beat it |
|---|---|---|
| **Imp** | chases, lunges | claws; roll through its lunge |
| **Shell** | guards behind a bracket shield, swings when it opens up | drum the guard away (`V`), or `strike` with a spell, which pierces |
| **Spitter** | keeps its distance and flicks ink blobs | close in, or swat the blobs with claws |
| **Dash** | a dash sign on four legs: it paws the ground, then **charges in a straight line** and cannot turn | sidestep with a roll, and lead it into a tree or stone: a crash stuns it |
| **Ampersand** | a plump summoner that keeps its distance and **calls imps** (never more than three at once) | find it and finish it: its imps come apart when it falls |
| **Comma** | a quick hopper that arrives in packs; brittle | claws; do not let it get behind you |
| **Tilde** | a wave that means *about*: it weaves and never walks straight at you | wait for its lunge, or `snare` it |
| **Dagger** | flies point first in a straight line, faster than a Dash, for two hearts | sidestep and let it spear a tree; `beckon` pulls it close |
| **Great Asterisk** | a poised summoner that calls commas out of its margins; it will not flinch | silence the star and the brood falls apart |
| **Serpent head** | rooted, bites in a wide sweep, spits from afar; falls open at 0 HP | wear it down, then **`(close nearest-gaping)`** while it gapes |

Spells fight too. Words that cost **ink** (the blue pips; it refills slowly and in pots): `strike`
hurts, `snare` stuns, `gust` shoves, `beckon` pulls, `close` finishes a gaping head, `mend` heals, `ward` shields.
Running dry is an ink blot of kind `:ink`, so it offers the usual restarts. Nouns such as
`nearest-foe`, `all-imps` and `nearest-gaping` make the combat words compose with `map`.

**Ink rings** are the demon-scroll arenas: step into one and it seals, waves of foes come out of
the ground, and clearing it pays **mon** (spend at Bunbuku's for rice and ink), **praise** (for
hearts, ink and claws) and a heal. Dying wakes you at the stone circle; a sealed ring reopens.
Foes, pickups and rings age by the *world clock*, which stands still in the mandala, so a spell
is never interrupted: ink, not reflexes, limits it.

**Praise** also comes from waking the ten **withered trees** (cast `bloom` on one) and finding
the ten scraps of the Scribe's writing. Praise for a tree is paid once, so rewinding and
recasting cannot farm it. A rewind after the cast only puts *puzzles* back; fights are never undone.

### Game feel

Everything here is a pure function of a player, an input and a time, like the rest of the game, so each piece is tested without a window.

* **Hit-stop.** A blow that connects holds the world still for a few hundredths of a second: a swipe 0.045 s, the tail-spin 0.075 s, the belly drum
  0.085 s (kills, gaping heads and being hurt always did). The hold is real for the tanuki too: `player-hold` carries every timestamp it is keeping (the
  blow it is swinging, the roll's invulnerability, the combo window, the drum's cooldown, its feet on the ground) forward by the length of the stop, so it
  neither slides nor slows down, and the swing carries on exactly where it paused. The camera can still be turned meanwhile (`rig-look`).
* **Input buffering.** A claw, drum or roll pressed up to 0.22 s too early is kept and carried out the moment it may be (the second claw of a combo
  as soon as the first can be cut short, a roll the instant a claw lets go), including keys pressed during hit-stop. A jump pressed up to 0.14 s before
  landing waits for the ground. A press from longer ago is forgotten, and keys pressed while the keys are off (a menu, a spell) are never kept.
* **Coyote time.** A jump still works for 0.10 s after walking off an edge. It never gives a second jump in the air.
* **Camera.** The camera looks a fifth of a second ahead of the way the tanuki is moving (never more than two paces: `camera-lead`), the lens opens a
  little at a run and more in a roll (`speed-kick`, from the tanuki's speed as a multiple of a walk), and a hard landing dips the camera and lets it
  come back (`landing-dip`).
* **Dust.** A hard landing throws a cloud and a ring; a running foot raises a small puff at every stride (`footfall-p`); both use the new `:dust` hue.
* **A dodge is rewarded.** Rolling clear of a blow that would have landed rings the spot with light and writes *DODGED* over the tanuki (once per blow,
  never more than twice a second), and counts as `:dodges` for the ledger. A flinch after being hurt does not count: only a roll.

![a hard landing](docs/121-hard-landing.jpg)
![rolling clear of a blow](docs/124-dodged.jpg)

### More spells for fighting

Eight words join the combat verbs. Each is taught by a shrine you restore (the Lantern Court, Stone Garden, Moon Pool, Reed Court,
Mirage Garden and Quote Grove), and the palette shows them as they unlock. Three statuses (burning, marked, stunned) get nouns of their own: `all-burning` / `nearest-burning`, `all-marked` / `nearest-marked`, `all-stunned` / `nearest-stunned`.

| Word | Ink | What it does |
|---|---|---|
| `kindle foe` | 1 | sets it burning: one damage a second for four seconds, and a burning foe does not flinch |
| `flare foe` | 3 | a burst of fire: two damage to the foe, one to every other foe within three paces, and all of them burn |
| `mark foe` | 1 | writes a glyph on it for eight seconds: every blow on it, claws and spells alike, does two more damage |
| `leech foe` | 2 | two damage to it, and a heart back to you for each foe it touches; ignores shields |
| `chain foe` | 3 | lightning: three damage, then it leaps to the nearest foe within six paces, and on to two more, hitting less each time; ignores shields |
| `quake foe` | 3 | cracks the ground in a line from you through the foe and four paces beyond: everything on the line takes three damage and is thrown back |
| `shatter foe` | 2 | six damage to a foe that cannot move (snared, drummed, dazed), one to any other; ignores shields |
| `mirror self` | 3 | for eight seconds every blow that would hurt you is turned back: you take nothing, and whoever threw it takes two |

They combine the way the old ones do: `(seq (snare nearest-foe) (shatter nearest-stunned))` is a two-step finisher, and
`(map kindle all-imps)` lights a whole ring. All of them live in `arsenal.lisp` as a mod, so they are an example of how much a mod can add.

### Visual effects

Everything a spell or a blow *looks like* is a **flourish**: a small immutable record (`vfx`) with a kind, a place on the ground, a lift,
a size, a life in seconds and a colour pair. Spells and brains only ever *return* them (`(:vfx kind x z …)`, or `fx-vfx`); applying the
effect puts the record into the world (`world-vfx`), stamped with when it was born, and the world forgets it when its life is over. Drawing is a
pure function of the record and its **age**: a **painter** `(vfx age lens) → items`, where an item is an instanced shape, a spray of
sparks, or a label. Because a painter depends only on its arguments, a rewound world repaints the very same picture and the screenshots are exact.

The kinds are `:burst` (a glassy flash, a starburst of rays and sparks), `:ring`, `:shock` (a dome of light rolling over two rings and a turning magic circle), `:pillar` (a shaft of light round a white-hot core with two ribbons spiralling up it), `:bolt` (one branching ribbon of lightning between two points, flickering between six shapes) and `:beam` (a wavering thread with a helix round it and motes streaming back along it, the leech), `:slash` (crossed crescents of light swept through the air), `:text` (damage numbers, *REFLECTED*), `:embers`, `:heal` (two ribbons spiralling up and a settling ring), `:sigil` (a turning magic circle with a knot of light and six gems), `:fissure` (the quake's crack of light with crystals jumping out of it),
`:dome` (the mirror: a hollow glass bubble that shines at its rim, with shards orbiting it), `:runes` (a great magic circle with a knot at its heart) and `:flash` (read by the post-processing, not painted in the world). Colours come from one table of named pairs
(`:gold :fire :spark :moon :bolt :leaf :ink :blood :earth :dust :mirror`). A mod adds its own kind with `add-vfx`.

![a bolt of lightning](docs/150-fx-bolt.jpg) ![a slash of light](docs/151-fx-slash.jpg)
![a pillar of light](docs/152-fx-pillar.jpg) ![a glass dome, the mirror](docs/154-fx-dome.jpg)
![the quake's fissure](docs/155-fx-fissure.jpg) ![healing](docs/157-fx-heal.jpg)

#### Effect geometry and the two effect materials

Effects used to be stretched stock shapes: a bolt was thirty cylinder rods, a dome a scaled ball, a warning fan three rods, all drawn flat. They are
now made of geometry of their own, taking **three.js** as the reference. `leaf/fxgeo.lisp` has the generators, carrying three.js's names and
parameters, and every one is a pure function from numbers to a `mesh-data`:

| Generator | After three.js | What it makes |
|---|---|---|
| `fx-ring-mesh` | `RingGeometry` | an annulus (or an arc of one) with `:theta-start`, `:theta-length`; the rims fade out |
| `fx-circle-mesh`, `fx-sector-mesh` | `CircleGeometry` | a disc, or a pie slice of one (the floor of a cone attack); `fx-sector-key` picks the nearest of eight standard fans |
| `fx-sphere-mesh` | `SphereGeometry` | `:phi-start :phi-length :theta-start :theta-length`: a hemisphere, a band, a wedge; `:fade-top` and `:fade-bottom` |
| `fx-cylinder-mesh` | `CylinderGeometry` | two radii (so a cone, or a shaft of light), `:open-ended`, a wedge, faded ends |
| `fx-torus-mesh`, `fx-torus-knot-mesh` | `TorusGeometry`, `TorusKnotGeometry` | a ring with an `:arc`; the `(p q)` knot |
| `fx-polyhedron-mesh` | `PolyhedronGeometry` | tetra-, octa- and icosahedron with `:detail`, flat shaded (shards and gems) |
| `fx-plane-mesh`, `fx-lane-mesh` | `PlaneGeometry` | a sheet; a strip of floor with melting edges for line attacks |
| `fx-crescent-mesh`, `fx-crystal-mesh` | | a pointed arc for a sword trail; a faceted crystal |
| `fx-ribbon-mesh`, `ribbon-mesh`, `fx-wave-path`, `fx-helix-path` | `Line2`, `TubeGeometry` | camera-facing ribbons along any path |
| `fx-lightning-mesh`, `fx-rays-mesh` | `LightningStrike` | a branching bolt (`:straightness`, `:branches`, `:depth` for forks of forks), a starburst |

Soft edges are **painted into the mesh** (the vertex alpha), the way three.js examples paint vertex colours, so a ring is a line of light rather than a
hard band. `mesh-recolor` paints any mesh from its own UVs and the paints stack. The whole set is `fx-mesh-catalogue`, merged into the game's catalogue,
so a mod may use all of it (`fx-` names are in the modelling vocabulary).

![the effect geometry: rings, fans, lanes, crescents, shells, shafts, knots, shards, crystals and ribbons](docs/163-fx-kit.jpg)

Two **materials** draw them, both additive, double-sided and fogged (`leaf-gl/shaders.lisp`). Their instance `params` are `(glow melt seed aux)`:

* **`:shell`** for surfaces: a rim that shines where the surface turns edge-on to the eye (`aux` 0 is flat light, 1 is hollow glass), light that drifts over
  the surface, and a **noisy dissolve**: `melt` from 0 to 1 eats the shape away with a bright seam at the edge of the hole, so effects break up as they die instead of just dimming.
* **`:energy`** for ribbons: a bolt, a beam or a helix is a line of points with two vertices to each; the vertex shader pushes them apart across the view,
  so a ribbon always faces the camera and is `aux` world units wide however it is turned (the technique behind three.js's `Line2`, `MeshLine` and the
  lightning example). A white-hot core fades through the colour to nothing at the edge, with light flowing along it, and thickness is painted per vertex so ends taper to points.

Meshes are cached static buffers, so nothing is rebuilt per frame. Animation is a pure function of the instance's numbers and the clock: a bolt flickers by
picking among six seeded shapes by age, a crescent sweeps because the painter turns it, and the flow and dissolve are in the shader. A painter that names a mesh nobody has made draws
nothing instead of crashing.

![the fan and lane warnings a foe draws on the ground](docs/161-fx-fan-warning.jpg) ![a line warning](docs/162-fx-line-warning.jpg)

Foes' ground warnings are built the same way: a filled `:fx-sector-N` pie for a cone (nearest the half-angle in `:tele-r`), a `:fx-lane` for a line, and rings
and discs for circles, each filling in as the blow comes. The claw swing and the belly drum in `view.lisp` use the crescent and a ring too.

**Particles.** An emitter is a pure description (`make-emitter`) and the GPU animates it from the clock alone, so a rewound world repaints the same
sparks. There are thirteen kinds: `:firefly :spark :bloom :curse :leaf :ember :smoke :streak :petal :star :glyph :rain :snow`. Each is its own
little shape and motion (sparks stretch along their velocity and cool from white to orange, embers rise and flicker, leaves tumble, petals flutter,
glyphs are drawn as runes, rain is a thin streak, snow a soft flake); `:curse` and `:smoke` are blended with alpha, the rest are additive. Rain and
snow use an emitter's `gravity` as the seconds a drop takes to fall, and drops that pass right beside the camera fade out so they never fill the screen.

**Post effects.** The `postfx` record has, besides exposure, vignette, saturation and tint, five fields for the effects of the moment:
`aberration` (colour fringing, kicked up by every blow), `radial` (a blur streaming toward a point: a pillar of light), `focus` (that point),
`shock` (a ring of warped picture spreading from a point: `(x y radius strength)`) and `flash` (white). `vfx-post-fields` works them out from the
live flourishes as a pure function of the world, the time and the camera.

### Weather

Every region has a climate (`+climates+` in `weather.lisp`): the Hollow is mostly fair with some rain and now and then drifting blossom, the Comma
Marsh is misty, the Ellipsis Dunes fair or dusty, the Footnote Peaks snowy, the Quotation Wood rainy. The weather is **not stored anywhere**:
`(weather-at region clock)` answers from the region and the game clock alone, in spells of two and a half minutes that fade in and out, so a save needs
nothing and a rewound world sees the same sky. Rain and snow fall as particles in a column that follows the tanuki, mist and dust as slow drifting
smoke, blossom as petals; the sky and fog change with it (rain darkens and thickens the air, mist swallows the distance, snow cools and brightens,
dust turns the haze gold), and in a hard rain the sky flashes with lightning every eleven seconds or so. *Settings → Weather* turns it all off.

![rain](docs/101-weather-rain.jpg) ![snow](docs/101-weather-snow.jpg)

### Photo mode

`P` (or *Extras → Photo Mode* in the pause menu) holds the world still and puts the camera in your hands: orbit and zoom, move the aim up and down, change the
lens, choose one of six **filters** (natural, vivid, ink wash, dusk, moonlit, dream), shoot under another **sky** (auto, clear, rain, snow, mist, dust,
blossom), give the tanuki the casting stance, and hide the panel. `Enter` or `Space` takes the picture and saves it as a PNG in `photos/` next to your
saves (the panel is kept out of the picture and the shutter flashes). It is built the way the rest of the game is: a `photo` record and pure
functions (`photo-step`, `photo-camera`, `photo-postfx`) turn keys into a camera and a filter; the shutter is a request in the outbox, like a save; the
program picks the file name and the frame carries it (`frame-capture`), and the renderer writes the picture once, from the framebuffer, just before it shows it.

![photo mode](docs/102-photo-panel.jpg) ![a clean photograph](docs/103-photo-clean.jpg)

### The wardrobe

*Extras → Wardrobe* in the pause menu dresses the tanuki while it turns on a turntable beside the menu. Three places, a few things for each, **every one earned
with a deed of the ledger**: a straw hat (*First Blot*), a hachimaki with the red sun (*Do Drum*), a kitsune mask pushed up at the side of the head
(*Ring-breaker*), a vermilion scarf with two tails that flutter (*Spell-slinger*), a golden bell on a cord (*Teapot's Best Customer*), and a paper lantern
that glows at the hip in place of the gourd (*Spell-keeper*). `Left` and `Right` try on the next thing you have earned; the hint under each row
says what is still to find and which deed pays for it. What you wear is three world flags, so it is saved, and the model reads it as a plist
(`(:head :kasa :neck :scarf :hip :lantern)`). The things themselves are sculpted: the mask is an SDF with pointed ears, eye slits and painted red
markings, the scarf a puckered lathe with a gold stripe, the hat a lathe with a rolled rim and a woven straw surface.

![wardrobe](docs/104-wardrobe.jpg)

### The Model Workshop

*Extras → Workshop* (on the title screen and in the pause menu) is where the game's models are looked at closely: a lit stage with the subject on a pedestal, the controls
in a panel on the left. It is also the quick way to make a mod: **edit a mod's file, save it, and the stage changes within a second**.

![the tanuki on the studio stage](docs/107-workshop-tanuki.jpg)

| Row | What it does |
|---|---|
| **Group** · **Subject** | Everything, only the models, or only the bare meshes; then every one of them in turn, the tanuki first, then every model the registry knows (each drawn on a plain entity of its kind), then every mesh. Mods' own models and meshes are in the list. |
| **Surface** | Dress every part in one surface (`fur`, `jade`, `straw`, a mod's `celadon`…) to judge a material on its own: grain, gloss, bump, fuzz. |
| **Light** | *Studio* (a key and a cool rim light), *daylight*, *dusk* or *moonlight*. The shadows are drawn close, since the stage is small. |
| **Pose** · **Outfit** | For the tanuki: any of the sixteen poses of the animation sheet, bare, as worn, or wearing everything. |
| **Measure** | The numbers over the picture (parts, meshes, triangles, vertices, size, the surfaces used) and, if you like, the box round the subject drawn as twelve glowing edges. |
| **Turn** | Let the stage circle the subject, or hold it still. |
| **Auto reload** · **Reload mods** | Watch the mods folder, or read it now. |

![a mod's teapot in celadon, with its box](docs/108-workshop-teapot.jpg)

The camera stands as far back as the subject needs, whatever its size, and aims a little to the left so the subject sits in the open half of the screen; a mesh that is
modelled below the floor is lifted onto it.

**Live reload.** The Workshop is pure like the rest: `workshop.lisp` makes the stage from an immutable `workshop` record, and the frame and panel are drawn from it. Reloading is a request
in the outbox, like a save. While the Workshop is open and *Auto reload* is on, the game asks `(:watch-mods)` once a second; `perform-requests` compares the folder's files and
their write dates with what the Workshop last saw, and only if they differ reads every mod again (`load-mods`) and hands back a new workshop with the new registry. The subject on the
stage and the surface it wears are kept by name, so the picture does not jump. A mod that will not load (a missing bracket, a name that is not allowed) is listed on the stage in red and the rest
are kept, so a typo in the file being written never empties the stage.

![a mod that would not load](docs/111-workshop-problem.jpg)

What the Workshop reads is only a preview: the game being played keeps the content it started with, and *New Game* or a restart plays with the changes.

### The Moon Dojo (duel mode)

*Practice → Moon Dojo*, on the title screen or in the pause menu, opens the **hall of rivals**: four casters, each with a one-line
description, your record against them, and a door that stays shut until you have earned it. Choosing one drops you into a lantern-lit ring
at the edge of the map (a side trip: it is not part of the valley, it is not charted, nothing in it is saved and no deed is earned).

* **Best of three.** The match is won at two rounds. Each round you start with **six hearts and eight ink**, whatever your adventure
  had, with **your own spellbook** (or a preset of strike, kindle, snare, shatter and mirror if you have none) and every word of every shrine
  unlocked, so a duel is about *using* spells, not about what you have solved. Your difficulty setting applies to the rival.
* **The count-in.** `ROUND n`, then `3 · 2 · 1`, while the rival rises out of the floor, then **FIGHT**. Keys are the adventure's:
  move, claws, belly drum, roll, `1`–`5` for spellbook slots, `E` for the mandala. Casting stops the clock as always.
* **Warnings.** Every rival move is **telegraphed on the floor**: a red circle where a slam will land, a fan where a sweep will pass, a ring
  that fills for a nova, three circles for a rain of pillars. Each warning tracks you for a part of the wind-up and then *locks*; what remains is the time
  to get out of it. Damage comes only when the warning has filled, so a duel is read, not guessed.
* **The knock-out.** The round's last blow runs in slow motion with the keys held back, then **K.O.** and the score. A round is yours if the rival falls
  first, or if you both do.
* **The four rivals.**

| Rival | Hue | Moves | Notes |
|---|---|---|---|
| **Gama**, the Toad Scribe | leaf | `lunge` `slam` `sweep` | 18 hp. A heavy hopper: its slam leaps and lands on the circle that was under you |
| **Kon**, the Fox Merchant | fire | `lunge` `volley` `blink` | 16 hp. Throws three ink blobs in a fan, and vanishes to reappear where the warning was |
| **Fukuro**, the Owl Professor | moon | `rain` `volley` `blink` `nova` | 20 hp. Floats; calls pillars down on three places at once |
| **Daruma**, the Wishing Doll | blood | `sweep` `nova` `slam` `rain` `lunge` | 30 hp, hits for two, does not flinch. Opens only after you have beaten the other three |

* **After the match.** The results card shows who won, the rounds, your time, hearts lost, spells cast and whether it was **flawless**; the **record book** (wins, losses, best time, flawless)
  is kept in `settings.txt` with the other things that outlive a game. *Rematch*, *Choose Rival*, or back to where you came from, which is handed
  back **exactly as you left it**: the adventure's world, hearts and position were kept in the duel record the whole time.
* **In the ring** the pause menu has Resume · Restart Match · Choose Rival · Settings · Leave the Dojo (which asks first).

The rivals are built from data and four small ideas. A **move** is a `duel-move` record: its name, the range where the rival may choose it,
the lengths of its wind-up, strike and recovery, how long the warning *tracks* you, and three functions: `aim` (what the warning looks like),
`release` (what happens as the wind-up ends) and `land` (what happens as the strike ends). The **brain** (`duelist-brain`) is one pure state
machine for every rival (reposition → telegraph → strike → recover) that picks moves deterministically (a hash of where the rival and the tanuki
stand, never the move it just used), so a duel can be replayed from its key presses. The **model** is any `define-model`, wrapped in `rival-parts`
(which adds a glowing orb that brightens during the wind-up, so a rival's intent is readable from any angle). The **flow** (`duel.lisp`) is two pure functions
folded into `game-step`: `duel-tick` (phases: intro → fight → ko → next round or over) and `duel-input` / `duel-time-scale` (the slow motion and the
held keys). The game does not know any of it is special, except that `side-trip-p` is true (so no autosave, no deeds) and the camera looks a third of
the way towards the rival.

### Story

Meet Bunbuku in the stone circle where you wake, then follow Cho's hints (`H`):
the Imp Ring, the Lantern Court, the Stone Garden, the Shell Field, the Moon Pool, and a
confession that changes what you are looking for (drum the teapot's belly), then the Open
Parenthesis and the Serpent's den. The journal lists every objective, with the optional ones
(trees, lore scraps, the Lantern and Moon rings) after the main ones.

When the Serpent falls the story is not over: Bunbuku points out how much page is left around the edges, and **chapter
two** (see *The Margins*) sends Poko to the far regions to restore four more courts and close the **Great Asterisk**, a
footnote that grew to fill the page.

### Animation

The tanuki is built like one: round body, striped mask, ringed tail, round ears, short legs,
a gourd, a leaf on the head. It is a pure function of one immutable **pose**:

```lisp
(tanuki-model root time pose)           ; pose = a TPOSE record of ~40 single-floats
(locomotion-pose :time t :stride s :speed v :air a)   ; idle breathing, blink, tail wag, trot, run, jump, land
(slash-pose idle progress combo)        ; claw right, claw left, tail-spin
(tpose-lerp pose-a pose-b 0.3)          ; blends every slot, so there are no hard cuts
```

States are built from the locomotion pose with `tpose-with` and eased in and out with
`overlay-pose`, which is why combos and dodges flow into each other. Sixteen named stills
(`+gallery-poses+`) are rendered by `bin/shots.lisp` into `shots/20-animation-row-*.png`. Foes use the
same idea with a smaller `foe-look` record (crouch, lunge, recover, stun, flash, dying, emerge,
gape, guard) derived from the phase and its age; `bin/shots.lisp` also renders the bestiary
(`22-…25-bestiary-*.png`).

## Architecture

```
tanuki   (game)       pure: state -> state, state -> frame             depends on: leaf
leaf-gl  (renderer)   frame -> pixels. OpenGL 3.3 via CFFI             depends on: leaf, cffi
leaf     (engine)     math, FP toolkit, DSLs, frame protocol           depends on: nothing
```

The game never calls OpenGL; the renderer never knows what a tanuki is. The only thing that
crosses the border is an immutable **`frame`**: camera, atmosphere, instanced batches, lights,
restoration zones, particle emitters, post-effects and UI rectangles. Batches are cached by key
and re-uploaded only when their `data` array is not `EQ` to last frame's, so static scenery costs
nothing per frame. The same frame renders in a window (`leaf-gl:run-windowed`) or into a PNG
(`leaf-gl:render-frame-to-png`).

```
tanuki/package    registry   glyph      world      core      shrines    terrain    player
                  mods as    spell VM   entities   verbs     4 puzzles  height fn  movement
                  data       + blots    + effects  (a mod)   (a mod)    + scenery  + camera
tanuki/animation  models     editor     combat     lore      creatures  game       ui
                  poses +    the tanuki the page   foes, ink story,     foe + NPC  state +    HUD, cards,
                  lerp       model      + cursor   rings,    NPCs, shop models      game-step  shop, journal
                                                   spells    quests
tanuki/view       modapi     main       play
                  state →    sandboxed  scripted   window/PNG
                  frame      mod loader play       (needs GL)
tanuki/menu       save       step       chart      deeds
                  menus as   the file   game-step  the 40x40  achievements
                  closures   codec +    (pure)     chart,     + the ledger
                  (g → g)    requests              fog
tanuki/spellbook  tutorial   coach
                  five       the lessons the coach: a step is done when
                  spell      as data,   its test (game, mark) → boolean
                  slots      the scarecrow holds, checked after every frame
tanuki/primer     Cho's ladder: a shrine's clues, the skeleton of its answer and the
                  guide (page, palette glow, marker), all computed from the shrine
                  and two counters in the world's flags
tanuki/regions    flora      margins    margin-creatures
                  the moon,  scenery    chapter 2  eight models for the
                  sky, the   per        as one     marks and the people of
                  compass    region     mod        the far regions
tanuki/analysis   library
                  the checker:  your kept words: a list in a
                  tokens → diagnostics, world flag; the editor above
                  + the printer         is the page and its cursor
tanuki/vfx        arsenal    rivals     duel
                  painters:  eight      the Moon   rounds, count-in, K.O.,
                  (vfx age   combat     Dojo: four slow motion, record book;
                  lens) →    spells +   rivals,    pure ticks folded into
                  items      statuses   moves       game-step
tanuki/materials sculpts    weather    photo      wardrobe
                  textures   the game's (region,   the camera,  what the tanuki
                  + the      own meshes clock) →   filters and  wears: items
                  surface    made with  kind and   the shutter  earned by deeds,
                  table      the atelier strength  (pure)       kept in flags
tanuki/workshop   the Model Workshop: a stage for every model and mesh; an
                  immutable record in, a frame out; reloaded from the mods
                  folder by a request in the outbox (`(:watch-mods)`)
```

### The five principles, where to see them

1. **Pure functions**: `vm-step`, `game-step`, `game-frame`, `player-step`, `mandala-layout`,
   `terrain-height`, the RNG (`rng-next` takes a state and returns a value *and* the next state).
2. **Functions as values**: a word is a struct holding a function (`word-fn`); a shrine holds its
   goal predicate; a tutorial step holds the test that says when it is done (`lesson-step-done`); the height function is a closure stored in `terrain`; models are stored per
   entity kind (`add-model`); `run-loop` takes `init/step/view/present` as arguments.
3. **Higher-order functions**: `compose`, `pipe`, `partial`, `fold`, `pmap-update`,
   `sequence-group-by`, `unlocked-names` (returns a predicate), `group-nouns` (returns installers).
4. **Immutability**: `define-record` structs are read-only with `-with` updaters; `pmap` is a
   persistent hash trie; the world, the VM, the editor and the game are values (a tutorial step compares the game
   with the *mark*, the game as it was when the step began). *Rewinding a
   spell is putting back the saved world value (`rewind` in `game.lisp`)* — the old world was never touched.
5. **No hidden global state**: contexts are passed explicitly (`spell-ctx`, the registry). The
   registry is a value, mods are `registry → registry` functions, two registries coexist in the
   tests. The only globals are constants and the mod package.

Combat follows the same rules: a foe's brain returns *effects* (`:move :phase :patch :damage
:hit :spawn ...`) and never touches the world; `combat-step` folds them into a new one. Hits on
the tanuki are *events* the world reports and `game.lisp` turns into damage, so nothing in
`combat.lisp` knows the player exists beyond the position it is handed.

## Leaf's layers

Each layer is a macro DSL that expands into the one below it. Read from the top down:

| Layer | What you write | What it becomes |
|---|---|---|
| L4 game DSLs | `define-mod`, `add-word`, `add-shrine` | closures stored in an immutable registry |
| L3 services | `define-model` (parts, limbs, mirrors), `define-shader`, `define-glsl-chunk`, `make-input-bindings` | functions returning parts / GLSL text / keymaps |
| L3 modelling | `lathe-mesh`, `tube-mesh`, `pillow-mesh`, `mesh-deform`, `limb` (see **Modelling**) | immutable `mesh-data`: interleaved `single-float` vertices and indices |
| L3 effects | `fx-ring-mesh`, `fx-sphere-mesh`, `fx-lightning-mesh`, `ribbon-mesh`, the `:shell` and `:energy` materials (see **Visual effects**) | meshes whose UVs, vertex alpha and normals mean something to the effect shaders |
| L3 atelier | `forge`, `geo-…`, `mesh-…`, `paint-…`, `solid-…`, `field-…`, `tex-…`, `surface-preset` (see **The atelier**) | meshes with vertex colour and UVs, baked texture maps, material records the shader reads |
| L2 vector compiler | `vexpr`, `define-vfn`, `define-mat4-op` | scalar-replaced `let*` over `single-float`s, one allocation |
| L1 micro structs | `define-micro`, `defscalar`, `declaim-fast` | read-only unboxed `single-float` structs, inlined |

`(show-expansion form)` prints one expansion step. Real output:

```lisp
(show-expansion (vexpr ((a :v3) (b :v3)) :v3 (+ a (* b 2.0))))
;; => no temporary v3, no generic arithmetic:
(let* ((a1 (v3-x a)) (a2 (v3-y a)) (a3 (v3-z a)) (b1 (v3-x b)) (b2 (v3-y b)) (b3 (v3-z b)))
  (declare (type f32 a1 a2 a3 b1 b2 b3))
  (%make-v3 (the f32 (+ a1 (the f32 (* b1 2.0))))
            (the f32 (+ a2 (the f32 (* b2 2.0))))
            (the f32 (+ a3 (the f32 (* b3 2.0))))))

(show-expansion (define-micro pt (x y)))
;; => (defstruct (pt (:constructor %make-pt (x y)) ...)
;;      (x 0.0 :type single-float :read-only t) (y 0.0 :type single-float :read-only t))
;;    plus an inlined coercing constructor, WITH-PT, PT->LIST, WRITE-PT! and PT-MAP.
```

Shaders are s-expressions too. `(define-shader shadow-shader ...)` generates:

```glsl
#version 330 core
layout(location = 0) in vec3 a_pos;  /* ... instance matrix a_m0..a_m3, colour, params ... */
uniform mat4 view_proj;
void main() {
  gl_Position = (view_proj * (mat4(a_m0, a_m1, a_m2, a_m3) * vec4(a_pos, 1.0)));
}
```

A creature is a function of its animation parameters:

```lisp
(define-model wisp-model (time calm)
  (part core :mesh :sphere :at (0 (+ 1.3 (* 0.25 (sin (* time 1.7)))) 0) :scale (0.3 0.3 0.3)
             :emissive (+ 1.2 (* 1.5 calm)) :material :glow))
;; (wisp-model root-matrix time calm) => list of placed parts, ready to batch
```

Performance notes (honest): hot files compile at `safety 0`; run the tests with
`sbcl --script bin/test.lisp debug` to get `safety 1`. Fused `vexpr` forms are allocation-free apart from the result; *un-fused* calls
such as `(v3+ a (v3* b 2.0))` written as ordinary function calls allocate a temporary struct per
call (they are inlined but still boxed), so use `vexpr` / `define-vfn` in inner loops. Rendering
was developed and verified on Mesa llvmpipe (software), so there are **no GPU timings**.

## Modelling

Everything the renderer draws is a **mesh**: an immutable `mesh-data` of interleaved vertices (position, normal,
uv) and triangle indices, with a unique keyword key the renderer caches it by. Making one is a pure function, and
changing one returns a new mesh, so models are built from three small layers:

| File | What it gives you |
|---|---|
| `leaf/mesh.lisp` | `parametric-mesh` (any surface `(u v) → (x y z)`, normals worked out by differences) and the plain solids: sphere, cone, cylinder, box, disc, ring, quad |
| `leaf/sculpt.lisp` | **the toolkit**: build, transform, deform and inspect meshes (below) |
| `leaf/shapes.lisp` | **the catalogue**: the shapes creatures are made of, each at a known unit size |
| `leaf/fxgeo.lisp` | **effect geometry**: arcs, shells, shafts, knots, shards, ribbons and lightning, after three.js (see *Visual effects*) |
| `leaf/model.lisp` | `define-model`: parts placed on a skeleton, `limb`s between joints, `:mirror` twins |

### The toolkit

| Build | |
|---|---|
| `(lathe-mesh key profile :segments n)` | spin a profile of `(radius y)` entries around the Y axis; `(r y :sharp)` makes a crease and `(r y nr ny)` gives the exact normal |
| `(tube-mesh key path radius :segments :steps :caps)` | sweep a circle along `path (u) → (x y z)`, with radius `(u) → r`; parallel-transport frames, so it never twists or flips |
| `(pillow-mesh key outline :thickness :centre)` | a flat counter-clockwise outline made plump, front and back: ears, leaves, feathers, wings |
| `(make-capsule-mesh key aspect :end-radius)` | two balls joined by their common tangent |

| Change (each returns a new mesh) | |
|---|---|
| `(mesh-transform mesh matrix :key)` | any 4x4; normals use the inverse transpose and a mirroring matrix flips the winding, so a mirrored mesh still faces outward |
| `(mesh-mirror mesh :x)` | the mirror image in x, y or z |
| `(mesh-deform mesh deformer :key)` | move every vertex by a function `(x y z) → (x y z)`; normals are rebuilt from the deformation's own derivative. Ready-made deformers: `(bend-deformer angle length)`, `(twist-deformer per-unit)`, `(taper-deformer from to length)` |
| `(mesh-displace mesh fn amount)` | push vertices along their normals by `fn(x y z) · amount` (lumpy rocks) |
| `(mesh-subdivide mesh)` | every triangle into four |
| `(mesh-smooth-normals mesh)` · `(mesh-flat-normals mesh)` | weld and average, or give every face its own normal |
| `(mesh-problems mesh)` | a list of what is wrong with it (bad indices, NaNs, non-unit normals); the tests run it on the whole catalogue |

### The catalogue

Every shape has a unit size, so a part's `:scale` is its size in the world (see the picture, [docs/27-shapes.jpg](docs/27-shapes.jpg)).

| Mesh | Unit size and use |
|---|---|
| `:sphere :cone :cylinder :box :disc :ring :quad` | the solids |
| `:egg` | radius 1, height 2, plump below: muzzles, paws, bodies, seeds |
| `:drop` | a ball with a point at y = 2: flames, nibs, spirit lights, tear drops |
| `:dome` | the top half of a sphere, flat underneath: caps, moss, shields |
| `:frustum` | a cone with its tip cut off (radius 1 → 0.5): lamp bases, hats, cups |
| `:pyramid` | four flat-shaded sides: roofs |
| `:torus` | radius 1, tube 0.3, lying flat: handles, rings |
| `:horn` `:claw` | tapering curved tubes, 1 high, bending toward +Z: horns, claws, fangs, antennae |
| `:ear` | a plump rounded triangle facing +Z: ears, fins |
| `:leaf` | an almond lying flat along X (−1…1): leaves, petals, wings |
| `:blade` | a pointed blade standing in the XY plane: feathers, straw |
| `:bean` | a curved sausage, 2.8 long: a sphere stretched and run through `bend-deformer` |
| `:rock` | a lumpy boulder (a sphere run through `mesh-displace`): rocks, round tree crowns |
| `:tuft` | three bent blades fanned around Y: grass |
| `:capsule-L` `:bone-L` `:spike-L` | limbs: radius 1 at the bottom, a round cap at each end, narrowing to 1, 0.62 or 0.30 at the top, in twelve lengths L from 2.3 to 16.4 |

(Building the catalogue's tests turned up an old bug: the standard `:box` was inside-out. It is fixed, and
`the-box-is-not-inside-out` checks every vertex normal now.)

### Limbs and mirrors in `define-model`

A **limb** is a tapering capsule from one joint to another. You name the joints (parts, usually with `:when nil`
so they draw nothing) and the radii; Leaf picks the capsule family from the radii and the length from the
distance, stretches it to fit, and puts the centre of each end ball exactly on its joint, so chains of limbs
meet without gaps. If the far end is the thicker one the limb is simply drawn the other way round. Move a joint and the limb follows:

```lisp
(define-model fox-model (time)
  (:let ((swing (* 0.4 (sin (* 6.0 time))))))
  (part hip-l  :at (0.2 0.5 0.3) :rot (swing 0 0) :when nil :mirror (hip-r))          ; the twin is made for you
  (part knee-l :parent hip-l :at (0 -0.25 0) :when nil :mirror (knee-r))
  (part foot-l :parent knee-l :at (0 -0.25 0.02) :when nil :mirror (foot-r))
  (limb thigh-l :from hip-l  :to knee-l :radius 0.09 :radius-end 0.06 :color (rgb 0.8 0.4 0.2) :mirror (thigh-r))
  (limb shin-l  :from knee-l :to foot-l :radius 0.06 :radius-end 0.04 :color (rgb 0.3 0.2 0.2)  :mirror (shin-r)))
```

`:mirror (twin-name rename…)` copies a part to the other side: x is negated, the rotation becomes `(rx -ry -rz)`,
the name is replaced, and a parent, `:from` or `:to` that has an earlier twin points at that twin. A rename
`(old . new)` swaps a variable in the copy, which is how the shellback's two tripods of legs walk out of phase
(`(ga . gb)`) from one description of three legs. A mesh is not mirrored (a `:leaf` is not symmetrical): give
the twin the other mesh, or turn it round.

`limb-placement from to radius radius-end` is the same thing as a function, returning `(values matrix mesh-key)`. The
Serpent's neck uses it directly: nine limbs between joints that a loop computes from the head's position.

### Bringing your own shapes: `add-mesh`

A mod can add meshes to the catalogue with `(add-mesh key mesh)`, built from the toolkit, and use them with `:mesh :key`
in any `define-model` it contains. A mod's mesh wins a clash with a standard one. `mods/lantern-moth/mod.lisp` sculpts a
wing with `pillow-mesh`, lays it flat with `mesh-transform`, makes its twin with `mesh-mirror`, and draws the wisp's tail as a `tube-mesh`:

```lisp
(let ((wing (mesh-transform (pillow-mesh :moth-wing '((0.0 -0.15) (0.55 -0.5) (1.0 -0.25) (1.05 0.2) (0.6 0.55) (0.05 0.15))
                                         :thickness 0.05 :centre '(0.5 0.0))
                            (mat4-rotation-x -1.5708))))
  (compose-installers (list (add-mesh :moth-wing wing)
                            (add-mesh :moth-wing-r (mesh-mirror wing :x)))))
```

The mod API exports `lathe-mesh tube-mesh pillow-mesh make-capsule-mesh make-sphere-mesh mesh-transform mesh-mirror
mesh-deform mesh-displace mesh-smooth-normals mesh-flat-normals mesh-subdivide bend-deformer twist-deformer
taper-deformer` and the `mat4-…` constructors they need.

### The atelier: modelling the way three.js does

The toolkit above makes shapes out of bare parts. The **atelier** (`leaf/atelier.lisp`, `shape2d.lisp`, `painting.lisp`, `solid.lisp`, `texture.lisp`,
`surface.lisp`) is the layer that makes them look modelled: generators for every common solid, outlines you extrude, sweep and loft, a recipe macro that
chains modifiers, vertex painting, soft-blended signed-distance solids for organic forms, a texture DSL, and **surfaces** (materials) with a toon-PBR
shader. Everything is a pure function from values to a new value, as ever.

![the materials of the game](docs/100-materials.jpg)

**Generators** (each returns a mesh; a generator named `geo-x` is written `(x …)` inside `forge`):

| | |
|---|---|
| `geo-box w h d :segments :radius` | a box, optionally with rounded edges |
| `geo-sphere r` · `geo-ellipsoid rx ry rz` · `geo-capsule r length` · `geo-cylinder top bottom height` · `geo-cone` · `geo-torus major minor` · `geo-torus-knot p q` · `geo-plane` · `geo-disc` | the solids, with segment counts |
| `geo-tetrahedron` `geo-octahedron` `geo-icosahedron` `geo-dodecahedron` `geo-icosphere r :detail n` · `geo-polyhedron vertices faces` | the polyhedra, flat or smooth |
| `geo-lathe (profile-curve points)` | spin a smooth profile of `(r y)` points round Y; `(r y :sharp)` keeps a corner |
| `geo-extrude shape depth :bevel :bevel-steps` | an outline made solid, with a rounded bevel (`shape-rect`, `shape-circle`, `shape-star`, `shape-ngon`, `shape-path` with `m`/`l`/`c`/`q` commands, `shape-smooth`, `shape-offset`, `shape-triangulate` by ear clipping) |
| `geo-sweep shape path :scale :twist` | an outline swept along a path (`path-arc`, `path-through`, or any `(u) → (x y z)`) |
| `geo-loft rings` | a surface through a list of sections (outline + matrix) |
| `geo-surface fn nu nv` | any parametric surface |
| `geo-solid solid :bounds :resolution` | a signed-distance solid turned into a mesh by surface nets (below) |

**Modifiers** (each returns a new mesh): `mesh-move mesh x y z`, `mesh-turn`, `mesh-scale`, `mesh-union`, `mesh-copies mesh n (lambda (i) matrix)` (arrays and
rings), `mesh-symmetrize`, `mesh-ground`, `mesh-recentre`, `mesh-inflate`, `mesh-noise amount scale :seed`, `mesh-relax` (smoothing), `mesh-subdivide`, `mesh-flat-normals`
and the older `mesh-deform` and `mesh-displace`. A **recipe** chains them without the nesting:

```lisp
(forge :pine-tier (lathe (profile-curve '((0.0 0.12) (0.7 0.04) (1.0 0.0 :sharp) (0.55 0.42) (0.14 0.84) (0.0 1.0)) :samples 4) :segments 24)
       (subdivide) (noise 0.07 4.0 :seed 5))
```

**Painting.** A vertex-colour layer, applied with `(mesh-paint mesh paint :mode :over)`; the renderer multiplies it into the part's colour, so a mesh
can be painted with its real colours and drawn white, or painted only with light and shade. A *paint* is a function of the vertex, and they compose:
`paint-solid`, `paint-gradient axis lo hi a b`, `paint-ramp`, `paint-slope direction colour` (moss on the sunny side), `paint-noise a b`, `paint-spots`, `paint-stripes`,
`paint-where predicate paint`, `paint-mix`, `paint-layers base layer…`; `mesh-cavity` darkens creases (cheap ambient occlusion, from a vertex's neighbours on the same skin); and `mesh-occlude mesh :radius :darken :strength` (`(occlude …)` in `forge`) is the real thing, **baked ambient occlusion**. `mesh-uv-box`, `-planar`, `-cylinder` and `-sphere` give a mesh its UVs.

**Baked occlusion.** `mesh-occlude` asks of every vertex how much of the *rest of the shape* stands over it, and darkens its colour by that much: the ground at the foot of a wall, the
underside of a chin, the hollow of a cup, the join of a leg and a slab. Each triangle becomes a small disc (a large one is cut into several, so a box with one big face a side shades its surroundings as
truly as a finely made one), a grid keeps the neighbour search short, and each vertex sums how much of its hemisphere each disc within `:radius` covers (Bunnell's disc approximation). Open shapes (a ball,
a box) are left exactly as they were. It multiplies the paint that is already there, so it goes *after* `mesh-paint`, and after `mesh-union`, so the joined pieces can shade one another. It is
pure and bakes once, when the mesh is made: the head of the tanuki, the crowns of the trees, the boulders and the tea-house mod's table and teapot carry it.

**Solids.** A *solid* is a distance function with an optional colour: `solid-sphere`, `-ellipsoid`, `-box :round`, `-cylinder`, `-torus`, `-round-cone` (a limb with two radii), `-capsule`,
`-plane`; combined with `solid-union`, `solid-smooth-union blend …` (shapes melt together, **and so do their colours**), `solid-intersect`, `solid-subtract shape cutter :blend`; moved with
`solid-move`, `-turn`, `-scale`, `-stretch`, `-mirror`, `-twist`, `-bend`, `-round`, `-shell`, `-displace`, `-warp`; coloured with `solid-tint`, `solid-paint`; and meshed with `geo-solid`. This is how
the tanuki's head is made, as eight tinted shapes melted into one skull, so the dark mask round the eyes has soft edges and the cheeks fade into the fur (`tanuki/sculpts.lisp`):

```lisp
(solid-smooth-union 0.04
  (solid-tint (solid-ellipsoid 0.30 0.26 0.28) fur)
  (solid-tint (solid-mirror (solid-round-cone 0.17 -0.05 0.07 0.29 -0.15 0.03 0.12 0.035)) cheek)
  (solid-tint (solid-round-cone 0 -0.035 0.17 0 -0.065 0.36 0.115 0.05) muzzle)
  (solid-tint (solid-sphere 0.037) nose)
  (solid-tint (solid-mirror (solid-move (solid-turn (solid-ellipsoid 0.125 0.08 0.085) 0 0 0.45) 0.118 0.03 0.20)) dark))
```

**Textures.** A texture is a *field* `(u v) → number` or colour, baked to a GPU texture on first use. Fields come from `field-noise`, `-fbm`, `-cells`, `-stripes`, `-wave`, `-checker`, `-bricks`
and combine with `field-add`, `-mul`, `-mix`, `-max`, `-min`, `-contrast`, `-smooth`, `-ridged`, `-warp`, `-tile` (a plain number is a constant field). `tex-ramp`, `tex-mix`, `tex-tint` and `tex-over` colour
them; `texture-colour`, `texture-normal` (a height field becomes a normal map) and `texture-orm` (occlusion, roughness, metalness) make the maps. Baked noise tiles without a seam.

**Surfaces.** A `surface` record is a material: roughness, metalness, specular, reflection, rim light, fuzz (velvet and fur), translucency (paper and leaves), a procedural pattern
(`:noise :stripes :spots :scales :wood :weave :bricks :marble :fur :checker :grain :hatch`), bump, and optional albedo, normal and ORM maps with a tiling `:map-scale`.
`surface-preset :gold :roughness 0.3` starts from one of the presets and overrides what you like; a *surface table* maps names to surfaces. The game's table (`materials.lisp`) has twenty-eight:
fur, fur-soft, fur-pale, nose, eye, cloth, glaze, vermilion, timber, bark, leaf, stone, moss, paper, iron, gold, bronze, bone, ice, marble, jade, wax, ink, silk, plastic, matte, tile and straw.
Parts name one: `(part body :mesh :tanuki-body :surface :fur …)`, or a model names a default for all its toon parts with a header clause `(:surface :stone)`.
The toon shader keeps the game's ink outlines and stepped light, and adds the physically-flavoured terms on top (GGX highlights, fresnel and reflection from the sky, fuzz, translucency, normal and ORM maps).

**`each`.** A model repeats parts with an index, so a flower is a few lines: `(each (i 6) (part petal :parent stem :mesh :leaf :at ((* 0.5 (cos (* i 1.0471976))) 1 …) :surface :silk))`.

**The game's sculpts** (`tanuki/sculpts.lisp`) are the atelier in use, built once when the game loads: the tanuki's head, body and paws; trunks with root flare; pine tiers with a ragged hem, shaded
darker underneath; crowns of knobbly foliage lumps; three mossy boulders; the stone lantern's curved roof; the crescent of a slash; the rune circle; the straw hat, fox mask, scarf and cord of the wardrobe. A model
names them like any other mesh (`:mesh :tanuki-head`). `mesh-problems` runs on every one in the tests.

Look at any of it in the [Model Workshop](#the-model-workshop). A mod gets the whole vocabulary (every `geo-`, `mesh-`, `paint-`, `solid-`, `field-`, `tex-`, `texture-` and `shape-` function, `forge`, `profile-curve`, `surface-preset`) and adds
surfaces with `(add-surface name surface)`. `mods/tea-house/mod.lisp` builds a teapot, a cup, a table, steam and a lantern with them and nothing else.

### What changed in the game's own models

The tanuki, every foe, the NPCs, the Serpent, the trees and the scenery use these tools: a tapering ringed tail
built from four limbs, hind legs with thigh, shin and paw, forelegs with two cream claws each, egg-shaped muzzle, jaw and paws,
real ears with a pink inner ear, whiskers as thin capsules, a leaf for the head-leaf; horns and claws on the imps,
a curved horn on the Dash and a gallop with knees, six jointed legs on the shellback, a quill with a drop-shaped nib and feather vanes on the Spitter, smooth tapering
necks on the Serpent, stone lanterns with a flared foot and a pyramid roof, and lumpy rocks and grass tufts in the landscape. With the atelier the tanuki got a sculpted head, body and paws (a pale muzzle, dark mask, cheek ruffs and a fur surface),
the trees real trunks, tiered pines and leafy crowns, the rocks moss, and every creature, person and prop a surface of its own (ink for the foes, glaze for Daruma, silk for the moth, stone for the lanterns, gold for coins).

## Low-end hardware

Choose **Settings → Graphics → Low-end**, or start with
`sbcl --script run.lisp --low-end` (the packaged executable accepts the
same flag). Performance is the default for new installations. The Low-end
preset keeps native-resolution UI, the original world and 60 Hz game
simulation while reducing the cost of rendering. See
[LOW-END-HARDWARE.md](docs/LOW-END-HARDWARE.md) for presets and benchmarks.

## Glyphcraft

**World Script is the earned adventure's magic system.** The Moon Scribe wrote
reality in clauses. Poko inspects typed fields, drafts immutable revisions, and
commits legal changes. The opening quick pages are now source code, not preset
attack identifiers:

```lisp
(rewrite nearest-lantern radiance 1)
(rewrite self impulse 1)
```

Use E to open the mandala, F1–F5 to inspect a quick page, Ctrl+T to trial on an
isolated copy, and Ctrl+K for runnable programming patterns. See
[WORLD-SCRIPT.md](docs/WORLD-SCRIPT.md) for the grammar, field schema, examples,
rank progression and safety model. Native one-word glyphs remain valid
shorthand for existing practice lessons and mods.

A spell is a flat token list (`:open :seq :open :light … :close :close`), so editing is trivial.
`parse-tokens` turns it into a form *or a blot*: an unclosed ring (the **Open Parenthesis curse**),
a stray close, an empty mandala. `vm-step` advances the VM one small step and returns a new
`vm`; the continuation is explicit data, which is why the moon-time debugger can slow, pause or
single-step it outside danger. Live combat cannot be paused by drawing or debugging.

A spell may now be several rings in a row (they run as a `seq`), and the language is a small, complete Lisp:

| Form | What it does |
|---|---|
| `(seq a b …)` `(if c a b)` `(when c a …)` `(cond (c a …) … (else b …))` | do in order, choose |
| `(and …)` `(or …)` | stop at the first false / true |
| `(repeat n a)` `(while c a …)` `(each x things a …)` | loops |
| `(let x v body …)` or `(let ((x v) (y w)) body …)` | names; later ones see earlier ones |
| `(fn (x y) body …)` `(call f a b)` | **closures**: a `fn` keeps the names in reach when it was made |
| `(map f things)` `(filter f things)` `(find f things)` `(any f things)` `(all f things)` `(fold f start things)` `(sort-by f things)` | higher-order forms: `f` is a `fn`, or simply the name of a verb |
| `(defword name (params) body …)` | a word of your own; it may call itself and the words defined before it |
| `(leaf a)` `(moon a)` | quote and unquote, as before |
| `(is kind thing)` `(has prop thing)` | questions: is the thing an imp, a shell…; does it have the property `lit`… (1 or 0) |

Words: arithmetic (`+ - * / mod min max abs sqrt floor round`), comparisons (`< > <= >= = !=`), lists (`list cons append reverse range length last take drop empty? member? sum`), and
questions about things (`health distance stunned? burning? marked? nearest weakest strongest`), plus `say`, which writes a value on the screen and gives it back.
Numbers are real numbers (`0.5`, `-3`, `1000`), a list is a value, a thing is a reference, and a function is a value too: `(map (fn (x) (* x x)) (range 5))` is `(0 1 4 9 16)`.
In the earned adventure, rank determines programming grammar; shrine lessons still govern native world actions. Curated practice uses the original shrine grants.
Words come from the registry. A word returns `(values result effects)`; effects are lists such as `(:set-prop 4 :lit t)` that
`apply-effects` folds into a new world. `leaf` captures the words in scope, so it is a real
closure; `echo` hands a leaf to the Moon Pool, which casts it from the water. Everything the VM does costs moonlight, so a loop that never ends
is a blot, not a freeze.

Errors never crash the caster: `glyph-fail` becomes a **blot** with restarts
`:retry :skip :substitute`. `run-spell` also signals a real `glyph-blot` condition with real Lisp
restarts, for callers who prefer `handler-bind`.

## Modding

The [Modding SDK (API 2)](docs/MODDING-SDK.md) organizes the public API into ten subsystem packages, with a command-line scaffold, API browser and validator. Mods may declare author, contributors, license and project URL in DEFINE-MOD; browse every installed mod and its credits in Extras → Mods. A mod is a folder `mods/<name>/` containing either a legacy `mod.lisp` or a `manifest.sexp` listing multiple source files in order. The loader reads with `*read-eval*` off and checks its public vocabulary before evaluation. Broken mods and unresolved dependencies are reported without discarding independent valid content. Only install trusted mods. See the opt-in `examples/mods/moon-garden/` for a complete model, spell, quest and localized content example.

```lisp
(define-mod lantern-moth (:requires (core shrines visuals))
  (add-word :hum 1 "(HUM lantern) lights a lantern and wakes the sprouts near it."
            (word-lambda (ctx target)
              (let ((lanterns (resolve-targets ctx "HUM" :lantern target)))
                (values target (mapcar (lambda (e) (list :set-prop (entity-id e) :lit t)) lanterns)))))
  (add-shrine :id :moth-meadow :title "Moth Meadow" :pos (v3 -56.0 0.0 -6.0)
              :entities '((:lantern -3.0 -4.0) (:moth -5.0 0.0))
              :goal (and-goals (all-have :lantern :lit) (all-have :moth :perched))))
```

| Form | Purpose |
|---|---|
| `add-word name arity doc fn` | a verb; `fn` is `(ctx args) → (values result effects)`; use `word-lambda` and `reply` |
| `add-noun name doc fn` | a name for a value, e.g. `all-lanterns` (`group-nouns` makes the usual pair) |
| `add-shrine :id :pos :entities :goal …` | a puzzle site; `:goal` is `(world id) → boolean`; `:grants` names words it unlocks. `:clues` (sentences, gentlest first) and `:answer` (a list of plays made with `make-play note form &key at`, `form-tokens` turns a spell into the tokens a play carries) give Cho's ladder something to say; without them Cho repeats the `:hint` |
| `add-model kind fn` | how an entity kind looks: `(entity root time since) → parts` |
| `add-effect kind fn` | a new kind of change: `(world effect) → world` |
| `add-vfx kind painter` | a new kind of visual effect; the painter is `(vfx age lens) → items` (built with `item-inst`, `shell-inst`, `ribbon-inst`, `item-spray`, `item-label`, `vfx-origin`, `strand-matrix`, `aim-rotation`, `fade-out`, `hue-rgb`; the `fx-` mesh generators work in `add-mesh` too); start one with `fx-vfx` or `world-flourish` |
| `add-duelist :kind :name :epithet :hue :moves :foe :model …` | a whole rival for the Moon Dojo in one form: its foe stats, brain, model and place in the hall; `:needs` lists rivals that must be beaten first |
| `make-duel-move :name :near :far :windup :strike :recover :track :aim :release :land` | a move of your own; `aim-on-player`, `aim-on-self`, `aim-along`, `aim-behind` make the floor warning, `hit-at` and `burst-here` make what lands |
| `add-hook event fn` | `:shrine-solved` → `(world shrine) → effects`; `:drum` → `(world x z) → effects` |
| `add-mesh key mesh` | a new shape for `:mesh`, built with the modelling functions (see **Modelling**) |
| `add-surface name surface` | a new material, made with `surface-preset` or `make-surface`; parts name it with `:surface` |
| `define-model` | the creature DSL, usable in mod files: `part`, `limb`, `:mirror`, `:let` |
| `add-foe :kind :hp :speed :style …` | a new enemy. `:style` is `:melee`, `:ranged`, `:charger`, `:summoner` or `:head`, or give a `:brain`; `:shield`, `:gapes`, `:poise` change the rules; a summoner names its `:minion` and `:brood` |
| `foe-nouns kind "PLURAL" "SINGULAR"` | `all-wisps` and `nearest-wisp` for spells |
| `foe-word name doc cost damage …` · `self-word name doc cost effect…` | combat verbs that spend ink |
| `add-encounter :id :pos :radius :waves …` | an ink ring; waves are lists of `(kind . count)`; `:requires` shrines, `:requires-flags` |
| `add-story id title page…` | full-screen cards; show one with the `(:story id)` effect |
| `add-npc :id :name :kind :pos :dialogue :shop` | `:dialogue` is `(world solved) → (values lines effects open-shop)` |
| `add-offer :id :label :currency :price :limit :effect` | a shop item; `:effect` is `hero → hero` (use `hero-with`); give `:held` (`hero → how many`) and `:cap` to make it a bag item |
| `add-quest :id :title :done :text :side` | an objective; `:done` is `(world solved) → boolean` |
| `add-fragment :id :title :text :pos` | a scrap of lore worth a point of praise |
| `add-achievement :id :title :doc :praise :test` | a deed for the ledger; `:test` is `(registry world solved) → boolean` (see `rings-cleared`, `charted-fraction`, `world-flag`) |
| `add-placement kind x z …props` | put any entity into the world |
| `add-region :id :title :blurb :x :z :radius :lift :hills :ridge :swell :ground :fog :haze :plants :motes` | a region of the map. It is data: the terrain's shape and ground colour, the scenery, the sky, the arrival banner, the map and the compass all read it (see `mods/salt-flats`). Quote the lists: `:ground '(1.0 0.0)`, `:plants '((:rock 22) …)` |
| `add-lesson :id :title :blurb :props :setup :steps` | a lesson for the Training Grove. `:props` are `(kind x z . props)` set out on the grass; `:steps` are made with `make-lesson-step`. `:for` lists the shrine ids it prepares for (Cho names it when asked about them); `:primer t` makes it optional: offered after the core lessons, never played unasked |
| `make-lesson-step :id :text :keys :recipe :point :begin :modes :cheer :done` | one step. `:done` is `(game mark) → boolean`, asked after every frame; `:recipe` is a spell to draw word by word; `:point` is `(game) → (x z)` for the beacon; `:begin` is `game → game` run once as the step starts. Helpers: `practice-thing`, `practice-things`, `grove-distance`, `fixed-point`, `draft-tokens` (the page on the workbench), `library` (the player's own words, as `(name tokens)` entries), `tally`, `tally-grew-p`, `lantern-lit-p` |

`mods/salt-flats/mod.lisp` adds a seventh region, a white salt pan to the south, with two scraps of lore, a withered tree
and an objective that the compass points at. Its header comment explains every slot of a region. Other things a mod can now
reach: `stone-mover` (a word that pushes stones in a direction of your choosing), `ink-cost`, `shrine-done-p`, `world-clock`,
`moon-phase`, `moon-light`, `moon-name` and `regions-visited`.

`mods/paper-crane/mod.lisp` adds a **fifth rival** to the Moon Dojo: Tsuru, a crane folded from paper, with a model written with `define-model`, a move of her own (the *Gale Fold*: the warning on the floor, then the leap, then feathers where she lands) and the new effect kind `:feather`. She waits behind Gama in the hall. It is the shortest way to see `add-duelist`, `make-duel-move` and `add-vfx` together.

`mods/lantern-moth/mod.lisp` is a complete example: a new verb, a noun pair, a creature, a
shrine and a hook, plus a **wisp** enemy with its own animated model, an ink ring to fight it
in, a shopkeeper, a shop item, a quest, a scrap of lore, a deed (*Friend of Moths*) and a lesson (*Moth Manners*: wake a sprout with the new verb, in the Training Grove). A loaded mod is listed on the
**Mods** page (*Extras → Mods*), the player's own first, with the game's own in gold and theirs in green. The sandbox is a **guard rail for
cooperative modders, not a security boundary**: a hostile mod could still loop forever inside a word.

## Tests

`sbcl --script bin/test.lisp` runs 105 engine tests (math, FP toolkit, vector compiler, meshes, GLSL generation,
input, mod sandbox, and the modelling layer: every catalogue mesh is sound and faces outward, each shape has the size it
promises, transforms, deformers, normals, subdivision, lathes, tubes and pillows, limb placement landing the balls on the joints, mirrored twins; the atelier: every generator is sound, closed and faces outward, shapes have the right area, `geo-plane` faces up (normals and winding agree), ear clipping, extrude, sweep and loft, `forge` recipes, painting and gradients, UVs, signed-distance solids and their booleans, surface-nets meshing with colour and holes; and materials: fields, baked textures that tile, normal maps, surfaces becoming uniforms, `(:surface)` defaults, `each`, the frame's capture and the screen-effect fields; and **effect geometry** (`fx-tests.lisp`): every catalogue mesh is sound, rings, discs, sectors, crescents and lanes have the right size, orientation and alpha ramps, spheres, cylinders, tori, knots and planes are sound, polyhedra are flat, outward and subdivide as three.js's do, crystals, ribbons and paths are well-formed, lightning is deterministic with the straightness, branches and depth asked for, rays and recolouring stack) and 475 game tests:

* **Glyphcraft**: parser blots and repairs, VM stepping and closures, fuel, blots and restarts,
  **every shrine's solution spell actually wins** (including the echo/leaf and `defword` ones).
* **Animation**: pose blending, all sixteen gallery poses build a model and no two are the same,
  the claw combo alternates sides, foe animation reads the phase, every creature model builds in
  every phase, and the model DSL's `:let` and invisible joints work.
* **Combat**: an imp walks the whole chase-windup-strike cycle, shields swallow claws but not spells
  or the drum, dead foes drop loot, boss heads gape and must be closed, claws sweep a cone, spells
  cost ink and blot when the brush is dry, `mend` and `ward` work.
* **World and story**: rings seal and pay, stay shut until their conditions hold, only the Serpent's
  den ends the game, defeat reopens rings, rewind rules (puzzles undo, fights do not), praise is paid
  once, shop prices and limits, Bunbuku's drum hook, the journal's order, and every story and foe
  an encounter names exists.
* **Menus and saving**: the title flow and difficulty choice, `Esc` pausing the world clock, the cursor skipping
  greyed rows, options and their `(:settings)` request, quit and return-to-title asking first, every menu screen
  drawing, a save written to text and read back into the same game (including props, flags, fog and vectors),
  `read-text` refusing `#.(…)`, damaged saves only toasting, real files in a temporary folder, settings between runs,
  the autosave asked for once and never mid-fight.
* **Map, bag, difficulty, new foes, deeds**: charting and fog, waystones and fast travel (refused in a sealed ring),
  buying versus eating, a full bag, hit points, damage and ink regeneration per difficulty, the Dash's charge and
  its crash, the Ampersand's imps vanishing with it, the new rings clear of everything else, deeds earned once, the
  ledger's counters, and a mod adding a deed.
* **The tutorial**: the title offers it and asks once, **no lesson step completes by itself** (five seconds of
  idling leaves every lesson on its first step), every lesson is played from start to finish with the same key presses a
  player uses and the coach must be on exactly the right step after each action (including the deliberate ink blot, the
  scarecrow's guard bouncing claws but not spells, and the drum breaking it), wrong words in a recipe are pointed out,
  `recipe-progress` and `recipe-target` as pure functions, skipping and leaving give the adventure back untouched,
  nothing is saved from the grove, the scarecrow mends and cannot die, and a mod's own lesson is played to the end.
* **Cho's ladder and the Primer** (`primer-tests.lisp`): every shrine has clues and an answer; **every answer solves its shrine** (and each of its plays matters, so none is
  padding) **using only words its prerequisites unlock**; the directions are taught before the Reed Court needs them; the skeleton keeps verbs and blanks the rest; the rungs run
  clue, shape, answer; each press of `H` climbs exactly one rung and never past the last; the first rung names the right lessons; away from a shrine `H` reads the objective;
  a restored or sealed shrine is not asked about and the grove has no ladder; the place on the ladder survives a save; the guide comes on with the last rung, shows the spell,
  lights the next word, speaks while exploring, takes the first shrine to restored, takes the Reed Court play by play, and loses its marker when you stand on it; rewinding a
  cast takes the count back; only the spell the guide asked for counts; the shrine hint offers Cho; the guide never overlaps another panel; the core lessons end where the Primer
  begins, lesson six's card offers it and *Play All* stops there; and lessons 7–10 are played from start to finish with key presses.
* **Spellbook and bestiary**: five slots, writing and clearing, `Shift+F`, `F` and the digits, the empty-slot message,
  the book surviving a save, defeated counts per kind, the field guide showing `(x1)` and hiding the training dummy,
  and the new deeds.
* **Game feel** (`feel-tests.lisp`): a claw pressed too early is kept and a stale press forgotten, a roll pressed during a claw comes
  out when it may, keys pressed while the keys are off are not kept, a jump has a moment of grace after an edge and waits for the ground, no
  double jump, hit-stop holds the tanuki exactly (position, speed, the blow's progress, invulnerability still to run, and none granted that had
  run out), the game holds still during a freeze while the camera can still turn, every blow that connects asks for a stop and one in the air does
  not, the camera's look-ahead and its limit, the lens opening with speed, the landing dip, dust at running feet and at hard landings but not at
  walking ones, and a dodge rewarded once and a flinch not.
* **Menu organisation** (`menu-tests.lisp`): the title has seven rows and the pause menu eight, both with the three doors, each marked `>`; everything the old menus
  offered is still reachable (Training Grove, Moon Dojo, Workshop, Mods, Controls, Wardrobe, Photo Mode), the wardrobe and photo mode only from the pause menu; nothing is
  called two things (no *Options*, *Tutorial* or *Duel* left); `Esc` returns to the row it went through; Settings, the lessons and the Workshop stand in the right groups
  (a caption sits between the rows it separates, clear of both); every hint fits the room under its rows; the doors show every row without scrolling; no text overlaps or
  runs off the panel on any of them or on Controls and Mods; Controls has its six groups; the title's difficulty is the one New Game starts on, kept in the settings file
  (and an old file has none); in an adventure it changes the adventure only; the Mods page marks exactly the game's own mods as its own, lists as many as fit and puts the player's first.
* **Screens** (`hud-tests.lisp`): no two pieces of text overlap on the title screen, the pause menu or the playing HUD (with a toast and notes), every
  row of the title and pause menus is on screen without scrolling and inside the panel, the layout keeps rows, hint and key line apart on every first
  screen, short menus keep their roomy spacing, the scrollbar appears only for a long list and its thumb stays on its track, the key line tells the truth
  about `Esc`, arrows show on a chosen adjustable row only, the status panel holds its words and no longer repeats the title, a toast hugs its words and
  fades in and out, a chip is centred on its panel, the objective and the compass share a centre, and the hearts flash when hit and beat when few.
* **Modelling**: every model in the game (the tanuki in all sixteen poses, every foe in every state, the NPCs, the
  Serpent, the base entities) names only meshes the catalogue has and produces finite matrices, the tanuki is built from limbs,
  the Serpent's neck is a chain of limbs, a mod brings its own meshes (and one wins a name clash), and a mod written
  with `add-mesh`, `lathe-mesh`, `limb` and `:mirror` loads and draws. Mod files read `nil` and `t` as themselves.
* **The bigger world**: regions are data (the Hollow plus five far ones, each with its own ground, plants and sky), the
  terrain's shape per region (a sunk marsh with water in it, dry dunes that really are long and short ridges, a high
  plateau), every scrap, tree, ring, person and shrine standing on dry ground and inside its region, the dry-versus-wet
  ground palette, the scenery's instance budget, the sky changing with the region and the moon, the compass (bearings, quest
  targets, arrival banners once), the leaf (glide sinks slowly and carries further, only with the flag), every Margin court's
  solution spell actually winning (including the twice-echoed one), `beckon` and the new stone words, the four new foes, the
  four new people's dialogue, the new deeds, old saves widened onto the new chart with new entities added and the
  player's work kept, and `mods/salt-flats` loading through the sandbox.
* **Spells and effects**: every new word's cost and numbers, statuses on the world clock, `chain` leaping foe to foe,
  `shatter` against stunned and unstunned foes, `mirror` returning blows, every effect kind painting at several ages
  into finite items, a painter being a pure function of its age.
* **Effect geometry in play**: every effect is built from the effect kit's meshes and the two effect materials with finite numbers at every age, a bolt flickers between its seeded shapes and fades, every telegraph (circle, ring, line, fan, melee reach) is drawn as light on the ground, a painter naming a mesh the catalogue lacks draws nothing instead of failing, and a mod may use `shell-inst`, `ribbon-inst`, `strand-matrix` and `aim-rotation`.
* **The Moon Dojo**: four rivals each with a foe, a model and moves, the geometry of the ring, a move chosen only within its range and never
  twice running, every rival drawn in every pose, **every rival warns (a wind-up) before it ever hurts**, a duel starting with six hearts,
  eight ink and the adventure's book and difficulty, the count-in raising the rival and then saying FIGHT, pausing stopping the count, the ring
  confining the tanuki, the knock-out's slow motion swallowing the keys, a fresh round after it, two wins or two defeats ending the match, a tie going to the
  tanuki, rematch, the record book (counts, best time, flawless) surviving a save, Daruma's locked door, the hall and pause menus, **leaving giving
  the adventure back unchanged**, nothing saved or earned inside, the dojo not counting as a region of the valley, and a mod bringing a rival, a move and an effect.
* **The language** (`lang-tests.lisp`): numbers and arithmetic, lists, closures that keep the names they were made with, `let` with several
  names, `cond`, `and`/`or`, `while` and `each` (and running out of moonlight rather than freezing), `filter find any all fold sort-by`,
  `is`/`has`, the entity questions, `say`, the words the Moon Pool and the Open Parenthesis hand out, and the README's own examples.
* **The workbench** (`editor-tests.lisp`): the page can never be unbalanced whatever is typed; the cursor and the rings it walks
  (`cursor-chain`, `cursor-path`); scope (parameters, `let` names, earlier `defword`s); the palette ranking, tabs, numbers and free names;
  every editing operation (insert, ring, step out, backspace/delete, copy/cut/paste, duplicate, wrap/unwrap, swap, along, in/out, home/end) and that
  **undo and redo restore the exact page and cursor**; the checker (unknown and locked words with the shrine named, arity, binders, `cond`, empty and
  several rings); the pretty-printer and where the caret falls in it; the trial cast changing nothing; the library (keep, replace, forget, limit,
  surviving a save); the keys a player presses, run through the real keymap; the coach reading a page whose rings are already closed; and
  lesson six played to the end.
* **The loader**: the fingerprint of the source files is the same for the same text and changes when a file's contents (or a file's name, or a new file) do, so a stale compiled file is never trusted.
* **The Workshop and baked occlusion**: occlusion leaves open shapes alone, darkens the ground at the foot of a wall and not the open ground far from it, never darkens past `:darken`, multiplies
  existing paint and changes nothing else about the mesh; the Workshop opens from the pause menu and the title screen and `Esc` leaves it; its list is the tanuki, every registered model and every mesh with no
  repeated name and the group narrows it; the controls turn through subjects and wrap; **every subject can be put on the stage** and framed by a finite camera with the subject standing on the floor;
  the camera backs away from bigger things; a surface dresses every toon part and the numbers say so; the numbers are positive and a fuller outfit has more parts; every light is valid and the studio has two
  point lights; the box and the numbers are drawn only when asked; the stage's clock runs and the game asks about the mods folder about once a second (never with *Auto reload* off); reading a real
  temporary mods folder brings in a new model without moving the stage, asking again when nothing changed hands back the very same workshop, a broken mod is reported by file name and the others are kept,
  mending it clears the report, and a missing folder is a gentle no.
* **Weather, photo mode and the wardrobe**: the weather is a pure function of region and clock, every climate has its own kinds and no others, a
  spell fades in and out, emitters grow with strength, the sky thickens in rain and mist, lightning only in a hard rain, the setting turns it off and survives
  a save; `P` enters photo mode and `Esc` leaves it, the world clock stands still, the arrows orbit and `W`/`S` zoom within limits, the camera stays above the
  ground, `Tab` changes the filter and it reaches the picture, `T` chooses a sky and the weather follows, the shutter asks for a file that the program
  names, the picture has no interface in it for a moment and the file name stays so it is taken once, and the Training Grove refuses photo mode; only earned things can be worn, trying on cycles
  through what is owned and wraps, what is worn reaches the model, the Wardrobe screen and its turntable camera, and the outfit is kept in saves; every sculpted mesh is sound; the post-effects asked
  for by blows and shock waves.
* **Registry and mods**, terrain determinism, the mod sandbox against hostile fixtures, the example
  mod's foe/ring/NPC/shop, every screen builds a frame, and whole play-throughs driven by key presses.

`sbcl --script bin/test.lisp debug` runs them with `safety 1`.

`bin/shots.lisp` scripts the same key presses and renders PNGs headlessly: the hub, the spells, the
story card, the shop, the journal, an ink-ring fight, defeat and the Serpent's den, the title, load, options,
mods and pause screens, the mini-map, the ledger and the world map, the Training Grove (the coach in each lesson, the
scarecrow's guard, a recipe half drawn and a word wrong, the lesson-complete card, the grove's pause menu, the
spellbook strip, the field guide with counts), each far region, a glide off the peaks and the chart (group them with a third
argument: `game`, `margins`, `duel`, `workbench`, `models`, `craft`, `feel`, `primer`, `menus` or `fx`), plus the Moon Dojo (the hall, the count-in, a warning, the knock-out, the results card), the new spells in the valley, the rivals' lineup, and a **craft** group: the sheet of every material, each kind of weather, photo mode and the wardrobe, the animation sheet, the bestiary, the scarecrow and the shape catalogue, and a **feel** group: dust at a run, a hard landing, a toast, the hearts after a hit and a rewarded dodge, and a **primer** group: Cho's idea, shape and guide at a shrine (with the marker), the ten lessons, a Primer lesson and the card that offers it, and a **menus** group: the title and pause screens, the three doors and the regrouped lesson list, Controls and Mods pages, and an **fx** group: each kind of effect caught mid-flight, a fan and a line warning on the ground, and the sheet of effect geometry.

## Layout

```
leaf.asd  leaf-gl.asd  tanuki.asd  load.lisp  run.lisp  build-*.lisp  bin/  mods/  tests/
leaf/      engine: fp micro scalar noise vexpr vec mat4 geometry mesh sculpt shape2d atelier painting solid field texture surface shapes fxgeo frame glsl model input loop mods test
leaf-gl/   renderer: ffi context png font shaders gpu renderer shell
tanuki/    game: see the diagram above (workshop.lisp is the Model Workshop)
```

### Graphics and performance

Open **Settings → Graphics** to choose Performance, Balanced (default), or
Quality and to enable the live frame-rate meter. The scene can scale down
while the interface and minimap remain native resolution. The Leaf renderer
uses terrain tiling, distance-based procedural mesh detail and separate
camera/light visibility passes. See [Performance](docs/PERFORMANCE.md) for
architecture, benchmark commands and real measurements.

### Elemental Glyphcraft

Learn five new combat glyphs and four targeting nouns through shrine
progression. Discover Steam, Deep Freeze, Conduction and Ice Fracture,
then unlock the master glyph Tempest by discovering any three of them.
See the **Glyphs** journal tab and the **Tide Weaver** arena loadout.
[Recipes and engine documentation](docs/ELEMENTAL-GLYPHCRAFT.md).

### Inkstorm — magic art

Glyphcraft now has illustrated water sheets, six-fold ice seals, crystalline
fracture, shaped flames, steam wisps, layered lightning, a storm crest, and
a compact elemental casting mandala. Particle detail scales with the graphics
preset while keeping spell geometry and combat warnings.
See [Inkstorm visual documentation](docs/INKSTORM-MAGIC-ART.md).

### Covenant Threads: regional worldbuilding

Eight inspectable landmarks and working craft sites tell the broken Covenant through props, routines and restored pigments. See [COVENANT-THREADS.md](docs/COVENANT-THREADS.md).

### Chapter I release menu

New Game starts Chapter I: The Colors of the Covenant. Continue and Load Game use saved adventures; Training Grove, Moon Dojo, Arena, Waves and Creative remain available. After the chapter ending, the valley remains explorable. See [CHAPTER-I.md](docs/CHAPTER-I.md).

### Sharing custom spells

In the Grimoire, Copy spell / Paste spell (Ctrl+C / Ctrl+V) exchange ordinary TQ1 text codes with other players. See [SPELL-SHARING.md](docs/SPELL-SHARING.md).

### Kinetic Codex and Borrowed Storms

Program gravity, mass, friction, momentum, pressure, humidity, temperature and wind shear. Natural storms borrow local energy at lower ink cost. See [KINETIC-CODEX.md](docs/KINETIC-CODEX.md).

### Matterweaving and physical wind

Movable props have real terrain, momentum and contact physics. Borrowed matter/weather is cheaper and weaker than arcane creation. Tornadoes use a new continuous alpha-over wind funnel shader. See [MATTERWEAVING.md](docs/MATTERWEAVING.md).

### Element Weaving

Physical elemental doses react across wind, movable bodies, foes, and temporary
ground patches. Use short `(THROW FIRE)`, `(LAY WATER)` and relative `ADJUST`
forms; preserve arbitrary bounded Lisp spell composition. See
[ELEMENT-WEAVING.md](docs/ELEMENT-WEAVING.md) for experiments and engine design.

### Sculpted spell effects
Leaf now has reusable volume loft and sweep geometry builders, a shaded
alpha-over spell material, distinct elemental missiles, actual ground surfaces,
crystal clusters, vapor lobes and spiral wind volumes.
See [SPELL-VOLUMES.md](docs/SPELL-VOLUMES.md).

### Natural Fire and Water art
Anchored, flickering flame tongues with differentiated hot cores, a connected
liquid splash crown and foam lip, ballistic droplets, and corrected projectile,
ground and tornado visuals. See [FIRE-WATER-ART.md](docs/FIRE-WATER-ART.md).

### Clear Rendering
Higher internal scene resolution, directional post-process anti-aliasing,
native UI coverage and mipmapped font sampling, smoother shadows, and cleaner
paper grain. All four graphics preset identifiers are preserved.
See [CLEAR-RENDERING.md](docs/CLEAR-RENDERING.md).

### Illustrated interface
The Grimoire opens as a two-leaf spellbook: the left page is its archive or pattern index, the right page is the original glyph source, a token-derived sigil, and spell actions. TAB changes ribbon bookmarks; Up/Down selects entries; Left/Right or the leaf arrows browse long spell source without altering it. Copy/Paste, Test, Inscribe, bind, and progression locks use the same runtime as before. The field journal uses a bound paper spread, the satchel uses woven and stitched materials, menus use warm shrine lacquer and brass details, and combat, exploration and programmer HUDs use separate charm, vermilion and inkwork treatments. The programmer layout uses two small washi diagnostic strips and a single syntax-colored spell-tag dock; live interpreter focus, fuel, effects, ink recovery and local physical readings are taken from actual VM and world state. All presentation is procedural vector geometry.

### Open Weaving
See [Open Weaving](docs/OPEN-WEAVING.md) for the programmable, shape-independent physical and pure-ink field primitives, composable reactions, and sample spells. All fields use the real simulation, source-dependent costs and bounded lifetimes.

### The two schools
[The Sealed Clause and the Unsealed Margin](docs/THE-TWO-SCHOOLS.md) documents the Covenant Scribes' lawful editing and the outlawed Margin Weavers' field composition. Witnessed fields affect village suspicion, reputation, resident memories and trade. The story explains the decree, and the journal displays both schools and local standing. Arena and Creative practice do not affect campaign relationships.

### Main magical disciplines

In the Grimoire (K), open Disciplines to switch between Covenant Scribes and
Margin Weavers. Ctrl+B switches schools in play. Each school has its own
remembered specialization, and prepared spells choose their appropriate
school automatically. The first three specializations are Storm Scribe,
Ward Binder and Moon Weaver; the forbidden three are Field Architect,
Kinetic Weaver and Thread Alchemist. Specialization benefits unlock at
Glyphcraft rank 3. See [The Two Schools](docs/THE-TWO-SCHOOLS.md).

The two public magic languages are deliberately compact. Scribes edit
clauses with a small Lisp; Margin Weavers program spatial warps with a flat
thread script and see the controlled volume in the world. The optional
recipe catalogue remains. See [Small Magical Languages](docs/SMALL-MAGICAL-LANGUAGES.md).

**Discipline skill trees:** open K → Disciplines → T. Each main school has
three branches with three connected skill nodes, independent investment
points, rank and practice prerequisites, and persistent mastery.
See [Skill Trees](docs/SKILL-TREES.md).

**Leaf 0.2 engine update:** continuous collision, generation-safe GPU resource
streaming, equal-distance procedural modeling, sampled motion channels,
concave UI tessellation, bounded compiler/mod input, improved audio and
renderer diagnostics. See [Leaf 0.2](docs/LEAF-ENGINE-0.2.md).

### Continental world
New Game begins with founding hamlets, population-driven construction, and a four-landmass 3.6 km world. See [Continental World](docs/CONTINENTAL-WORLD.md) for generation, ferry routes, caves, simulation and references.

### Leaf 0.7 — painted village upgrade
See [Painted Villages](docs/PAINTED-VILLAGES.md) and [Leaf Illustration Studio](docs/LEAF-ENGINE-0.7.md).

### Enterable buildings
Doors, furnished rooms, shop counters, role-specific signs, upper-storey access and shared wall collision: [Building Interiors](docs/BUILDING-INTERIORS.md).

### Android (experimental)
Linux and Windows builds remain supported. Leaf's Android target is a separate
Common Lisp/CFFI NativeActivity backend with GLES 3, multitouch, private saves,
low-end graphics and a Lisp-driven APK builder. See docs/ANDROID.md for setup,
controls and current alpha limitations.

## Android R10 low-memory edition
See [docs/ANDROID.md](docs/ANDROID.md) for the separate 3 GB-targeted phone build, test evidence, and rebuild instructions.

## Android R11 native-resolution edition
See [docs/ANDROID.md](docs/ANDROID.md) for true on-demand render chunks, native-resolution shading, live timing and source instructions.

## Android R12 native runtime edition
See [docs/ANDROID.md](docs/ANDROID.md) for the ARM64 ECL AOT compiler, reactive menus, native rendering and actual ECL benchmark.

## R28 measured CPU and GPU performance update

[Research, architecture, exact parity tests and benchmarks](docs/R28-PERFORMANCE-RESEARCH.md).
R28 retains Common Lisp, improves packed road sampling and spatial queries,
and adds optional GPU-side particle dispatch with a CPU submission fallback.
On Linux with Mesa, `sh tools/run-cpu.sh` selects software OpenGL rendering.
