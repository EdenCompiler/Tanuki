# R31: GPU skinning and crowd pose sharing
R28 rendered stock bird wings with nine baked poses per side and the tanuki's
tail with seven baked blend poses. This update preserves their exact CPU assets
for collision/support contacts, frustum bounds, mods, and compatibility. The
new 16-bone bounded palette path uploads one weighted rest mesh per rig and
evaluates bone matrices and per-bone inverse-transpose normals on the GPU.
Tail blend interpolation is performed against the normalized skinned extreme
normal, matching the original blend shape. Player and low-detail tail variants
and stock bird/hawk wings use the same actual gameplay mesh keys, not a
separate demo-only animation system. Toon, outline, and shadow vertex shaders
use identical shared GLSL skin code; mobile phone shaders use it too. If one
program fails to compile or link, all three use original CPU geometry instead.
Set LEAF_CPU_SKINNING=1 to force the fallback. The original mobile packed
submission path handles every unaffected batch; a skinned batch takes the
palette-aware path in its original position.

Static CPU baked pose memory and collision work are **not** removed; there was
no dynamic per-vertex CPU skinning in this original gameplay path. The measured
benefit is fewer *GPU resident geometry copies / first-use uploads*, and
shared instance meshes for all stock animation poses. It is not a claim that
GPU vertex skinning necessarily improves steady-state mobile FPS. Mobile
frame time needs physical-device profiling.

Civilian human gait now solves each leg once instead of twice for its knee and
ankle; compatible passive idle gaits share the exact immutable result. Remote
passive gaits beyond 18 m share 96 phase bins. Walking speed, clock/secondary
motion, speech/interaction, working poses, and actual gameplay are unchanged.
Military NPCs beyond 18 m not striking and not on alert share local immutable
rig prototypes with 1/128-radian walking amplitude bins; transforms, equipment,
orientation and ground contacts remain individual. Nearby or active combat
poses use the original exact function. Baked creature poses already provided
sharing for the other body plans in R28.

## Verification
Run:
    sbcl --script bin/r31-animation-check.lisp
    LEAF_TEST_GLES=1 sbcl --script bin/r31-animation-check.lisp
    LEAF_TEST_GLES=1 LEAF_TEST_MOBILE_SHADERS=1 sbcl --script bin/r31-animation-check.lisp

- 32 pose samples, 89,150 vertices: maximum CPU emulated GPU formula versus
  original baked position error 0.000000125 m and normal error 0.000000256.
- The largest checked distant civil gait joint difference was 0.0108 m;
  the analytic 0.4 m bone lengths were retained.
- 512 troops × 12 local pose evaluations after two warm rounds: 72 ms /
  110,742,864 bytes exact versus 24 ms / 33,022,048 bytes shared, 73 prototypes,
  unchanged part counts (SBCL host; timing varies). GLES runs showed equivalent
  allocation and timing reductions.
- Real stock hawk and tanuki models (18 hawks, 7 tanuki): GL with shadows and
  outlines differed by one of 691,200 RGB channels, by one integer code.
  First frame uploaded 44 distinct meshes / 10,699,536 bytes versus 24 meshes /
  5,925,072 bytes. Same triangles and visible instances.
- GLES 3 host geometry/image parity: zero differing channels. Patched phone
  render pipeline with native-resolution mobile shader and packed dispatcher
  fallback also returned zero differing channels. Native ARM64 packed calls
  require real Android/native runtime verification; the dispatcher routes
  skinned draws around it. Host tests use Mesa rather than physical Mali/Adreno.

The accompanying PNGs are raw rendered framebuffers, not retouched images.
