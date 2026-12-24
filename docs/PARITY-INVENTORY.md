# World History r2 → C PC parity inventory

Authority: the user-supplied **Tanuki-World-History-Source-r2(1).zip**, not the
later Android R9 branch. This file inventories *semantic* ports; C does not
preserve Lisp symbol names or implementation architecture line for line.
A native system being present does not mean that its original tests all pass.
No original Lisp executable or source is embedded in the distributable.

| Original subsystem | Native implementation / status |
| --- | --- |
| Leaf math, noise, shapes, model, geometry, solid, sculpt, painting, topology, texture | Leaf/math, model, geometry, architecture, topology, deform, texture. Native triangle-soup model surface and SDF DSL, mesh weld/repair, Loop, lattice, skinning and painted relief. Native typed Atelier hierarchy, lofts, named models and 25 Surface presets. Native indexed UV/tangent/material pipeline now coexists with the legacy stream; atlas/triplanar/glTF and exact catalogue remain different. |
| Leaf spatial, frame, loop | Leaf/spatial; native building, camera and civic broadphase; spring follow/orbit/dialogue framing. SDL input/loop and separate renderer. Not identical persistent scene graph. |
| Leaf motion, skeleton, organic, illustration | Leaf/animation, deform, hero_models, models. Procedural joint/contact motion, morph/skinning API; original clip catalog and exact outlines remain distinct. |
| Leaf-gl shader, font, renderer, PNG | Native GLES2 renderer, procedural fog/water/shading, native atlas, PNG photo export. Packed shadow map and scene grading added; per-fragment local restoration and packed surfaces, analytic particle pass; original full postprocessing and instanced pipeline remains different. |
| LeafScore and soundtrack, audio-mix, native-audio | Native typed C score DSL, themes and mixed music/ambience/cues. Synthesis reconstructed; native PCM16/24, aligned stems and Type-1 MIDI export with tempo/meter; exact audio mix and full original automation differ. |
| Main menus, extras, settings, HUD, localization, photo, wardrobe, workshop | Native App screens, persisted settings, four HUD layouts, localization catalog, selectable characters, save slots, photos, model browsing, wardrobe unlocks. Source living HUD now displays five quick slots, source clock, no mandatory objective and direct source bindings. Remaining original layouts and dynamic strings are not exact. |
| Glyph/lang/editor/world-script/physics-laws/air-laws | ASL typed native parser and transactional VM (replacement grammar, deliberately not Lisp), world queries, drafts and commit, safe preview, atmospheric cells, movement, elemental effects. Original general higher-order VM operations not identical. |
| Force-weaving, school-dsl, spellbook, mastery, progression, skill-tree | Original Loom surface language on native runtime, persistent drafts, share codes, 16 pages, quick slots, ranks and branch tiers. Both discipline identities preserved; some R9 spell operators/tactics still differ. |
| Regions, terrain, continents, frontier, seasons, weather | Canonical seed zero has original ordered site registry, 5m triangulated landscape and 4000 sampled heights within .24mm; nonzero seeds retain native variations. Canonical opening road meshes and 1575 source paint samples match; source-style ground shading and 170 source atmosphere scenarios are native. Day/night, seasonal weather, local air and maps remain, but other roads, settled decoration, foliage geometry and distant LOD differ; 4488 ordered natural flora anchors match the original. |
| Flora, opening-layout, cultures, architecture, building-interiors, village-roads | Procedural authored opening, original court sites, biome foliage, role/culture buildings and interiors, graded roads/rail, shared parcel/road/atlas planning, age-gated wells and lanterns. Visual/collision exact architecture still differs. |
| Wildlife, creature-intelligence, population, life-simulation, civic history | Native ecology food/water, predation, gestation, migration; source six-town census at tested scale, stable family and individual refugee transfers, casualty memorial and livelihood. Full six-by-96 source population and workforce matched with a compact dormant roster; exact offscreen path and institutional behavior, ecological ticks and history remain different. |
| Relationship, reputation, dialogue, economy, artifact-economy, living-world | Local friendships/favors, trade restrictions, finite prices and stocks, faith/offerings and faction consequences. Native persistent fronts, supply-driven artifact trade, relationship favors and civic memory; source founding and established civic production and hunger verified over 42 isolated turns, while real shipment timing, growth and political rules remain different. |
| Lore, animal-history, shrines, margins, combat | Authored collectible fragments and optional courts, original ink-ring compositions and boss mechanics. Original optional story routes and endings are now restored; glyph syntax intentionally differs. |
| Arena-trials, duel, bestiary, tactics | Native trial state machines, ten-wave siege, timed rush, gauntlet/circuit/endless, best-of-three rivals, persistent scores, tactical attack patterns and procedural models. Original siege imp approach/strike timing and player locomotion/action buffer are measured against source. Other rivals, exact damage and model geometry still require comparison. |
| Satchel, gear, materials, wardrobe, deeds, chart | Craft recipes, renewable gathering, loadout, wardrobe gates and achievement ledger, cartographic discovery, optional puzzle rewind. |
| Mod API and modding helpers | Native ModC typed content, all-or-nothing parse, metadata and dependencies, modular local includes, models, spell, creature, object, lore, quest/event effects, dialogue, regions and persistent waves. Not arbitrary Lisp installers or user-native code, original registration surface broader. |
| Tutorial, primer, coach | Ten authored native training courses and primers with real gameplay completion predicates and Cho hints. |
| Ruins, caves, dungeon traversal | Native dungeon runtime and procedural geometry; parity measured against actual playable rooms, not only exterior models. |
| Historical story demo, pilgrimage, cinematic | Living-world sandbox is main New Game; older optional story/cinematic material is separate and not the primary goal. Colors of the Covenant (29 objectives, 28 waves, both races), Lantern Accord (7 objectives), Bell That Remembers (6 objectives, two choices) now restored as optional routes. Exact rendering and timing differ. |
| Android, mobile cache | Out of scope by user's latest PC-only instruction; retained folder but no updated APK. |

