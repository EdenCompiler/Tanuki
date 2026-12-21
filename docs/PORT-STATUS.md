# Native PC migration status — 0.18

Reference: **Tanuki-World-History-Source-r2(1).zip**, supplied by the developer.
SHA-256: 5bc8c772515f4242bfa7b81cd726420141f5646a441d21092db10af6f5a9df91.
The Common Lisp original remains intact. This is a native C11 PC migration,
with substantially more original content than 0.2, but not yet full parity.

## Original game model authoring pass 0.18
- 24 original game-named sculpt recipes and two composite hierarchical
  models (village gate and frontier lantern), with high/lite variants.
- Pose-resolved model callback, dynamic visibility/tint/asset transforms,
  and continuous anatomical endpoint limbs in the native Atelier.
- Real carved architecture on the existing village/valley paths: cutout
  cage, gilded moon relief, fluted canopy and roof finial; close residents
  use shared original-style torso, head and open-hand sculpts.
- Workshop Game sculpts inspection and standalone indexed OBJ export.
- Scale-aware topology area tolerance avoids labeling fine facial triangles
  as degenerate solely because the model is smaller than one world unit.

## Leaf sculpt and original unit catalogue parity pass 0.17

- All 93 original unit keys, with 21 base shapes and 72 round/muscle limb
  recipes. Ninety solid meshes are closed and manifold; three are flat.
- Indexed shared-edge subdivision, flat/smooth normals, analytical
  deformation and seam-aware displacement preserve UV/pigment/optics.
- Rounded outline pillows, curved pointed horns, lathe shoulders/caps
  and exact original limb family/aspect lookup are reusable native APIs.
- Actual Poko, wild/resident ears and flowers now use closed pillow geometry.
- Unit library Workshop group browses all 93 assets; the rock tests GPU
  triplanar albedo, normal and ORM materials. Export indexed OBJ with UVs.

## Leaf indexed authoring parity pass 0.16

- Native indexed parametric grids and mesh conversion preserve UV seams,
  vertex pigment, packed surface attributes and tangent-space handedness.
- Affine transforms correct inverse-transpose normals and mirrored winding;
  mesh merge rebases indices. Lazy named model/material catalogue caches
  generated resources independently from the GPU.
- Simple concave contours can be offset and mirrored, rounded with a
  true quarter-circle bevel, or swept along a programmable path with scale,
  twist and rotation-minimizing frames. Caps share the side boundary.
- GPU indexed rendering uses native element buffers, outline and shadow
  passes, UV albedo, tangent normal and packed ORM textures with mipmaps.
  Two new Workshop samples and the valley's rounded lantern plinth exercise
  the APIs; OBJ/MTL/TGA export is available for the textured examples.
- Full legacy mesh-catalogue and material atlas/triplanar migration remain
  work in progress. Existing streaming geometry ABI remains unchanged.

## Leaf modelling parity pass 0.15

- Added separate C modelling modules corresponding to the original Lisp
  solid, foundry, organic, painting, forge and architect toolkits. These
  are reusable engine APIs, not special-purpose game props.
- Constructive primitives, smooth Boolean and transformed solids, real
  polygon cutouts, curved closed shells, anatomy/morph lofts,
  arc-length flexible sweeps, sculpted profiles, procedural painting,
  welded sculpt/relax, projected coordinates and bounded occlusion.
- Typed forge recipes support closed torus/knot, regular polyhedra,
  geodesic subdivisions, symmetry and repeats. Architectural grammar
  expands/fits scoped modules and generates real openings, roofs and stairs.
- Improved marching tetrahedra: canonical shared-edge interpolation,
  topology-consistent outward winding and tiny exact-grid regularization
  avoid cracks and collapsed triangles; native sculpt geometry stays intact.
- Eight engine-authored samples in the Workshop Model Forge group and
  a standalone OBJ exporter. All eight pass actual watertight,
  orientation, degenerate-triangle and volume checks.

See [Leaf modelling APIs](LEAF-MODELLING.md).

## Living villages and painted seasons pass 0.14

- The original culture architecture now informs the fittings: animal
  round/arched paper windows, carved orchard medallions, human metal-framed
  jade glazing, twin industrial stacks, roof-aware finials and mill sails,
  timber seams and braces. Window geometry is fitted to the real wall,
  not duplicated floating rectangles. Footprints, doors and floors remain.
- Four named heritage crafts have stable resident role identities.
  Their work destination is the original rotated 2.4-metre bench offset;
  attendance requires an active work shift and a stopped worker at the
  station. Actual attended work contributes goods to market stock. The
  workshop props and optional heritage journal read that same live stock.
- Wildlife retain six bounded learned memories each, timed kin alarms,
  recalled danger, injured/guarded prey assessment, wolf group hunting
  and juvenile parent-following. Learning persists via native save v6,
  with v5-prefix import tested on Linux.
- Terrain supplies fragment-level biome weights and separate worn-earth
  and courtyard masks in packed bytes. The original seasonal pigment
  blending, near relief and soil grain respond to the live clock;
  collision/terrain heights remain unchanged. Sculpted bark, mottled moss,
  translucent mushroom wax, luminous quotations and the teahouse's
  paper lantern retain the original painted material vocabulary.

## Planted movement and painted light pass 0.13

- Poko uses four persistent world-space paw anchors and distance-normalized
  stance/swing cycles. Fixed anchors survive multiple update ticks, swing
  paws lift and settle over actual terrain triangles, and the connected
  two-bone limbs use the original front/rear lengths with reach constraints.
  A shared support shift keeps the assembled body from sinking into slopes.
- The serpent's entire linked rig receives a common terrain clearance
  correction, including its tail. Six additional authored motion modes use
  the claws, coil, torso and tail, not a disconnected approximation.
- Terrain cache supports two geometry/pigment resolutions. The 35-metre
  fine-ground radius and visible resident support tiles retain fine samples
  of the same collision triangle; authored pond and opening terrain remain
  unchanged. No terrain heights or save format were altered by the LOD.
- The Leaf renderer now uses eight packed material bytes per vertex:
  roughness, metalness, emission, smoothness, specular, sky reflection,
  fuzz and translucency. Real foliage, crystals and resident cloth use the
  optical terms. Normal graphics retain a deeper violet ink wash and a
  weather-dependent, world-space brush cloud deck. Low-end remains bounded.

## Motion and living spell art pass 0.12

- Poko's original airborne, falling, landing, leaf-gliding, two claw strokes,
  full tail-spin and belly drum pose language now has native articulated
  geometry, driven by actual simulation events. Workshop previews include
  fifteen poses; the Serpent keeps its separate existing rig.
- Animated feathered wind strokes, surface flames, ballistic water droplets,
  pooling, curling vapor, frost branches and overhead lightning use actual
  native field and dose lifetimes, rather than independent showcase objects.
- Resident meshes now support three distance-adaptive sampling tiers.
  Articulated bones, cloth color, face anatomy, hands, occupation accessories
  and foot contact are retained. Dialogue and Workshop retain full geometry.
  Four measured biped examples use 48–58k vertices near, 27–31k middle
  and 13–15k far. The test fixtures retain silhouettes across the tiers.
- Original Lisp runtime now executed separately for direct comparison.
  Purple ink contours, a legible face and broader curved leaf cap take
  cues from the fresh original portrait. The shipped game remains native C.

## Wildlife and painted landscape pass 0.11

- Original-based wild deer, fox, hare, wolf and otter shapes, soft
  continuous muscles, distinct eyes, antlers, ears and feathers.
- Human and sapient animal resident skulls and hands, rounded limb
  geometry, regional clothing and actual job-specific props.
- More irregular curved trunks and mixed gold-pendant/conifer woodland,
  rounded rocks and finer ponds; shared render/physics terrain sampling.
- Painted teal water and broken wind ripples, soft matte lighting and
  airy haze. Actual near-shore rings are clipped by terrain.
- Conservative camera culling skips far offscreen actor mesh generation.
  The full graphics profile retains deferred shadows and paper grading
  in larger scenes with a bounded 786432-vertex stream; the low profile
  remains immediate. Native geometry is still generated by code.
- Workshop includes ten actual resident specimens, not generic stand-ins.

All systems remain native C; original Lisp assets and simulation are not
yet identical. See validation and the gallery/actual gameplay recordings.

## Illustrated creature and prop pass 0.10

- Cho's moth wings use a separate feathered alpha-mesh pass; named characters
  use matte forms and selectively illuminated eyes and glyphs.
- Imp, Shellback, Spitter and Dash now use source-matched colors, silhouettes,
  facial details and combat pose geometry. Simulation stays unchanged.
