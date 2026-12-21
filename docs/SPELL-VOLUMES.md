# Sculpted spell effects — Leaf 3D volume kit

This release changes the geometry and appearance of spell effects, not their
combat balance or the Element Weaving simulation. All models are generated
in Common Lisp, uploaded once, and instanced. There are no external assets.

## Engine API

Leaf exports two reusable geometry tools in `leaf/fxgeo.lisp`.

- `(fx-volume-loft key profile :segments 20 :levels 18)`: builds a real
  circumferential surface around Y. The profile takes angle fraction and
  height and supplies X/Z radii and X/Z center offsets. Taper both ends
  to zero to close the shape; asymmetry creates organic silhouettes.
- `(fx-volume-sweep key path radius :segments 10 :steps 18 :flatten 1.0)`:
  follows a 3D centerline, builds an orthonormal tangent frame and sweeps a
  tapered elliptical cross-section along it. This is an actual mesh, not a
  camera-facing line. Paths can be curved, twisted or branched by merging
  meshes. Normals, UV and triangle indices are generated at build time.

`fx-volume-meshes` supplies the shared models through the existing catalogue.
The shader `:spell-volume` uses the regular packed instance layout:
opacity, phase, seed, elemental family. It shades normals, animated pigment
and directional rims, uses depth testing and alpha-over blending, and culls
back faces. Existing additive highlights and particle passes remain available.
No extra framebuffer or simulation grid is needed. This is closed/tapered
surface geometry, not full raymarched volumetric fluids.

## Game integration

- Fire: bent, tapered, two-variant flame tongues with hot cores; animated
  independent sweeps on bursts, burning enemies, loose matter and wind.
- Water: curling, thick liquid crests, droplets and an irregular shallow
  puddle surface. Water darts are distinct from the fire and ice darts.
- Ice: multi-prism, faceted clusters with connected base positions; on
  freeze, fractures, surfaces and projectiles. The material state still
  changes real friction as before.
- Lightning: merged, spatially branching tube meshes alongside thin
  highlights, with three reusable variations instead of rods.
- Steam: lobed closed billowing volumes, reduced flat smoke.
- Healing: curled leaves in a spiral; ward and mirror: translucent faceted
  shield volume with old glyph accents.
- Moonbolt: sculpted comet; elemental projectile model selects its physical
  material and follows the actual shot transform.
- Tornadoes: retain the shader-driven funnel, add continuous swept 3D spiral
  bands and material-specific traveling flame tongues, droplets, ice or arcs.
- Ground and matter: material surfaces and carried doses use the same mesh
  library instead of recolored rings and eggs.

The viewport's particle budget still applies; geometry is bounded per
effect. Native mesh validation checks indices, finite coordinates, normals,
three-dimensional bounds and triangle counts. No custom geometry is
tessellated per simulation frame.

## Gameplay verification

`bin/spell-volume-playthrough.lisp` starts at the public title, walks the
campaign normally to rank 4, writes the spell slots through the Grimoire, and
performs water + cold and natural storm + fire using normal key inputs.
The same physical state, costs, cooldowns and collision rules remain in place.

Run with `fast` for a no-capture simulation or an RGB filename for native
854x480 30-fps footage; the WAV is written separately. The game and code
remain the public demo with Practice and Moon Dojo available.