## Completion bar

Full port completion requires translating and verifying each original public
gameplay mode and all supported assets and operations, including original
test scenarios, plus Linux and Windows runtime smoke tests and comparative
screenshots. This build's tests and PC recording are progress evidence, not
a declaration of full parity.

## 0.4 remaining work

Prioritize visual and simulation comparison with the authoritative build, exact NPC and ecology rules, the remaining original model/renderer/audio workflows, remaining ModC registration surfaces, and ASL equivalents for the original higher-order spells. Run reference comparisons and Linux/Windows live playtests before declaring parity. Android remains excluded.

## 0.5 checkpoint

Bounded ASL iteration, world queries, local state and numeric operations now
cover additional original gameplay scripts. ModC 6 ports merchants and quests
triggered by regions and encounters, but not arbitrary Lisp extension hooks.
Settlement research uses actual daytime work and local materials. The
renderer adds native bloom and a world-space sky, not a pixel-exact pipeline.
The next comparison should target the original scene/model and spell-effects
authoring workflows, remaining runtime behaviors, and Windows verification.

## 0.6 visual checkpoint

The supplied original screenshots and source informed direct native ports
of title, settings, character hall, three HUD layouts, the satchel and
spell workbench/book. Model rigs, colored forms, room furniture, vegetation,
terrain pigments, mandala, handheld loom and tornado anatomy are reconstructed.
Remaining differences include per-fragment restoration/lighting/material maps,
the full authored mesh catalogue, some menus, exact UI typography and model
scene pipeline. Continue reference screenshot comparisons rather than inventing
new art directions. The original Lisp runtime was not available on the build
computer; screenshots in the supplied archive are the comparison authority.

## 0.7 visual checkpoint

Direct visual reconstruction now includes named companion and NPC models,
interior upper floors, the journal and interactive atlas, discipline tree,
workshop and local lights. Native C preserves different geometry sampling,
lighting implementation and controllable shader limits; remaining source
parity includes arbitrary original surface/authoring callbacks, exact
per-fragment restoration/pigments, full character content behaviors, exact
terrain and asset catalogue. The two DSLs intentionally remain C-backed.

## 0.8 visual checkpoint

