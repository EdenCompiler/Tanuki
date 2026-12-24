# Footage-guided visual parity (0.29)

Compared decoded frames from recordings of the actual Common Lisp build:
- Tanuki-World-History-Gameplay.mp4 (6.07s), Sunreed and Whitepine.
- Tanuki-Creature-Anatomy-Gameplay.mp4 (8.47s), wildlife and sapient animals.
- Tanuki-Painted-Villages-Gameplay.mp4 (10.40s), Petalbrook, Sunreed, Ironvale, Whitepine.
- Tanuki-Illustrated-Trees-Gameplay.mp4 (7.47s), opening, Loom, and skill trees.
- Previous original Lisp live opening screenshot in the v0.27 comparison.

The C v0.28 playback shows the camera passing through a pavilion roof
and tree canopy. The original has distinct violet ink contours around
animals, pale illustrated material relief and crisp gold paths.
This pass addresses those observations, not just the list of source modules.

## Rendering changes
- Source-appropriate stronger character outlines: near creatures are drawn
  as a separately budgeted outlined batch, rather than losing their ink when
  a village or woodland exceeds the scenery hull budget. Poko has a slightly
  heavier line. Far geometry is still cheap.
- The economical scene-only AA resolve can apply the reference display grade
  without bloom or a shadow map. UI is still drawn at native resolution
  after the resolve; unset renderer flag retains the AA-only behavior.
- Fragment-scale architectural pigment tags for plaster, brick, cut stone,
  painted timber, shingles, and thatch. These are stamped only on geometry
  ranges that represent that material. The shader makes individual staggered
  seams, variable tile pigment and paint grain at pixel resolution while
  preserving native geometry and the 52-byte packed Vertex layout.
  Roof and wall silhouette geometry remains collision-compatible.
- The opening's ochre mask is sharpened with a brush-jittered edge and less
  muddy grain, using the unchanged underlying path/court terrain masks.

## Camera
Static generation records bounding proxies of actual tall vegetation and
rocks. The pavilion records only the upper roof, not the open space under
its four columns. The visual camera arm is swept against those cached
proxies after the existing terrain and building checks. This does not
invent player colliders or change the world seed. The first cache rebuild
populates the list; a cache reset discards stale proxies.

This is partial visual parity. The C settlement plans, seed landscape
and some model silhouettes still differ. Comparisons use earlier authentic
Lisp footage rather than simulated reference imagery; comparison views may
have different positions because the native terrain and settlement simulation
are not identical.
