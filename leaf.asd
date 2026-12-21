;;;; leaf.asd — the engine. Zero dependencies, zero graphics: everything in here is
;;;; plain Lisp that runs (and is tested) without a GPU or a window.

(asdf:defsystem :leaf
  :description "Leaf: a layered, function-oriented game-engine toolkit in Common Lisp"
  :author "Tanuki project"
  :license "MIT"
  :version "0.7.0"
  :serial t
  :pathname "leaf/"
  :components
  ((:file "package")
   ;; Layer 1 — language toolkit
   (:file "fp")            ; compose/pipe, persistent maps, immutable records
   (:file "micro")         ; DSL: micro structs (unboxed single-float structs)
   (:file "scalar")        ; scalar math, easing, springs
   (:file "noise")         ; hashing, noise, pure random numbers
   (:file "worldgen")     ; seeded generation fields
   (:file "field")         ; noise in space, noise that tiles
   ;; Layer 2 — math compilers
   (:file "vexpr")         ; DSL: vector-expression compiler (scalar replacement)
   (:file "vec")           ; v2 v3 v4 quat, written in the vexpr DSL
   (:file "mat4")          ; DSL: unrolled 4x4 matrix operations
   (:file "spatial")      ; shared broadphase and scene partition queries
   (:file "geometry")
   (:file "motion")      ; curves, SDFs, rays, collision helpers
   ;; Layer 3 — engine services
   (:file "mesh")          ; procedural meshes from parametric surfaces
   (:file "mobile-cache")    ; portable code-generated geometry cache for mobile
   (:file "sculpt")        ; shaping meshes: lathe, tube, pillow, deformers, normals
   (:file "shape2d")       ; flat outlines: rounded rects, stars, Bezier paths, ear clipping
   (:file "atelier")       ; the modelling DSL: primitives, extrude, sweep, loft, FORGE recipes
   (:file "topology")      ; welded topology, repair, crease normals, Loop subdivision and OBJ
   (:file "foundry")       ; multi-contour profiles and cubic curved shells
   (:file "detail")        ; relief sculpting, morph lofts, deformation cages, radial and surface detail
   (:file "painting")      ; vertex paint, cavity shading, relaxing, UV projections
   (:file "solid")         ; signed-distance sculpting: smooth CSG, colour, surface-nets meshing
   (:file "organic")       ; robust implicit meshing, branching armatures, flexible sweeps and skinning
   (:file "precision")     ; annular profiles, beveled gears, flutes and masonry panels
   (:file "skeleton")      ; joint hierarchy, animation clips, blending and sockets
   (:file "morph")         ; relative position/normal morph targets
   (:file "architect")     ; scope/shape grammar and reusable architecture geometry
   (:file "population")    ; deterministic traits, schedules and rectilinear navigation
   (:file "shapes")        ; the catalogue of unit shapes built with all of the above
   (:file "fxgeo")         ; the geometry of effects: arcs, shells, shafts, knots, shards, ribbons, lightning
   (:file "texture")       ; textures made of functions: fields, colour ramps, baked maps
   (:file "surface")
   (:file "illustration")       ; materials: roughness, metalness, patterns, maps; presets
   (:file "frame")         ; the render protocol: immutable "frame packets"
   (:file "glsl")          ; DSL: s-expressions -> GLSL
   (:file "model")         ; DSL: animated part models -> instances
   (:file "input")         ; immutable input snapshots
   (:file "loop")          ; fixed-timestep clock and the generic game loop
   (:file "mods")          ; sandboxed mod reader and mod ordering
   (:file "test"))         ; tiny test framework
  :in-order-to ((test-op (test-op :leaf/tests))))

(asdf:defsystem :leaf/tests
  :depends-on (:leaf)
  :serial t
  :pathname "tests/"
  :components ((:file "leaf-tests") (:file "atelier-tests") (:file "material-tests") (:file "fx-tests") (:file "engine-upgrade-tests") (:file "skeleton-tests") (:file "spatial-tests"))
  :perform (test-op (o c) (uiop:symbol-call :leaf-tests :run)))