- Poko has additional sit and hurt poses; ordinary gameplay settles into a
  sit after five seconds of rest and displays a short flinch on health loss.
- The gallery has independent fixed camera angles and idle, casting,
  walking, sitting and hurt portraits. A tighter studio shadow volume and
  interpolated shadow sampling reduce blocky shadows.
- Rounded bevel boxes preserve bounds, while timber/stone shapes, paper
  lantern star motifs and patterned roof caps refine authored architecture.
  Shrine paving is a continuous color wash with shared normals rather than
  per-triangle colored tiles.
- Original-style centered story pages, warm paper programmer HUD and
  readable live spell/slot telemetry.

This improves the source-based art direction, not pixel-for-pixel equality.
Native runtime and the C-based DSLs are retained.
## Storybook visual pass 0.9

The reference screenshots and procedural Lisp definitions guide the C port.
Poko uses denser face sampling with fixed facial geometry across expressions,
rounded connected limbs, a grounded idle pose, and matte pigments. The
renderer now uses gentler cel lighting, subtle paper grain, muted sage and
pastel color, and thin pigment-colored edges. The original Quote Grove pools
and complete shrine paving are represented by refined, collision-aligned
terrain. Ambient fireflies, drifting leaves and shrine motes use bounded
deterministic geometry. Dialogue text is wrapped before its reveal and
the Workshop's clean portrait capture mode matches the reference framing.

Use `--playtest --scenario portrait --normal-quality --frames 2 --capture portrait.png`
or `--scenario portrait-side` / `--scenario painted-valley` to inspect
the actual native scene. These are real engine draws, not an art mockup.
Full visual and simulation parity remains incomplete.

## Visual parity pass 0.8

- Native per-fragment regional pigment restoration, independent from HUD and
  extended scene grading. Restored and blighted terrain can coexist on screen.
- Leaf surface recipes with 25 presets, deterministic local paint patterns and
  packed material attributes on meshes. The renderer honors metallic,
  smoothness, roughness and emissive terms. Workshop previews all presets.
- Typed Atelier modeled assemblies with named parts, inherited joints,
  nested model instances, lofted profiles, surface assignment and validation.
  See LEAF-ATELIER.md and the workshop's stone lantern model.
- Reference-based third-person spring camera, movement-independent orbit,
  sprint/cast lens behavior, landing dip, dialogue framing and wall clearance.
- Bounded analytic particles and separate translucent spell effects:
  motes, embers, droplets, streaks and rings generated by the original
  emitter-style model, without adding gameplay-affecting actors.
- Reference basin passes, raised approaches, additional formations and blended
  regional ground palette; facing settlement parcels, coherent shared road
  graph, railway setbacks, age-gated street lanterns and wells.
- Compact tutorial and action HUD, revised controls and contextual guidance.

Lisp visual and simulation parity is not complete. Original exact model catalog,
full material shader graph, and all quest and procedural variants remain
different. Native changes are independently testable, not copied Lisp runtime.

## Visual parity pass 0.7

- Original Cho companion, Bunbuku teapot, Ume/Old Wick and named Margin
  villagers rendered from procedural rigs, with short reference-based
  conversations for the six named world anchors. Existing story and mod
  interactions retain priority. Their full original merchant and quest
  branches are not recreated by these short conversations.
- Human/Handborn/Firstborn regional residents, attached animated wrists,
  job props, two serpent forms and juvenile/adult wildlife distinctions.
- Warm lantern pools and limited real local lights with moonlit palette,
  painted shadow and reduced-flash safeguards; low-end bounded light budget.
- Original natural/arcane/fire/water vortex pigments, volumetric fire/water
  and six modeled surface/status effects.
- Culture-specific rounded rooms and turrets, real upper floors and
  stairs using unified model/collision plans. See ARCHITECTURE.md.
- North-up illustrated atlas/minimap, actual discovered/restored travel
  destinations, separate discipline-tree preview and branch selection.
- Eight-tab field journal with live lore, encounters, relationships and
  map, original dialogue/merchant folios, Mods credit details and an
  isolated model workshop with selectable native/mod models, temporary
  pigment, poses, outfit, lighting, measurements and topology.
- Native save format remains version 5.

## Visual parity pass 0.6

Directly compared the supplied Lisp reference's source and included native
render screenshots. This is a source-based procedural reconstruction, not
imported screenshots or raster assets.

- Title/extras lacquer banner, cutpaper folios, Caveat lettering, spaced menu
  rows, right-side live valley, actual stone-circle title ambience. Settings
  groups and aligned value columns, original-style satchel and segmented
  exploration/combat/programmer HUDs, active spell tags, real mouse hit areas.
- Original interior traveler hall: solid timber room, lanterns, matching
  pedestal/character positions and selection highlight. Poko's tapered
  rig and painted features, Serpent's layered cloth, claw/thumb and jaw.
- Eight named enemy rigs rebuilt against reference shapes including the
  Redactor's folded robes, mask, open crescent staff and pages.
- Flora SDFs, rounded moss boulders, authored vegetation density, petal shapes,
  pavilion's continuous roof and collision-aligned terrain pigment subdivision.
- Settlement roof eaves, seeded culture style/palette and real furnishings,
  role signs, shop canopies, counters and displays. Existing walkable
  collision shells unchanged.
- Reference-style aerial nested mandala, handheld loom and spatial thread
  lattice, tapered vortex shells, volumetric flame and droplet shapes.
- Native three-column spell workbench over live gameplay; illustrated four-tab
  grimoire, paging, active preview, source sharing and protected deletion.

Original shader/material implementation, fully detailed terrain and some
UI layouts remain different; the C version does not yet claim pixel-exact
parity. Native save format remains 5 (same as v0.5).

## Restored in 0.5

- Original gameplay-style ASL world queries and iteration: count and aggregate
  properties, select strongest or weakest targets, loop over local subjects
  and apply effects conditionally. Programs have bounded execution, with
  unsafe or failed casts rolled back. Loom keeps its existing syntax.
- Settlement research uses workshops, stockpiles and paid work shifts.
  Inventions affect production, can be damaged or rebuilt, and appear on
  the Civilization Ledger's Research tab. The native world reaches them
  without developer commands.
- ModC 6: merchant purchases with persisted inventory, region-visit
  quests, and gated encounters with mixed waves. Old Wick's original
  Lantern Oil offer returns (Tab after greeting).
- The broken bell starts its quest in ordinary play. Restored pilgrimage
  color fades by region, and the cinematic uses its authored lens angles.
- Bloom for emissive magic, lamps and scenery, edge smoothing, world-aligned
  clouds, moon and stars. The Low-end preset bypasses the new bloom passes.
- Expanded PT-BR labels, control help and all training courses; three HUD
  detail levels now change what is shown, not just the setting label.

This version uses native save format 5. Earlier native saves do not load.

## Restored in 0.4

- All ten authored Training Grove courses and primers with real native input,
  movement, spell, guard, inventory and archive completion conditions.
- Optional Colors of the Covenant (29 objectives, 28 encounter waves, both
  character routes), Lantern Accord (7 objectives) and Bell That Remembers
  (6 objectives and two choices); persistent progression, typewriter dialogue,
  quest targets, native spell stations and staged color restoration.
- Creative tools: isolated sandbox, editable climate and color, flight,
  safe teleport, spawn and clear creatures/physics bodies, finite/infinite Ink,
  pause AI, time advance and demolition.
- Grimoire editing with syntax highlights, caret placement, undo/redo, preview,
  quick-slot binding and persistent named spell archive.
- Artifact economy, border fronts, truces, supply and citizen favors;
  humans use imported sealed artifacts, never innate magic.
- Active material physics: boulder conjuring, swept contact, traction affected
  by wet/icy terrain, interacting field movement, collision and mass transfer.
- ModC 5 with dialogue, region and wave registration, dependency resolution
  and validated modular includes; more original bundled mods restored.
- Camera-local packed shadow map, grade and vignette, low-end fallback;
  faster sparse skeletal clip sampling, native stereo WAV16/24, stems and
  Type-1 MIDI export with tempo and meter changes.

## Previously restored

- Spatial indexing, fixed building broadphase, topology inspection and repair,
  Loop subdivision, lattice and other deformation, blend shapes, skinning,
  relief engraving, procedural pigment and color/normal/ORM texture fields.
- Cleaner original opening, court architecture, 72 culture/role building
  configurations (including inside/outside), articulated wildlife, updated
  wardrobe visuals, painterly lighting and outlines on higher quality profiles.
