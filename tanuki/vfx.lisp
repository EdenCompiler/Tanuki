;;;; vfx.lisp — visual effects: bursts, rings, bolts, floating numbers, and the auras that show what a foe is doing to you.
;;;;
;;;; Two kinds of thing are drawn here, and neither one ever changes the game.
;;;;
;;;;   VFX RECORDS live in the world (see world.lisp). A spell, a blow or a hurt makes one with the effect
;;;;   (:vfx kind x z ...), which is only data, so effects come and go with everything else the world holds. Each kind
;;;;   has a PAINTER, a function  (vfx age lens) -> items,  registered with ADD-VFX. A painter is a pure function of how
;;;;   old the effect is; it knows nothing about the game, only about a LENS: how high the ground is at a point and where
;;;;   a point lands on the screen. (Both are passed in as functions, so painters can be tried out with nothing at all.)
;;;;
;;;;   AURAS are not stored anywhere. They are worked out each frame from what the entities already say about
;;;;   themselves: a burning foe has :burn-until, a marked one :mark-until, a foe winding up a blow has a :windup phase and
;;;;   perhaps a :tele- shape that says where the blow will land. The warning you see is the same number the foe's brain uses.
;;;;
;;;; An ITEM is one of  (:inst mesh material draw-inst)  (:spray emitter)  (:label ui-item); VFX-FRAME sorts them into the
;;;; batches, emitters and UI items a frame is made of.

(in-package :tanuki)

;;; --- Colour -------------------------------------------------------------------------------------------------------------------

(defparameter +vfx-hues+
  '((:gold   (1.00 0.73 0.28) (0.89 0.41 0.12))
    (:fire   (1.00 0.49 0.13) (1.00 0.16 0.047))
    (:spark  (1.00 0.96 0.75) (1.00 0.72 0.30))
    (:moon   (0.48 0.76 1.00) (0.33 0.47 0.92))
    (:bolt   (0.26 0.65 1.00) (0.18 0.40 0.96))
    (:leaf   (0.65 1.00 0.65) (0.30 0.85 0.55))
    (:ink    (0.60 0.30 0.90) (0.18 0.06 0.32))
    (:blood  (1.00 0.45 0.55) (0.85 0.12 0.28))
    (:earth  (0.95 0.74 0.42) (0.62 0.42 0.26))
    (:dust   (0.90 0.85 0.76) (0.58 0.55 0.52))
    (:mirror (0.88 1.00 1.00) (0.55 0.88 1.00))
    (:tide (0.24 0.93 0.98) (0.10 0.50 0.76))
    (:frost (0.83 1.00 1.00) (0.43 0.70 0.96))
    (:steam (1.00 0.92 0.76) (0.70 0.65 0.60))
    (:storm (0.87 0.65 1.00) (0.26 0.52 1.00)))
  "Every colour pair an effect may be painted in: (name (r g b) (r g b)). A pair is the start and the end of a fade.")

(defun hue-rgb (hue which)
  "HUE's colour: WHICH is :A (the bright start) or :B (the darker end), an opaque V4."
  (destructuring-bind (a b) (cdr (or (assoc hue +vfx-hues+) (assoc :gold +vfx-hues+)))
    (destructuring-bind (r g bl) (if (eq which :a) a b) (rgb (float r 1.0) (float g 1.0) (float bl 1.0)))))

(defun hue-tint (hue which alpha)
  "HUE's colour with ALPHA, for particles."
  (color-with-alpha (hue-rgb hue which) (float alpha 1.0)))

;;; --- Sprays: the particle recipes the painters share ---------------------------------------------------------------------------------

(defun spray (kind v origin &key (count 12) (radius 1.0) (size 0.1) (speed 1.0) (gravity 0.0) (hue (vfx-hue v)) (alpha 1.0) (duration (vfx-life v)))
  "An emitter of KIND at ORIGIN that begins when V did, in V's colours (fading from HUE's bright colour to its dark one)."
  (item-spray (make-emitter :kind kind :origin origin :start (vfx-born v) :duration duration :count count :radius radius :size size :speed speed
                            :gravity gravity :color-a (hue-tint hue :a alpha) :color-b (hue-tint hue :b 0.0) :seed (vfx-seed v))))

(defun smoke-spray (v origin &key (count 8) (radius 0.5) (size 0.4) (speed 1.2) (alpha 0.55))
  "Grey smoke that climbs from ORIGIN."
  (item-spray (make-emitter :kind :smoke :origin origin :start (vfx-born v) :duration (* 1.0 (vfx-life v)) :count count :radius radius :size size :speed speed
                            :color-a (v4 0.62 0.6 0.66 alpha) :color-b (v4 0.25 0.24 0.3 0.0) :seed (+ 3.0 (vfx-seed v)))))

;;; --- The lens ---------------------------------------------------------------------------------------------------------------------

(define-record lens (:export t)
  "What a painter may know of the world it is painting in: GROUND is (x z) -> the height of the ground there, PROJECT is
(v3) -> (screen-x screen-y), or NIL when the point is behind the camera."
  (ground (lambda (x z) (declare (ignore x z)) 0.0)) (project (lambda (p) (declare (ignore p)) nil)))

(defun lens-point (lens x z lift)
  "The world point LIFT above the ground at (X, Z)."
  (v3 (float x 1.0) (float (+ lift (funcall (lens-ground lens) x z)) 1.0) (float z 1.0)))

(defun vfx-origin (v lens) (lens-point lens (vfx-x v) (vfx-z v) (vfx-lift v)))
(defun vfx-target (v lens) (lens-point lens (vfx-to-x v) (vfx-to-z v) (vfx-to-lift v)))

;;; --- Items ------------------------------------------------------------------------------------------------------------------------

(defun item-inst (mesh material matrix color glow)
  "A copy of MESH to draw: GLOW is how brightly it shines (additive materials multiply the colour by it)."
  (list :inst mesh material (make-draw-inst :matrix matrix :color color :params (v4 (float glow 1.0) 0.0 0.0 0.0))))

(defun shell-inst (mesh matrix color glow &key (melt 0.0) (seed 0.0) (rim 0.0))
  "A glassy effect surface (:SHELL): GLOW is its brightness, MELT (0..1) how much of it the noisy dissolve has eaten, SEED varies the flowing
light and the dissolve from one copy to the next, RIM how strongly its edge shines (0 is flat light, 1 is hollow glass)."
  (list :inst mesh :shell (make-draw-inst :matrix matrix :color color :params (v4 (float glow 1.0) (float melt 1.0) (float seed 1.0) (float rim 1.0)))))

(defun ribbon-inst (mesh matrix color glow width &key (melt 0.0) (seed 0.0))
  "A camera-facing ribbon (:ENERGY), WIDTH being half its width in world units wherever the mesh is at its thickest."
  (list :inst mesh :energy (make-draw-inst :matrix matrix :color color :params (v4 (float glow 1.0) (float melt 1.0) (float seed 1.0) (float width 1.0)))))

