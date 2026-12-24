# Native shader stages and articulated creature sculpts — v0.25

Leaf's bounded shader language now compiles three independent GLSL ES stages.
These use actual GPU shaders, not a CPU-only effect simulator.

```sh
./build/tanuki --compile-shader examples/shaders/grove-sway.leaf
./build/tanuki --effect-shader examples/shaders/moon-glow.leaf \
  --surface-shader examples/shaders/painted-surface.leaf \
  --vertex-shader examples/shaders/grove-sway.leaf
```

- `effect { ... }`: RGB and alpha in the additive particle/magic pass.
- `surface { ... }`: RGB, roughness, metalness and emission before the
  normal opaque lighting calculation. World position, normal, time and
  source material channels are available. Terrain packed biome masks,
  water, UI and additive effects are excluded from this stage.
- `vertex { ... }`: `offset = vec3(x,y,z)` from position, normal, time and
  authored weight. Offset is bounded to ±0.35 game units before applying
  weight. Only weighted vertices (e.g. foliage canopy, blossom petals)
  can move. The same displacement is applied in scene and shadow passes.
  Physics, collisions and gameplay positions do not move.

The compiler keeps each stage's inputs and outputs distinct, rejects
extraneous code, wrong-stage bindings, nested/operation-budget violations,
unknown identifiers and duplicate outputs, reports source row/column,
and handles nonfinite results before they reach color or position output.
The public C API `renderer_init_pipeline` accepts three source strings;
omitted sources use the original effect and identity material/vertex
stages. Older `renderer_init_effect` and effect sources still work.

The new native GPU regression draws an initially green object with a
user-authored red material and verifies that weighted vertices shift
approximately 21.5 screen pixels in both renderer profiles. The tests
also check wrong-stage input/output errors and shader source diagnostics.

## Creature models

The bestiary now consumes the actual cached original-style anatomy
sculpts rather than substituting ellipsoids for every part. The moth's
continuous ribbed wings and insect thorax, mantis thorax and joined
sickle limbs, Warden's cloth-shaped chest, sculpted fists/boots and
segmented shield, Sentinel's beast-shaped torso, blended wolf skull
and fused paws, and Redactor's open hand and gripping fist all follow
their existing articulated parent joints and combat pose clocks.
Selective luminous eyes and cores retain pigment. Metal grain is baked
once in local space and reused so texture marks do not crawl in motion.
Low and high detail versions share a pose; the Workshop uses high detail,
the game uses lightweight assets at distance or in the performance mode.
The Redactor's hand targets are clamped to physically reachable IK lengths.

The source reference was rendered in its actual Lisp model gallery with
a fully restored-color zone for comparison. Scene angle, lighting, timing
and geometry still differ; the revision improves parity but is not an
exact match of every creature.

```sh
make -j all test
SDL_VIDEODRIVER=offscreen make test-visual
```
