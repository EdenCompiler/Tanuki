;;;; frame.lisp — LAYER 3: the render protocol.
;;;;
;;;; This file is the ENTIRE contract between the engine and any renderer. Each tick the
;;;; game turns its state into one immutable FRAME — a plain description of what the world
;;;; looks like at that instant — and hands it to a renderer. The renderer never reads game
;;;; state; the game never calls a graphics API. Swap the OpenGL backend for Vulkan, a
;;;; software rasteriser, or a test that just counts draw calls, and nothing else changes.

(in-package :leaf)
(declaim-fast)

(export-api pack-instances batch-of camera-view camera-projection-view ui-rect ui-text ui-text-width
            +instance-floats+)

(defconstant +instance-floats+ 24 "Per instance: mat4 (16) + colour (4) + params (4).")

;;; --- Draw instances: one copy of a mesh -------------------------------------------------------

(define-record draw-inst (:export t)
  "One placed copy of a mesh. PARAMS depend on the material.
  :toon :glow :ribbon :terrain :water   (emissive corruptible sway reserved)
    emissive    0..1+  self-lit amount (lanterns, glyph orbs)
    corruptible 0..1   how strongly the ink-blight desaturates this object when not restored
    sway        0..1   wind movement amount (leaves, grass)
  :shell :energy (the effect materials, see fxgeo.lisp)   (glow melt seed aux)
    glow        0..    brightness multiplier
    melt        0..1   how much of the shape the noisy dissolve has eaten (0 whole, 1 gone)
    seed        any    varies the flowing light and the dissolve from one instance to the next
    aux         :energy the half-width of a ribbon in world units;  :shell how much the rim shines (0 flat, 1 hollow glass)
  :ink-seal :spell-coat (intensity, normalized age, seed, family 0..6)
    Alpha-over procedural pigment and translucent elemental surfaces."
  (matrix (mat4-identity) :type mat4)
  (color (v4 1 1 1 1) :type v4)
  (params (v4 0 1 0 0) :type v4))

