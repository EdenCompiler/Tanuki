;;;; Shader-painted magic layers: pure render descriptions, independent of GL.
;;;; The existing geometry, particles and hit timings remain authoritative.
(in-package :tanuki)

(defun shader-family (hue)
  (case hue (:tide 1) (:frost 2) (:fire 3) ((:storm :bolt) 4) (:leaf 5) (:mirror 6) (otherwise 0)))
(defun pigment-seal (pos radius hue age seed &optional (strength 1.0))
  (let ((r (max .025 (float radius 1.0))))
    (list :inst :disc :ink-seal
          (make-draw-inst :matrix (at-scale pos r 1.0 r) :color (hue-rgb hue :a)
                          :params (v4 (float strength 1.0) (saturate age) (float seed 1.0)
                                      (float (shader-family hue) 1.0))))))
(defun elemental-coat (mesh pos radius height hue age seed &optional (strength .75))
  (let ((r (max .025 (float radius 1.0))) (h (max .025 (float height 1.0))))
    (list :inst mesh :spell-coat
          (make-draw-inst :matrix (at-scale pos r h r) :color (hue-rgb hue :a)
                          :params (v4 (float strength 1.0) (saturate age) (float seed 1.0)
                                      (float (shader-family hue) 1.0))))))
(defun shader-effect-items (v age lens)
  "A maximum of two cheap shader-driven layers per supported effect. Only
actual magical events use seals: physical claws, damage numbers and enemy
telegraphs keep their distinct silhouettes. All ages and dimensions are bounded."
  (let* ((kind (vfx-kind v)) (hue (vfx-hue v)) (progress (art-progress v age))
         (size (clampf (vfx-size v) .1 4.5)) (seed (vfx-seed v))
         (r (* size (+ .42 (* .65 (ease-out progress)))))
         (ground (lens-point lens (if (eq kind :bolt) (vfx-to-x v) (vfx-x v))
                                  (if (eq kind :bolt) (vfx-to-z v) (vfx-z v)) .145))
         (grow (max .06 (smoothstep 0.0 .22 progress))))
    (append
     (case kind
      (:water-splash
       (list (pigment-seal ground (* 1.10 r) :tide progress seed .14)))
      (:ice-bloom
       (list (pigment-seal ground (* 1.18 r) :frost progress seed 1.0)
             (elemental-coat :fx-crystal ground (* .62 size grow) (* 1.15 size grow) :frost progress seed .8)))
      (:ice-fracture
       (list (pigment-seal ground (* 1.30 r) :frost progress seed 1.0)
             (elemental-coat :fx-dome ground (* 1.12 r) (* .45 r) :frost progress seed .65)))
      (:embers
       (list (pigment-seal ground (* .78 r) :fire progress seed .12)))
      ((:thunder-crown :bolt)
       (list (pigment-seal ground (* 1.12 r) :storm progress seed 1.0)
             (elemental-coat :fx-dome ground (* .82 r) (* .70 r) :storm progress seed .74)))
      (:steam-cloud (list (pigment-seal ground (* 1.10 r) :tide progress seed .72)
                          (elemental-coat :fx-dome ground (* .85 r) (* .65 size grow) :steam progress seed .42)))
      (:heal (list (pigment-seal ground (* 1.10 r) :leaf progress seed 1.0)
                   (elemental-coat :fx-dome ground (* .88 r) (* size .80 grow) :leaf progress seed .65)))
      (:dome (list (pigment-seal ground (* 1.11 r) :mirror progress seed 1.0)
                   (elemental-coat :fx-dome ground (* .96 size grow) (* size .86 grow) :mirror progress seed .88)))
      ((:pillar :sigil :runes) (list (pigment-seal ground (* 1.25 r) hue progress seed 1.0)))
      (otherwise nil))
     (when (member kind '(:ice-bloom :ice-fracture :thunder-crown :bolt :heal :pillar :sigil :dome))
       (list (spray (if (member kind '(:embers :ice-fracture :bolt)) :ink-fleck :rune-spark)
                    v (v3+ ground (v3 0 .3 0)) :count 12 :radius (* .45 size)
                    :size .10 :speed (* .9 size) :gravity -2.0 :hue hue :alpha .75))))))
(defun shader-player-aura (w pp time)
  "Persistent protection has a real translucent patterned shell. Ward remains
gold, Mirror remains cool silver. Both follow the player without leaving decals."
  (let ((ward (> (hero-ward-until (world-hero w)) (world-clock w)))
        (mirror (> (world-flag w :mirror-until -1.0) (world-clock w))))
    (append (when ward
              (list (pigment-seal (v3+ pp (v3 0 .12 0)) 1.45 :gold .27 2.0 .80)
                    (elemental-coat :fx-dome pp 1.34 2.0 :gold .25 2.0 .42)))
            (when mirror
              (list (pigment-seal (v3+ pp (v3 0 .14 0)) 1.62 :mirror .27 3.0 .85)
                    (elemental-coat :fx-dome pp 1.5 2.25 :mirror .25 3.0 .50))))))
(defun shader-mandala-item (g hue)
  (let* ((pos (v3+ (player-pos (game-player g)) (v3 0 .17 0)))
         (cast (eq (game-mode g) :cast))
         (r (if cast 1.84 1.38)))
    (pigment-seal pos r hue .28 (if cast 2.0 1.0) (if cast 1.0 .81))))
