# Reference engine inventory

The supplied Tanuki-main archive (84c42eebd4d1db9dbb0f2188dc5439afba629b52)
is now the engine reference. Its leaf and leaf-gl source trees match the
previous clean R2 engine checked for the C port. The game remains a C11
application using the Leaf core and Leaf-gl renderer, with no Lisp runtime.

| Lisp engine responsibility | Corresponding C implementation / current status |
| --- | --- |
| vec, scalar, mat4, noise | Leaf/math; seeded coordinate hashing, transforms and fields |
| mesh, geometry, shapes, shape2d | Leaf/model, geometry, shapes, indexed, foundry, profile |
| solid, sculpt, organic, detail | Leaf/solid, sculpt, organic, geometry, deform; code-generated species assets |
| architect, foundry, atelier, precision | Leaf/architecture, grammar, foundry, atelier, precision; real openings, gear bores, fluted columns, masonry |
| painting, texture, surface, illustration | Leaf/painting, texture, surface; Leaf-gl native material tags and illustrated lighting |
| skeleton, morph, motion | Leaf/animation, deform; CPU poses and skinning, cached wing poses and creature IK |
| spatial and visibility | Leaf/spatial; conservative visibility, collision candidates, LOD helpers |
| field and fxgeo | Leaf/physics, particles, shader and vfx, Tanuki/magic; selected source effects are ported with distinct C APIs, not yet full fxgeo parity |
| model and mods | Leaf/atelier model hierarchy, C composition; Tanuki/mod_api and C-like ModC |
| glsl, ink-shaders | Leaf/shader, Leaf-gl/renderer; native compiled shader/effect stages |
| frame, loop, input, gpu, renderer | Leaf-gl/desktop, renderer, Tanuki/app; split scene/UI pass and CPU profiling; frame protocol is a C implementation rather than source-identical |
| population and fp | Tanuki/ecology, community, world; mutable C simulation rather than Lisp persistent maps |
| leaf-audio | Leaf/audio and score_io |
| leaf-mobile | Android scaffold retained; PC is current release target |

This is a functional mapping, not a claim that every exported Lisp symbol
has a C equivalent. Highest-value unported gaps include additional fxgeo
shape generators, advanced field sampling, full source frame/visibility
partitioning and instanced renderer/material behavior. The C engine
continues to preserve small data structures and separate renderer modules.
