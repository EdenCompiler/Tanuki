# Leaf shader compiler and visual effects (v0.24)

Superseded in v0.25 by [the three-stage pipeline](LEAF-SHADER-PIPELINE.md), which adds surface and vertex stages.
Leaf is still native C. This new compiler is an initial **effect shader**
compiler, not a general C compiler or arbitrary GLSL replacement.

```sh
./build/tanuki --compile-shader examples/shaders/moon-glow.leaf
./build/tanuki --effect-shader examples/shaders/moon-glow.leaf
```

The first command validates and prints generated GLSL ES without opening
a window. The second loads and links it on the actual GPU for the additive
magic / VFX geometry pass. Without a flag, the game compiles its built-in
effect. Syntax errors include row and column. Invalid names, functions,
assignments, nesting, injected trailing code and oversized programs are
rejected before driver compilation. Drivers report GPU errors separately.

```
effect {
  let pulse = 0.76 + 0.12 * sin(time * 2.5 + flow * 4);
  let attenuation = exp(-distance * 0.007 * haze);
  rgb = vec3(red*pulse*attenuation, green*pulse*attenuation, blue*pulse*attenuation);
  alpha = opacity;
}
```

Inputs: `red green blue opacity time flow distance haze x y z`.
Operators: unary minus, +, -, *, /, parentheses. Functions: sin, cos, abs,
exp, sqrt, floor, fract, min, max, pow, mod, clamp, mix, smoothstep.
Local names are scoped to the effect, must be declared first, and cannot
shadow inputs. `rgb` must be a three-component vector. Alpha is optional.
The output is safely bounded. No loops, memory operations, includes or
arbitrary GLSL injection. Surface-material and vertex-shader stages are
not part of this first compiler.

## VFX graphs

`Leaf/vfx.h` exposes small fixed-capacity graphs with up to eight
`LeafVfxLayer` values. A layer contains a reusable local-coordinate
`LeafEmitter`, a start delay, finite or periodic duration, and alpha or
additive blending. `LeafVfxInstance` supplies origin, scale, deterministic
seed and intensity. `leaf_vfx_begin` sets camera, range, low-end sampling
and a shared particle budget. `leaf_vfx_paint` emits into two ordinary
Leaf meshes. It never changes physics, spells or save state.

The native game now emits layered glints, embers/drops/runes and smoke
from active spell projectiles and lit stone lanterns. The actual game
uses the custom generated GLSL for additive geometry, including Mandala
and Loom. Reduced flashes skips the extra graph effects. The established
spell particles and shaders remain intact.

## Modelling and color parity

The original Lisp warped skull pigment, oval ears, compact body proportions,
and leaf glow drive the revised Poko meshes. A denser expressive facial
mesh is used for close-ups; gameplay has its own lighter mesh. Stone lanterns
now use original proportions: broad stone foot, turned post, collar, cup,
sculpted lantern cap, jewel and an actual radiant flame. Sprouts have the
original jointed stem, alternating leaves, bloom and emissive petals.

Native vertices have a separate retained-pigment channel, independent of
surface optics. It is preserved by indexed welding and subdivision.
The sandbox adventure starts in gray/lavender with golden paths, colored
petals, sparks, Poko and pavilion accents. Solving actual shrines and rings
restores their local region; optional pilgrimage restoration remains intact.
Creative mode still controls its own color. The hero silhouette uses a
dedicated outline pass even on the performance profile, without outlining
every distant object twice. The underlying world scale and seed system are
unchanged. This advances visual parity but is not pixel-identical.

## Checks

```sh
make -j all test ui-parity-capture
SDL_VIDEODRIVER=offscreen make test-visual
SDL_VIDEODRIVER=offscreen ./build/tanuki --hidden --playtest \
  --scenario illustrated-valley --effect-shader examples/shaders/moon-glow.leaf \
  --frames 240 --record build/illustrated-route
```

The route verifies the colorless normal adventure, native player movement,
a real cast and a visible active player projectile. Windows is cross-built.
