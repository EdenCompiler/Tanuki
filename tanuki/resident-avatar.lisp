;;;; resident-avatar.lisp — shared code-generated character components.
(in-package :tanuki)

(defun resident-head-solid (species)
  (ecase species
    (:tanuki (solid-stretch (tanuki-head-solid) 1.22 1.24 1.24))
    (:fox (solid-smooth-union 0.085
            (solid-ellipsoid .35 .30 .31)
            (solid-move (solid-ellipsoid .23 .14 .26) 0 -.065 .22)
            (solid-move (solid-ellipsoid .13 .095 .11) 0 -.08 .40)))
    (:wolf (solid-smooth-union .075 (solid-ellipsoid .35 .29 .34)
             (solid-move (solid-ellipsoid .22 .145 .28) 0 -.070 .28)
             (solid-move (solid-ellipsoid .14 .095 .10) 0 -.09 .48)))
    (:deer (solid-smooth-union .060 (solid-ellipsoid .215 .30 .27)
             (solid-move (solid-ellipsoid .155 .13 .28) 0 -.11 .24)
             (solid-move (solid-ellipsoid .10 .09 .14) 0 -.15 .43)))
    (:hare (solid-smooth-union .075
             (solid-ellipsoid .33 .34 .29)
             (solid-move (solid-ellipsoid .23 .17 .20) 0 -.095 .17)))
    (:otter (solid-smooth-union .075
              (solid-ellipsoid .35 .31 .29)
              (solid-move (solid-ellipsoid .25 .16 .20) 0 -.085 .19)))
    (:frog (solid-smooth-union .065
             (solid-ellipsoid .45 .29 .31)
             (solid-move (solid-ellipsoid .145 .16 .145) .255 .19 .13)
             (solid-move (solid-ellipsoid .145 .16 .145) -.255 .19 .13)))))
(defun resident-head-key (species &optional low)
  (intern (format nil "NPC-HEAD-~A~A" (symbol-name species) (if low "-LOW" "")) :keyword))
(defun resident-head-mesh (species resolution low)
  (let* ((solid (resident-head-solid species))
         (mesh (geo-implicit solid :bounds '(-.58 -.45 -.48 .58 .51 .72) :resolution resolution :edge-margin .06
                                   :key (resident-head-key species low)))
         (base (case species (:tanuki (rgb .52 .34 .20)) (:fox (rgb .94 .57 .27))
                     (:wolf (rgb .48 .49 .52)) (:deer (rgb .68 .47 .29)) (:hare (rgb .91 .83 .72)) (:otter (rgb .66 .46 .33)) (t (rgb .55 .78 .48)))))
    (mesh-paint mesh
      (paint-mix (paint-solid base) (paint-solid (rgb .98 .90 .70))
                 (lambda (x y z) (declare (ignore x))
                   (* (smoothstep .09 .33 z) (- 1.0 (smoothstep -.03 .14 y))))))))
(defun resident-lock-mesh ()
  (forge :npc-hair-lock
    (flex-sweep (path-through (list (v3 0 0 0) (v3 -.018 -.12 .014) (v3 .015 -.23 .028) (v3 .027 -.31 .045)))
      (lambda (u a) (values (* (+ .015 (* .040 (sin (* +pi+ u)))) (cos a))
                            (* (+ .012 (* .025 (sin (* +pi+ u)))) (sin a))))
      :steps 20 :segments 16)))
(defun resident-apron-mesh ()
  (let ((grid (loop for j below 4 for y = (* -0.36 (/ j 3.0))
                    collect (loop for i below 4 for x = (* (- i 1.5) (/ (+ .30 (* j .045)) 3.0))
                                  collect (list x y (+ .02 (* .055 (- 1.0 (abs (/ x .20)))) (* .012 (sin (* i 1.6)))))))))
    (forge :npc-apron (bezier-shell grid .017 :u-steps 12 :v-steps 16))))
(defun resident-staff-mesh ()
  (forge :npc-walking-staff
    (flex-sweep (path-through (list (v3 0 -.6 0) (v3 -.01 -.20 0) (v3 .018 .22 .01) (v3 .025 .65 .02)))
      (lambda (u a) (let ((r (+ .018 (* .009 (- 1.0 u)))))
                      (values (* r (cos a)) (* r (sin a))))) :steps 18 :segments 12)
    (paint (paint-noise (rgb .41 .26 .15) (rgb .68 .47 .25) :scale 5 :seed 17))))
(defun resident-cape-mesh ()
  ;; Curved shoulder cape with a real closed thickness and softly flared hem.
  (let ((grid (loop for j below 4 for y = (* -.43 (/ j 3.0))
                    collect (loop for i below 4 for f = (- (* 2.0 (/ i 3.0)) 1.0)
                                  collect (list (* f (+ .19 (* j .048))) y
                                                (+ -.21 (* -.15 (- 1.0 (* f f))) (* -.02 j)))))))
    (forge :npc-cape (bezier-shell grid .018 :u-steps 12 :v-steps 16))))
(defparameter +resident-meshes+
  (leaf::with-baked-mesh-group :resident
    (append
   (loop for species in '(:tanuki :fox :hare :otter :frog :wolf :deer)
         append (list (resident-head-mesh species 38 nil) (resident-head-mesh species 22 t)))
   (list (resident-lock-mesh) (resident-apron-mesh) (resident-staff-mesh) (resident-cape-mesh)
         (forge :npc-glasses-ring (torus .044 .005 :segments 28 :sides 10) (turn (/ +pi+ 2) 0 0))
         (forge :npc-book (box .14 .21 .045 :radius .008))
         (forge :npc-basket (lathe '((0 0) (.10 0 :sharp) (.13 .10) (.14 .16 :sharp) (.12 .16 :sharp) (.10 .03) (0 .03 :sharp)) :segments 28) (clean :epsilon 1f-5))))))
