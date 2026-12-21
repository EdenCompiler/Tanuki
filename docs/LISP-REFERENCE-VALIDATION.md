# Lisp reference execution (World History r2 original)
 
The reference ZIP SHA256 is 5bc8c772515f4242bfa7b81cd726420141f5646a441d21092db10af6f5a9df91. No changes to the authoritative extracted source. A disposable copy was executed under /tmp; runtime dependencies were extracted from Debian binary packages, without sudo. SBCL 2.5.2 (Debian), CFFI 0.24.1-3, Alexandria 20240125, Babel 20240605, trivial-features 20250129. Headless EGL and system Mesa; original OpenGL renderer, not an image recreation.

- `sbcl --script bin/character-portraits.lisp <dir>`: exit 0, original seven poses and gameplay screenshot, under portraits/.
- `sbcl --script bin/magic-art-shader-check.lisp`: exit 0, native shader particle check.
- `sbcl --script bin/test.lisp`: engine 154/155, existing catalogue count assertion expected 57 got 93. Full original game suite completed: 846/865 passed (19 failures, including content counts, old campaign tests and heritage worker behavior). It is not appropriate to claim the clean Lisp reference has an entirely passing historical suite.

Concrete semantic comparison targets (original tests/motion-tests.lisp):
- Four-paw world-space stance continuity through 110 locomotion steps, not merely local-space sinusoidal gait.
- Connected two-bone IK with .20/.12 front and .25/.14 rear bone lengths, low terrain target error.
- Dialogue gesture released outside talk mode.
- Actual triangle height and shared connected-pose vertical correction on slopes, including serpent tail.
- Low-end fine ground tiles under visible sapient residents even outside camera's fine-ground radius.
Original tests/magic-art-tests.lisp:
- Distinct fire, water, steam, frost, thunder meshes and particle kinds throughout effect age.
- Lower quality caps particle count without reducing primary geometry instance count.
- Five uniquely volumetric projectile silhouettes and anchored flame/water shapes, not coiled tubes.
- Original finite transform, closure, bounds and mesh triangle limits; native tests should check analogous behavior rather than necessarily copying representation.

The genuine new-game screenshot shows gray/purple desaturation outside golden paths, glow globes, dark violet rather than black outlines, segmented parchment HUD and minimap. Model front portrait shows golden irises and broad dark mask patches, rounded face and leaf cap.
- Targeted original motion and magic-art tests: TANUKI-TESTS: 16/16 tests passed. Ran all 16 actual original tests in disposable suite filter.
