# Opening identity and source-authored pigments (0.30)

This pass compares the original native Common Lisp renders in
`Tanuki-Storybook-Preview.jpg`, `Tanuki-Illustrated-Trees-Gameplay.mp4`
and the original opening plate from v0.27. The source oracle is
`tanuki/models.lisp`, `tanuki/sculpts.lisp`, `tanuki/opening-layout.lisp`,
`tanuki/witness.lisp` and `leaf-gl/shaders.lisp`.

- The hero's original painted skin pigments were already present, but the
  generic C renderer was applying extra wash, rim and a secondary gamma lift.
  Mark source-authored matte ranges through `mesh_storybook_pigment` (no
  vertex ABI change); render them using the source's pre-light blight mix,
  warm/violet light bands and scene-linear grade compensation. Keep the
  original 25% corruption for Poko's coat rather than overwriting it with
  a blanket hero retention. The original mint-green glowing leaf is retained. Close-up pixel samples
  from the original portrait revealed too-yellow forehead and overly dark
  paws, so the coat receives a separate warmer-violet shadow calibration.
  The close Workshop uses the high-density original-coordinate face; the
  original default belly=1 restores the missing 21% torso thickness.
- `model_stone_lantern` is shared between static scenery, magical entities
  and the Workshop. It uses the source foot, slim post, genuine round
  torus, inverted cup, square roof and tapered drop (the source drop
  extends two units above its centre). The unlit box disappears when the
  lantern is lit; no invented thin cage posts. Lit lanterns use the
  source golden emission, an inexpensive soft halo, and the stone ink silhouette even when the lamp is spellable.
- First four garden lanterns occupy the original authored entrance
  positions and are the interactive entities, rather than duplicated
  static scenery plus a second set of props. Sprouts, loose stones and
  fire practice materials are grouped away from the walking plaza.
- The start area's fictitious circle of six stone stumps is replaced by
  the source Bell That Remembers marker at (0, 5.1). Resting remains
  supported nearby. The opening's round trees use original trunk and
  crown proportions. Bed placement uses the source's stable hash2,
  independent of the world seed. Worn paths remain ink-grey until restoration, with narrower ochre
  pigment and less mottling when recoloured; the terrain's physical collision shape is unchanged.
- The original and C seed/terrain algorithms still diverge outside the
  authored district. This is a visual and spatial correction, not a
  claim that the entire original scene is pixel-identical. The C
  game retains its own sandbox world simulation and spell controls.
