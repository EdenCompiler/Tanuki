# Leaf 0.6 — precision procedural geometry

All operations produce normal indexed meshes, with positions, normals, colors
and UVs. No imported models, renderer dependencies or new asset libraries.
The same API can be used in mods, in a standalone modeling tool or by a game.

| API | What it creates |
|---|---|
| `geo-annular-profile` | Closed revolved cross-sections with genuine central holes, indexed faceted surfaces, independently modulated radial rings. |
| `geo-toothed-wheel` | Beveled mechanical gear with tooth shoulders and flat tips, configurable tooth count, thickness, radius and bore. |
| `geo-fluted-column` | Tapered molded columns, pipe ribs and carved channels with variable depth, count and resolution. |
| `geo-masonry-panel` | Actual staggered, clipped bevel-edged bricks, real mortar recesses and seeded vertex tones. |

Examples:

```lisp
(leaf:geo-toothed-wheel :teeth 24 :radius 1.5 :bore .3
                        :thickness .18 :bevel .025)
(leaf:geo-fluted-column :radius .35 :height 4 :flutes 16 :depth .16)
(leaf:geo-masonry-panel :width 3 :height 2 :brick-width .5
                        :brick-height .25 :depth .08 :seed 42)
```

Triangle count and resolution are explicit. The engine validates numeric
dimensions, supports ordinary mesh composition and can inspect welded topology
with `mesh-topology`. Tanuki uses the wheels in artifacts and trains, fluted
columns in enchanted villages, and shared masonry panels on human buildings.
The game caches geometry and partitions railway track instances into existing
24-pace scenery tiles. Engine remains Leaf, with separated graphics and audio.

This is visual game modeling; the gear is not a manufacturing-grade involute
specification.