(defun item-spray (emitter) (list :spray emitter))
(defun item-label (ui-item) (list :label ui-item))

(defun fade-out (age life) (saturate (- 1.0 (/ age (max 0.01 life)))))
(defun ease-out (e) (- 1.0 (* (- 1.0 e) (- 1.0 e))))
(defun scaling (sx sy sz) (v3 (float sx 1.0) (float sy 1.0) (float sz 1.0)))

(defun at-scale (pos sx sy sz) (mat4-trs pos (quat-identity) (scaling sx sy sz)))

(defun aim-rotation (direction)
  "The turn that takes +Y to DIRECTION (a unit V3)."
  (let* ((up (v3 0.0 1.0 0.0)) (axis (v3-cross up direction)) (cosine (max -1.0 (min 1.0 (v3-y direction)))))
    (cond ((> (v3-len axis) 0.0001) (quat-axis-angle axis (acos cosine)))
          ((> cosine 0.0) (quat-identity))
          (t (quat-axis-angle (v3 1.0 0.0 0.0) +pi+)))))

(defun segment-matrix (a b radius)
  "The canonical cylinder spans Y=0..1, radius 1. Place its base at A and its end at B."
  (let* ((d (v3- b a)) (len (max 0.001 (v3-len d))))
    (mat4-trs a (aim-rotation (v3* d (/ 1.0 len))) (scaling radius len radius))))

(defun strand-matrix (a b)
  "The matrix that lays a unit strand (a ribbon or bolt that runs from the origin up to (0 1 0)) from A to B, scaled evenly so its crookedness
grows with its length."
  (let* ((d (v3- b a)) (len (max 0.001 (v3-len d))))
    (mat4-trs a (aim-rotation (v3* d (/ 1.0 len))) (scaling len len len))))

(defun flicker (variants seed age &optional (rate 24.0))
  "One of the VARIANTS (a vector of mesh keys), changing RATE times a second: the shape a bolt has at AGE."
  (aref variants (mod (+ (round seed) (floor (* age rate))) (length variants))))

