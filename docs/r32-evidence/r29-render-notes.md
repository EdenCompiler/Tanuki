# R29 renderer and GPU residency

R28 already caches immutable GPU meshes/VAOs and exact unchanged instance buffers,
does one-sample scene rendering without a redundant multisample resolve, batches
particles, and bounds resource lifetime. The production Android override already
promotes the menu renderer to direct GLES window output when native depth is
available, renders the UI in the same framebuffer, skips the unused bloom passes,
and discards transient scene depth. It does not read back frame pixels in the
gameplay loop. R29 builds on these paths, rather than reimplementing them or
further reducing resolution.

- **Persistent dirty spans.** Compare packed instance arrays in typed numeric
  code, updating only a bounded changed contiguous span in the existing GL
  buffer; unchanged prefixes can shrink without transferring data. Most-changed
  buffers and growth beyond capacity retain the backend's original full upload
  (including GLES buffer renaming). Mesh generations and live mod changes still
  invalidate VAOs; instance order and count are preserved.
- **Hierarchical visibility.** For sufficiently dense scenes (at least 768
  candidate batches), build/update bounded immutable tile-run bounds from the
  union of actual child bounds, including overhanging trees and mod meshes.
  Convex frustum tests accept or reject whole runs when safely separated from
  boundaries. Intersecting runs descend to the original leaf tests; output
  order is identical. Parent AABB endpoints are double precision and near-plane
  numerical uncertainty falls back to the legacy float leaf tests. Small
  scenes use the cheaper flat culler, based on timing the existing world
  scenes. Parent cache is CPU-only and bounded to 256 entries.
- **Render passes.** Reuse a rendered shadow map only when its target, light
  matrix and ordered immutable geometry/instance sources are unchanged.
  Changed pose/light/target invalidates it. Single-sample offscreen LDR output
  shares the final native-resolution texture with composite/UI to avoid one
  framebuffer copy and redundant color attachment (multisampling retained).
  Compute view-projection inverse once for the pass instead of twice.
- **Fallback.** The original leaf culler, full uploads, full shadow pass and
  separate output resolve remain callable by dynamically disabling
  `*hierarchical-visibility*`, `*incremental-instance-upload*`,
  `*reuse-shadow-pass*`, and `*direct-single-sample-output*`.
  Existing GL/GLES pathways and software GL fallback remain intact.

Synthetic and actual route acceptance tests:
`sbcl --script bin/r29-render-check.lisp`. Android portable module check uses
actual ECL/GLES libraries and production override order, with an EGL pbuffer
substituting for a phone's native surface:
`ecl -norc -shell mobile/test-r29-render-ecl.lisp`. No software-host timing is
claimed to be native phone FPS. Dirty subrange updates save bytes, but actual
Mali/Adreno buffer synchronization cost requires physical traces. A bare
Android GPU-less device still needs an available GLES implementation; Leaf's
fallback does not add a separate pure-Lisp rasterizer.