Regional pigment grading now works at fragment granularity within a bounded
visible zone set. Native mesh material packets carry four quantized terms; the
25 presets and named Atelier assemblies are directly accessible to C authors
and the Workshop. Camera, settlement terrain/roads and analytic spell
particles are closer to the original. Remaining work includes full shader
material behavior (reflection, fuzz, procedural normal maps), exact meshes
and animal/architecture varieties, original UI routes and contextual gameplay,
world scale/detail and simulation parity, as well as Windows runtime testing.

## 0.11 art-direction checkpoint

Direct wildlife, resident and forest geometry reconstruction, refined water
and matte shading, camera-conservative offscreen actor culling and bounded
larger deferred frame storage. The Workshop now exposes the resident model
catalogue directly. Full original behaviors, authored models and scene
composition remain separate areas to validate and complete.

## 0.12 motion and spell art checkpoint

Poko motion now maps the original air/glide/landing, claw pair, tail spin and
belly drum pose intents onto native simulation state; full Serpent motion
mapping and exact skeletal interpolation still differ. Elemental spell
art follows the original ribbon, ballistic splash and natural vapor
principles with bounded native meshes driven by actual physics state.
Resident LOD changes mesh sampling without altering identity or locomotion.
These are verified semantic ports; neither source language implementation
nor exact frame-by-frame geometry is assumed equivalent.

### Executed reference baseline
The previously unavailable Lisp runtime now runs in an isolated, temporary
reference installation. Original motion and magic-art groups passed 16/16,
and original shader smoke passed. Historical all-suite assertions are not
a reliable green baseline (engine 154/155, game 846/865; catalogue, village,
campaign and heritage-worker assertions fail). See LISP-REFERENCE-VALIDATION.md for the concrete
remaining semantic checks. Next priorities are world-space four-foot stance
history, direct triangle-ground IK targets, low-end resident support tiles,
and the remaining named original projectile volumes and materials. A direct
visual comparison uses fresh captures of the original, not an inferred design.

## 0.13 grounded animation and optical materials

World-space four-foot stance history and connected two-bone terrain-aware
pose support now match the semantic motion targets documented in v0.12.
Serpent lower-body slope contact applies a uniform correction to the complete
rig; original separate cloth and tail interpolation still differ. The
fine-ground resident tile policy is now present with identical collision
triangles. Eight surface terms and weather-aware cloud deck are live in the
native GLES renderer. Texture maps, the complete original BRDF and exact
authored scene layouts are still separate parity work. Next, prioritize
remaining original simulation/content behavior tests and asset catalogue
rather than assuming every older fixture has a direct C equivalent.

## 0.14 living villages and painted seasons

The original culture and craft sources now inform fitted windows, roofs,
mills and workplace geometry. Four original heritage jobs have real
world-space attendance and connected market stock, and discovered sites
are available in the journal. Original wildlife memory, kin alarm and
parent-following semantics are represented in the native persistent state.
Terrain now blends independent packed biome/road/court channels in the
fragment shader, with original-style seasonal palette and relief.
Remaining differences include a full one-to-one authored asset catalogue,
persistent scene/instancing behavior, exact politics and historical event
rules, original arbitrary surface maps and middleware workflows, and the
remaining original DSL semantic operations. C save v6 reopens v5 native
saves by prefix migration, not Lisp saves.

## 0.15 modelling engine parity

Six original source toolkits are now represented by separate native APIs:
solid graph, foundry contours/extrusion/Bezier, organic loft/profile/sweep,
painting and welded sculpt processing, forge primitive recipe stack, and
architectural grammar/scopes. Shared marching-tetrahedra winding and
intersection fixes benefit existing SDF models. Eight code-only Workshop
examples and an offline OBJ exporter exercise those APIs directly.
The indexed UV/normal/ORM material system, exact original mesh catalogue,
fully generic variable cross-section bevel operations and additional
model DSL authoring semantics remain to be compared individually.

## 0.16 indexed authoring parity

