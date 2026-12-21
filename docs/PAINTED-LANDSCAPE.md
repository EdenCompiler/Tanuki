# Painted landscape parity, v0.26

Reference: clean Common Lisp Tanuki, `leaf-gl/shaders.lisp`, `tanuki/sculpts.lisp`,
`tanuki/flora.lisp`, `tanuki/materials.lisp`, and `tanuki/models.lisp`.
This pass ports specific reference features, not a replacement art direction.

- Ground relief: differentiate the reference cubic value noise analytically
  (four corner hashes instead of four complete noise samples). Perturb the
  normal before lighting, on both full and economical profiles, fading at
  18–68 m. The geometry, terrain height and collision are not displaced.
- The original two/four octave broad wash, 1.8-unit earth and 8-unit grit
  frequencies, short ink marks, pollen, and blight ink variation are
  approximated in the native fragment shader. Far detail fades and the
  existing independent path/court restoration masks remain intact.
- `Vertex.art[2..3]` are normalized bark/foliage pigment masks. The helper
  `mesh_plant_pigment` stamps ranges of native meshes. Masks use unused
  tangent channels for unmapped meshes; real indexed material maps retain
  their tangent frame. No increase in packed vertex size. Bark is furrowed;
  foliage has an irregular painted wash. More radial stations make trunks
  and pine tiers less angular. World-space wind uses the reference sine/cosine
  rates and the authored displacement weights from v0.25 in both the color and
  shadow passes. The user vertex DSL still adds its own bounded offset.
- Budgeted static ink hulls: batch-level ceiling 330,000 vertices in low mode
  and 180,000 for near dynamic scenery/creatures. The full profile continues
  to outline opaque geometry. Light ink violet remains even in blight;
  other world pigment is restored normally.
- Opening stone lantern geometry uses the reference 2.3m height, flared
  foot, collar, cup, open flame, curved roof and top jewel. The collider and
  light position follow the new geometry. The decorative lamp does not alter
  the spellable lantern entity's gameplay.

No external assets or Lisp runtime are needed by the C build. Remaining
differences include the reference camera/layout and some reference material
maps, atmospheric lighting and animated model silhouettes.
