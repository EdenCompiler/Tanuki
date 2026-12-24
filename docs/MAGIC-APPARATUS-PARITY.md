# Cast apparatus parity (v0.22)

Reference: clean Tanuki Lisp r2, player.lisp rig, view.lisp mandala-batches,
loom-batches and loom-spatial-grid-batches, editor.lisp mandala-layout,
leaf/fxgeo.lisp brush-circle and leaf-gl shell/glow render passes.

## Covenant Mandala

The new inscription language stays intact. mandala_art derives a tolerant
semantic ring tree directly from the actual authored page, even for
incomplete spells. A property rewrite is one ring with four orbs
(operator, subject, property, value), as in the Lisp form. Multiple
top-level clauses use the semantic implicit sequence ring; arithmetic
and condition expressions form nested rings. Connector words are
not spurious extra magical operands. Source positions drive caret focus;
the old brace-based source remains accepted and drawable.

Ring child sizes, angles and depth hues follow the source reference.
Calligraphic brush strokes use the original tapered edges and gaps.
The Leaf GL additive ink pass is separate from normal alpha-over smoke,
water and ground pigment. Native execution remains transactional rather
than claiming per-frame parity with the original asynchronous Lisp VM.

## Margin Loom

The original handheld reference retains its frame, brass bushings,
sixteen alternating warp threads, rigid heddle, woven picks, glyph knots
and the animated boat shuttle. Warm wood/brass/cloth materials and active
magic use closeup lighting matching the reference style. Both player
races carry the small torso-attached portable loom while using Margin.
Writing and casting advance an independent apparatus clock so the shuttle
continues moving even while the simulation is paused.

The actual Loom compiler now also emits a partial preview specification.
Invalid/incomplete operands retain the last complete warp state; live
field parameters, anchoring, shape, flow and limits are not invented by
the renderer. The camera centers the selected warp region, and the
reference four-cell spatial grid, camera-side carrier threads and player
anchor lines use the same force footprint as the gameplay field.
Low-end uses fewer tube sides, not fewer spatial subdivisions. Loom
syntax, rank/cost rules and live field execution are unchanged.

## Verification

Both renderers were captured at 960x540 with settled drawing cameras.
Original and C environments/camera yaw, base health and glyph syntax
still differ; these are apparatus comparisons, not whole-scene pixel
parity. The native real ui-author input route creates, tests and casts
both kinds of spell. Native fixtures check the four semantic operands,
implicit sequence, shared partial Loom parser, and all existing model,
magic, UI and render regressions.
