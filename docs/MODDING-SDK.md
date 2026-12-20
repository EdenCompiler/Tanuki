# Tanuki mod SDK — API 2

Mods live in `mods/<id>/`. The SDK is Common Lisp, while player spells are the game's restricted glyph language. API 1 single-file mods continue to load without changes.

## Start a mod
From the project directory:
```sh
sbcl --script bin/mod-tool.lisp new moon-garden
sbcl --script bin/mod-tool.lisp check mods/
sbcl --script bin/mod-tool.lisp list-api
sbcl --script bin/mod-tool.lisp list-api spells
```
The scaffold refuses to overwrite an existing folder. Edit the files, check them, then launch the game. Extras → Mods lists installed content. The developer Model Workshop previews registered models; it is not a requirement for playing the public demo.

For multiple files declare their order in `manifest.sexp`:
```lisp
(:id :moon-garden :api 2 :files ("models.lisp" "spells.lisp" "mod.lisp"))
```
The mod's single `define-mod` must use the same ID and API version. Put local helpers first and the installation declaration last. Every file is checked before evaluation. Dependencies use `:requires (core visuals)`; use existing mod IDs there. A missing, cyclic or failed dependency is reported without disabling independent mods.

## Creator metadata

In your main `mod.lisp`, declare the optional credits alongside the version and dependencies. Existing mods do not need to change:

```lisp
(define-mod my-mod
    (:api 2 :version "1.0.0"
     :author "Your name"
     :contributors ("Artist name" "Composer name")
     :license "Your chosen license"
     :url "https://example.org/my-mod"
     :requires (core)
     :doc "Description of your mod.")
  ;; your installers here
  )
```

Use plain strings for author, license and project URL; contributors are a literal list of names (quoted lists also work). You can omit any credit or set it to NIL. Missing credits are shown as "Not declared." The four bundled installable mods and optional SDK example explicitly declare **Dev** as author and **MIT** as license; internal game modules are not installable mods and do not appear in the Mods menu. Third-party mods receive neither value automatically. See [bundled mod license notice](BUNDLED-MOD-LICENSE.md). These are self-declared credits, not verified identities or an automatic grant of a license. The SDK checker and Extras → Mods show them. Use Up/Down, Left/Right or click an installed mod to inspect its credits; the project URL is display-only.

For runtime queries, `(registry-mod-metadata registry :my-mod)` returns the installed metadata plist including `:author`, `:contributors`, `:license`, `:url`, `:api` and `:requires`, or NIL if absent.

## Modules
All packages share the original TANUKI-API symbol identities. Qualify by subsystem to make your imports legible; the unqualified names remain available.
| Package suffix | Responsibility |
|---|---|
| CONTENT | Mod metadata, installers, stable IDs, translations, registration |
| SPELLS | Words, nouns, typed world-field revisions, targeting, paid effects |
| WORLD | Immutable entities and hero queries, standard effect constructors |
| QUESTS | Lore, stories, quests, NPCs, shrines, regions and placements |
| COMBAT | Foes, duelist moves, encounter registration and tactics |
| TRAINING | Lessons and coach predicates |
| VFX | Particle emitters, trails, visual effect registration |
| PHYSICS | Read-only bodies, environment, momentum, terrain and elemental doses |
| MATH | Vector, quaternion, matrix, color and interpolation operations |
| MODELS | Procedural model DSL, meshes, deformation, surfaces and textures |

These modules are exposed as `TANUKI-API/SPELLS`, etc. Run `list-api <module>` for exact exports; packages are not separate game dependencies.

## Example: a spell
```lisp
(tanuki-api/spells:define-spell garden-glow (ctx target)
  "(GARDEN-GLOW lantern) lights a lantern for one ink."
  (apply #'tanuki-api/spells:paid-reply ctx "GARDEN-GLOW" 1 target
         (mapcar (lambda (e) (tanuki-api/world:effect-set e :lit t))
                 (resolve-targets ctx "GARDEN-GLOW" :lantern target))))
```
Return values and effects rather than changing the world directly. The game applies effects in order, checks affordability, and retains its normal VM budget and progression. Register via a `define-mod` installer; use `grant-words` if your content explicitly unlocks new glyphs for a campaign player. Creative mode is convenient for unrestricted experimentation. Use `(mod-id :my-mod :some-object)` for entity/content IDs and `(mod-state-key :my-mod :some-flag)` for state keys so mods do not accidentally collide. Optional `add-translation` provides PT-BR text in the mod's registry.

## Working sample
Copy `examples/mods/moon-garden/` as a folder into `mods/`, restart, and enter Creative Sandbox. The beacon and lantern are beside the opening courtyard. Open the Grimoire with K, import the share code `TQ1 ( GARDEN-GLOW NEAREST-LANTERN )`, then inspect and cast it near the lantern. The example includes a procedural model, a spell, placements, a quest, lore and translations. It is opt-in and does not change the stock demo.

## Verification and trust
Use the headless checker to validate metadata, whitelisted source, manifest paths, duplicate IDs, dependency order and installer execution. Test actual spell, model and combat callbacks in-game: installing successfully does not prove all possible runtime behavior. The loader's whitelist is a guardrail, **not an operating-system security sandbox**. Only run trusted mods. Arbitrary untrusted Lisp, malicious resource usage and incompatible mod behavior are not made safe by the SDK.
