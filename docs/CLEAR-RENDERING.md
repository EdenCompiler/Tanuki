# Clear Rendering — native output, cleaner scene and HUD

## User-facing graphics presets
The output always uses the actual window/framebuffer dimensions, with a
native-resolution interface. The 3D scene has a separate proportional scale
and a cap for large windows.

| Preset | Scene scale | Scene cap | Scene antialiasing | Shadow map |
|---|---:|---:|---|---:|
| Low-end | 75% | 1152×648 | edge-aware directional filter | 512 |
| Performance (default) | 85% | 1920×1080 | edge-aware directional filter | 1024 |
| Balanced | 100% | 2560×1440 | lighter edge-aware filter | 1536 |
| Quality | 100% | native framebuffer | 4× MSAA | 2048 |

At 1280×720 the old Performance preset rendered 896×504; the new one uses
1088×612. Low-end moves from 794×446 to 960×540 and remains the lowest-cost
preset, retaining frustum/near-shadow culling, stock-model LOD, reduced
particles, low-cost lighting and quarter-resolution bloom. Scene cost rises
with resolution; this is a tunable tradeoff via Graphics quality,
not a claim of zero-cost supersampling. Balanced now reaches native 1080p,
and Quality exposes true native 4K on a capable GPU.

## Leaf render pipeline

- The composite shader is a contrast-aware directional filter. It estimates
  luminance gradients from source-scene texel neighbors, bypasses flat areas,
  filters along edges and rejects an outer candidate outside the local
  luminance range. It uses the actual scene texel size, not the viewport
  size. Existing chromatic aberration/radial effects retain their own samples.
  4× MSAA Quality output bypasses the extra edge filter.
- No extra framebuffer or global high-cost render pass. The shader only
  changes existing scene compositing.
- The low-end shadow shader now uses four local depth-comparison taps to
  replace the single hard, stair-stepped shadow texel. Performance and
  Balanced have more shadow texels; Quality remains unchanged.
- HUD text uses mipmapped antialiased coverage in the generated font atlas,
  so small letters average proper coverage instead of selecting one texel.
  Native UI vector coverage is enabled even in Low-end (2 requested samples
  up to 1080p; protects oversized desktop buffers at larger output).
- Lower ordinary scene grain and paper noise make the painted edges cleaner;
  explicit photo filters still keep their own grain.

Nothing changes world physics, spell code, damage, character models, quests,
demo mode, save format or input controls. The setting retains its existing
four choices and uses the same identifiers in settings files.

## Verification

`bin/clarity-benchmark.lisp` enters the public Training Grove through title
menu input, approaches the practice dummy and renders the identical frozen
frame for each graphics preset. The before/after comparison uses the same
1280×720 output and a 2× nearest-neighbor crop of identical coordinates,
so the viewer can see real render pixels. Timing is an eight-frame
software-renderer mean after three warm-up frames (glFinish after every
render). It is a diagnostic, **not** a measured frame rate on player hardware.

`bin/clarity-gameplay.lisp` runs the public story demo through ordinary
inputs, using the new Performance preset and native 1280×720 30-fps
capture. It verifies the actual ice and fire-wind spell reactions.

### Measured diagnostic on this build
1280×720 same rendered Training Grove scene, software renderer, not physical GPU:

| Preset | Before ms | After ms |
|---|---:|---:|
| Low-end | 48.0 | 73.0 |
| Performance | 101.0 | 115.5 |
| Balanced | 142.0 | 134.5 |

Timing can vary from run to run. The Low-end preset is still the least
expensive and retains its shader/geometry budgets; increased scene samples
and smoother coverage have a measurable cost. Quality was also verified
at native 1920×1080 with 4× MSAA. For low-spec machines choose Low-end, and
for clearer default rendering use Performance or Balanced.
