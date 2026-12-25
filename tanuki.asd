;;;; tanuki.asd — the game. Depends only on the engine (:leaf): it never touches OpenGL,
;;;; so all game logic is testable without a GPU. The renderer is attached in tanuki/main.

(asdf:defsystem :tanuki
  :description "Tanuki and the Quoted Moon: a Glyphcraft adventure on the Leaf engine"
  :author "Tanuki project"
  :license "MIT"
  :version "1.0.1"
  :depends-on (:leaf :leaf-audio)
  :serial t
  :pathname "tanuki/"
  :components
  ((:file "package")
   (:file "materials")    ; the game's textures and surfaces: fur, bark, lacquer, paper ...
   (:file "sculpts")      ; the game's own sculpted meshes: tanuki head and body, trunks, crowns, boulders
   (:file "registry")     ; words, nouns, shrines, mods as immutable data + DEFINE-MOD
   (:file "glyph")        ; Glyphcraft: tokens, parser, spell VM, ink blots
   (:file "world")        ; entities, the world, effects
   (:file "core")         ; the base game's words, nouns, effects (it is just a mod)
   (:file "shrines")      ; the four shrines and their puzzles (also just a mod)
   (:file "frontier-data")
   (:file "animal-history") ; First Speaking, Shape Accord and the two inherited lineages
   (:file "heritage-data")
   (:file "population")    ; seeded residents, traits and street navigation
   (:file "resident-avatar") ; connected heads and reusable NPC props
   (:file "opening-layout") ; curated opening landscape and shared terrain masks
   (:file "pilgrimage-data")
   (:file "continents")
   (:file "terrain")      ; regions, height function, terrain mesh
   (:file "railway") ; continuous human rail geometry, trains and station travel
   (:file "flora")        ; plant kinds, and the scenery each region grows
   (:file "player")
   (:file "motion")       ; pure movement, actions (slash, drum, roll) and camera
   (:file "animation")    ; poses: idle, trot, leap, cast, claw combo, belly-drum, roll ...
   (:file "models")       ; tanuki, lantern, shrine ... written in the model DSL
   (:file "serpent-hero") ; playable serpentine models, pose banks and race
   (:file "editor")       ; the structure editor behind the mandala
   (:file "analysis")     ; the spell checker and the code pane's layout
   (:file "state")        ; the records of the game: a cast, the settings, the tutorial's coach, the game
   (:file "localization") ; EN/PT-BR catalog, pure view text
   (:file "localization-r57-campaign")
   (:file "localization-r57-progression")
   (:file "localization-r57-world")
   (:file "localization-r57-legacy")
   (:file "localization-r57-ui")
   (:file "dialogue")     ; frame-independent NPC typewriter and stable word wrapping
   (:file "photo")        ; photo mode: the camera, the filters, the shutter (all pure)
   (:file "combat")       ; foes, ink, claws, ink rings: brains as pure functions returning effects
   (:file "vfx")          ; visual effects: painters, auras and hit flashes, all pure
   (:file "lore")         ; the story, characters, quests, shop and ink rings (a mod made of data)
   (:file "creatures")    ; how foes, characters, pickups and ink rings look (model DSL)
   (:file "margin-creatures") ; the marks and folk of the far regions (model DSL)
   (:file "chart")        ; the map: terrain tiles, the fog of exploration, waystones
   (:file "regions")      ; the moon, the sky over each region, arrival banners, the compass
   (:file "seasons")
   (:file "weather")      ; rain, snow, mist, dust and blossom-fall by region, from the clock alone
   (:file "margins")      ; chapter two: the far regions, four more shrines, four folk, the Great Asterisk (a mod)
   (:file "magic-art")  ; procedural illustrated spell art
   (:file "shader-effects") ; shader-driven render descriptions
   (:file "arsenal")      ; eight more fighting spells and the nouns for burning, marked and stunned foes (a mod)
   (:file "elemental")    ; elemental glyphs, reactions, mastery and native VFX
   (:file "traversal")    ; movement glyphs and exploration rewards
   (:file "lang")         ; numbers, lists and questions about things: the words that make Glyphcraft a language (a mod)
   (:file "rivals")       ; the Moon Dojo and the four rival casters: land, foes, brains and models (a mod)
   (:file "spellbook")    ; five slots of favourite spells, kept in a world flag
   (:file "library")      ; the words the tanuki keeps, kept in a world flag
   (:file "deeds")        ; the ledger and the achievements (a mod made of data)
   (:file "wardrobe")     ; what the tanuki wears: items earned by deeds, kept in world flags
   (:file "workshop")     ; the Model Workshop: every model and mesh on a lit stage, reloaded live from the mods folder
   (:file "tutorial")     ; the training grove: lessons made of data, a scarecrow to practise on
   (:file "primer")       ; Cho's ladder: clues, the shape and the answer for a player stuck at a shrine
   (:file "reputation")
   (:file "relationships")  ; resident bonds, favors and branching faction choices
   (:file "dialogue-personality") ; authored motives, fears, voice and remembered speech acts
   (:file "cultures")
   (:file "animal-rigs") ; biped, quadruped and serpentine resident models
   (:file "architecture") ; procedural house grammars and cultural kit
   (:file "culture-architecture") ; industrial towns vs enchanted fantasy villages
   (:file "building-interiors")
   (:file "frontier")
   (:file "demo")
   (:file "ruins")
   (:file "bestiary-models")
   (:file "bestiary")
   (:file "tactics")
   (:file "gear")
   (:file "mastery")
   (:file "magic-progression")
   (:file "skill-tree")
   (:file "physics-laws")
   (:file "air-laws")
   (:file "world-physics")
   (:file "element-physics")
   (:file "force-weaving")
   (:file "world-script")
   (:file "school-dsl")
   (:file "civilization")  ; destructible settlements and persistent supply networks
   (:file "military") ; equip, recruit, command and render settlement squads
   (:file "artifact-economy") ; lawful seals and human mechanical trade
   (:file "living-world") ; unscripted world, faith and autonomous border disputes
   (:file "life-simulation") ; persistent residents, family, needs, households and indoor routines
   (:file "ecosystem") ; habitat food chains, needs, migration, reproduction
   (:file "creature-intelligence") ; bounded cognition, social memory and learning
   (:file "wildlife-models") ; organic wild animals and habitat resource models
   (:file "roaming-encounters")
   (:file "village-roads") ; persistent crew projects and staged paths
   (:file "city-growth") ; demand-led districts and physical expansion
   (:file "world-history") ; structured history, legends and paid research
   (:file "economy")
   (:file "heritage")
   (:file "caravans")
   (:file "witness")      ; regional supply, reputation, atomic trade
   (:file "pilgrimage")
   (:file "campaign")
   (:file "progression-mastery")
   (:file "crime-encounters")
   (:file "creative")     ; isolated creative mode, debug tools and flight
   (:file "game")         ; the game state and the step of each mode
   (:file "coach")        ; the tutorial's coach: watches the player and moves from step to step
   (:file "duel")         ; the duel itself: rounds, the count-in, the result, starting and leaving it
   (:file "arena-trials") ; timed and wave-based standalone challenges
   (:file "menu")         ; the title screen, the pause menu and the options
   (:file "save")         ; saving and loading: the codec, the files, the outbox
   (:file "world-generator") ; canonical geography and lazy terrain/scenery chunks
   (:file "dungeons")
   (:file "progression-adventure")
   (:file "cho-companion")
   (:file "step")         ; GAME-STEP, the one pure step function
   (:file "demo-polish") ; chapter objective clarity and contextual combat cues
   (:file "ui-skin")
   (:file "minimap")      ; native vector cartography, terrain/roads/compass
   (:file "ui")
   (:file "arena-hud") ; dedicated combat HUD and hit regions
   (:file "hud-layouts") ; mode-independent HUD and programmer telemetry
   (:file "gear-ui")
   (:file "spell-sharing")
   (:file "grimoire-ui")
   (:file "skill-tree-ui")
   (:file "progression-ui")
   (:file "economy-ui")        ; market folio
   (:file "ui-actions")   ; pointer hit-testing and shared layout actions
   (:file "low-end")
   (:file "view")         ; game state -> frame
   (:file "cinematic")    ; in-engine animated opening and exact gameplay handoff
   (:file "intro-score")  ; deterministic synthesized soundtrack
   (:file "soundtrack")   ; original adaptive music, ambience, PCM effects
   (:file "soundscape")   ; pure directional audio cues
   (:file "audio-mix")    ; offline gameplay reference mixer
   (:file "modding/helpers")
   (:file "modding/packages")
   (:file "modding/loader") ; manifest authoring and dependency-safe loading
   (:file "modding/portable") ; data-only transport for desktop/mobile mods
   (:file "modapi") ; compatibility umbrella
   (:file "main"))        ; entry points
  :in-order-to ((test-op (test-op :tanuki/tests))))