- Original named playable world regions, seasons, moon/Ink recovery, ten
  habitats with predator/prey roles, reproduction, migration, finite local
  markets, citizen routines, faith allegiance, heritage sites and trade cargo.
- Eight authored magic courts, 28 original lore fragments, sixteen optional
  multi-wave Ink Rings, Kakko's eight gaping heads and Great Asterisk brood.
- Three original ruins: guards, hidden cache, gate key, boss, relic, cave
  harvest; floor support, collision, and persistence use real playable rooms.
- Five arena/trial modes including ten-wave Ink Siege, four rivals, timed
  rush, loadout presets, replay scores, medals and isolated arena terrain.
- Native ASL: rank budgets, named clauses, draft/commit, read-only preview,
  local words, echoed spells, stone movement, wisp calming, travel, protective
  spells, local atmosphere, natural and arcane vortexes. Loom surface grammar
  retained. Both languages gain named pages, quick slots and skill progression.
- Original wardrobe styles, unlocks, deed ledger, map discovery, belly drum
  and restricted puzzle-object rewind; persistent PC options and save slots.
- Fifteen soundtrack themes, 33-second intro, twenty-six procedural cues,
  crossfade/music and separate audio buses, native PNG photo export.
- Native ModC API 4 modules, local includes, object placement, lore, quest
  events and effect declarations, headless validation and optional SDK sample.

## Scope remaining

See [PARITY-INVENTORY.md](PARITY-INVENTORY.md) for remaining differences.
The native port is not a line-for-line rewrite: exact rendering, advanced
content registrations and some original scripted behaviors are still missing.
The public living-world sandbox stays the main New Game, with older cinematic
content optional. The three authored optional routes are now playable; exact visual and simulation equivalence remains unverified.

Linux tested; Windows x64 cross-compiled (not runtime-tested). Leaf-mobile
remains in the folder layout, untouched in this PC pass. No APK included.

### 0.56 regional markets
- Regional profiles, seasonal local goods and stock-aware prices retain the
  original market identity. Imports now persist across seasonal cycles and are
  replenished by physical shipments of the specific goods.
- Supply sources debit stock; a destroyed wagon or closed route loses its cargo.
  Food and tools remain tied to the civic warehouse rather than infinite shops.
- The market folio exposes incoming cargo and supplier status. Native game
  captures exercise purchases, depletion, accelerated delivery and repurchase.

### 0.57 refugee journeys
- Ported the original same-culture shelter and refugee census rules into
  visible route-following groups with reserved capacity and saved journeys.
- Groups replan from the current position when refuge is lost. Player aid
  consumes actual rice, modifies trust and offsets the destination food cost.
- Terrain-route planning is shared with the caravan subsystem; no frame-level
  rerouting or unbounded actor creation. Groups are aggregate representatives.

### 0.58 rail infrastructure
- Source timetable, fare/trust restrictions, route-aligned trains and wagon
  spacing ported; civic construction and border closure govern availability.
- Continuous raised grades, shared junction heights, viaducts, platform ramps,
  ticket shelters and player support use common generated path geometry.
- Source fast-travel ticket semantics preserved; platform approach, actual
  ticket purchase and safe arrival exercised by native gameplay.

### 0.59 resource ecology
- Original wood and stone production rates now draw from seeded, visible and
  finite resource sites; construction, road and research warehouse costs reuse
  the same stores. Seasonal timber regrowth and fire affect wildlife capacity.
- Managed trees/stumps and quarry rocks share stock and collision state;
  player harvesting and replanting act on the same saved resource supply.

### 0.60 camera parity and readability
- Preserves the source idle orbit and input/landing/casting behavior; adds
  explicit subject visibility checks, separated trunk/canopy geometry, dynamic
  managed-grove and station proxies, shoulder search and eased boom recovery.
- Verified native game against the same previously obstructed forest encounter.

### 0.61 projectile combat
- Native first-contact trace mirrors source projectile-circle-entry plus
  vertical bounds, room geometry, real objects, weaves and terrain.
- Elemental impact geometry is drawn at actual contact, not just a generic
  hit flash. Open doors allow a bolt through; walls/closed doors intercept it.

### 0.62 tactical coordination
- Source attack-permits budget and age/distance/crowd ordering are now a
  frame snapshot, not sequential first-come actor evaluation.
- Waiting enemies reserve separate feasible positions; ranged enemies
  avoid blocked lanes using the same projectile trace and ally cylinders.
- Verified live attack rotation and commitment limits in a multi-foe arena.

### 0.63 elemental progression
- Source elemental reaction catalog, timers, consumptive nearest wet/frozen
  selectors, bounded lightning chain and three-reaction Tempest unlock ported.
- Original one-time adventure capacity reward, journal entries, timed status
  persistence, and live chain VFX verified with actual Mandala casting.

### 0.64 original spell lessons
- Ported authored lessons from `world-script.lisp` to the native school DSLs;
  60 catalogue items compile, with ten navigable pages and editable previews.
- `guard-state` is read-only; a direct paid vigor revision pierces guard.
- Original `MONSOON` is a rank-five, six-Ink bounded nearest-neighbor drench;
  includes the target and up to four nearby hostile foes within 4.5 paces.
  It uses the same reaction/runtime path and excludes selected foes from
  redundant steam splash. No new host language or special-case recipe bypass.

### 0.65 soundscape source parity
- Native `soundscape.c` maps the original region, nearby combat, ruin and
  arena music direction; explicit menu/dialogue/reading bus attenuation and
  cinematic seek use the existing LeafScore compiler/mixer.
- The simulation emits typed, bounded transient world events; spatial
  attenuation uses the original 34-pace smooth falloff and camera-relative
  equal-power pan. Reactions, impacts, motion and typewriter speech are
  real events, not keypress sounds. At most eight distinct cues per tick.
- Spell preview cannot publish events. Native saves v25 strip audio events
  and retain v24 prefix migration. Desktop capture emits the same mixer PCM.

### 0.66 photo mode
- Ported original `photo.lisp` camera equations, constraints, input rates,
  all six filter presets and seven weather choices, two poses and clean
  shutter timing into native `photo.c`, independent of world/save state.
- Leaf GL now supports photo-only tint and restrained radial/chromatic
  effects; desktop saves distinct clean PNG files in `photos/`. On the
  low profile, bloom is still budget-limited; graphics settings remain intact.
- Native fixture covers bounds, wraparound, tone presets, shutter and ground
  clearance; live gameplay scenario opens Photo Mode, adjusts the camera,
  cycles filters/sky, changes pose, takes two photos and returns to gameplay.

### 0.67 Moon Dojo combat
- `rivals.lisp` move data is represented by `rivals.c` and integrated with
  native enemy AI. The existing damage scale and adaptive selection are
  retained rather than copying the Lisp HP units directly.
- Warning tracking stops at the authored fraction. Strike time is separate
  from windup and recovery; the leap/lunge advance the actor itself, the
  three rain pillars use deterministic offsets and timed contacts, and
  the nova hits its full circle. A shield, dodge or invulnerability still
  resolves through the common native combat path.
- Rival warnings are colored by caster with matching damage footprints;
  successive rain pillars and expanding rings use native generated meshes.
  Native tests exercise timing, landing height, sweeps, rain, dodge and
  prior duel/scorebook behavior. Save v26 preserves compatible v25 state.
- Duel HUD uses the actual round maximum health and labels the distinct
  windup/strike/recovery phases. Rain and landing hints match their visible
  circles instead of inaccurately calling them projectile fans or lanes.

### 0.68 shared rival models and Moon Dojo
- Removed the duplicate simplified arena rival meshes. The original
  four named folk now use one model for story NPCs, talking and duel
  poses, with cached cloth, paw and wing sculpts, independent joint
  rotation, painted materials, and a single combat pose wrapper.
- The original source Dojo props reuse Leaf's authored lantern cage,
  sculpted base, lotus, cap, finial, moon relief, and doorway trim
  instead of stand-in roof/cylinder arrangements.
- Executed the pinned original's actual headless GL lineup with the
  same positions, turn, pitch, distance and FOV as the native fixture.
  The original fails to render one missing batch, `:NPC-HEAD-FOX`;
  for the comparison only, that single nil batch was omitted without
  changing the original source. The native version builds a continuous
  fox head. Palette/lighting differences are still visible.
- Native tests verify shared geometry/materials, independently animated
  combat poses, owl suspension, emissive lanterns and a real GL lineup.

### 0.69 Leaf source illustration and atmosphere
- Implemented `LeafAtmosphere`, exact reference band lighting, ACES display
  mapping, color restoration wash, and three-sample integrated fog.
  The C world maps the original lunar/rural day, region, weather and
  seasonal equations into the engine's separate color channels.
