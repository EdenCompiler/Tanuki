# Ground contact
The old collision function sampled the continuous terrain noise, while the
renderer displayed interpolated triangles several metres wide. Even at high
resolution those are not identical. The difference could put paws below
visible grass, particularly near slopes and authored clearings.

The game now samples the same indexed triangle planes as the terrain mesh,
including their exact diagonal. Dungeon pavement remains an explicit solid
floor above the recessed mesh. The world enforces a minimum terrain density
so small authored features survive; distant terrain can still use coarse
tiles, except near visible creatures.

The Tanuki's four IK targets sample a small sole footprint instead of a
point. An inexpensive mesh-bounds broad phase and actual lower-body vertex
tests detect residual penetration from the posed model, including differently
sized human/animal residents, soldiers and serpent tails. Only the necessary
upward correction is applied to the entire connected visual pose, preserving
bone lengths and lifted swing feet. The world-space root still follows the
physical terrain and jumps/rolls retain their simulation timing. Old saves
below the new surface are raised without changing horizontal position.

This correction is not a full foot-by-foot IK system for every NPC. On steep
irregular slopes, a raised pose can leave a downhill foot slightly above the
surface; the priority is no buried legs or separated limbs. The existing
Tanuki contact rig still maintains planted paws throughout stance.
