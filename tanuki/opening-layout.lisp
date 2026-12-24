;;;; R44 — the Hollow arrival district. One deliberately composed plan for
;;;; grading, paths, paving, scenery, buildings, lamps and physical collision.
(in-package :tanuki)

(defparameter +opening-plaza-centre+ '(0f0 7.5f0))
(defparameter +opening-plaza-radius+ 5.6f0)
(defparameter +opening-teahouse-centre+ '(9.2f0 -1.8f0))
(defparameter +opening-storehouse-centre+ '(17.8f0 -.2f0))
(defparameter +opening-garden-centre+ '(-9.2f0 7.5f0))

;; Main routes radiate from the small square, not from competing little paths.
;; All destinations keep their canonical quest coordinates.
(defparameter +opening-walks+
  '(((0f0 7.5f0) (3.8f0 3.3f0) (7.5f0 1.2f0))
    ((0f0 7.5f0) (-7f0 11f0) (-16f0 13.5f0) (-24f0 16.8f0) (-30f0 18f0))
    ((0f0 7.5f0) (8f0 10.5f0) (17f0 14f0) (24f0 16.8f0) (30f0 20f0))
    ((8f0 10.5f0) (13.5f0 17f0) (16f0 22f0) (17.5f0 28f0) (18f0 34f0) (23f0 43f0) (23f0 47f0))
    ((3.8f0 3.3f0) (5.5f0 -4f0) (10f0 -12f0) (16f0 -20f0))
    ((-4.5f0 5.5f0) (-7f0 3f0) (-10.5f0 -5.5f0))))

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
(defun opening-distance (x z point)
  (sqrt (+ (expt (- x (first point)) 2) (expt (- z (second point)) 2))))
(defun opening-plaza-p (x z)
  (< (opening-distance x z +opening-plaza-centre+) (+ +opening-plaza-radius+ 0.15f0)))
(defun opening-area-p (x z)
  (and (< -48f0 x 48f0) (< -35f0 z 65f0)))
(defun opening-pigments (x z)
  (if (not (and (< -52f0 x 52f0) (< -39f0 z 69f0))) (values 0f0 0f0)
      (values (- 1f0 (smoothstep .95f0 2.65f0 (opening-walk-distance x z)))
              (max (- 1f0 (smoothstep (+ +opening-plaza-radius+ .15f0) (+ +opening-plaza-radius+ 3f0)
                                       (opening-distance x z +opening-plaza-centre+)))
                   (- 1f0 (smoothstep 3.3f0 5.3f0 (opening-distance x z +opening-teahouse-centre+)))
                   (- 1f0 (smoothstep 7.3f0 10f0 (opening-distance x z '(23f0 43f0))))))))
(defun paint-opening-terrain (mesh)
  (mesh-paint mesh (lambda (x y z nx ny nz u v)
                     (declare (ignore y nx ny nz u v))
                     (multiple-value-bind (path court) (opening-pigments x z)
                       (values (- 1f0 (if (opening-area-p x z) path
                                         (max path (- 1f0 (smoothstep 1.25f0 4.3f0 (if (< (+ (* x x) (* z z)) 500000f0) (pilgrim-trail-distance x z) 9999f0))))))
                               (- 1f0 court) 1f0 1f0)))))

;; Tree silhouettes and small planting beds frame the arrival sight line;
;; no plants, rubble or random specimens in the main square or travel lanes.
(defparameter +opening-groves+
  '((:round (-14f0 4f0) (-17f0 6f0) (-16f0 -7f0)
            (22f0 0f0) (25f0 3f0) (20f0 -13f0))
    (:pine (-22f0 -10f0) (-25f0 -13f0) (-30f0 -10f0)
           (28f0 -11f0) (31f0 -14f0) (38f0 40f0) (42f0 44f0))
    (:rock (-19f0 -12f0) (24f0 -16f0) (-34f0 31f0) (37f0 52f0))))
(defparameter +opening-garden-beds+
  '((-13.5f0 4f0 2.1f0) (-16f0 5f0 2f0) (14.3f0 1.2f0 1.5f0)
    (21f0 -4f0 2.4f0) (-21f0 -9f0 2.5f0) (35f0 42f0 2.1f0)))
(defparameter +opening-lanterns+
  ;; Deliberate pairs on the edge of the pedestrian lanes.
  '((-7.1f0 12.8f0) (-7.8f0 8.1f0)
    (6.4f0 12.8f0) (10.4f0 9.3f0)
    (16.1f0 26.2f0) (20.1f0 26.1f0)))

;; Four clear approach posts rather than a fence of repeated columns in the
;; nearest shrines. Other courts preserve their original ten-post layouts.
(defun opening-shrine-angles (shrine)
  (if (member (shrine-id shrine) '(:lantern-court :stone-garden))
      '(0.95f0 2.25f0 4.0f0 5.33f0)
      (loop for i below 10 collect (* +tau+ (/ i 10f0)))))
(defparameter +opening-bell-posts+ '(.92f0 2.12f0 3.83f0 5.1f0))

(define-model opening-plaza ()
  (:let ((stone (rgb .62 .57 .52)) (inlay (rgb .32 .28 .38))))
  (part floor :mesh :disc :at (0 .045 0) :scale (5.55 1 5.55) :surface :stone :color stone)
  (part inner :mesh :disc :at (0 .065 0) :scale (4.8 1 4.8) :surface :stone :color (rgb .74 .68 .59))
  (part centre :mesh :disc :at (0 .078 0) :scale (2.55 1 2.55) :surface :stone :color inlay)
  (part centre-paper :mesh :disc :at (0 .089 0) :scale (2.37 1 2.37) :surface :stone :color stone)
  (each (i 12)
      (part tessera :mesh :box :at ((* 5.13 (cos (* i (/ +tau+ 12)))) .075 (* 5.13 (sin (* i (/ +tau+ 12))))) :rot (0 (- (* i (/ +tau+ 12))) 0)
            :scale (.24 .055 .45) :surface :stone :color inlay))
  (each (i 4)
      (part rune :mesh :box :at ((* 1.75 (cos (* i (/ +tau+ 4)))) .10 (* 1.75 (sin (* i (/ +tau+ 4))))) :rot (0 (- (* i (/ +tau+ 4))) 0)
            :scale (.5 .035 .11) :surface :stone :color inlay)))

;;; Signature teahouse. Its open front faces the square; seats and table
;;; sit in the back half. No decorative object stands on the main walk.
(define-model opening-teahouse ()
  (:let ((wood (rgb .46 .27 .18)) (stone (rgb .47 .44 .41)) (roof (rgb .32 .27 .33))))
  (part deck :mesh :box :surface :timber :at (0 .10 0) :scale (2.8 .10 2.45) :color (rgb .65 .52 .36))
  (each (i 4)
    (part foundation :mesh :sculptor-stone-base :surface :stone :at ((- (* (mod i 2) 4.7) 2.35) .10 (- (* (floor i 2) 3.8) 1.9)) :scale (.49 .28 .49) :color stone)
    (part column :mesh :cylinder :surface :timber :at ((- (* (mod i 2) 4.7) 2.35) .24 (- (* (floor i 2) 3.8) 1.9)) :scale (.22 2.9 .22) :color wood))
  (each (i 2)
    (part lintel :mesh :box :surface :timber :at (0 3.13 (- (* i 3.8) 1.9)) :scale (2.72 .16 .21) :color wood)
    (part beam :mesh :box :surface :timber :at ((- (* i 4.7) 2.35) 3.13 0) :scale (.18 .16 2.25) :color wood))
  (part roof :mesh :frontier-roof :surface :tile :at (0 3.15 0) :scale (3.18 .93 2.65) :color roof)
  (part ridge :mesh :cylinder :surface :tile :at (0 4.17 -2.68) :rot (1.5708 0 0) :scale (.14 5.35 .14) :color roof)
  (each (i 2)
    (part eaves :mesh :box :surface :timber :at ((- (* i 5.9) 2.95) 3.02 0) :scale (.12 .11 2.68) :color wood))
  (part table :mesh :cylinder :surface :timber :at (0 .20 -1.1) :scale (.84 .52 .84) :color wood)
  (part table-top :mesh :cylinder :surface :timber :at (0 .73 -1.1) :scale (.90 .14 .90) :color (rgb .71 .49 .29))
  (each (i 3)
    (part cup :mesh :frustum :surface :glaze :at ((- (* i .48) .48) .87 -1.1) :scale (.17 .18 .17) :color (rgb .63 .78 .63)))
  (each (i 2)
    (part bench :mesh :box :surface :timber :at ((- (* i 2.8) 1.4) .45 -1.34) :scale (.47 .10 .63) :color wood)
    (part bench-leg :mesh :box :surface :timber :at ((- (* i 2.8) 1.4) .25 -1.34) :scale (.30 .25 .20) :color stone))
  (part paper-lamp :mesh :egg :surface :paper :at (0 2.76 .9) :scale (.34 .45 .34) :color (rgb .97 .67 .36) :emissive .30))

(define-model opening-storehouse ()
  (:let ((wood (rgb .48 .28 .18)) (plaster (rgb .79 .71 .57)) (roof (rgb .36 .28 .31))))
  (part foundation :mesh :box :at (0 .16 0) :scale (2.2 .18 1.8) :surface :stone :color (rgb .47 .44 .40))
  (part walls :mesh :box :at (0 1.64 0) :scale (2.02 1.32 1.6) :surface :painted-plaster :color plaster)
  (each (i 4)
    (part upright :mesh :box :at ((- (* (mod i 2) 3.9) 1.95) 1.66 (- (* (floor i 2) 3.1) 1.55)) :scale (.12 1.34 .12) :surface :timber :color wood))
  (part door :mesh :box :at (0 1.10 1.63) :scale (.53 .85 .06) :surface :timber :color wood)
  (each (i 2)
    (part window :mesh :box :at ((- (* i 2.6) 1.3) 1.77 1.63) :scale (.38 .36 .07) :surface :timber :color wood))
  (part roof :mesh :frontier-roof :surface :tile :at (0 2.93 0) :scale (2.52 .82 2.01) :color roof)
  (part step :mesh :box :at (0 .19 1.97) :scale (.75 .16 .40) :surface :stone :color (rgb .53 .49 .42)))

;;; Low gate to the first shrine; visible silhouette without solid railings.
(define-model opening-route-gate ()
  (:let ((wood (rgb .54 .29 .21)) (stone (rgb .50 .46 .41))))
  (each (i 2)
    (part base :mesh :sculptor-stone-base :surface :stone :at ((- (* i 3.4) 1.7) 0 0) :scale (.36 .24 .36) :color stone)
    (part post :mesh :box :surface :timber :at ((- (* i 3.4) 1.7) 1.23 0) :scale (.17 1.15 .17) :color wood))
  (part lintel :mesh :box :surface :timber :at (0 2.42 0) :scale (2.1 .13 .20) :color wood)
  (part lower-beam :mesh :box :surface :timber :at (0 1.98 0) :scale (1.86 .095 .15) :color wood)
  (part crest :mesh :box :surface :timber :at (0 2.23 .13) :scale (.3 .35 .08) :color (rgb .74 .53 .31)))

;;; The plum spirit's tended circular bed and two small directional waymarkers.
(define-model opening-garden ()
  (part bed :mesh :disc :at (0 .045 0) :scale (3.05 1 3.05) :surface :leaf :color (rgb .32 .49 .23))
  (part path :mesh :disc :at (0 .057 0) :scale (1.5 1 1.5) :surface :stone :color (rgb .65 .60 .49))
  (each (i 5)
    (part edge :mesh :sculptor-stone-base
          :at ((* 2.78 (cos (+ 1.25 (* i .53)))) .08 (* 2.78 (sin (+ 1.25 (* i .53)))))
          :scale (.30 .20 .30) :surface :stone :color (rgb .53 .5 .43))))
(define-model opening-waypost (direction)
  (part base :mesh :sculptor-stone-base :surface :stone :scale (.28 .19 .28) :color (rgb .52 .49 .43))
  (part post :mesh :box :surface :timber :at (0 .83 0) :scale (.1 .77 .1) :color (rgb .47 .28 .18))
  (part board :mesh :box :surface :timber :at ((* .33 direction) 1.46 0) :scale (.52 .15 .065) :color (rgb .74 .57 .35))
  (part arrow :mesh :box :surface :timber :at ((* .79 direction) 1.46 0) :rot (0 0 .7854) :scale (.16 .16 .068) :color (rgb .82 .66 .39)))
