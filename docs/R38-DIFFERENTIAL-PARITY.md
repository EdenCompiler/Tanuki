# Native C 0.106 — R38 differential parity
The supplied Tanuki-main R38 snapshot was executed independently with SBCL 2.5.2. This update uses actual source output rather than replacing the source with an approximated visual target. The Lisp checkout and GitHub main branch are unchanged.

## Exact terrain and world geography
- The mobile/seeded 360×360-cell source grid retains the same 121 authored site records.
- Desktop stock now uses the true 720×720-cell, 5m Lisp terrain, with original node heights, pigment coordinates and normals (LTG2). Seeded worlds preserve the 10m reference grid, as the source world generator does.
- Both terrain and physics use the source triangle diagonal. The 5m tile path constructs each 32×32-cell chunk with 2 triangles per cell, and never substitutes a different elevation surface.
- Seed field trigonometry rounds from double to float in the same order as the SBCL reference. **4,096 original desktop and 4,096 original seeded samples matched bit-for-bit**, not merely approximately.
- Opening paths are visible in seeded worlds as in the original; terrain pigment and road geometry remain aligned.

## Source static scenery and appearance
The Lisp scenery generator was run at both stock grid resolutions. Its exact authored vegetation data is loaded by C: 13,142 desktop instances and 1,029 natural colliders, and 13,294 mobile instances and 1,044 natural colliders. The files preserve 24m tile coordinates, all 24 original binary32 instance lanes, three source LOD mesh keys, surface and outline metadata. Every one of the 34 referenced mesh keys resolves in the supplied LMF6 bank. Seeded worlds reproject the original placements by the exact sampled difference in terrain height. Native land-clearing and resource exclusion remain functional.

The C renderer still bakes these instances into cached native geometry; its shader/material representation is not identical to Lisp's GL3 instance renderer. The snapshot comparison includes actual 960×540 scene captures from both engines at seed 12345678. The source position (0, 0.12, 8), 4/4 ink, camera and main terrain and opening placements now align more closely. Source sprite/style differences, extra ambient NPCs, dynamic props and UI pins remain; the image is not claimed pixel-identical.

Original stock Poko geometry from 0.105 remains; Serpent skull and lower jaw and the original Kasa and fox-mask assets now use exact baked reference meshes when the bank is present. Procedural fallbacks remain available.

## Native compiler
`Leaf/native_kernel.c` lowers trusted f32 expressions and record operations to shared SSA values with constant folding, identifier/lane/arity validation, ordered in-place output and no fast-math contraction.
- `Leaf/stock-kernels.leafk` implements the six R38 kernels: distance, blend, integrate, scale-add, affine-mesh and morph-accumulate.
- `make native-kernels` regenerates standalone C11.
- `make native-objects` emits LLVM IR and uses the optional installed libLLVM C API to build optimized x86-64 and AArch64 Android-compatible ELF objects. It does not require a compiler runtime on the player device.
- `make build/tanuki-native` links the x86-64 native object in place of the generated C kernel object. The normal `make` build retains generated C11 fallback.
- The Android shell build accepts `LEAF_NATIVE_OBJECT` pointing to the AArch64 object. It compiles the rest of the game as native C with NDK r27c. The preview APK uses the direct AArch64 object.
- Stable actor range filtering invokes the compiled distance kernel in bounded chunks. The existing native mesh-bank and geometry paths are retained.

The original Lisp compiler was separately run on its own kernel sources, then its emitted LLVM was compiled independently. All six numerical kernels were compared on 15 sizes (including zero, non-power-of-two lengths and 8,191 records):
1. Native C backend versus original generated x86-64: bitwise equal.
2. Native LLVM backend versus original generated x86-64: bitwise equal.
3. Native LLVM backend versus original generated ARM64: QEMU user-mode executable exit 0, exact outputs and untouched lanes.

The developer verification entry points are `tests/native_kernel_test.c` and `tests/arm64_kernel_oracle.c`. The optional differential macro `LEAF_COMPARE_LISP_NATIVE` expects an independently emitted original object; the normal C tests need no Lisp. QEMU validates ARM64 machine instructions, not Android graphics or Moto G24 performance.

## Tests and delivery
- Main C suite: 98,795 assertions. 89 standalone suites including the original LMF bank, native compiler and world oracle tests passed. A 190-frame SDL/GLES gameplay test moved 7.08m and executed two casts.
- Actual Lisp baseline: 154/155 engine tests and 843/865 game tests passed. The remaining source failures include stale expected catalogue counts and old menu flows. They were observed in the supplied reference without changing it; C parity must be measured against current behavior rather than those older assertions.
- Android native APK: ARM64, SDK 26 minimum, independent package `org.leaf.tanuki.nativepreview`, version 106. Verified APK v2/v3 signature and 16 KiB native segment/archive alignment. Uses the original launcher icon and splash assets. Preview key is not included in source. The app does not replace the installed Lisp package or share its save files. Preview signing is not intended for production distribution.
- Linux x86-64 package links the direct native kernel object. Requires system SDL2 and GLES-compatible drivers. Use `./run.sh`.
- No handset FPS claims: the actual desktop test used software Mesa and is not representative of an integrated GPU or a Moto G24. More geometry is now preserved from the source.

## Remaining one-to-one blockers
This is a verified incremental port, **not complete one-to-one parity**. Remaining work includes the Lisp renderer's exact GPU instancing, materials/textures and postprocessing, the actual source dynamic entity registry and seeded world-body placements, every AI/ecology/civilization/magic progression and mod-language behavior, full animation pose/appearance equivalence and compatible save migrations. The user-facing Android build must also be tested on a real representative phone. Exact stock scene data is only an input to the C implementation, not a claim that every gameplay state is identical.

## Binary data
All stock assets and placement oracles were generated by the user-supplied reference source. The C runtime does not execute Lisp. LTG2 same header as LTG1, then node records (height,u,v,red,green,nx,ny,nz; 8 little-endian binary32 fields). LSC1: magic, batch count and circle count (u32); circles x,z,r (f32); each batch tile x,z (i32), three length-prefixed LOD keys and surface name, outline (f32), count (u32), then count×24 little-endian f32 instance records. LTS1 test fixtures: magic, seed and sample count, then little-endian f32 x,z,height records. The stock bank and old LTG1 remain readable.
