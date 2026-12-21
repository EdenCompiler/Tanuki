# R19 mobile performance

R18 was an experiment, not a release. An animated palette reduced ~36 draws
per frame and matched every pixel at three sampled frames, but on the constrained
Mesa host neither the uniform-array nor UBO variant improved actual presentation.
It is intentionally excluded from the R19 default.

R19 uses conventional OpenGL ES draws and the original shaders. Native Leaf
submits bounded arrays of VAO/count/instance commands instead of crossing the
Lisp/GL dispatch boundary for every draw. The gameplay and rendering description
remain Lisp; the ECL native bridge is generated at compile time. The existing
portable path is fallback when native GL pointers are unavailable.

Retained scenery: fixed witness monuments and resource nodes reuse immutable
geometry across frames. Their animated glows and leaf sway are updated directly
with the same equations, not frozen. The test checked 95 retained batches against
the original model transforms and glow values. Background wildlife/event work
and resident steering alternate their 15 Hz updates instead of spiking together.
The portable fallback retains the original two-argument frontier routine.

CPU-only constrained host medians: pipeline preparation interval 14.38 -> 12.77 ms;
frontier p90 8.03 -> 6.79 ms; resource build 0.856 -> 0.037 ms;
witness build 0.643 -> 0.016 ms. Isolated native dispatch test: median submission
21.33 -> 16.28 ms; median displayed interval 75.46 -> 71.51 ms. Final combined
run retains ordered actual gameplay, unchanged route length 12.933992 m,
native 1600 × 720 and exact 3750 terrain support samples. See actual meter on
Android for R19-PAR and PACK to confirm the accelerated lanes are active.

These are real host GLES/software-rendering results, not measured ARM-phone FPS.
The last confirmed actual phone report was R15 at 8 FPS. The target of sustained
30 FPS is still unverified. R17 is current main commit
34a65c766ea70135dfcd57c366b5d16134e91eda.
