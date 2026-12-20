;;;; Tea House — an example mod for the modelling vocabulary: a teapot sculpted from solids, a table forged from primitives, a glaze painted
;;;; with the texture DSL, and a tea set that puts them together.
;;;;
;;;;   (geo-solid solid ...)      mesh a signed-distance SOLID: spheres, capsules and boxes blended together with smooth unions
;;;;   (forge :key (box ...) ...)  a recipe for a mesh: a generator, then steps that move, bend, round, paint ...
;;;;   (texture-colour ...)        a colour texture baked from FIELD-* functions; (texture-normal ...) turns a height field into a normal map
;;;;   (surface-preset :jade ...)  a material: how rough, how shiny, which maps; (add-surface ...) lets models name it with :surface
;;;;   (each (i 3) (part ...))     three copies of a part, I the number of the copy
;;;;   (occlude :radius r)         bake ambient occlusion into a mesh: the underside of the table top and the feet of its legs go darker
;;;; Everything above is a pure function: the same arguments always make the same teapot.

(define-model tea-set-model (time pour)
  (part table :mesh :tea-table :at (0 0 0) :color (rgb 1 1 1) :surface :lacquer-table)
  (part pot :mesh :teapot :at (0 1.08 -0.1) :rot (0 0.5 (* -0.25 pour)) :scale (1 1 1) :color (rgb 1 1 1) :surface :celadon)
  (each (i 3)
    (part cup :mesh :teacup :at ((* 0.5 (- i 1)) 0.82 0.7) :rot (0 (* 0.8 i) 0) :color (rgb 1 1 1) :surface :celadon))
  ;; steam rises from the spout while tea is poured, and from the pot's lid otherwise
  (each (i 3)
    (part steam :mesh :sphere :at ((* 0.05 (sin (+ (* time 1.5) i))) (+ 1.5 (* 0.16 i) (* 0.05 (sin (+ (* time 2.0) i)))) -0.1)
                :scale ((* 0.05 (+ 1 i)) 0.05 (* 0.05 (+ 1 i))) :color (rgb 1 1 1) :emissive 0.35 :corruptible 0.0 :material :glow)))

(define-mod tea-house (:author "Dev" :license "MIT" :version "1.0" :requires (core)
                       :doc "A tea set waits beside the first path. It is the mod to copy when you want to model something with Leaf's atelier.")

  ;; ---- the glaze: a pale green ground with a crackle of fine cells, baked once on the GPU the first time it is drawn -------------------
  (add-surface (surface-preset :jade :name :celadon :pattern :none :map-scale 2 :roughness 0.22
                               :albedo-map (texture-colour :celadon-albedo 128
                                                           (tex-ramp (field-add (field-fbm 4 :octaves 3 :seed 21) (field-mul (field-cells 9 :seed 3) 0.25))
                                                                     (list (list 0.0 (rgb 0.55 0.72 0.62)) (list 1.0 (rgb 0.86 0.95 0.88)))))))
  (add-surface (surface-preset :wood :name :lacquer-table :pattern-colour (rgb 0.1 0.03 0.02) :roughness 0.35 :specular 0.5))

  ;; ---- shapes ----------------------------------------------------------------------------------------------------------------------------
  ;; A teapot is a belly, a lid and a knob, a spout and a handle, melted together where they meet.
  (add-mesh :teapot
            (mesh-occlude
             (geo-solid (solid-smooth-union 0.06
                                           (solid-ellipsoid 0.34 0.26 0.34)
                                           (solid-move (solid-ellipsoid 0.2 0.05 0.2) 0 0.25 0)
                                           (solid-move (solid-sphere 0.045) 0 0.33 0)
                                           (solid-chain (list (v3 0.28 0.0 0) (v3 0.42 0.12 0) (v3 0.54 0.3 0)) '(0.09 0.055 0.04))
                                           (solid-chain (list (v3 -0.28 0.17 0) (v3 -0.5 0.2 0) (v3 -0.52 -0.02 0) (v3 -0.3 -0.12 0)) '(0.045 0.045 0.045 0.045)))
                       :bounds '(-0.7 -0.4 -0.45 0.7 0.5 0.45) :resolution 56 :key :teapot)
             :radius 0.12 :darken 0.55))
  (add-mesh :teacup
            (geo-solid (solid-subtract (solid-round-cone 0 0.07 0 0 0.2 0 0.08 0.13)
                                       (solid-move (solid-sphere 0.105) 0 0.235 0) :blend 0.012)
                       :bounds '(-0.17 -0.02 -0.17 0.17 0.3 0.17) :resolution 72 :key :teacup))
  ;; A table is a slab with four legs; MESH-PAINT darkens the underside so it reads as shadowed even before the light does.
  (add-mesh :tea-table
            (forge :tea-table (box 1.5 0.07 1.1 :radius 0.02)
                   (move 0 0.78 0)
                   (add (box 0.07 0.78 0.07) (move 0.65 0.39 0.45))
                   (add (box 0.07 0.78 0.07) (move -0.65 0.39 0.45))
                   (add (box 0.07 0.78 0.07) (move 0.65 0.39 -0.45))
                   (add (box 0.07 0.78 0.07) (move -0.65 0.39 -0.45))
                   (paint (paint-gradient :y 0.0 0.8 (rgb 0.55 0.5 0.5) (rgb 1 1 1)))
                   (occlude :radius 0.35 :darken 0.6)))

  (add-model :tea-set (lambda (e root time since)
                        (declare (ignore e since))
                        (tea-set-model root time (max 0.0 (sin (* time 0.5))))))
  (add-placement :tea-set 7.0 5.0))
