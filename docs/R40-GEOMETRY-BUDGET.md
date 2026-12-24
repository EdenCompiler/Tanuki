# R40 — Geometry budgeting and streaming

The Lisp edition now applies the C edition's distance- and pressure-aware triangle budgeting to the desktop and Android rendering paths. This is an implementation in Lisp, not a replacement of the Lisp game with the C port.

- Bounded terrain chunk cache, progressive terrain LOD with matching edge samples, and visibility selection; the original height/collision queries remain authoritative.
- Fixed roads, important landmarks and nearby solid vegetation are prioritized independently of optional scenery. Optional vegetation is budgeted by preset and frame pressure.
- Relative vertex-clustering LOD for eligible actor meshes, with bounded cache entries, preserved bounds and per-instance animation transforms. Custom mod geometry and GPU-skinned topology retain their original meshes.
- Independent scene/shadow budgets, distance ordering and whole-instance culling. Photo/source quality keeps its original geometry. Protected geometry can exceed a soft budget to preserve gameplay readability.
- Both desktop and the mobile streaming frame wrapper apply actor LOD. Native Android builds recompile the changed Lisp modules and native AOT groups.

## Measured opening scene

Same 360-cell game opening, Mesa software OpenGL, 640×360 offscreen. Scene triangles are actual submitted triangles; shadow triangles are reported separately. Warm timing is the average of two draws of the same frame, not an on-device gameplay FPS measurement.

| Setting | R39 scene triangles | R40 scene triangles | Reduction | R39 shadow triangles | R40 shadow triangles | Warm draw R39 → R40 |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Low-end | 422,510 | 164,454 | 61.1% | 304,610 | 79,578 | 46 → 30 ms |
| Balanced | 1,148,508 | 318,098 | 72.3% | 1,162,522 | 199,758 | 82 → 52 ms |

The terrain streaming fixture covers 48 travel locations and 21 exact seam checks, with no warm-cache misses in the opening. The renderer budget fixture covers 800 C-reference pressure transitions. Physical Moto G24 and PC GPU performance, temperature and long-running frame pacing still need device testing.

### Reproduce

From the source root, run `sbcl --script tests/r40-render-route.lisp` with the project's normal Lisp dependencies and working EGL/GL driver (`EGL_PLATFORM=surfaceless` for Mesa headless rendering). The test outputs scene/shadow counters and PNGs in `/tmp`, with `R40_LABEL` controlling their prefix. See `tests/r40-render-budget.lisp` and `tests/r40-streaming-fixture.lisp` for the focused fixtures.
