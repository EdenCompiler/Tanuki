# Native C PC 0.18 validation
 
## 0.18 game-scene model verification
- 39 native regression executables including 24 original game sculpt
  recipes and two hierarchical assemblies at both quality tiers.
  Individual closed models checked for watertightness and area,
  and assemblies checked for valid component geometry.
- Native Atelier pose callback, transformed child hierarchy, hidden
  parts, nested models and continuous anatomical limbs tested.
- Four actual SDL/GLES graphics/UI suites; actual Workshop and village
  gameplay route; Windows x64 cross-build (not executed).

 
## 0.17 sculpt & unit catalogue verification
- 38 native regression executables including all 93 original unit keys;
  90 closed solids satisfy manifold/watertight/positive-volume checks,
  and disc/ring/quad are intentionally planar. UV seams, subdivision,
  displacement, normals, limb choice and lazy cache covered.
- Four actual SDL/GLES graphics/UI suites including UV and triplanar
  albedo/ORM and normal-relief pixel tests.
- Real Workshop unit-gallery route and painted valley gameplay capture.
  Windows x64 cross-compiled but not executed. No mobile build.

 
## 0.16 indexed modelling verification
- 37 native regression executables, 36 individual fixtures plus the core
  assertions. All 10 Model Forge samples are watertight with positive volume
  and no degenerate, duplicate, inconsistent or nonmanifold faces/edges.
- Indexed fixture verifies explicit seams, analytic grid dimensions,
  unit tangent frames, contour offsets and rejection of collapse, concave
  bevel caps and sweeps, reflected winding, merge, cache reuse, OBJ and map
  variation.
- Four real SDL/GLES graphical UI fixtures passed; render smoke now compares
  actual GPU indexed model red/blue map pixels for both quality profiles,
  and verifies ORM darkening and tangent-space normal relief in normal quality.
- Linux native runtime and Windows x64 cross-build; Windows not executed here.
 


v0.12 was compared against the original World History r2 runtime, not just bundled
screenshots. The original remains intact. SBCL/CFFI executed separately from
the C deliverable; all 16 targeted original motion/magic-art tests and the
original shader smoke passed. Historical aggregate tests have preexisting
failures (engine 154/155, game 846/865); see [reference validation](LISP-REFERENCE-VALIDATION.md).

- Linux C11: 36 native regression executables, including 68,336 core
  assertions. Four actual SDL/GLES UI/graphics fixtures passed.
- Seven added native modelling regressions: solid graph, foundry,
  organic lofts, procedural painting/weld operations, forge, architecture
  grammar and the actual eight example models. All example meshes are
  watertight, consistently wound, free of degenerate triangles, and have
  positive volume. The exporter writes the same assets without graphics.
- Culture geometry fixture: all 84 role/culture variations, distinctive
  paper and jade window material, tall factory chimneys and existing
  interior/terrain support constraints.
- Heritage worker regression: four stable jobs, rotated work destination,
  schedule/stop attendance, market production and renewal; 240-frame
  actual native heritage input route observed working station and ledger.
- Original wildlife bounded memories, local alarm, learning and group
  prey/parent behavior, plus v6 round-trip and v5 prefix import.
- Packed biome/path/court channel assertions and actual GPU autumn/spring
  sample verify seasonal pigment response with fixed terrain geometry.
- Four-paw terrain fixture exercised 110 locomotion ticks: 142 held
  world-space stance contacts, 280 swings and exact ground-mesh clearance.
  Actual native slope-motion input route records planted anchors and swings.
- Serpent original-style -.22z slope regression checks exact whole-pose
  lift, preserved normals, eight actual terrain samples, six motion modes.
- Fine/coarse terrain mesh fixture checks resident pins outside 35m,
  barycentric heights, and unchanged diagonal support. Both quality modes
  were exercised in the native village route.
- Additional packed optics GPU sample, weather-cloud coverage comparison,
  and surface preset/instancing tests passed; old effects and grading pass.
- Actual SDL gameplay input checks observe eight Poko motion events
  (rise, fall, land, each combo phase, drum, dodge) in 185 frames;
  the glide pose is verified in Workshop, not a live unlock route.
- Actual 240-frame spell-art route verifies natural runtime states:
  conjured vortex, fire vortex, water, and steam via Mandala casts.
- Native resident LOD: 72–75% fewer far-tier vertices, four biped
  species with preserved approximate extents, full detail when speaking.
  Low-profile village fixture: 258,122 triangles rather than 277,146
  in v0.11 at the same 110-frame endpoint (6.9% geometry reduction);
  wall-clock software-frame rates are not comparable under concurrent builds.
- Wildlife rig grounding/finite vertices, young/adult scales; human and
  animal residents and their differentiated occupation models.
- Workshop builds and measures all ten sample resident meshes.
- Terrain, new shoreline refinement, original shrine courts and collision
  agreement. Animated teal water on both graphics profiles.
- Conservative camera sphere clipping fixture and dense 330,000-vertex
  deferred renderer fixture. Frame storage remains bounded.
- Native gallery and gameplay captures, not mockups. Software rendering
  and fixed simulation playback are not retail hardware benchmarks.
- Windows x64 cross-compiled; not runtime tested on Windows. Android
  source remains untouched and is not distributed.

Full visual and gameplay equivalence with Lisp is not yet verified.
