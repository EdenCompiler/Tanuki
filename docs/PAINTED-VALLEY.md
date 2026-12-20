# The Painted Valley — visual overhaul

The storybook Tanuki now belongs to an illustrated world. The overhaul is
implemented in the procedural Common Lisp engine and its OpenGL shaders.
It does not depend on imported art or generated bitmap assets.

## Art direction

- **Ground:** broad watercolor washes replace the strong continuous
  zebra-like lines. Short irregular ink strokes, mottled ground pigment,
  and small pollen marks provide texture without surface relief.
- **Biomes:** meadows use moss green; marshes retain teal water and
  reeds; dunes use warm ochre; peaks cool to pale blue. Regional haze,
  weather and moon phase remain functional.
- **Restoration:** cursed ground and vegetation still turn to dark
  violet ink; the actual restoration zones reveal the full regional
  pigments. The restoration radius, progress, and collision do not change.
- **Scenery:** softer procedural crowns and stone silhouettes, decorative
  flowers in existing grass placements, and actual geometry for the
  shrine pillars' bases and caps. Shrine floors receive radial painted
  inlays. Plant placements, colliders and shrine positions are unchanged.
- **Creatures:** matte illustration lighting extends to built-in creature
  and scenery materials. These retain authored model geometry and
  animation; this update is a visual treatment, not a complete remodel of
  every enemy. Missing default toon materials use a named storybook
  surface. Named mod materials and non-toon effects are not replaced by
  this fallback. Specialty ice, gold and metallic accents retain their
  original material style.
- **Lighting:** shared soft cel lighting for ground and painted materials,
  with warm local lantern light, contact shadows, subdued fog, a cream
  moon and painterly water streaks.
- **Spells:** less overexposed white core, more saturated ribbon strokes,
  softer shell breakup and reduced bloom. Spell timing, radius, warning
  geometry, damage, and particle simulation remain unchanged.

## Engine and verification

The existing Leaf `:illustration` style now uses `shade-illustration`
for consistent diffuse bands, ground shading and local lights. The
surface pattern vocabulary additionally includes `:inlay` (radial
floor pigment, index 13); older pattern IDs are unchanged. The original
`:smooth` and `:toon` material branches remain available.

```sh
sbcl --script run.lisp
sbcl --script bin/test.lisp
sbcl --script bin/shots.lisp portraits/ storybook
```

The native headless screenshot group covers blighted and restored
regions, a photo-mode view, a live spell sequence and the enemy lineup.
The compact archive contains the complete runtime source, tests and
mods, and a new comparison preview; earlier historical screenshots
remain in the earlier archives.