(asdf:defsystem :tanuki/tests
  :depends-on (:tanuki :leaf)
  :serial t
  :pathname "tests/"
  :components ((:file "tanuki-tests") (:file "world-tests") (:file "arena-tests") (:file "lang-tests") (:file "editor-tests") (:file "feel-tests") (:file "hud-tests") (:file "primer-tests") (:file "menu-tests") (:file "elemental-tests") (:file "magic-art-tests") (:file "traversal-tests") (:file "relationship-tests") (:file "dialogue-tests") (:file "audio-tests") (:file "ruin-tests") (:file "bestiary-tests") (:file "motion-tests") (:file "gear-tests") (:file "economy-tests") (:file "mastery-tests") (:file "ink-shader-tests") (:file "worldsim-tests") (:file "witness-tests") (:file "world-script-tests") (:file "low-end-tests") (:file "heritage-tests") (:file "physics-law-tests") (:file "force-weaving-tests") (:file "magic-schools-tests") (:file "chapter-loom-tests") (:file "disciplines-tests") (:file "school-dsl-tests") (:file "skill-tree-tests") (:file "creative-tests") (:file "arena-hud-tests") (:file "hud-layout-tests") (:file "extras-update-tests") (:file "localization-tests") (:file "mod-api-v2-tests") (:file "civilization-tests") (:file "serpent-military-tests") (:file "creature-anatomy-tests") (:file "intelligence-tests") (:file "history-tests"))
  :perform (test-op (o c) (uiop:symbol-call :tanuki-tests :run)))

;;; The playable program: the game plus the OpenGL renderer.
(asdf:defsystem :tanuki/play
  :depends-on (:tanuki :leaf-gl)
  :pathname "tanuki/"
  :serial t
  :components ((:file "intro-audio") (:file "native-audio") (:file "play")))

(asdf:defsystem :tanuki/android
  :depends-on (:tanuki :leaf-mobile/android)
  :serial t :pathname "mobile/"
   :components ((:file "world-pack") (:file "tanuki-mobile")))
