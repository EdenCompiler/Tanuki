# Fire and Water — readable natural elements

A focused visual correction to the Sculpted Magic update. Spell rules, ink
prices, ranks, hit tests, pressure and damage are unchanged.

## Fire

- Replaced bulky flame lobes with slender asymmetrical tapered lofts, waists,
  pointed tips and a narrower golden inner flame. Each flame root remains in
  place; the vertex shader smoothly bends the tip and varies its height.
- Red-orange exterior and hotter golden interior are rendered separately.
  World-space normal/rim fading and upward animated noise break the surfaces
  up; the color is preserved against the game's mist without excessive bloom.
- Removed the bright additive flame ribbons, spinning circles and redundant
  dome overlay. Reduced sparks, embers and smoke sizes to retain the silhouette.
- Fire darts have a coherent hot head and tapered wake. Ground fire and
  burning entities use the same flame model. A fire-infused tornado retains
  the wind funnel, but the turbulence has a darker red-orange smoke color and
  flames that follow the real swirl instead of a yellow solid column.

## Water

- Replaced overlapping swept tubes with one connected, outward-spreading
  liquid splash. A closed curved cross-section follows an irregular crown
  and rolls over its lip. A separate broken foam mesh follows exactly the
  same analytic crest functions.
- Splash height rises then collapses while the radius expands. Droplets are
  carried on outward ballistic arcs, oriented with their velocity; they
  separate and fall. No constantly spinning geometry.
- Deeper blue volume with restrained white specular highlights, partly
  transparent thickness and subtle reflections; removed the old additive
  coils and duplicate shader dome.
- Water darts look like a coherent rounded liquid body with droplets breaking
  off the wake. Water on the ground is a shallow patch, not a spinning tube;
  soaked creatures have dripping droplets instead of a glowing circle.
- Water-bearing wind has cool liquid coloring with separately moving drops.

## Verification

All mesh models remain in Leaf's code-generated catalogue. No new assets,
render targets, textures or simulation overhead are required; the free-flowing
motion is evaluated during existing instanced draw calls. A faint origin
seal remains to communicate that a spell was cast, but does not cover the
water/fire geometry. Modders can still reuse the old meshes and shader coats
for other purposes.

Native before/after close-ups are generated with identical camera, time and
effect size for comparison. `bin/fire-water-practice.lisp` enters public
Training Grove by title-menu input, authors KINDLE and DRENCH in the mandala,
assigns quick slots, and casts on an actual scarecrow. 
`bin/fire-water-playthrough.lisp` is an input-driven route from the title
to rank 4 in the story demo; it checks ice formation and a real ignited
natural vortex. The MP4 is recorded from actual simulation and renderer.