(defun pack-instances (insts)
  "Flatten a list of DRAW-INSTs into the float array the GPU wants (done once per batch)."
  (let ((data (make-array (* +instance-floats+ (length insts)) :element-type 'single-float)) (o 0))
    (declare (type fixnum o))
    (dolist (inst insts data)
      (replace data (draw-inst-matrix inst) :start1 o)
      (write-v4! data (+ o 16) (draw-inst-color inst))
      (write-v4! data (+ o 20) (draw-inst-params inst))
      (incf o +instance-floats+))))

(define-record batch (:export t)
  "All instances of ONE mesh drawn with ONE material. DATA is a packed float array.
The renderer caches GPU buffers by KEY and re-uploads only when DATA is not EQ to what it
saw last time — so static scenery costs nothing per frame, and animated things simply
build a new array.
MATERIAL: :toon (lit, inked outline) :glow (additive emissive) :terrain :ribbon (double-sided glow)
  :shell (additive effect surface: rim light, flowing light, dissolve)  :energy (additive camera-facing ribbons: bolts, beams, trails)
:ink-seal, :spell-coat, :spell-volume and :vortex are depth-tested alpha-over procedural VFX.
:spell-volume params = (opacity, visual phase, seed, family).
:vortex params = (strength, simulation age, swirl seed, arcane flag).
SURFACE: a SURFACE record (surface.lisp) giving the toon material its roughness, patterns, maps...; NIL is the plain matte look."
  (key nil) (mesh nil) (material :toon) (surface nil)
  (data (make-array 0 :element-type 'single-float) :type (simple-array single-float (*)))
  (count 0 :type fixnum)
  (outline 0f0 :type single-float))

(defun batch-of (key mesh material insts &key (outline 0f0) surface)
  (make-batch :key key :mesh mesh :material material :outline outline :surface surface
              :data (pack-instances insts) :count (length insts)))

;;; --- Camera ---------------------------------------------------------------------------------------

(define-record camera (:export t)
  (eye (v3 0 8 14) :type v3) (target (v3 0 1 0) :type v3)
  (fov 0.9f0 :type single-float) (near 0.15f0 :type single-float) (far 500f0 :type single-float))

(defun camera-view (camera)
  (mat4-look-at (camera-eye camera) (camera-target camera) (v3 0 1 0)))

(defun camera-projection-view (camera aspect)
  "Returns (values projection view)."
  (values (mat4-perspective (camera-fov camera) aspect (camera-near camera) (camera-far camera))
          (camera-view camera)))

;;; --- Lighting, atmosphere, effects -----------------------------------------------------------------

(define-record atmosphere (:export t)
  "Everything about the sky and light. SUN-DIR points *toward* the light (here, the moon)."
  (sun-dir (v3-norm (v3 -0.4 0.7 -0.5)) :type v3)
  (sun-color (v4 0.75 0.8 1.1 1) :type v4)
  (ambient (v4 0.25 0.27 0.4 1) :type v4)
  (fog-color (v4 0.12 0.1 0.2 1) :type v4)
  (fog-density 0.012f0 :type single-float)
  ;; x: floor altitude, y: falloff per world unit, z: uniform-air fraction,
  ;; w: blend of path-integrated height fog (0 preserves legacy appearance).
  (fog-layer (v4 -2 .075 .35 .65) :type v4)
  ;; Clouds: coverage, opacity, world-space scale, wind drift speed.
  (clouds (v4 .38 .68 .035 .55) :type v4)
  ;; Wind x/z, wave amplitude, speed. No geometric displacement/collision.
  (water-motion (v4 .8 .45 .65 1) :type v4)
  (horizon (v4 0.35 0.2 0.45 1) :type v4)
  (zenith (v4 0.02 0.03 0.12 1) :type v4)
  (stars 1f0 :type single-float)
  (moon-size 0.045f0 :type single-float)
  (water-level -1.5f0 :type single-float)
  (water-color (v4 0.05 0.12 0.2 1) :type v4)
  (shadow-extent 38f0 :type single-float)
  (restoration 0f0 :type single-float)
  (season (v4 1 0 0 0) :type v4))

(define-record point-light (:export t)
  (position (v3 0 0 0) :type v3) (color (v4 1 0.7 0.3 1) :type v4) (radius 8f0 :type single-float))

(define-record emitter (:export t)
  "GPU particles. Every particle is a pure function of (emitter, time, index), so the CPU
sends one tiny record and the vertex shader does the rest.
KIND: :firefly :spark :bloom :curse :leaf  — and :ember (rising sparks that cool), :smoke (soft puffs), :streak (a spark drawn as the line it
travels), :petal (tumbling petals), :star (four-pointed twinkles), :glyph (magic punctuation), :droplet, :iceflake, :flame, :ink-fleck, :rune-spark (shader-shaped particles), :rain and :snow (a column of weather: SPEED is
its height, GRAVITY the seconds a drop takes to fall). See the particle shader."
  (kind :spark) (origin (v3 0 0 0) :type v3)
  (start 0f0 :type single-float)       ; world time the emitter began (age = time - start)
  (duration 0f0 :type single-float)    ; 0 = loop forever
  (count 64 :type fixnum)
  (radius 1f0 :type single-float) (size 0.1f0 :type single-float)
  (speed 1f0 :type single-float) (gravity 0f0 :type single-float)
  (color-a (v4 1 1 1 1) :type v4) (color-b (v4 1 1 1 0) :type v4)
  (seed 1f0 :type single-float))

(define-record postfx (:export t)
  (exposure 1f0 :type single-float) (bloom 0.55f0 :type single-float)
  (vignette 0.4f0 :type single-float) (grain 0.03f0 :type single-float)
  (saturation 1f0 :type single-float) (tint (v4 1 1 1 1) :type v4)
  ;; Optional luminance-preserving contrast and split tone; defaults neutral.
  (contrast 1f0 :type single-float)
  (shadow-tint (v4 1 1 1 0) :type v4)
  (highlight-tint (v4 1 1 1 0) :type v4)
  (moon-time 0f0 :type single-float)   ; >0 while the spell stepper runs (slow-motion look)
  (aberration 0f0 :type single-float)  ; chromatic aberration: red and blue pulled apart toward the edges (0.004 is a hit, 0.015 a blast)
  (radial 0f0 :type single-float)      ; radial blur toward FOCUS: speed lines (0.05 is a lunge, 0.2 is a hyperjump)
  (focus (v2 0.5 0.5) :type v2)        ; where aberration and radial blur are centred, in 0..1 screen space (y up)
  (shock (v4 0.5 0.5 0 0) :type v4)    ; a shock wave: (centre-x centre-y radius strength); radius in screen heights, strength about 0.03
  (flash 0f0 :type single-float))      ; light added over everything: 0 none, 1 white-out

(define-record frame (:export t)
  "One instant of the world, ready to draw. Immutable."
  (time 0f0 :type single-float)
  (camera (make-camera) :type camera)
  (atmosphere (make-atmosphere) :type atmosphere)
  (batches '() :type list)
  (lights '() :type list)             ; list of POINT-LIGHT (renderer uses the nearest 8)
  (zones '() :type list)              ; list of V4 (x y z radius): where the world is restored
  (emitters '() :type list)
  (postfx (make-postfx) :type postfx)
  (ui '() :type list)                 ; see UI-RECT / UI-TEXT
  (capture nil))                      ; a file name: the renderer saves this picture there, once, the first time it draws a frame that asks

;;; --- UI items: plain lists in a virtual 1280x720 space (origin top-left) -------------------------------

(defun ui-rect (x y w h color) (list :rect x y w h color))
(defvar *ui-text-transform* nil "Optional pure localization function for one UI frame.")
(export '*ui-text-transform*)
(defun ui-display-string (string) (if *ui-text-transform* (funcall *ui-text-transform* string) string))
(defun ui-text (x y scale string color) (list :text x y scale (ui-display-string string) color))
(defun ui-text-width (string scale) (* scale 6f0 (length (ui-display-string string))))

;; Vector UI items are ordinary frame data and can be rendered by any backend.
(export-api ui-round ui-disc ui-poly)
(defun ui-round (x y w h r color) (list :round x y w h r color))
(defun ui-disc (x y radius color) (list :disc x y radius color))
(defun ui-poly (points color) (list :poly points color))

;; Three exact vector vertices, with independent painted colors. Useful for
;; cartographic gradient terrain, continuous meters and other native UI.
(export-api ui-gradient-triangle)
(defun ui-gradient-triangle (points colors)
  (list :gradient-triangle points colors))