- Native GLES2 source profile uses a bounded 2.0 scene-linear RGB range
  in the existing normalized RGBA8 target, performs one source-grade
  resolve, and preserves UI colors. Legacy path remains available,
  including mobile. Mapped/metallic materials retain their separate paths.
- The real GL oracle matched expected CPU RGB (184,196.5,141.2)
  against rendered (184,197,140); ungraded UI was checked independently.
- Matched Lisp/C lineup comparison used the original archive, with only
  the known missing Kon head batch omitted in the Lisp reference.
  Mean absolute RGB error (0–255 component values) across the top sky
  rectangle (x=0..1279,y=0..99) improved from 29.74 in v0.68 to 2.15;
  the bottom floor rectangle (x=0..1279,y=550..699) improved from 20.25
  to 2.18 after matching atmosphere and authored floor pigment.
  This is a specific render comparison, not a claim of pixel-identical
  model or gameplay parity.
- Source Dojo floor's stone paving and broad radial rings now use native
  brush patterns and retained pigments; the exterior remains colorless.

### 0.70 Moon Dojo rules and interface

- Ported the source duel's five default pages (Strike, Kindle, Snare,
  Shatter, Mirror) to the native arcane syntax. Stock page costs are
  5/3/3/4/3 actual Ink; native power scaling and elemental interactions
  remain in place. The new piercing clause and nearest-stunned selector
  are editable through the native workbench.
- Unlike normal arena trials the Dojo starts with 8 Ink and no supplies,
  carries existing prepared slots including Loom pages, and restores
  hearts/Ink and clears temporary wards at each round. Match time includes
  count-ins and scaled KO time; successful casts and damage taken are
  tracked separately. Save v27 accepts compatible v26 saves.
- Native HUD displays six heart segments and eight Ink segments, split
  round markers, waiting/rival state, real stock costs and availability,
  count-in/KO banners, and a results card. Records aggregate wins,
  losses, fastest win and flawless across difficulties. Native game tests
  cover paid spell combinations, book inheritance, slow motion, and reset.
- Remaining scope: exact source combat numerics, all arena variants and
  alternative HUDs, source model pose parity and native platform validation.

### 0.71 Moon Arena / Ink Siege

- Source arena-trials.lisp initializes 10 hearts (100 native HP), 12
  actual Ink and two supplies. The intermission adds 30 HP and 5 Ink,
  clears spent fields, projectiles and wards, and advances the wave at the
  next bell. Supplies refill fully in the isolated unearned trial rules;
  adventure balance is unchanged.
- Prepared slots and grimoire pages now use actual editable loadout
  programs. Weave Architect's three field programs use the native Loom
  language; its two self/finishing clauses remain Mandala. The other
  presets use their source spell roles in native ASL, with actual dry
  four-target Chain, area Flare, and independent eight-second arena Mark.
- All 50 alternative preset strings compile; all 25 selected starting
  pages are executed against live test worlds and their actual paid cost
  agrees with the HUD. Native raw HP damage math remains scaled; spell
  visual and simulation parity is ongoing.
- Source-style wave progress, timed rush meter, countdown, recovery banner,
  supplies, score and personal-best result card. Ready/intermission
  input locks allow pause without moving or casting. Save format unchanged.

### 0.72 Starter Ink creature rigs

- Replaced the simplified sphere-and-straight-tube approximations with
  translations of the four named source model DSLs in ink_foes.inc.
  Cloth torso, beast body, paw, fist and hoof use the generated sculpt
  catalogue. Original horn/claw/egg/drop/ear/blade unit keys use a new
  persistent Leaf triangle cache, with local joint transformations and
  source-authored pigment retention.
- Imp hand claws and paw contacts, Shellback's independently hinged
  halves and six tripod legs, Spitter's nested stalk and feather vanes,
  Dash's four contact legs, curved horn, articulated tail and charge
  streaks share the current real combat pose clock. Parent-scale and
  normal transforms use the existing native rig math.
- Native arena HUD shows original small-foe health units (native HP
  divided by four); the combat simulation keeps its native HP units.
- Source model-space artistic colors and geometry are closer, but
  exact mesh, pose, framing, performance, and game-wide visual parity
  remain continuing work. Save layout unchanged.
- In the low-end game profile, the starter rigs select their cached lite
  sculpts before spending the outline budget. The high-quality lineup
  retains the full meshes; no geometry is generated again per actor.

### 0.73 Punctuation foes and Kakko

- Replaced the earlier margin silhouettes with the source models from
  margin-creatures.lisp and creatures.lisp, including Comma's curling
  tail, Tilde's seven connected wave joints, the Dagger's paired pyramid
  blades, the Ampersand's two gold loops/raised summoning arms, and the
  rotating eight-point Asterisk with stationary eye. Unit primitives
  reuse the Leaf triangle cache introduced in v0.72.
- The Serpent head has the authored skull, muzzle, hinged lower jaw,
  three curved horns, fangs, forehead opening mark and seal ring.
  The world-anchored nine-segment neck ends at the animated skull root,
  including during the bite/gape; rounded joint overlap prevents seams.
  The body uses the source mound and crest, rings and matching closing
  glyph. Open/closing glyphs have separate tapered parabolic stroke
  meshes, not a torus or closed ring.
- Native original-scale display and pigment retention extend to the
  margin species. The Comma selects its lightweight sculpt if needed
  for the render budget. Save layout unchanged. Full source combat,
  terrain, and mesh parity remain ongoing.
- Rendered the actual original Lisp five-foe lineup and separate Kakko
  lineup at matching camera settings. To render the two glyphs in the
  standalone original lineup, the original model's own two mesh factory
  results were added to the temporary reference catalogue, as the
  original creatures mod does in gameplay. No source files modified.
  The C gameplay run used real AI, ward/strike inputs and a fixed
  mixed-foe trial fixture, not a scripted animation.

### 0.74 Source combat phase parity

