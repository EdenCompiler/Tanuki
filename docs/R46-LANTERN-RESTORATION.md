# R46 — Lantern pigment restoration

Previously lighting a lantern changed its lit flag, but world pigment was
only restored by a completed shrine or campaign objective. Mixed puzzles
and independent lantern groups consequently stayed grey even when all their
lamps were lit.

A successful lantern transition now restores its own 12-pace radius. When
every lantern in an authored cluster is lit, a broad connected zone covers
the cluster. The ordinary shrine requirements, rewards, and story flags
remain independent. The existing pigment wave and local color rendering
process both types of restoration.

The renderer chooses its eight shader zones based on effective growing
radii and omits zones already enclosed by broader selected zones, preventing
completed clusters from crowding out adjacent restoration. Old saves with
lit lanterns but no pigment are repaired on load and district reentry.
Regional pigment remains isolated across travel.

Regression: nineteen original lanterns in six shrine clusters, side-cache
lamps, remote main and side quest clusters, save/reload, travel, unchanged
mixed puzzle requirements, and actual before/after low-end GL rendering.