(defparameter +bolt-meshes+ #(:fx-bolt-0 :fx-bolt-1 :fx-bolt-2 :fx-bolt-3 :fx-bolt-4 :fx-bolt-5) "The shapes a bolt of lightning flickers between.")
(defparameter +beam-meshes+ #(:fx-beam-0 :fx-beam-1 :fx-beam-2) "The ways a beam wavers.")
(defparameter +fork-meshes+ #(:fx-fork-0 :fx-fork-1 :fx-fork-2) "The little cracks that spread from a bolt's feet.")

(defun spin-about-y (angle) (quat-axis-angle (v3 0.0 1.0 0.0) (float angle 1.0)))

(defun jagged-points (a b parts amount seed age)
  "PARTS+1 points from A to B with the middle ones thrown sideways: lightning. The shape changes 24 times a second."
  (let* ((flick (floor (* age 24.0))) (d (v3- b a)) (side (v3-norm (v3 (- (v3-z d)) 0.0 (v3-x d)))))
    (loop for i from 0 to parts
          collect (let* ((u (/ (float i 1.0) parts)) (base (v3-lerp a b u)) (envelope (sin (* +pi+ u)))
                         (jx (- (unit-float (hash2 (+ (round seed) (* 7 i)) flick)) 0.5))
                         (jy (- (unit-float (hash2 (+ (round seed) (* 7 i) 3) flick)) 0.5)))
                    (v3+ base (v3+ (v3* side (* 2.0 amount envelope jx)) (v3 0.0 (* 2.0 amount envelope jy) 0.0)))))))

;;; --- The painters: (vfx age lens) -> items --------------------------------------------------------------------------------

(defun paint-burst (v age lens)
  "A flash that swells into a glassy shell and melts away, a starburst of rays, and a spray of sparks; fire adds embers and smoke, anything else streaks of light and twinkling stars."
  (let* ((life (vfx-life v)) (e (saturate (/ age life))) (o (vfx-origin v lens)) (s (vfx-size v)) (hue (vfx-hue v)) (seed (vfx-seed v))
         (core (* s (+ 0.18 (* 0.4 (ease-out e))))) (reach (* s (+ 0.5 (* 1.1 (ease-out e))))))
    (cond ((eq hue :fire) (art-fire v age lens))
          ((eq hue :tide) (art-water v age lens))
          ((eq hue :frost) (art-fracture v age lens))
          ((eq hue :dust)
           ;; Foot contact is dust, not another magical orb/firework.
           (list (smoke-spray v o :count 6 :radius (* .55f0 s) :size (* .16f0 s)
                                   :speed (* .8f0 s) :alpha .32f0)
                 (spray :streak v o :count 5 :radius (* .55f0 s) :size .055f0
                         :speed (* .75f0 s) :gravity -6f0 :hue :earth :alpha .40f0)))
          (t (append (list (shell-inst :fx-orb (at-scale o core core core) (hue-rgb hue :a) (* 1.4 (- 1.0 e) (- 1.0 e)) :melt (* 0.7 e e) :seed seed :rim 0.5)
                  (ribbon-inst :fx-rays (at-scale o reach reach reach) (hue-rgb hue :a) (* 2.6 (- 1.0 e)) (* 0.07 s (- 1.0 e)) :melt (* 0.8 e) :seed seed)
                  (spray :spark v o :count (round (+ 12 (* 10 s))) :radius (* 1.2 s) :size (* 0.08 (+ 0.6 s)) :speed (* 1.9 s) :gravity -3.0))
            (if (eq hue :fire)
                (list (spray :ember v o :count 18 :radius (* 0.5 s) :size 0.1 :speed (* 2.2 s))
                      (smoke-spray v o :count 7 :radius (* 0.4 s) :size (* 0.3 s) :speed 1.4))
                (list (spray :streak v o :count (round (+ 8 (* 6 s))) :radius 1.0 :size 0.05 :speed (* 3.4 s) :gravity -5.0)
                      (spray :star v o :count 7 :radius (* 0.8 s) :size (* 0.13 (+ 0.5 s)) :duration (* 1.3 life)))))))))

(defun paint-ring (v age lens)
  "A spreading ring; leaf magic adds an airy ink-brush vortex."
  (let* ((life (vfx-life v)) (e (saturate (/ age life))) (r (* (vfx-size v) (+ 0.25 (* 0.75 (ease-out e))))) (o (vfx-origin v lens))
         (hue (vfx-hue v)) (fade (art-fade e)))
    (append (list (shell-inst :fx-ring (at-scale o r 1.0 r) (hue-rgb hue :a) (* 1.55 fade) :melt (* .75 e) :seed (vfx-seed v)))
            (when (eq hue :leaf)
              (list (art-stroke :fx-vortex-stroke o (scaling r .42 r) (* age 4.6) :leaf (* 1.35 fade) .08 4.0)
                    (art-stroke :fx-comet-stroke (v3+ o (v3 0 .36 0)) (scaling r .4 r) (+ 2.1 (* age 4.6)) :leaf (* .75 fade) .05 8.0)
                    (spray :petal v o :count 14 :radius r :size .13 :speed -1.0 :hue :leaf))))))

(defun paint-magical-shock (v age lens)
  "A shock wave: a dome of light rolling outward over two rings of light, a turning magic circle under them, dust thrown up, and streaks of light flung outward."
  (let* ((life (vfx-life v)) (e (saturate (/ age life))) (o (vfx-origin v lens)) (s (vfx-size v)) (hue (vfx-hue v)) (reach (* s (ease-out e))) (seed (vfx-seed v)))
    (list (shell-inst :fx-ring-thin (at-scale o reach 1.0 reach) (hue-rgb hue :a) (* 3.2 (- 1.0 e)) :melt (* 0.7 e) :seed seed)
          (shell-inst :fx-ring-wide (at-scale o (* 0.7 reach) 1.0 (* 0.7 reach)) (hue-rgb hue :b) (* 2.0 (- 1.0 e) (- 1.0 e)) :melt (* 0.9 e) :seed (+ 1.0 seed))
          (shell-inst :fx-dome (at-scale o (* 0.85 reach) (* 0.35 reach) (* 0.85 reach)) (hue-rgb hue :a) (* 1.6 (- 1.0 e) (- 1.0 e)) :melt (* 0.8 e) :seed (+ 2.0 seed) :rim 1.0)
          (item-inst :rune-ring :glow (mat4-trs o (spin-about-y (* 2.5 age)) (scaling (* 0.8 reach) 1.0 (* 0.8 reach))) (hue-rgb hue :b) (* 1.6 (- 1.0 e)))
          (spray :spark v (v3+ o (v3 0.0 0.2 0.0)) :count 22 :radius s :size 0.12 :speed (* 1.5 s) :gravity -2.0 :alpha 0.9)
          (spray :streak v (v3+ o (v3 0.0 0.3 0.0)) :count 20 :radius 1.0 :size 0.06 :speed (* 2.2 s) :gravity -4.0)
          (smoke-spray v o :count 12 :radius (* 0.45 s) :size (* 0.18 (+ 1.0 s)) :speed 0.9 :alpha 0.4))))

(defun paint-shock (v age lens)
  "Physical earth impacts have a traveling ground wave, local soil and
   a dissipating edge, distinct from magic's luminous dome."
  (if (member (vfx-hue v) '(:earth :dust))
      (let* ((e (art-progress v age)) (fade (art-fade e))
             (s (min 8f0 (vfx-size v))) (r (* s (+ .08f0 (* .92f0 (ease-out e)))))
             (o (art-ground v lens .10f0)) (seed (vfx-seed v)))
        (append
         (loop for i below 8 for a = (* +tau+ (/ i 8f0))
               for b = (+ a (* .76f0 (/ +tau+ 8f0)))
               for p = (lens-point lens (+ (vfx-x v) (* r (cos a))) (+ (vfx-z v) (* r (sin a))) .08f0)
               for q = (lens-point lens (+ (vfx-x v) (* r (cos b))) (+ (vfx-z v) (* r (sin b))) .08f0)
               collect (calligraphy-segment p q (* .04f0 (min s 3f0)) :earth (* .80f0 fade) (+ seed i)))
         (list (smoke-spray v o :count 12 :radius (* r .75f0) :size (* .12f0 s) :speed .8f0 :alpha (* .35f0 fade))
               (spray :streak v o :count 12 :radius (* .7f0 r) :size .09f0 :speed (* 1.1f0 s)
                       :gravity -8f0 :hue :earth :alpha .68f0))))
      (paint-magical-shock v age lens)))

(defun paint-pillar (v age lens)
  "A column of light that shoots up, then thins away: a glassy shaft round a white-hot core, two ribbons of light spiralling up it, a magic circle at its foot, stars rising round it."
  (let* ((life (vfx-life v)) (e (saturate (/ age life))) (o (vfx-origin v lens)) (s (vfx-size v)) (hue (vfx-hue v)) (seed (vfx-seed v))
         (height (* 3.4 s (smoothstep 0.0 0.16 e))) (width (* 0.34 s (- 1.0 (* 0.72 e)))) (base (lens-point lens (vfx-x v) (vfx-z v) 0.0))
         (foot (v3 (v3-x o) (v3-y base) (v3-z o))) (fade (- 1.0 e)))
    (list (art-circle (v3+ base (v3 0 .07 0)) (* s (+ .35 (* .6 (ease-out e)))) hue (* 1.15 fade) (* age 1.2) (* .55 e))
          (shell-inst :fx-shaft (at-scale foot width (max 0.01 height) width) (hue-tint hue :a .65) (* 1.05 fade) :melt (* 0.6 e e) :seed seed :rim 0.9)
          (shell-inst :fx-column (at-scale foot (* 0.35 width) (max 0.01 height) (* 0.35 width)) (hue-rgb hue :a) (* 1.45 fade) :melt (* 0.7 e) :seed (+ 1.0 seed))
          (ribbon-inst :fx-helix (mat4-trs foot (spin-about-y (* 3.0 age)) (scaling (* 0.9 width) (max 0.01 height) (* 0.9 width))) (hue-rgb hue :b) (* 2.0 fade) (* 0.06 s) :melt (* 0.5 e) :seed seed)
          (ribbon-inst :fx-helix (mat4-trs foot (spin-about-y (+ 3.14 (* 3.0 age))) (scaling (* 0.9 width) (max 0.01 height) (* 0.9 width))) (hue-rgb hue :a) (* 2.0 fade) (* 0.05 s) :melt (* 0.5 e) :seed (+ 2.0 seed))
          (item-inst :rune-ring :glow (mat4-trs (v3+ base (v3 0.0 0.1 0.0)) (spin-about-y (* 1.8 age))
                                                (scaling (* s (+ 0.4 (* 0.8 e))) 1.0 (* s (+ 0.4 (* 0.8 e))))) (hue-rgb hue :b) (* 2.2 fade))
          (spray :star v (v3+ base (v3 0.0 (* 0.5 height) 0.0)) :count 14 :radius (* 0.9 s) :size 0.16 :duration life)
          (spray :ember v (v3+ base (v3 0.0 0.2 0.0)) :count 14 :radius (* 0.5 s) :size 0.09 :speed (* 2.5 s)))))

(defun paint-bolt (v age lens)
  "Lightning from one point to another: one branching ribbon with a white-hot core and a wide halo, flickering between six shapes, a burst of rays and a flash of light where it lands."
  (let* ((life (vfx-life v)) (e (saturate (/ age life))) (a (vfx-origin v lens)) (b (vfx-target v lens)) (s (vfx-size v)) (hue (vfx-hue v)) (seed (vfx-seed v))
         (strike (strand-matrix a b)) (shape (flicker +bolt-meshes+ (* 7.0 seed) age)) (glow (* 2.4 (- 1.0 e))) (thin (* 0.07 s (- 1.0 (* 0.6 e)))))
    (list (volume-bolt-item a b hue (* .92 (- 1.0 e)) age seed)
          (ribbon-inst shape strike (hue-rgb hue :a) (* .90 glow) thin :melt (* .8 e e) :seed seed)
          (ribbon-inst shape strike (rgb .82 .95 1.0) (* .46 glow) (* .30 thin) :melt (* .82 e e) :seed seed)
          (shell-inst :fx-orb (at-scale b (* 0.19 s) (* 0.19 s) (* 0.19 s)) (hue-rgb hue :b) (* 2.4 (- 1.0 e)) :melt (* 0.6 e) :seed seed :rim 0.6)
          (ribbon-inst :fx-rays (at-scale b (* 0.9 s) (* 0.9 s) (* 0.9 s)) (hue-rgb hue :a) (* 2.0 (- 1.0 e)) (* 0.05 s) :melt (* 0.7 e) :seed (+ 1.0 seed))
          (ribbon-inst (flicker +fork-meshes+ seed age 18.0) (mat4-trs (v3+ b (v3 0.0 0.1 0.0)) (aim-rotation (v3 (cos (* 2.0 seed)) 0.2 (sin (* 2.0 seed)))) (scaling (* 0.9 s) (* 0.9 s) (* 0.9 s)))
                       (hue-rgb hue :a) (* 1.2 glow) (* 0.5 thin) :melt (* 0.6 e) :seed (+ 2.0 seed))
          (spray :streak v b :count 12 :radius 1.0 :size 0.05 :speed (* 2.5 s) :gravity -5.0)
          (spray :spark v a :count 6 :radius (* 0.4 s) :size 0.07 :speed (* 1.2 s) :gravity -2.0))))

(defun paint-beam (v age lens)
  "A wavering thread of light with a helix wound round it, and motes that stream from the far end to the near one (a life drawn out of a foe)."
  (let* ((life (vfx-life v)) (e (saturate (/ age life))) (a (vfx-origin v lens)) (b (vfx-target v lens)) (s (vfx-size v)) (hue (vfx-hue v)) (seed (vfx-seed v))
         (len (max 0.01 (v3-dist a b))) (turn (aim-rotation (v3* (v3- b a) (/ 1.0 len)))) (fade (- 1.0 e)))
    (append (list (ribbon-inst (flicker +beam-meshes+ (* 5.0 seed) age 9.0) (strand-matrix a b) (hue-rgb hue :b) (* 2.2 fade) (* 0.07 s) :melt (* 0.6 e e) :seed seed)
                  (ribbon-inst :fx-helix (mat4-trs a (quat-mul turn (spin-about-y (* 4.0 age))) (scaling (* 0.25 s) len (* 0.25 s))) (hue-rgb hue :a) (* 2.0 fade) (* 0.035 s) :melt (* 0.5 e) :seed (+ 1.0 seed)))
            (loop for k below 6
                  collect (let* ((u (mod (+ (* 1.7 age) (/ k 6.0)) 1.0)) (p (v3-lerp a b u)) (r (* 0.16 s (sin (* +pi+ u)))))
                            (shell-inst :fx-orb (at-scale (v3+ p (v3 0.0 (* 0.3 (sin (* 6.0 u))) 0.0)) r r r) (hue-rgb hue :a) (* 3.0 fade) :seed (float k 1.0) :rim 0.4))))))

(defun paint-slash (v age lens)
  "A crescent of light swept across the place a blow landed, tilted differently every time: a bright arc whose tail dissolves behind it, a wider ghost lagging after, a starburst of rays at the point of impact and sparks flying off.
Two arcs cross at right angles so that one of them faces the camera whichever way the blow came."
  (let* ((life (vfx-life v)) (e (saturate (/ age life))) (o (vfx-origin v lens)) (s (vfx-size v)) (hue (vfx-hue v)) (seed (vfx-seed v))
         (n (round (* 10 seed))) (yaw (* 6.28 (unit-float (hash2 n 5)))) (tilt (+ -0.9 (* 1.8 (unit-float (hash2 n 9)))))
         (sweep (ease-out (min 1.0 (* 3.0 e)))) (glow (* 3.6 (- 1.0 e))) (radius (* 1.6 s (+ 0.55 (* 0.45 sweep)))) (melt (* e e))
         (lay (quat-axis-angle (v3 0.0 0.0 1.0) tilt)))
    (flet ((arc (mesh plane angle size colour brightness lag)
             (shell-inst mesh (mat4-trs o (quat-mul (spin-about-y (+ yaw plane)) (quat-mul lay (spin-about-y (- (+ angle (* lag -0.6)))))) (scaling size size size))
                         colour brightness :melt (min 0.95 (+ melt (* 0.3 lag))) :seed seed)))
      (list (arc :fx-crescent 0.0 (- 1.2 (* 2.6 sweep)) radius (hue-rgb hue :a) glow 0.0)
            (arc :fx-crescent 1.5708 (- 1.2 (* 2.6 sweep)) (* 0.9 radius) (hue-rgb hue :a) (* 0.7 glow) 0.0)
            (arc :fx-crescent-wide 0.0 (- 1.2 (* 2.6 sweep)) (* 1.2 radius) (hue-rgb hue :b) (* 0.9 glow) 1.0)
            (ribbon-inst :fx-rays (at-scale o (* 0.7 s) (* 0.7 s) (* 0.7 s)) (hue-rgb hue :a) (* 2.4 (- 1.0 e)) (* 0.05 s) :melt (* 0.8 e) :seed seed)
            (spray :streak v o :count 10 :radius 1.0 :size 0.05 :speed (* 3.0 s) :gravity -4.0)))))

(defun paint-claw-trail (v age lens)
  "A directional swipe anchored at the attacking paw, not a random hit spark.
The tail finisher traces a full circle; the other two sweep opposite ways."
  (let* ((p (saturate (/ age (vfx-life v)))) (o (vfx-origin v lens))
         (yaw (atan (- (vfx-to-x v) (vfx-x v)) (- (vfx-to-z v) (vfx-z v))))
         (spin (string= (vfx-text v) "spin"))
         (side (if (string= (vfx-text v) "left") -1.0 1.0))
         (r (* (vfx-size v) (+ 0.88 (* 0.22 p))))
         (fade (* 2.0 (- 1.0 p))) (hue (vfx-hue v))
         (turn (quat-mul (spin-about-y (+ yaw (* side (lerpf -0.55 0.8 p))))
                         (quat-axis-angle (v3 0.0 0.0 1.0) (* side 0.18)))))
    (if spin
        (list (shell-inst :fx-ring-wide (at-scale o r 1.0 r) (hue-rgb hue :a) fade :melt p :seed (vfx-seed v)))
        (list (shell-inst :fx-crescent (mat4-trs o turn (scaling r r r)) (hue-rgb hue :a) fade :melt p :seed (vfx-seed v))
              (shell-inst :fx-crescent-wide (mat4-trs o turn (scaling (* 1.1 r) r (* 1.1 r))) (hue-rgb hue :b)
                          (* 0.65 fade) :melt p :seed (vfx-seed v))))))

(defun paint-text (v age lens)
  "Floating damage and reactions. Coloured elemental callouts have an ink
   drop shadow so they remain legible over the matching magic effect."
  (let* ((life (vfx-life v)) (e (saturate (/ age life))) (text (vfx-text v))
         (elemental (member (vfx-hue v) '(:tide :frost :storm :steam)))
         (scale (max 2 (round (* (if elemental 2.5 3.0) (vfx-size v)))))
         (screen (funcall (lens-project lens) (lens-point lens (vfx-x v) (vfx-z v) (+ (vfx-lift v) (* 1.4 (ease-out e)))))))
    (when screen
      (let* ((c (hue-rgb (vfx-hue v) :a)) (alpha (saturate (* 2.5 (- 1.0 e))))
             (x (- (first screen) (* 0.5 (ui-text-width text scale)))) (y (second screen)))
        (append (when elemental (list (item-label (ui-text (+ x 1.5) (+ y 1.5) scale text (v4 .06 .09 .15 (* .82 alpha))))))
                (list (item-label (ui-text x y scale text (v4 (v4-x c) (v4-y c) (v4-z c) alpha)))))))))

(defun paint-embers (v age lens)
  "Fire glyph: curled fire strokes and native flame particles."
  (art-fire v age lens))

(defun paint-heal (v age lens)
  "Two ribbons of light spiralling up round the tanuki, petals drifting up, stars twinkling, and a ring settling on the ground."
  (let* ((life (vfx-life v)) (e (saturate (/ age life))) (o (vfx-origin v lens)) (hue (vfx-hue v)) (seed (vfx-seed v))
         (ground (lens-point lens (vfx-x v) (vfx-z v) 0.12)) (rise (* 2.4 (smoothstep 0.0 0.25 e))) (fade (- 1.0 e)))
    (append (loop for i below 10 for a = (+ (* i 2.39996) (* age 3.0))
                  for h = (* rise (mod (+ (/ i 10.0) (* age .55)) 1.0))
                  for p = (v3+ ground (v3 (* .82 (cos a)) h (* .82 (sin a))))
                  collect (volume-item :fx-volume-leaf p (scaling .33 .48 .33)
                            (quat-mul (art-yaw a) (quat-axis-angle (v3 0 0 1) (* .8 (sin (+ a age)))))
                            (rgb .65 1.0 .54) (* .85 fade) age i :leaf))
            (list (art-circle ground (* 1.55 (- 1.0 (* .28 e))) hue (* .85 fade) (- age))
          (spray :petal v (v3+ o (v3 0.0 1.4 0.0)) :count 26 :radius 1.1 :size 0.12 :speed -2.2)
          (spray :star v o :count 12 :radius 1.1 :size 0.15 :duration life)
          (ribbon-inst :fx-helix (mat4-trs ground (spin-about-y (* 2.2 age)) (scaling 0.9 (max 0.01 rise) 0.9)) (hue-rgb hue :a) (* 2.4 fade) 0.07 :melt (* 0.7 e e) :seed seed)
          (ribbon-inst :fx-helix (mat4-trs ground (spin-about-y (+ 3.14 (* 2.2 age))) (scaling 0.9 (max 0.01 rise) 0.9)) (hue-rgb hue :b) (* 2.0 fade) 0.06 :melt (* 0.7 e e) :seed (+ 1.0 seed))
          (shell-inst :fx-ring (at-scale ground (* 1.6 (- 1.0 (* 0.4 e))) 1.0 (* 1.6 (- 1.0 (* 0.4 e)))) (hue-rgb hue :a) (* 2.0 fade) :melt (* 0.7 e) :seed seed)))))

(defun paint-sigil (v age lens)
  "A small magic circle turning in the air with a knot of light turning inside it, six gems circling it and magic punctuation rising from it. Written on whatever a spell has marked."
  (let* ((life (vfx-life v)) (e (saturate (/ age life))) (o (vfx-origin v lens)) (s (vfx-size v)) (hue (vfx-hue v)) (spin (* 3.0 age)) (seed (vfx-seed v))
         (size (* s 0.95 (+ 0.5 (* 0.5 (ease-out e))))) (fade (- 1.0 e)))
    (append (list (item-inst :rune-ring :glow (mat4-trs o (spin-about-y spin) (scaling size 1.0 size)) (hue-rgb hue :a) (* 2.2 fade))
                  (shell-inst :fx-knot (mat4-trs o (quat-mul (spin-about-y (- (* 1.7 spin))) (quat-axis-angle (v3 1.0 0.0 0.0) (* 0.4 spin))) (scaling (* 0.55 size) (* 0.55 size) (* 0.55 size)))
                              (hue-rgb hue :b) (* 2.4 fade) :melt (* 0.7 e e) :seed seed :rim 0.7)
                  (spray :glyph v o :count 8 :radius (* 0.7 s) :size 0.24 :speed 1.4))
            (loop for k below 6
                  collect (let ((a (+ spin (* k (/ +tau+ 6.0)))))
                            (shell-inst :fx-ico (at-scale (v3+ o (v3 (* s 0.9 (cos a)) 0.0 (* s 0.9 (sin a)))) 0.11 0.11 0.11) (hue-rgb hue :a) (* 3.0 fade) :seed (float k 1.0) :rim 0.5))))))

(defun paint-fissure (v age lens)
  "The ground splits along a line: a crack of light that flickers between shapes, a row of crystals that jump up one after another, each with a glassy glow of its own."
  (let* ((life (vfx-life v)) (e (saturate (/ age life))) (hue (vfx-hue v)) (s (vfx-size v)) (seed (vfx-seed v))
         (a (lens-point lens (vfx-x v) (vfx-z v) 0.15)) (b (lens-point lens (vfx-to-x v) (vfx-to-z v) 0.15)) (len (v3-dist a b))
         (points (jagged-points a b 9 (* 0.25 s) seed 0.0)) (fade (- 1.0 e)))
    (append (list (ribbon-inst (flicker +bolt-meshes+ seed age 8.0) (strand-matrix a b) (hue-rgb hue :b) (* 1.2 (* 2.8 fade)) (* 0.32 s) :melt (* 0.7 e e) :seed seed)
                  (ribbon-inst (flicker +bolt-meshes+ (+ 3.0 seed) age 8.0) (strand-matrix a b) (hue-rgb hue :a) (* 2.8 fade) (* 0.13 s (- 1.0 (* 0.5 e))) :melt (* 0.8 e e) :seed (+ 1.0 seed)))
            (loop for p in (rest points) for k from 1 below 9
                  for local = (- age (* 0.045 k))
                  when (< 0.0 local 0.55)
                    append (let* ((u (/ local 0.55)) (h (* 1.7 s (sin (* +pi+ (min 1.0 (* 1.3 u)))))) (mesh (if (oddp k) :fx-crystal :fx-crystal-fat))
                                  (turn (spin-about-y (* 2.4 (unit-float (hash2 k (round (* 10 seed)))))))
                                  (m (mat4-trs p turn (scaling (* 0.55 s) (max 0.01 h) (* 0.55 s)))))
                             (list (item-inst mesh :toon m (hue-rgb hue :b) 0.0)
                                   (shell-inst mesh m (hue-rgb hue :a) (* 1.6 fade) :seed (float k 1.0) :rim 1.0))))
            (list (spray :spark v (v3-lerp a b 0.5) :count 30 :radius (* 0.5 len) :size 0.13 :speed 1.4 :gravity -3.0 :alpha 0.9)
                  (spray :ember v (v3-lerp a b 0.5) :count 24 :radius (* 0.5 len) :size 0.1 :speed 2.0)
                  (smoke-spray v (v3-lerp a b 0.5) :count 14 :radius (* 0.5 len) :size 0.45 :speed 1.1 :alpha 0.4)))))

(defun paint-dome (v age lens)
  "A glassy bubble that blinks into being around the caster and rings outward: a hollow shell that shines at its rim, a ring spreading on the ground and shards of glass orbiting it. The mirror going up."
  (let* ((life (vfx-life v)) (e (saturate (/ age life))) (o (vfx-origin v lens)) (s (vfx-size v)) (hue (vfx-hue v)) (seed (vfx-seed v))
         (r (* s (+ 0.6 (* 0.6 (ease-out e))))) (fade (- 1.0 e)) (ground (lens-point lens (vfx-x v) (vfx-z v) 0.12)))
    (append (list (volume-item :fx-volume-ward o (scaling r r r) (art-yaw (* age 1.5))
                               (hue-rgb hue :a) (* .38 fade) age seed :mirror)
                  (shell-inst :fx-orb (at-scale o r r r) (hue-tint hue :b .50) (* .95 fade) :melt (* 0.8 e e) :seed seed :rim 1.0)
                  (shell-inst :fx-ring (at-scale ground (* s 1.6 (ease-out e)) 1.0 (* s 1.6 (ease-out e))) (hue-rgb hue :a) (* 2.6 fade) :melt (* 0.8 e) :seed seed))
            (loop for k below 6
                  collect (let ((a (+ (* 1.5 age) (* k (/ +tau+ 6.0)))))
                            (shell-inst :fx-tetra (mat4-trs (v3+ o (v3 (* r 0.95 (cos a)) (* 0.3 (sin (* 3.0 a))) (* r 0.95 (sin a)))) (spin-about-y (* 3.0 a)) (scaling 0.12 0.12 0.12))
                                        (hue-rgb hue :a) (* 2.4 fade) :seed (float k 1.0) :rim 0.6))))))

(defun paint-runes (v age lens)
  "A great magic circle on the ground: it turns, a second smaller one turns the other way, a ring of light closes round them and a knot of light spins at the heart; runes and stars lift off it."
  (let* ((life (vfx-life v)) (e (saturate (/ age life))) (s (vfx-size v)) (hue (vfx-hue v)) (seed (vfx-seed v)) (base (lens-point lens (vfx-x v) (vfx-z v) 0.12))
         (grow (ease-out (min 1.0 (* 4.0 e)))) (fade (* 2.4 (- 1.0 (* e e)))))
    (list (art-circle (v3+ base (v3 0 .035 0)) (* s grow 1.18) hue (* .6 fade) (- age) (* .5 e))
          (item-inst :rune-ring :glow (mat4-trs base (spin-about-y (* 0.8 age)) (scaling (* s grow) 1.0 (* s grow))) (hue-rgb hue :a) fade)
          (item-inst :rune-ring :glow (mat4-trs (v3+ base (v3 0.0 0.02 0.0)) (spin-about-y (* -1.3 age)) (scaling (* 0.6 s grow) 1.0 (* 0.6 s grow))) (hue-rgb hue :b) (* 0.8 fade))
          (shell-inst :fx-ring-thin (at-scale (v3+ base (v3 0.0 0.01 0.0)) (* 1.08 s grow) 1.0 (* 1.08 s grow)) (hue-rgb hue :a) (* 0.9 fade) :melt (* 0.6 e e) :seed seed)
          (shell-inst :fx-knot (mat4-trs (v3+ base (v3 0.0 0.08 0.0)) (spin-about-y (* 0.6 age)) (scaling (* 0.34 s grow) (* 0.34 s grow) (* 0.34 s grow))) (hue-rgb hue :b) (* 0.8 fade) :melt (* 0.6 e e) :seed seed :rim 0.5)
          (spray :glyph v base :count 16 :radius (* 0.85 s) :size 0.28 :speed 2.0)
          (spray :star v base :count 12 :radius (* 0.9 s) :size 0.14 :duration life))))

(defun paint-flash (v age lens)
  "A flash of the whole screen is not painted in the world at all: VFX-FLASH reads it and the picture's post-processing does the rest."
  (declare (ignore v age lens))
  '())

(defun paint-calligraphy-release (v age lens)
  (art-calligraphy-release v age lens))

(defparameter +vfx-painters+
  '((:calligraphy-release . paint-calligraphy-release) (:burst . paint-burst) (:ring . paint-ring) (:shock . paint-shock) (:pillar . paint-pillar) (:bolt . paint-bolt)
    (:beam . paint-beam) (:slash . paint-slash) (:claw-trail . paint-claw-trail) (:text . paint-text) (:embers . paint-embers) (:heal . paint-heal)
    (:sigil . paint-sigil) (:fissure . paint-fissure) (:dome . paint-dome) (:flash . paint-flash) (:runes . paint-runes))
  "The effect kinds the base game draws, each with the name of its painter.")

;;; --- Auras: worked out from the entities every frame ------------------------------------------------------------------------

(defun ground-pos (lens e lift) (lens-point lens (v3-x (entity-pos e)) (v3-z (entity-pos e)) lift))

(defun telegraph-items (registry e clock lens)
  "What a foe winding up a blow shows on the ground: the place the blow will land, filling in as the moment comes.
A foe whose brain wrote a :tele-kind (:circle :line :ring :fan) is shown that shape; a plain melee foe is shown the reach of its swing."
  (let* ((age (phase-age e clock)) (p (saturate (/ age (max 0.05 (entity-prop e :t-windup 0.5)))))
         (hot (rgb 1.0 (- 0.75 (* 0.55 p)) (- 0.30 (* 0.2 p)))) (glow (+ 0.7 (* 2.4 p))) (kind (entity-prop e :tele-kind))
         (x (entity-prop e :tele-x (v3-x (entity-pos e)))) (z (entity-prop e :tele-z (v3-z (entity-pos e)))) (r (entity-prop e :tele-r 2.0))
         (def (entity-foe registry e)) (seed (float (entity-id e) 1.0)))
    (case kind
      (:edict
       (loop for mark in (redactor-seals e)
             for i from 0 for o = (lens-point lens (v3-x mark) (v3-z mark) .14)
             append (list (shell-inst :fx-ring (at-scale o r 1.0 r) hot glow :seed (+ seed i))
                          (shell-inst :fx-disc (at-scale o (* r (max .02 p)) 1.0 (* r (max .02 p))) hot (* .45 glow) :seed (+ seed i)))))
      (:annulus
       (let* ((o (ground-pos lens e .14)) (inner (redactor-annulus-inner r)))
         (list (shell-inst :redactor-annulus (at-scale o r 1.0 r) hot (* .4 glow) :seed seed)
               (shell-inst :fx-ring-thin (at-scale o r 1.0 r) hot glow :seed seed)
               (shell-inst :fx-ring-thin (at-scale o inner 1.0 inner) hot glow :seed (+ seed 1)))))
      (:circle (let ((o (lens-point lens x z 0.14)))
                 (list (shell-inst :fx-ring (at-scale o r 1.0 r) hot glow :seed seed)
                       (shell-inst :fx-disc (at-scale o (* r (max 0.02 p)) 1.0 (* r (max 0.02 p))) hot (* 0.5 glow) :seed seed))))
      (:ring (let ((o (ground-pos lens e 0.14)))
               (list (shell-inst :fx-ring (at-scale o r 1.0 r) hot glow :seed seed)
                     (shell-inst :fx-ring-wide (at-scale o (* r (max 0.02 p)) 1.0 (* r (max 0.02 p))) hot (* 0.7 glow) :seed seed))))
      (:line (let* ((len (entity-prop e :tele-len 8.0)) (ux (entity-prop e :aim-x 0.0)) (uz (entity-prop e :aim-z 1.0)) (o (ground-pos lens e 0.14))
                    (turn (spin-about-y (atan ux uz))))
               (list (shell-inst :fx-lane (mat4-trs o turn (scaling (* 0.5 r) 1.0 len)) hot (* 0.4 glow) :seed seed)
                     (shell-inst :fx-lane (mat4-trs o turn (scaling (* 0.5 r) 1.0 (* len (max 0.02 p)))) hot (* 0.9 glow) :seed seed))))
      (:fan (let* ((len (entity-prop e :tele-len 9.0)) (ux (entity-prop e :aim-x 0.0)) (uz (entity-prop e :aim-z 1.0)) (o (ground-pos lens e 0.14))
                   (turn (spin-about-y (atan ux uz))) (key (fx-sector-key r)))
              (list (shell-inst key (mat4-trs o turn (scaling len 1.0 len)) hot (* 0.45 glow) :seed seed)
                    (shell-inst key (mat4-trs o turn (scaling (* len (max 0.02 p)) 1.0 (* len (max 0.02 p)))) hot glow :seed seed))))
      (t (when def
           (let* ((style (foe-style def))
                  (o (ground-pos lens e 0.14))
                  (lunging (and (member style '(:melee :weaver :charger)) (> (foe-lunge def) 0.0)))
                  (spitting (or (eq style :ranged) (and (eq style :head) (eq (entity-prop e :attack) :spit))))
                  (radius (cond ((eq style :head) 5.2) ((eq style :charger) (+ (foe-radius def) 0.8))
                                (t (melee-radius def)))))
             (cond ((or lunging spitting)
                    (let* ((len (if lunging (+ (* (foe-lunge def) (foe-strike def)) radius) 10.0))
                           (width (if lunging (+ radius 0.5) 0.95))
                           (turn (spin-about-y (atan (entity-prop e :aim-x 0.0) (entity-prop e :aim-z 1.0)))))
                      (list (shell-inst :fx-lane (mat4-trs o turn (scaling width 1.0 len)) hot (* 0.44 glow) :seed seed)
                            (shell-inst :fx-lane (mat4-trs o turn (scaling width 1.0 (* len (max 0.02 p)))) hot (* 0.72 glow) :seed seed))))
                   ((member style '(:melee :weaver :head))
                    (list (shell-inst :fx-ring (at-scale o radius 1.0 radius) hot glow :seed seed)
                          (shell-inst :fx-disc (at-scale o (* radius (max 0.02 p)) 1.0 (* radius (max 0.02 p))) hot (* 0.4 glow) :seed seed))))))))))


(defun foe-auras (registry e clock time lens)
  "Fire on a burning foe, a turning sigil over a marked one, and the warning on the ground while it winds up."
  (let ((h (entity-height e)))
    (append (when (burning-p e clock)
              (append (volume-flames (ground-pos lens e .05) .30 (min 1.2 (* .7 h)) time .71 3)
              (list (item-spray (make-emitter :kind :flame :origin (ground-pos lens e (* 0.25 h)) :count 12 :radius 0.48 :size 0.23 :speed 1.1 :gravity 5.0
                                              :color-a (hue-tint :fire :a 1.0) :color-b (hue-tint :fire :b 0.0) :seed (float (entity-id e) 1.0))))))
            (when (marked-p e clock)
              (let ((top (ground-pos lens e (+ h 0.7))))
                (append (list (shell-inst :fx-ring-thin (at-scale top 0.55 1.0 0.55) (hue-rgb :gold :a) 2.2 :seed (float (entity-id e) 1.0)))
                        (loop for k below 3
                              collect (let ((a (+ (* 2.6 time) (* k (/ +tau+ 3.0)))))
                                        (shell-inst :fx-ico (at-scale (v3+ top (v3 (* 0.55 (cos a)) 0.15 (* 0.55 (sin a)))) 0.1 0.1 0.1) (hue-rgb :gold :a) 3.0 :seed (float k 1.0) :rim 0.5))))))
            (elemental-auras e clock time lens)
            (when (eq (foe-phase e) :windup) (telegraph-items registry e clock lens)))))

(defun player-auras (world clock time pp)
  "Charms that circle the tanuki while the ward is up (gold) or the mirror is (silver): little gems on a ring of light."
  (let ((ward (> (hero-ward-until (world-hero world)) clock)) (mirror (> (world-flag world :mirror-until -1.0) clock)))
    (flet ((halo (hue count radius lift speed)
             (loop for k below count
                   collect (let ((a (+ (* speed time) (* k (/ +tau+ count)))))
                             (shell-inst :fx-octa (mat4-trs (v3+ pp (v3 (* radius (cos a)) lift (* radius (sin a)))) (spin-about-y (* 3.0 a)) (scaling 0.1 0.13 0.1))
                                         (hue-rgb hue :a) 3.0 :seed (float k 1.0) :rim 0.6)))))
      (append (when ward (append (halo :gold 5 1.25 0.9 2.0)
                                 (list (shell-inst :fx-ring (at-scale (v3+ pp (v3 0.0 0.15 0.0)) 1.35 1.0 1.35) (hue-rgb :gold :b) 1.6 :seed 1.0))))
              (when mirror (append (halo :mirror 4 1.5 1.5 -2.6)
                                   (list (shell-inst :fx-ring (at-scale (v3+ pp (v3 0.0 0.2 0.0)) 1.6 1.0 1.6) (hue-rgb :mirror :a) 2.0 :seed 2.0))))))))

(defun vfx-items (registry world lens time pp &key range)
  "Every item to draw: the painted effects that are alive, and the auras of foes and of the tanuki (at PP, an absolute point)."
  (let ((clock (world-clock world)))
    (append (loop for v in (world-vfx world)
                  for age = (- time (vfx-born v))
                  for painter = (registry-painter registry (vfx-kind v))
                  when (and painter (<= 0.0 age (vfx-life v))
                            (or (null range) (< (xz-distance pp (v3 (vfx-x v) 0.0 (vfx-z v))) range)
                                (< (xz-distance pp (v3 (vfx-to-x v) 0.0 (vfx-to-z v))) range))) append (append (funcall painter v age lens) (shader-effect-items v age lens)))
            (loop for e in (living-foes registry world)
                  when (and (entity-foe registry e) (foe-alive-p e) (or (null range) (< (xz-distance pp (entity-pos e)) range))) append (append (foe-auras registry e clock time lens) (physics-aura-items world e (ground-pos lens e 0.0) time)))
            (player-auras world clock time pp)
            (physics-aura-items world nil pp time)
            (air-vortex-items world lens)
            (weave-items world lens)
            (ground-dose-items world lens)
            (shader-player-aura world pp time))))

(defun items->batches (items meshes)
  "The :INST items as batches, one for each mesh and material."
  (mapcar (lambda (group)
            (destructuring-bind ((mesh . material) . members) group
              (batch-of (list :vfx mesh material) (pmap-get meshes mesh) material (mapcar #'fourth members))))
          (sequence-group-by (lambda (item) (cons (second item) (third item)))
                             ;; a painter (a mod's, say) that names a mesh nobody has made draws nothing rather than crashing the renderer
                             (remove-if-not (lambda (item) (and (eq (first item) :inst) (pmap-get meshes (second item)))) items))))

(defun items-of (items kind) (mapcar #'second (remove kind items :key #'first :test-not #'eq)))

(defun vfx-flash (world time)
  "(values strength hue): how brightly the screen is flashing, 0..1, and in which colour. The strongest live flash wins."
  (let ((best 0.0) (hue :spark))
    (dolist (v (world-vfx world) (values best hue))
      (when (eq (vfx-kind v) :flash)
        (let ((s (* (vfx-size v) (fade-out (- time (vfx-born v)) (vfx-life v)))))
          (when (> s best) (setf best s hue (vfx-hue v))))))))

;;; --- Effects on the whole picture --------------------------------------------------------------------------------------------------

(defun vfx-screen-uv (v lens)
  "Where V's effect lands on the screen, as (u v) in 0..1 with v counted upward, or NIL when it is behind the camera."
  (let ((p (funcall (lens-project lens) (vfx-origin v lens))))
    (when p (list (float (/ (first p) 1280.0) 1.0) (float (- 1.0 (/ (second p) 720.0)) 1.0)))))

(defun vfx-post-fields (world time lens)
  "PURE: what the live effects ask of the picture as a whole, as a plist for POSTFX-WITH. A blow tears the colours apart for a moment
(chromatic aberration), a shock wave pushes the picture outward along a ring that spreads, and a pillar of light drags it toward itself."
  (let ((aberration 0.0) (radial 0.0) (focus nil) (shock nil) (shock-power 0.0))
    (dolist (v (world-vfx world))
      (let* ((e (/ (- time (vfx-born v)) (max 0.01 (vfx-life v)))) (left (- 1.0 e)))
        (when (<= 0.0 e 1.0)
          (case (vfx-kind v)
            ((:slash :burst)
             (let ((k (* 0.004 (min 2.0 (vfx-size v)) left left)))
               (when (> k aberration) (setf aberration k focus (or (vfx-screen-uv v lens) focus)))))
            (:shock
             (let ((k (* 0.03 (min 1.5 (/ (vfx-size v) 5.0)) left)) (uv (vfx-screen-uv v lens)))
               (when (and uv (> k shock-power))
                 (setf shock-power k shock (v4 (first uv) (second uv) (* 0.9 (ease-out e)) k)
                       aberration (max aberration (* 0.5 k))))))
            (:pillar
             (let ((k (* 0.03 left)))
               (when (> k radial) (setf radial k focus (or (vfx-screen-uv v lens) focus)))))))))
    (append (list :aberration aberration :radial radial)
            (when focus (list :focus (v2 (first focus) (second focus))))
            (when shock (list :shock shock)))))

;;; --- The mod ------------------------------------------------------------------------------------------------------------------------

(defun effect-vfx (world fx)
  "(:vfx kind x z :lift :to-x :to-z :to-lift :size :life :hue :text): begin an effect."
  (destructuring-bind (kind x z &rest opts) (rest fx)
    (apply #'world-flourish world kind x z opts)))

(defun fx-vfx (kind x z &rest opts)
  "The effect that begins a visual effect: (fx-vfx :burst x z :hue :fire :size 1.5). Spells return these among their effects."
  (list* :vfx kind x z opts))

(defparameter +vfx-mod+
  (define-mod visual-effects (:author "Dev" :version "1.0" :requires (core)
                              :doc "Bursts, rings, shock waves, bolts, beams, floating numbers, fire, sigils and the warnings on the ground.")
    (add-effect :vfx #'effect-vfx)
    (compose-installers (loop for (kind . name) in +vfx-painters+ collect (add-vfx kind (symbol-function name))))))
