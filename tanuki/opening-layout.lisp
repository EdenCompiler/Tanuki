;;;; opening-layout.lisp — an authored landscape grammar for the first clearing.
;;;; Coordinates are world paces, shared by the terrain paint and planting plan.
;;;; Nothing here moves a quest, resource, arena or NPC.
(in-package :tanuki)

(defparameter +opening-walks+
  ;; Center lines from Stone Circle to the old bell, the two shrine approaches,
  ;; and the first ink ring. The lakeside way follows the dry witness trail.
  '(((0.0 8.0) (0.0 5.1) (3.0 8.0) (8.0 13.0) (11.0 16.0)
     (14.0 19.0) (16.0 22.0) (17.5 25.0) (17.5 28.0) (17.0 31.0)
     (18.0 34.0) (20.0 37.0) (22.0 40.0) (23.0 47.0))
    ((0.0 8.0) (-5.0 10.0) (-12.0 13.0) (-19.0 15.0) (-30.0 18.0))
    ((8.0 13.0) (14.0 14.0) (21.0 16.0) (30.0 20.0))
    ((1.0 3.0) (0.0 -1.0) (4.0 -8.0) (10.0 -14.0) (16.0 -20.0))))
(defun opening-segment-distance (x z a b)
  (destructuring-bind (ax az) a
    (destructuring-bind (bx bz) b
      (let* ((dx (- bx ax)) (dz (- bz az))
             (f (clampf (/ (+ (* (- x ax) dx) (* (- z az) dz))
                          (max .0001 (+ (* dx dx) (* dz dz)))) 0.0 1.0)))
        (sqrt (+ (expt (- x (+ ax (* f dx))) 2)
                 (expt (- z (+ az (* f dz))) 2)))))))
(defun opening-walk-distance (x z)
  (loop for walk in +opening-walks+
        minimize (loop for (a b) on walk while b minimize (opening-segment-distance x z a b))))
(defun opening-area-p (x z)
  (and (< -35.0 x 37.0) (< -24.0 z 54.0)))
(defun opening-pigments (x z)
  "R/G weights for worn earth and the stone-circle courtyard. Outside the
   curated district return zero. Distances are evaluated once per terrain vertex."
  (if (not (and (< -41.0 x 43.0) (< -30.0 z 60.0))) (values 0.0 0.0)
      (values (- 1.0 (smoothstep 1.15 4.2 (opening-walk-distance x z)))
              (max (- 1.0 (smoothstep 6.5 10.0 (sqrt (+ (expt (- x 1.5) 2) (expt (- z 3.5) 2)))))
                   (- 1.0 (smoothstep 7.5 10.6 (sqrt (+ (expt (- x 23.0) 2) (expt (- z 43.0) 2)))))))))
(defun paint-opening-terrain (mesh)
  "Encode independent surface masks in the terrain's vertex colours.
   The native terrain shader blends pigments, not a second hovering mesh."
  (mesh-paint mesh (lambda (x y z nx ny nz u v)
                     (declare (ignore y nx ny nz u v))
                     (multiple-value-bind (path court) (opening-pigments x z)
                       (values (- 1.0 (max path (- 1.0 (smoothstep 1.25 4.3 (if (< (+ (* x x) (* z z)) 500000f0) (pilgrim-trail-distance x z) 9999f0))))) (- 1.0 court) 1.0 1.0)))))
(defparameter +opening-groves+
  ;; Dense, asymmetrical groups frame the plaza and leave clear views and routes.
  ;; Each row is a species followed by hand-positioned trunks.
  '((:round (-9.0 -5.0) (-13.5 -2.0) (-16.0 2.0) (-19.0 -3.0)
            (12.5 5.0) (15.0 2.0) (19.0 5.0) (22.0 1.0)
            (-10.0 18.0) (-13.0 21.0) (-15.5 24.0))
    (:pine (-17.0 -7.0) (-22.0 -11.0) (-24.0 -5.0) (20.0 -9.0)
           (25.0 -13.0) (28.0 -8.0) (-17.0 29.0) (-21.0 30.0)
           (39.0 47.0) (42.0 51.0))
    (:rock (-8.5 -2.0) (-14.0 0.0) (14.0 6.5) (19.0 2.5)
           (-11.0 21.0) (-16.0 26.0) (9.0 24.0) (9.0 35.0)
           (34.5 48.0))))
(defparameter +opening-garden-beds+
  '((-10.0 -2.0 3.0) (-15.0 3.0 3.8) (14.5 4.0 3.0)
    (19.0 1.5 4.0) (-13.5 22.0 3.8) (-19.0 28.0 3.6)
    (10.0 23.0 2.5) (10.0 36.0 2.5) (29.0 45.0 3.0)))
(defparameter +opening-lanterns+
  ;; Pairs mark entrances and bends, not an even scatter of glowing objects.
  '((-4.0 8.0) (4.8 7.6) (-7.5 2.0) (9.0 -2.0)
    (11.5 18.5) (18.5 21.0) (20.5 32.5) (24.0 38.5)))

;;; A small tea pavilion: open on all four sides, with a raised roof, weathered
;;; timber and a stone foundation. Bunbuku waits in front of the open entrance.
(define-model opening-teahouse ()
  (:let ((wood (rgb .50 .25 .17)) (stone (rgb .44 .39 .38)) (roof (rgb .32 .22 .25))))
  (each (i 4)
      (part foundation :mesh :sculptor-stone-base :surface :stone :at ((- (* (mod i 2) 4.2) 2.1) .01 (- (* (floor i 2) 3.4) 1.7)) :scale (.49 .40 .49) :color stone :corruptible .45)
      (part column :mesh :cylinder :surface :timber :at ((- (* (mod i 2) 4.2) 2.1) .22 (- (* (floor i 2) 3.4) 1.7)) :scale (.20 2.85 .20) :color wood :corruptible .35))
  (each (i 2)
    (part lintel :mesh :box :surface :timber :at (0 2.96 (- (* i 3.4) 1.7)) :scale (2.46 .16 .19) :color wood :corruptible .35)
    (part side-beam :mesh :box :surface :timber :at ((- (* (mod i 2) 4.2) 2.1) 2.96 0) :scale (.15 .15 1.95) :color wood :corruptible .35))
  (part roof :mesh :frontier-roof :surface :tile :at (0 3.00 0) :scale (2.85 .76 2.28) :color roof :corruptible .4)
  (part ridge :mesh :cylinder :surface :timber :at (0 3.93 -2.30) :rot (1.5708 0 0) :scale (.12 4.60 .12) :color (rgb .57 .34 .20) :corruptible .35)
  (part low-table :mesh :cylinder :surface :timber :at (0 .08 -.65) :scale (.78 .50 .78) :color wood :corruptible .35)
  (part table-top :mesh :cylinder :surface :timber :at (0 .52 -.65) :scale (1.06 .12 1.06) :color (rgb .68 .43 .26) :corruptible .35)
  (each (i 3)
    (part teacup :mesh :frustum :surface :glaze :at ((- (* i .48) .48) .66 -.58) :scale (.17 .18 .17) :color (rgb .63 .78 .63) :corruptible .3))
  (part paper-lamp :mesh :egg :surface :paper :at (0 2.54 1.6) :scale (.32 .45 .32) :color (rgb .97 .67 .36) :emissive .38 :corruptible .12))
