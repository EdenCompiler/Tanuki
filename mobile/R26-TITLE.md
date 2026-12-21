# R26: restore mobile title preview

The lightweight Android menu deliberately avoided creating the living world
and full 3-D renderer. That left the right-hand preview blank. R26 restores
it with a real 720×720 render from Tanuki's opening valley: Poko, Cho, and
the lantern court, with no in-game HUD.

A single cached RGBA texture is drawn through the existing fullscreen
presentation shader inside the right-hand virtual UI viewport. The original
menu buttons and text are drawn on top unchanged. No extra world simulation,
geometry build, shader compilation, or offscreen scene target is required
for the title. Renderer context teardown resets the texture cache.

Actual GLES pbuffer validation at 1600×720: one uploaded texture, 60 cached
menu draws averaged 14.301 ms versus 12.025 ms for the blank control on
software rendering. The normal idle-menu optimization still avoids
redrawing an unchanged title. The attached preview screenshot is the
actual rendered title with touch buttons.

## Performance experiment not shipped

An experimental fresh simulation root/camera frame between full scene
rebuilds produced 43/55 acceptable consecutive walking candidates. Paced
owner-loop surrogate with synthetic 35ms view delay and 15ms presentation
showed 134 distinct presentations versus 125 in the control, but only 21
full scene updates versus 125. That trade-off is not acceptable for
world animation, so the experiment is not part of R26. No phone FPS claim.

The native renderer/engine is unchanged from R24; R25 portable Mods remain
included. Physical Android sharing and 30 FPS validation remain open.

R26 also passed the full 900-frame constrained native ECL GLES travel test
with R25 Mods and R26 preview code loaded: 77.44717 m movement, 54 packet
opens, 775 visible-set hits, readable 559700-byte autosave and clean worker
shutdown. Median presentation interval ~64 ms in this run versus 60.32 ms
for R24; the run overlapped APK packaging and test activity. No speed gain
is claimed. Native engine binary is identical; preview logic bypasses
all 3-D frames. APK integrity, v2/v3 signatures, alignment, and the five
mod/preview package entries were checked; versionCode 26.