- Original combat.lisp / margins.lisp movement profiles now supply
  reach, tracking fraction, warning, committed strike, recovery and
  actual lunge speed. The shared per-slot strike state (originally the
  rivals' runtime) drives simulation and animation; a negative strike
  timer has a real duration, not a guessed animation tail.
- Imp/Comma/Tilde use swept single contacts on 12/12/10m/s lunges;
  Dash/Dagger use 17/21m/s committed charges, with actual obstacle,
  terrain and ring collisions and the source 2.4s crash stun.
  Shellback drops guard on the strike, slams at 46% of .25s; the
  Parenthesis bites or spits at 40% of .3s. Warning lanes show the
  real committed travel length and radius. Spitter tracks during the
  first 65% of its warning and uses 9.5m/s, 3.5s ink blobs.
- Source-specific aim lock and contact advance on the simulation clock;
  negative strike timers reserve squad attack slots and avoid a second
  integration by the native physics step. Keep existing native scaled
  damage and adaptive tactical scheduling rather than claiming exact
  source numerical balance. No save layout change; the shared state is
  already serialized.

### 0.75 — source combat shell artwork
The Leaf translucent shell pass now uses per-vertex UV feathering, procedural
flow, melt and rim parameters in packed material channels. Native beast danger
lanes and disks expand with actual wind-up progress and follow terrain; the
contact beat emits an independent dissipating impact shell. Spitter ink blobs
are separate from generic elemental projectiles, with dark cores, two orbiting
violet motes, the source collision radius, and impact feedback. Neutral moon
shots have a blue core, spinning gold ring and blue trail. This is a focused
combat-effect parity pass, not complete visual or combat equivalence.

### 0.76 — persistent source status art
Leaf now generates faceted shell gems and six-fold tapered snow sigils. Active
ward and mirror spells display their original five gold and four silver
orbiting charms simultaneously, with separate rings and exact expiry. Enemy
marks use source height metrics, and do not generate a false wet aura. Wetness,
frost, and fire visuals now read their real status clocks; anchored flame
volumes, four falling droplets, ice crystals and a snow rune replace duplicate
generic status overlays. Translucent pigment and additive shell draws remain
separate; nearby status actors and particles are capped on low-end hardware.
The original runtime confirmed nine simultaneous charms and two rings. Native
casts tested all six statuses, including wet-to-frozen-to-shattered-to-burning.

### 0.77 — status and defense mechanics
The Lisp runtime was exercised directly: an ordinary shield blocks a blow,
a marked foe takes two extra source hearts, and fire ticks once per second
for one heart without the mark bonus. At the native creature-health scale,
this is +8 on a discrete strike and 4 on a fire beat. Continuous fields no
longer apply a full mark bonus each simulation frame. Fire refresh keeps its
tick cadence, and mark, root, wetness, and burn clocks are independent.
Story Ward/Mirror are single-hit protection; isolated trial protection
retains the original six/eight-second windows. Reflection affects only foes
near the actual blow, including multiple nearby foes; it no longer chooses
an arbitrary remote enemy. Claw and projectile contacts report blocked
shields, and burn/ward/mirror have new readable feedback. Save format 28
appends status clocks and reconstructs them for legacy saves.

### 0.78 — earned Glyphcraft and brush economy
The original Lisp rank table was queried at runtime and copied into one
native API: brush capacity 4–8, paid glyph limits 1/2/2/3/4, spell range,
damage and healing caps, windup, recovery, and combat regeneration. New
living-world saves start with four Ink, not thirty. Rank now advances from
restored shrines, found records, every three hostile defeats and trusted
villages using the source 3/8/17/30 score thresholds; optional main
pilgrimage uses the 3/7/13/22 stage thresholds. Promotion refills the brush
and teaches the rank's pages, preserving optional relic/mod capacity bonuses.
Story bolts obey the source brush range and scaled damage cap. Paid
direct attacks and mending use source Ink prices; natural and pure-Ink
field costs remain distinct. Combat Ink regeneration pauses for 1.5
simulation seconds after a paid glyph, then uses the rank's rate and
bounded gear bonus; exploration uses .40 per second, with the existing
lunar factor applied. Recovery and supply cooldowns persist in save version
29, free glyphs do not restart recovery, a blow interrupts a pending
cast, and Ink pots replenish 65 percent (minimum two Ink) with a 1.25-second
supply lock. Creative and curated trials keep their separate rules.
Native gameplay verified Lantern Court restoration, rank 1→2, capacity
4→5, complete Ink expenditure, 40 empty frames and supply lock-out.

### 0.79 — source Loom contact and force simulation
The original runtime verified the natural/arcane price of the same field
(2 versus 6), the beam's uniform 0.9 force profile, and the exact orbit
vector. Woven field volume tests now follow the local terrain underneath
the field, including terrain-following bolt, prop, resource and water
interactions. Player and ordinary foe momentum use the source bounded
horizontal impulse; woven updrafts apply their stronger vertical force to
props. Poised bosses resist ordinary force, while the separate atmospheric
vortex retains the existing tornado simulation. Stationary Ink fields
pulse after 0.45 seconds and then every 1.25 seconds; a moving field hits
each stable creature identity once. Source damage (one to three creature
hearts) uses the native 4:1 scale, without mark multiplication or shield
bypass. Material contacts use the same discrete beat: fire/steam damage,
water extinguishing, short icebound contact, and conductive consumption.
Terrain and civic destruction remain part of the playable simulation,
including richer natural intake and the dedicated atmosphere. Source
field creation price and original creation-rank launch limits are shared
between runtime and fixtures. Save v30 appends per-field contact clocks
and stable hit identities. Verified native natural jet, arcane orbit,
fire infusion and launched arcane field in live gameplay.

### 0.80 — source Loom shell and spell-volume shader
The original Lisp renderer was run with a fire annulus and natural beam.
The native engine now has a dedicated GLES2 spell-volume material: packed
local UV, phase, seed and element-family attributes drive the source
procedural pigment, rim, glint, fire and water formulas. Alpha blending
keeps fire orange rather than adding it to white; magic retains its own
color even in the unpainted landscape. The GPU reading in a zero-saturation
scene was RGB 223/159/85 for source fire. Woven fields now use source thin
feathered rings, rim-lit beam shells, single wind volumes and nine animated
motes or flame volumes. Fade-in and expiry use persistent simulation time;
save v31 appends field birth times. The portable Loom and preview threads
remain, while live lattices are less visually dominant and follow terrain.
Native gameplay separately exercised natural jet, arcane orbit, dyed fire,
beam, ring/updraft, water-to-steam combination and launched fields. The
source and C screenshots illustrate the changed material without implying
that the two distinct encounter layouts are identical.

### 0.81 — source physical elemental volumes
Leaf's material dispatcher routes its procedural volume catalogue to the
appropriate source shader family (fire, water, ice, charge, vapor), keeping
normal paint geometry in a separate stream. Legacy CPU preview and test paths
remain available. Direct projectiles now use separate source-shaped flame
bodies and hot cores, water bulbs and trailing droplets, a rolled solid ice
cluster, and independently rotating dual lightning volumes. Actual flight
orientation supports vertical launches. Elemental residue and persistent
creature status use the same colored material shader, including splash
crowns, frost, steam, puddles and burning. Vortex wind ribbons and fire tongues
are also material volumes; the funnel's existing brush geometry remains
separate. The original full vortex shader is still a future parity task.
No save-format or spell-cost changes are required.

### 0.82 — source atmospheric vortex material
Leaf now exposes a separate procedural weather-funnel primitive with periodic
angle/height UVs and two independently rotating alpha-over cloud instances.
The source GLES2 vortex shader evaluates advected billows, pigment density,
spiral bands, edge fade, view-dependent rim and family-specific coloration
per fragment; it replaces the former per-vertex pigment approximation in
live gameplay. The model uses the saved field birth clock for smooth growth
and expiry, natural 6.7m and arcane 7.8m silhouettes, surface-shaped wind
ribbons and source 12-flame / 8-droplet or ice/charge profiles (half at low
LOD). Dust, smoke and debris are accounted for separately, with glow only
for arcane/fire debris. No new save schema is needed, and the CPU fallback
remains for legacy tools/fixtures. Source runtime was rendered for three
variants and native Sandbox casts exercised natural formation, arcane fire,
water absorption and water/steam residues. The source atmospheric force,
drift and hit cadence remain a separate simulation parity task.

### 0.83 — source atmospheric simulation
The native atmospheric vortex now follows the original force vector:
tangential wind plus .55 inward inflow, zero force at the eye and outside
the radius, linearly decreasing strength, natural cap .65 versus arcane
1.0. The same force reaches the hero, ordinary creatures and movable
props without vertical launch. The field center drifts at .65 m/s and is
clamped to the native world bounds. The first contact occurs at .7s,
then every 1.5s in the inner 72% radius, with native 4/8 health units
for natural/arcane (source 1/2 hearts), normal shield rules and no force
or status damage to anchored bosses. Elemental shots enter the inner
cylinder through an analytic swept intersection; neutral projectiles
can pass through atmospheric wind. Ground patches are consumed on
contact, a neutral vortex can remove an existing finite prop dose or
one existing wet/burning status, and a pulse shares the remaining
dose with clean props without extending its expiry. Save v32 appends
the one-status-per-storm latch; v31 remains readable. Existing native
civilization/structure consequences are retained as a sandbox extension.
The Lisp oracle independently returned natural (-2.255,-4.1) and
arcane (-3.025,-5.5) vectors and passed four targeted storm tests.
Native arena gameplay confirmed 3.55m drift and 48 damage after
an actual fire infusion.

### 0.84 — original Moon Dojo floor and summoning presentation
The source four concentric stone discs are now an overlapping-free static
floor mesh with source pigments, terrain-following heights and correctly
sized stone border tiles. The four 10%-wide inlay bands use Leaf's new
independent source glow material (additive, view rim and fog attenuation)
rather than opaque yellow painted stone. Source trial hues are selected by
actual challenge type. The existing modular lantern posts, galleries and
gate sculptures now use their source palette and gallery dimensions.
Wave births use the same deterministic anchor as gameplay spawning: two
counter-rotating rune rings with 24 ticks and six diamonds each, a central
3D knot, feathered outer ring and rising spell particles fading over 1.2s
(1.4s for duel). Geometry and particles have low-tier budgets.
The camera resets to the original 0.40 rad for trials and 0.42 rad for
duels, preserving mouse orbit, cast framing, 0.85 base FOV and clamp at
14.45m. It tracks rivals specifically in duels, rather than shifting for
every ordinary arena foe. Exploration, photo and room cameras retain
their existing controls. Source runtime at 2.704s reported 3 living
wave-one imps, source eye offset 14.45m, pitch .40 and FOV .85.
The native graphics test confirmed distinct dark/light stone brightness
through additive inlays. Source arena UI typography, labels, and other
remaining visual differences are still separate parity work.

### 0.85 — source combat HUD and emergence timing
The default combat layout now follows the original source arena HUD
rather than sharing exploration/programmer styling. Source-size fixed
atlas type, uppercase trial and target names, paper combat cards,
heart and ink segments (capped at 16), source monochrome status text,
challenge timer, five distinct spell glyph silhouettes and hue-specific
ready/recover/low-ink/no-target/custom states are drawn from live native
data. The input legend keeps native bindings, including X rice, Ctrl
dodge, and G drum. The danger cue moves to the source right-hand
position, prioritizing wind-up progress, gaping, shield and recovery.
Overhead health gauges use source per-species height metrics, with
wet/ice timers, shield rims and sealing prompts. Source wave messages
use light folio toasts instead of dark overlays. Compact/programmer
layouts and their existing navigation remain intact.
Actual spawned wave actors have a stable seed-keyed birth clock and
source 0.9s emergence phase; they cannot initiate AI attacks during
that phase, while external forces still work. The clock also drives
the visual root deformation and lasts through save v33 (v32 readable).
The original four arena HUD tests passed; native tests cover actual
dock cast and menu hitboxes, source birth timing, and save restoration.
Comparisons still show residual differences in underlying creature
rendering and terrain/lighting; this is not a claim of full port parity.

### 0.86 — original creature ground-contact and birth pose

The original `grounded-entity-parts` calls `grounded-creature-parts` after
constructing every living foe/NPC pose. At world clock 2.704s the three
source imps have age 0.448s and emerge 0.497; the original raises the
entire connected geometry by 0.560m. The C implementation previously
sank the rig without this second pass, making all three invisible.
`actor_ground_pose` now measures lower-body vertex penetration against
the same collision-height callback and shifts the complete model range
by the maximum penetration plus 3mm. This does not change a creature's
physical root, limb lengths, hit registration or gameplay emergence
timer. Raised and airborne poses are not snapped down; dead foes retain
their disappearance animation. Wildlife retains its own contact IK.
The slope and emergence fixtures verify the shared shift and unchanged
model height. `arena-reference` runs a genuine no-input trial for
clock-aligned visual comparison, while `arena-parity` plays the battle.
The original support pass is confirmed by its two ground-contact tests.

### 0.87 — source arena companion and atlas particles

The source always renders Cho in `companion-batches`; the native arena
previously excluded her. `cho_arena_orbit` maps the original 2.4-scale
orbit into the arena's rotated coordinate frame. `model_cho_source`
uses the original insect sculpt, sphere, horn and hinged leaf meshes,
emissive silk, additive aura and eye-spots, retaining the 24-radian/s
wing flap and cast position. The existing cinematic/interior companion
is unchanged. No collision or combat changes.

Leaf's `leaf_particle_atlas` emits six packed vertices per font/star
billboard. The GLES2 scene renderer has a dedicated additive particle
material that uses the bundled original font atlas with precise cell
coverage and the original analytic four-point star shader. It shares
the existing texture unit and packed vertex channels. Source birth
sprays use 16 glyphs, 12 stars, the source hue/size/lifetime and original
dojo coordinate hash; the native arena rotates their offsets correctly.
The economical profile retains the full three-imp wave particle count
while bounding larger waves. GPU regression verifies that glyphs add
light while leaving empty parts of their billboards transparent.
The live 2.700s arena matches the source 2.704s screenshot substantially
more closely: Cho and the floating brackets, ampersands and stars appear.

### 0.88 — source imp geometry, outline budget and glow material

The economical ink imp used 75,618 expanded vertices, dominated by four
fused paw/fist sculpts. Leaf now generates a third, cached digit tier at
12 cells from the same smooth constructive geometry and clipping bounds
as the 20-cell and 36-cell assets. The compact sculpts are connected,
watertight and retain measured bounds. Detailed Workshop geometry remains
available. The three live imps now use 102,078 opaque vertices and 7,776
additive vertices in total instead of 226,854 opaque vertices, restoring
all three outlines without increasing the 170,000-vertex outline budget.

Imp feet use the original alternating gait and local paw rotation;
whole-rig support still corrects contact on the sampled terrain. Eyes,
mouth, and stunned stars now use the original separate additive material
with source intensities and pupil locations. The render-only tag is
extracted after grounding so the facial geometry follows the same pose.
Arena notification paper cards size to the actual fixed-width storybook
font and include left/right padding, fixing the clipped wave text.

Verified actual clock-aligned three-imp frames at 2.700 and 3.400s against
the source's 2.704 and 3.408s, respectively. All three ink silhouettes
are present. The live arena route, original creature-model and imp
combat tests, and native render and topology fixtures verify the result.
Remaining source visual differences include camera/floor wash,
notification lifetime, and exact pursuit speed.

### 0.89 — source pursuit and wave/duel notification timing

Rebuilt the checkout from the delivered 0.88 archive and the supplied
clean Lisp source after the disposable development workspace was reset.
The source Lisp simulation was executed directly at 30 Hz; its three
imps remain in emergence through 3.1667s, enter chase at 3.2000s and
first advance at 3.2333s. At 3.4000s each has walked .9600m. The old
native simulation started a tick early, then accelerated through drag
and diverted distant foes waiting for an attack reservation (only
.5199m walked at 3.4000s).

Native source-spawned imps now transition on their own tick, use the
authored 4.8m/s walking motor, and pursue directly until near attack
range. The last commanded walking velocity is stored separately from
residual rigid-body momentum. Spell impulses and vertical gravity
remain integrated by the physics solver; timed physical overrides
retain the ordinary force-based locomotion. The actual path measures
gait distance. At the same 30 Hz sample the native and original three
positions agree to four decimal places and walk distance agrees to
.0001m. Tests also preserve an independent knockback and motor state
over a save round trip (save v34, reads v33 and earlier).

Wave notices last the source 1.2 seconds with the same ease-in/out,
capitalization and punctuation; the paper card fades as a single UI
group. Wave-clear notices last two seconds. The duel count-in now
plays the rival's birth runes at actual emergence age, including the
Gama/Kon/Daruma hues, and preserves the 2.6-second taunt across FIGHT.
Source preparation does not add a duplicate generic particle burst.

### 0.90 — frame-matched source imp attack and recovery

Executed the original Lisp simulation at 30 Hz and isolated the first
naturally born arena imp at frame 68, with the same native input.
The old C creature flanked before it was within attack range, carried
fractional time through state boundaries, used seven native HP per
imp strike, and invented knockback for a centered impact.

Source-born imps now use an absolute phase clock for strict windup,
committed strike and natural recovery boundaries; attack reservations
only steer a waiting imp once actually within reach. The strike travels
the full simulation step until the source phase changes and checks
the actual swept path, with one contact. Ordinary explicit drum/frost/
snare interruptions retain their own durations instead of being
overwritten by natural recovery. The continuously integrated adventure/
mod foe path remains available.

Incoming imp damage maps the source one heart to ten native HP
(normal difficulty), including source rounding by difficulty; the
source flinch applies a 9m/s directional impulse with no artificial
centered-hit shove, followed by source hurt/idle damping and queued
hit-stop. Physical overrides keep the previous physics behavior.
The native save format v35 stores phase clocks and pending hit-stop,
with v34 and earlier compatibility and reconstructed older phase clocks.

The independent 187-frame fixture matches both actual hit frames
(174 and 229), player health on every frame, and final recovery.
Maximum measured position deviation is 0.2mm for the imp and 0.1mm
for the player (four-decimal output precision). Source C test also
verifies explicit stun extension and phase save roundtrip. The
`imp-reference` native app scenario reproduces both contacts using real
game updates and graphics. Normal Ink Siege remains a separate actual
gameplay route.

### 0.91 — source player controller and independent momentum

Measured the real Lisp player with the same 125 scripted input frames at
30 Hz: walk, release, sprint, backward roll, idle, jump and aerial walk.
The original's exponential target controller is now part of Leaf as
`BodyDrive`, shared by PC gameplay. Walking/running use source 7/11.5m/s,
Serpent applies its source 1.12/1.10 speed multipliers, and the motor uses
19/26 (move/brake), 7 (air), 38 (roll), 10 (claw) and 8 (hurt) response
rates. Source 8.5m/s takeoff and 26m/s² character gravity are independent
of generic rigid-body gravity. Jump buffering and coyote time use source
0.14s and 0.10s windows. Roll uses its actual speed envelope and damping,
not an instant velocity reset. Native stamina remains the PC constraint.

External impulses accumulate separately from the commanded velocity.
Their momentum decays with the source 3.8 rate and an integrated average
velocity, while mass, friction, gravity and traction overrides continue
to affect the body. Collision/rail/teleport changes invalidate unrealized
drive; a hit and claw reset the drive from their committed velocity.
The existing room, ruin, water, rail and creative-flight paths remain.
Save v36 appends the drive runtime and loads the v35 prefix; finite
compatible momentum is restored while loaded combat actions remain
canceled as before.

All 125 measured flat-arena positions match the original with maximum
deviation 0.1mm (four-decimal coordinate precision), and all action states
match, including roll and jump. Maximum measured velocity deviation is
0.4mm/s. The independent native fixture also exercises impulse retention,
timed gravity and save roundtrip; the prior source imp contact fixture
still matches. Real SDL trail and Ink Siege playtests exercise the shared
controller. Full different terrain, camera aim, cast/glide and other
action parity remain to be checked.

## 0.92 — original action buffer, combo and combat movement

The input controller now accepts one pending dodge, drum, claw, or jump
in the original priority order. The new input supersedes older intent,
with a 220ms lifetime (140ms for jumping), measured on simulation time,
including through hit-stop. A claw starts before physics, moves at the
original lunge speed, and can be canceled after its actual impact and
halfway point. A roll-canceled claw does not extend the combo window;
the next claw is the first one again. An action pressed near the end of
a roll or claw is executed on the first valid step, not discarded.
The drum is also dispatched through the game controller before movement
and strikes once at 62% of its 0.95s animation (3.2s cooldown).
Input facing is independent of camera yaw: an unsteered claw seeks a
nearby foe within 7m, a directed claw only assists inside the 5m forward
cone, and free body facing turns toward actual travel. The PC stamina
and creative-mode extensions are retained. Save v37 accepts v36 and
older state; queued combat input is deliberately cleared when loading.

A deterministic isolated 125-frame action fixture with the same original
Lisp and C input at 30Hz matched every action, grounded flag and combo
number. Maximum sampled position deviation was 0.1mm, velocity 0.4mm/s.
The fixture includes claw → buffered roll → buffered claw → combo → 
buffered drum → jump; tests/motion_runtime_test.c exercises the native
timing and regression after hit-stop. The raw source/native measurements
are in tests/fixtures/player-actions-v92.txt. This is a player-controller
comparison, not a claim that all enemy classes, combat damage, world
systems, visuals or every mode now exactly match.

## 0.93 — founding and established civic economy

The civic yield calculation is now a small, pure C function translating the
original Lisp profiles, ceiling(population/6) demand, seasonal weather,
tool scarcity, workforce, founding subsistence and established specialization.
Hunger rises by missing meals, falls by three when fed, and the original
12-point famine and 24-point mortality thresholds are shared by the ledger,
roads, history and military. The isolated original civic-tick oracle
(secondary systems and trade disabled) matched 336 measured scalar results
over 42 cases: six towns across seven independent production turns, including
destroyed fields, winter with no tools, famine, deaths and established sectors.
See tests/fixtures/civic-yield-v93.txt and tests/economy_test.c.

New settlements have the original 4–6 founders, 18 food, 5 tools, two actual
homes and a first farm only in the three farming villages. Planned farm
capacity is precisely 2 Petalbrook, 4 Lotus Landing, 6 Goldgrain; the other
cultures depend on supply. Founding lots now require population demand,
wood, stone and tools rather than a generic timed list. The native hall is
still a founding granary marker so losing it triggers the previous ruin
mechanic. Native residents, roads, construction, limited physical resource
patches, actual caravans and refugee routes remain integrated; their
additional delays and costs mean the entire long-run world is not identical.

To keep interdependence meaningful as settlements grow, the native
simulation transitions to the original specialized established-town rule
at 18 citizens. This is an intentional integration choice, not a Lisp
founding-mode rule. The transition is irreversible and saved in v38
(backward-reading v37); mature food reserve is two periods, founding reserve
three periods plus five. The native control-vs-destroyed-hall scenario
retains actual cargo conservation and refugee resettlement rather than
instant arrival. Growth is limited to four beds per real home. Original
Lisp Goldgrain grew 5 -> 22 in 35 turns; native growth is near that rate
but construction and research details still differ.

## 0.94 — individual families, casualties and living refugees

Replaced the artificial 18-resident-per-town cap and one-person-per-turn
reconciliation with the original individual census logic while native actor
capacity permits. A founding resident, a later settler and a newborn have
different age and savings profiles; each sixth growth turn specifically
requests a birth. The resident keeps a stable name key and an individual
seed/id independent of the destination town or roster role. Children
receive their own identity and parent links, household allocation still
requires four real beds per finished house, and needs derive from the
original food shortage rather than residual hunger alone.

Famine and other ledger casualties now retire actual actors, retaining a
bounded 512-entry memorial with the person's ID, seed, parents, age stage,
name key and day. Refugees preserve their original actor and family in a
reserved slot that cannot be recycled by enemies or wildlife; the journey
shows the original model, species, appearance, and age. At arrival the same
person becomes a resident in the new town, with their relationships and
family intact. Waiting refugees and journey assignments survive save/load.
Native trips retain real movement, food, shelter and reroutes rather than
the source's immediate transfer. Save v39 appends the refugee reservations
and memorials; the stable name key fits the old Creature padding, older
v38 and prior saves remain readable.

The isolated original life-sync-population fixture matched 30 census
values across five ledger stages (founding, two settlers, birth, disaster
and resettlement). Native tests check parent links, actual casualty
identity, save mid-route, no slot reuse, stable name/seed/ID/relationship
on arrival, and assignment to a real home. The 35-turn six-town growth
fixture has one actor per resident at the tested scale. The native fixed
320-actor pool still reserves space for wildlife and combat; larger
populations may remain aggregate until the separate persistent/offscreen
roster is implemented. Full geography, art and long-run source simulation
parity remain incomplete.

## 0.95 — persistent full-scale population with a bounded actor pool

A separate dormant citizen tier carries up to 768 resident identities
without increasing MAX_CREATURES (320). Each cold record is 268 bytes
including its life data and social memory, name, appearance, occupation,
position, health, household, relationship and journey. It does not enter
the frame-by-frame collider, rendering or actor simulation loops. The
existing six-town economic cycle counts active and dormant workers exactly
once and updates needs, age and work assignments at the ordinary 20-second
civic interval. Housing counts both representations against four beds per
real home. New cold residents have unique identities and can retain family
links across both populations.

When the player approaches, one dormant resident can materialize per
half-second, preserving their identity and social state. If the active
budget is full, the system swaps with a distant, unprotected resident
instead of allocating a new actor slot. Existing named craft roles,
interacted-with or quest-relevant residents, active builders and inventors
are protected from demotion. Each resident exists in only one tier. Cold
casualties enter the same permanent memorial ring; a cold refugee is
assigned to the same physical journey and preserves their identity on
arrival, whether active or dormant. The renderer can show their correct
silhouette and age without allocating a live actor for each traveler.
Save v40 extends v39 with the dormant tier; older migrations remain
accepted.

The original Lisp source fixture set all six villages to 96 people.
Native C matched all six individual counts and workforce factors, then
the 94-person / one death / one refugee result after the same loss in
Ironvale: 15 measured values. The native stress fixture had 162 active
citizens and 414 dormant citizens, with wildlife in the same 320-slot
actor pool. It verified a resident streaming near the hero without
changing identity, stable cold refugee and casualty IDs, preserved names
and relationships, save/load, and ongoing hunger. The full game has not
yet reached complete source parity: dormant movement and distant
institution behavior use lower-frequency models rather than the source's
full world entity path simulation, and the 768-row cold tier is bounded.

## 0.96 — original canonical terrain

Seed 00000000 (the default seed in the desktop menus) now runs the
original source geography procedurally in C. Its 123 ordered site
influences, 17 regions (including the bundled Salt Flats), 39 route
points, full pass openings, continental masks, drainage carvings, and
foundation overrides are native constant data and C functions, not a
baked image, a precomputed heightmap or an embedded Lisp runtime. The
previous seeded algorithm remains available for nonzero world seeds.

The original five-metre reference lattice has 721 x 721 floats (~2 MiB)
on the Terrain state. The coarse 10m nodes are sampled from it. Collision
and the close terrain mesh use the same two triangle planes; visual
sampling can be read separately from raised civic roads and paved ruin
floors. Near or resident-pinned tiles use the original 5m geometry,
opening and shrine pigment mesh detail is retained, and distant tiles
keep the coarse LOD to avoid quadrupling the graphics budget. Source
height data and existing procedural seeded variation remain separate.
The terrain mesh close support test checks actual triangle interiors.

Compared 4,000 original Lisp terrain-visual-height samples spanning
the continents and central valley. Previous C stock height sampler
mean absolute deviation 0.491m, maximum 8.371m; C 0.96 canonical visual
sampler mean 0.000005m, maximum 0.000232m. The source test measurements
are compiled only in tests/fixtures/terrain_reference_v96.h.
The source Quotation Wood ponds, ruin slab heights, and the original
sea/canyon locations are preserved. The native founding-road mechanics
remain separate, and the physical floor can be above the visual sample.
Nonzero seeds keep the earlier native terrain generator and distinct
seed sharing. Distant LOD silhouettes, exact road layouts, custom
mod-region generators, detailed vegetation/architecture, and the full
rendered appearance still differ from the original in some places.

## 0.97 — original illustrated landscape and opening road geometry

The PC authored-terrain pass now evaluates the source terrain shader in
linear light: four seasonal pigments, fine normal relief, irregular ink
marks, blight, restoration edge, worn clay/courtyard masks, and fog.
The low tier uses its cheaper analytic gradient and two noise octaves.
The existing generic material path remains for non-terrain geometry.

The canonical seed's four paint channels use the original five-metre
triangle interpolation. 1,575 samples extracted from the unmodified
Lisp mesh match within 0.0000015 per channel before vertex quantization.
The historic pilgrimage trail is included in the worn-earth mask. The
opening's original 24 shallow crowned walk strips now have their own
procedural earth material and physical support up to 12 cm, protected
courts and damped shoulders. These are existing paths of the authored
Hollow, not new roads in the growing villages. Noncanonical seeds keep
their previous world geometry.

The original Lisp runtime was run with its own EGL renderer and compared
against the native opening camera in a real PC frame. The matching path
silhouette is now actual geometry rather than bright terrain paint.
Distant flora, exact lighting/postprocessing, creature assets and the
complete HUD still have differences. This is not full visual parity.

## 0.98 — original procedural vegetation anchors and shared ecology collision

The canonical seed now uses a native habitat generator rather than the
previous random 8m scenery grid. The 71 source regional/wild passes keep
their exact RNG state, attempted counts, biome ownership, height and
slope limits, noise density, site/road/rail clearance and shared 5m
occupancy. The procedural input table is only the original roster and
authored path samples. The world does not load a baked plant list.

All 4,488 ordered accepted original source anchors match, with 991 solid
anchors and every accepted-index key/species preserved. Horizontal error
is below 0.2 mm and height error below 0.68 mm. Native tree, rock, grass,
reed, crystal, cactus and mushroom meshes are generated in C. Tree roots,
sizes and yaw follow the original keys; near geometry uses the more
detailed sculpts, distant silhouettes keep a lower tessellation budget,
and grass density is restricted to the near camera. All 28 original
authored opening grove colliders are preserved. The same occupancy hash
is used by collision, wildlife and projectile queries, and land scars
remove destroyed plants. Nonzero seeds retain the previous generator.
Settled ground decoration, exact source foliage mesh profiles, light
and postprocessing still differ in some cases.

## 0.99 — source lighting, sky, and collectible glow

The freshly uploaded original Lisp ZIP is identical byte-for-byte to
the reference used for the terrain and flora milestones. The source
atmosphere order now matches across all 17 regions (including bundled
Salt Flats), both static lunar and living day/night modes, five
weather/season points per mode: 170 source scenarios, all 24 tested
atmospheric components within 0.0000001. The original static lunar
opening retains its violet sky with blighted soil; the original living
sandbox instead starts colorful with its day/night weather cycle.
The optional pilgrimage still restores pigments, while creative color
switching operates through terrain zones without desaturating the UI or
unrelated magic. The stock visual regression route is separate from
actual living gameplay, just as in the Lisp source.

Lore fragments now have the source rotating scroll, two capsule caps,
0.65m additive gold sphere, floor ring and 5m local point light. Taking
a fragment removes its physical model, glow and light together. The
opening static lamplight positions and source intensity are matched,
while native mutable lanterns retain programmable radiance. Low tier
retains the two-light and bounded shadow budget without artificial fog.
The source post shader and decorative entity geometry still differ in
places; numerical atmosphere parity does not imply pixel-identical art.

## 0.100 — source living-world interface and quick casting

The real living adventure and creative laboratory now show the source's
five prepared spell cells even when the character is healthy, including
the named starter pages and locked rank labels. The stock unbalanced
classic reference hides the empty strip. The map displays the source
world-time day and HH:MM, range, and "No goal"; a goal is present only
when an optional pilgrimage is active. Cho's living-world help offers
unstructured exploration. The health card displays source life units
(8 initially, +1 per rank), while the existing native normalized HP
combat representation is preserved; this is presentation parity, not
a new damage rebalance.

Native playable world controls now match the source: E opens the spell
editor, Enter interacts, F1–F5 recall pages, digits 1–5 cast bound pages
directly, Q eats rice, Z drinks ink, C dodges, V drums, B changes the
map range, F9 opens help, and G/R/T prepare the travel spells. Ctrl+Q
continues to cast a written draft (also from its editor), X is a rice
alias, Ctrl dodge and U drum still work, and Ctrl+F5/F9 save/load.
Creative's own F3 debug is retained. Recorded diagnostic scripts using
old key bindings are explicitly marked; the source-hud route uses
actual default player inputs. The direct text editor and both native
spell DSLs are retained, so Space remains text while typing.

The optional pilgrimage's Bloom/Mend prepared-slot lessons are now
taught at rank two, rather than the living world's rank three.
The source-state helpers are renderer-independent in hud_state.c.


## v0.101 — Named folk and source geometry
- Leaf exposes rounded joint-centre limb placement using the original
  nearest catalogue family and aspect, inverse-scale normals and cached
  meshes. Seven matrices from the unchanged Lisp implementation verify
  spout, tail, trunk and reversed radius order.
- Bunbuku uses the source's kettle, cream belly, flat torus handle, domed
  lid, drop knob, connected spout, dark paw and face anatomy. An open lid
  reveals the source tapered closing-parenthesis glyph shape.
- Ume's parent-child trunk, face, independent asymmetrical branches, pink
  crown and drifting almond petals are now derived from the actual
  source recipe. Both named opening NPCs have their source scale and yaw.
- Art remains procedural native C; exact renderer, minor shader sway, all
  other creature appearances and Windows runtime remain open.


## v0.102 — Poko sculpt, scroll and opening details
- Native source-tail selection and skinned morph bake: 72 source samples,
  seven consistent closed meshes, maximum bound error 0.002922 m.
- Scroll roller and attached bands use original sizes and source parent
  rotations; tail and body remain connected to live pose and IK.
- Witness bell uses the source egg, torus lip, column and flat ground seal.
  The pure-metal branch removes yellow diffuse, with source GGX,
  ambient/sun and a bounded environment reflection. A GPU swatch test
  confirms the source metal response; original full sky reflection differs.
- Source sprout uses two joint limbs, separate almond leaves and drop bud
  plus four petals driven by real bloom state.


## v0.103 — Interactive world placement and tree restoration
- Canonical source shrine/object roster verified against the actual Lisp
  living-world-start: 65 shrine entities, 22 withered trees, 18 movable
  bodies with source placement search offsets and orientation. The
  independent source fixture has 105 anchors. X/Z match under 1 mm; max
  3D error is 0.112244 m for two differing terrain heights.
- The original eight entrance lamps are scenery and cannot satisfy a
  spellable lantern query. Optional bundled mod content restores six
  Meadow lamp/sprout anchors and the salt-flat tree.
- Withered trees are real independent targets, with a source joint chain,
  source bloom crowns and local pigment recovery. ASL supports
  `growth of nearest-tree becomes 1` and `all-trees`, distinct from sprouts.
- Moon pools render at water level, and shrine stones have the original
  rounded carved/moss silhouette rather than generic loose-body geometry.
  Shrine wisps remain anchored and neutral until calmed, separately from
  combat wisps. Full mod shrine mechanics, exact terrain sampling and
  original material/sway implementation remain open.


## v0.104 — Source Moth Meadow and mod shrine goals
- ModC 6 supports `goal = sanctuary <region>;`, `requires-shrine = moon-pool;`
  and encounter `requires-quest = <quest>;`, with referenced IDs validated.
  The sanctuary searches the mod's declared subjects in the region rather
  than every unrelated nearby plant.
- Original Moth Meadow uses three lanterns, three sprouts, two separate
  moth spirits at (-61,-6), (-51,-4), and the original Moon Pool requirement.
  ASL `hum nearest-lantern` or `hum all-lanterns` lights the lamps and wakes
  actual sprouts within 6 paces. `lure nearest-moth` / `lure all-moths`
  settles eligible moths. Region discovery alone cannot unlock the Wisp
  Ring. Tested both waves, completion and saved progress.
- Native source sculpted moth wings and changing glow; distinct source
  peaceful wisp and mod combat ghost-flame art. Canonical static opening
  lanterns regain their proper outline without being magic targets.
