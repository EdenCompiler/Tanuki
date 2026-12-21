# Leaf creature anatomy
The core renderer still receives ordinary instanced meshes. Creature modeling adds two reusable tools:

- `geo-anatomy-loft`: ordered cross-sections `(height half-width half-depth center-x center-z)`, independent radii, curved spine offsets, smooth interpolated rings, closed caps. Used for torsos, chests, insect bodies and hooves.
- `(limb ... :profile :muscle)`: baked muscle/tendon profile families, joint-cap centers unchanged. Rig-local attachment uses the inverse root transform once and then applies the complete root matrix to every limb. Nonuniform character size, age, root scale and rotations now preserve limb proportions. Standard round profile still works.
- Shared models remain generated once and instanced; no remeshing per frame. Existing LOD, procedural vertex painting and collision/IK are preserved.

Tanuki limbs and body have clearer shoulders, rump and paws. Sapient animal and wild foxes share their species body plan; distinct fox, wolf, deer, otter and tanuki torso profiles, heights, head geometry, leg lengths, knee poles and paw/hoof shapes are used. Upright animals have hands with actual digits and joined arm segments; people use articulated forearms and modeled boots. Serpentine residents share sculpted snake skull, lower jaw and continuous tapered body. Hare hops now articulate four legs rather than bouncing fixed feet. Songbirds have feet and shaped tails; hawks have a distinct silhouette, longer wings, hooked bill and talons. Shared creature-based enemies and guardians use new chest, limb, fist and paw shapes, while their deliberately geometric magical designs remain distinct.

No changes to faction, creature stats, spell or combat rules.