Original `mesh.lisp` indexed parametric data, merge and transform semantics,
`shape2d.lisp` offset/mirror, `atelier.lisp` quarter-circle bevel extrusion and
arbitrary profile sweep, `texture.lisp` albedo/normal/ORM maps and the keyed
mesh catalogue now have native reusable APIs. Standard UV maps render via
actual GPU index buffers on both desktop quality tiers (normal relief in
normal quality). Actual Workshop assets 08/09 exercise the pipeline.
The rest of the original named creature/building catalogue, triplanar/atlas
surfaces, and indexed LOD/instancing are not yet matched.

## 0.17 original unit shapes and sculpt parity
`shapes.lisp` unit catalogue now has all 93 keys including the 72 original
limb family/aspect/profile combinations, and original-style pillowed
outlines, pointed horns and lathes. `sculpt.lisp` midpoint subdivision,
normal recalculation, deformation and displacement operate natively while
keeping explicit UVs. Actual Poko/animal ears and petals use the new builders.
Triplanar world-space sampling is implemented for indexed material draws.
The original complete high-level model/creature/building catalogue and scene
batching still require further work.

## 0.18 game-specific sculpt/model hierarchy parity
The native game catalogue implements 24 named original `sculpts.lisp`
recipes and two `frontier.lisp` assemblies at two LODs. Existing actual
village and resident geometry consumes the new sculpts. Native Atelier
evaluates pose expressions against a structural recipe and uses tangent
limbs generated with the ported shape catalogue. Full original model
art/pose variants, material atlas and GPU instanced batching remain open.


## 0.101 named folk and articulated source limbs

Ported the actual Bunbuku and Ume creature DSL recipes: cached sphere, egg,
dome, torus, drop, leaf and sculpted paw meshes, source colors, joint
hierarchy, full-scale opening roots and authored yaw. Source rounded limb
placement now exists in Leaf/shapes as a reusable engine operation rather
than approximating curved joints as independent tapered tubes. Seven
original Lisp matrices (spout, tail, trunk and a flipped taper) match
native matrix components within 0.000002. Blink height is clamped positive
to avoid degenerate/inverted geometry; source shader sway and glow material
are still approximated by the native renderer. Other character models
and the complete visual catalogue remain to be matched.


## 0.102 source tanuki tail and opening props

Poko's tail is the actual source warped ellipsoid and z-axis fur ramp,
using native three-bone skin binding and seven precomputed morphs instead
of a swept tube. All 72 original selection samples match the source key;
seven watertight native bakes match source bounds within 3 mm. The source
scroll body and both bindings/roller ends now share its torso joint.
Source marker and sprout use cached unit meshes and connected joints.
The authored metallic shader now removes diffuse at metalness 1, uses
the source GGX shape and linear source lighting with a reconstructed
sky reflection; exact environment reflection and all remaining
material maps are still separate parity work.


## 0.103 canonical interactive roster

The original living-world seed-zero roster now contains 65 shrine entities,
22 core withered trees and 18 natural bodies from the nine original
placement anchors. Source world-body search winner offsets reproduce the
actual source positions and yaw rather than native random beds; nonzero
seeds keep the native variation. Verified all 105 XZ anchors within 1 mm,
with 11.2 cm maximum 3D discrepancy from two terrain triangle samples.
The eight entrance lanterns are architectural decor, not spellable
objects. Source shrine wisps are stationary, neutral, and require harmony
rather than combat defeat. The ModC bundled Meadow has the original six
lantern/sprout placements; the salt mod provides its original withered tree.
The full moth perched-state shrine and source wisp visual are still open.
Native nearest-tree/all-trees address withered trees without conflating them
with sprouts; bloom updates the actual mesh and local color zone.


## 0.104 Moth Meadow and source spirit models

The bundled mod now declares two distinct peaceful moths at the original
positions, source HUM and LURE spell examples, a sanctuary goal evaluating
the mod's own declared lamp/sprout/moth subjects, Moon Pool prerequisite
and a quest-gated Wisp Ring. The same generic ModC fields support other
mod regions. Native sanctuary completion and merchant/encounter persistence
were exercised across save/load. Source base tranquil wisp colors, drop
and aura, hostile blue mod wisp flame/core/tapered tail, and source
moth pillow geometry with mirrored articulated wings are now native
procedural meshes. The full original mod-specific foe combat timing,
deed praise conversion and Moth Manners lesson remain separate parity work.
