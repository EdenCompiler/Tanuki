;;;; sculpts.lisp — the game's own shapes, made with Leaf's atelier instead of from bare primitives.
;;;;
;;;; Each shape is a pure expression: a SOLID (spheres and capsules blended with smooth unions, tinted where they should be a different colour)
;;;; meshed by GEO-SOLID, or a FORGE recipe of generators and modifiers, then painted. They are built once when the game loads and sit in
;;;; +SCULPTS+, an immutable list of MESH-DATA that GAME-MESH-CATALOGUE merges into Leaf's standard shapes. Models name them like any other
;;;; mesh (`:mesh :tanuki-head`).
;;;;
;;;; Vertex colours multiply the colour of the part that draws the mesh, so a mesh painted with its real colours is drawn by a white part,
;;;; and a mesh painted only with light and shade (darker underneath, darker in the creases) is drawn by a coloured one.

(in-package :tanuki)

;;; --- The tanuki ---------------------------------------------------------------------------------------------------------------------

(defun tanuki-head-solid ()
  "Shape a single rounded skull through a smooth coordinate warp.
   The muzzle is part of the silhouette: there are no added cheek balls."
  (solid-warp (solid-ellipsoid 0.307 0.253 0.263)
              (lambda (x y z)
                (let* ((cheek (+ 1.0 (* 0.085 (exp (- (expt (/ (+ y 0.075) 0.135) 2))))))
                       (muzzle (* 0.087
                                  (exp (- (+ (expt (/ x 0.155) 2)
                                             (expt (/ (+ y 0.069) 0.105) 2))))
                                  (smoothstep 0.045 0.25 z))))
                  (values (/ x cheek) y (- z muzzle))))
              :lipschitz 0.65))

(defun tanuki-oval (x y cx cy rx ry &optional (soft 0.17))
  (let ((d (+ (expt (/ (- x cx) rx) 2) (expt (/ (- y cy) ry) 2))))
    (- 1.0 (smoothstep (- 1.0 soft) (+ 1.0 soft) d))))

(defun tanuki-mask-field (x y z)
  (let* ((a (abs x))
         (d (tanuki-oval a (- y (* 0.22 (- a 0.15))) 0.148 0.042 0.113 0.112 0.22)))
    (* (smoothstep 0.045 0.148 z) (smoothstep 0.035 0.077 a) d)))

(defun storybook-face-paint (blink mouth)
  "All lines, eyes, highlights and the mouth are pigments on the skull.
   Fixed expression keys alter colour only, preserving identical topology."
  (let ((fur (rgb 0.47 0.29 0.16)) (light (rgb 0.98 0.82 0.58))
        (brown (rgb 0.115 0.068 0.052)) (ink (rgb 0.045 0.027 0.024))
        (gold (rgb 0.64 0.315 0.085)) (cream (rgb 1.0 0.97 0.81))
        (pink (rgb 0.85 0.33 0.23)))
    (lambda (x y z nx ny nz u v)
      (declare (ignore nx ny nz u v))
      (let* ((a (abs x)) (front (smoothstep 0.07 0.165 z))
             (eye-h (if (= blink 1) 0.033 0.051))
             (cheek (* front (- 1.0 (smoothstep -0.10 0.015 y))))
             (col (rgb 0.47 0.29 0.16)))
        (labels ((lay (c alpha)
                   (let ((s (saturate alpha)))
                     (setf col (v4 (lerpf (v4-x col) (v4-x c) s)
                                   (lerpf (v4-y col) (v4-y c) s)
                                   (lerpf (v4-z col) (v4-z c) s) 1.0))))
                 (oval (cx cy rx ry &optional (edge 0.20))
                   (* front (tanuki-oval a y cx cy rx ry edge))))
          (lay fur 1.0)
          (lay light (* cheek (+ 0.6 (* 0.4 (smoothstep 0.12 0.27 z)))))
          (lay brown (tanuki-mask-field x y z))
          ;; dark almond with ochre iris, ink pupil, and one painted catchlight.
          (if (= blink 2)
              (lay ink (* front (tanuki-oval a (- y (* 6.0 (expt (- a 0.145) 2)))
                                             0.145 0.041 0.056 0.010 0.4)))
              (progn
                (lay ink (oval 0.145 0.058 0.063 (+ eye-h 0.009)))
                (lay gold (oval 0.143 0.057 0.052 eye-h))
                (lay ink (oval 0.143 0.062 0.041 (* eye-h 0.91)))
                (lay cream (oval 0.126 (+ 0.063 (* 0.37 eye-h)) 0.015 0.014 0.28))))
          ;; soft nose triangle, little philtrum, a smiling ink stroke.
          (lay ink (* (smoothstep 0.247 0.301 z)
                      (tanuki-oval x y 0 -0.051 0.044 0.027 0.25)))
          (lay cream (* (smoothstep 0.27 0.31 z) (tanuki-oval x y -0.010 -0.042 0.015 0.007 0.40) 0.65))
          (lay ink (* front (tanuki-oval x y 0 -0.092 0.009 0.029 0.34)))
          (if mouth
              (progn
                (lay ink (* front (tanuki-oval x y 0 -0.133 0.065 0.037 0.24)))
                (lay pink (* front (tanuki-oval x y 0 -0.148 0.040 0.014 0.31))))
              (lay ink (* front (tanuki-oval x (- y (* 3.6 x x)) 0 -0.125 0.073 0.010 0.45))))
          ;; three almost-ink whisker freckles on each cheek, no geometry bars.
          (lay brown (* 0.75 (oval 0.175 -0.097 0.009 0.009 0.4)))
          (lay brown (* 0.75 (oval 0.204 -0.110 0.008 0.008 0.4)))
          (lay brown (* 0.70 (oval 0.178 -0.126 0.007 0.007 0.4)))
          (values (v4-x col) (v4-y col) (v4-z col) 1.0))))))

(defun tanuki-face-key (blink mouth)
  (cond ((>= blink 0.72) (if (> mouth 0.28) :tanuki-head-closed-mouth :tanuki-head-closed))
        ((> mouth 0.28) :tanuki-head-talk)
        ((>= blink 0.30) :tanuki-head-half)
        (t :tanuki-head)))

(defun tanuki-head-meshes (&optional (resolution 114) low)
  (let ((base (geo-solid (tanuki-head-solid) :bounds '(-0.37 -0.29 -0.30 0.37 0.29 0.39)
                                             :resolution resolution :key :tanuki-head)))
    (loop for (key blink mouth) in '((:tanuki-head 0 nil) (:tanuki-head-half 1 nil)
                                    (:tanuki-head-closed 2 nil) (:tanuki-head-talk 0 t)
                                    (:tanuki-head-closed-mouth 2 t))
          collect (mesh-rekey (mesh-paint base (storybook-face-paint blink mouth)) (if low (list key :lite) key)))))

(defun tanuki-body-mesh (&optional (resolution 46) (key :tanuki-body))
  "One rounded bean-like torso, with warm back and inked cream underside."
  (mesh-paint
   (geo-solid (solid-warp (solid-ellipsoid 1.0 0.91 1.0)
                         (lambda (x y z)
                           (let* ((width (+ .90 (* .11 (exp (- (expt (/ (+ z .50) .41) 2))))
                                                (* .12 (exp (- (expt (/ (- z .42) .35) 2))))))
                                             (rise (* .08 (smoothstep -.3 .8 z))))
                             (values (/ x width) (- y rise) z))))
              :bounds '(-1.10 -1.05 -1.10 1.10 1.05 1.10) :resolution resolution :key key)
   (paint-mix (paint-solid (rgb 0.48 0.30 0.17)) (paint-solid (rgb 0.92 0.73 0.48))
              (lambda (x y z)
                (let ((d (- y (* 0.49 z))))
                  (* (- 1.0 (smoothstep -0.45 -0.25 d))
                     (- 1.0 (* 0.35 (smoothstep 0.72 0.99 (abs x))))))))))

(defun tanuki-ear-mesh (&optional (resolution 36) (key :tanuki-ear))
  "One oval, with the inner ear painted rather than attached."
  (mesh-paint
   (geo-solid (solid-ellipsoid 1.0 1.0 0.50)
              :bounds '(-1.10 -1.10 -0.60 1.10 1.10 0.60) :resolution resolution :key key)
   (paint-mix (paint-solid (rgb 0.14 0.085 0.065)) (paint-solid (rgb 0.88 0.55 0.41))
              (lambda (x y z)
                (* (smoothstep 0.11 0.23 z) (tanuki-oval x y 0 -0.08 0.69 0.70 0.20))))))

(defun tanuki-paw-mesh (&optional (resolution 34) (key :tanuki-paw))
  "Smooth mitten paw; short dark lines suggest toes without separate knuckles."
  (mesh-paint
   (geo-solid (solid-warp (solid-ellipsoid .92 .91 .72)
                          (lambda (x y z) (values (/ x (+ .78 (* .22 (smoothstep -.45 .55 y)))) y
                                                   (+ z (* .055 (cos (* 8 x)) (smoothstep .2 .75 y))))))
              :bounds '(-1.03 -1.02 -0.81 1.03 1.02 0.81) :resolution resolution :key key)
   (paint-mix (paint-solid (rgb 0.14 0.085 0.065)) (paint-solid (rgb 0.055 0.034 0.028))
              (lambda (x y z)
                (* (- 1.0 (smoothstep -0.18 0.15 z))
                   (smoothstep 0.32 0.62 y)
                   (max (tanuki-oval x y -0.30 0.64 0.039 0.35 0.5)
                        (tanuki-oval x y 0.30 0.64 0.039 0.35 0.5)))))))

(defun tanuki-tail-mesh (&optional (resolution 48) (key :tanuki-tail))
  "A bushy tapered tail, continuous from root to dark tip."
  (mesh-paint
   (geo-solid
    (solid-warp (solid-move (solid-ellipsoid 0.157 0.142 0.46) 0 0 -0.36)
                (lambda (x y z)
                  (let* ((u (saturate (/ (- z) 0.82)))
                         (width (+ 0.66 (* 0.44 (sin (* 3.1415927 u)))))
                         (up (* 0.15 u u)))
                    (values (/ x width) (/ (- y up) width) z)))
                :lipschitz 0.6)
    :bounds '(-0.22 -0.19 -0.88 0.22 0.32 0.16) :resolution resolution :key key)
   (paint-ramp :z (list (list -0.90 (rgb 0.14 0.11 0.10))
                       (list -0.61 (rgb 0.15 0.09 0.065))
                       (list -0.38 (rgb 0.44 0.28 0.16))
                       (list 0.10 (rgb 0.48 0.30 0.17))))))

;;; A continuously deformed tail, with seven baked blend-shape samples
;;; shared by every tanuki. No rebuilding or streaming vertices per frame.
(defconstant +tanuki-tail-poses+ 7)
(defun tanuki-tail-pose-key (index)
  (if (= index 3) :tanuki-tail (intern (format nil "TANUKI-TAIL-POSE-~D" index) :keyword)))

(defun tanuki-tail-key-p (key)
  (and (keywordp key) (or (eq key :tanuki-tail) (search "TANUKI-TAIL-POSE-" (symbol-name key)))))

(defun tanuki-tail-meshes (&optional (resolution 48) lite)
  (let* ((base (tanuki-tail-mesh resolution))
         (rig (make-skeleton
               (list (list :root nil (make-joint-pose))
                     (list :mid :root (make-joint-pose :translation (v3 0 .025 -.27)))
                     (list :tip :mid (make-joint-pose :translation (v3 0 .065 -.28))))))
         (binding (skeleton-bind-mesh rig base (list (v3 0 .025 -.27) (v3 0 .065 -.28) (v3 0 .055 -.25))
                                      :influences 3 :falloff 3.4 :softness .045)))
    (labels ((extreme (sign)
               (let* ((pose (skeleton-rest-pose rig))
                      (mid (skeleton-joint-index rig :mid)) (tip (skeleton-joint-index rig :tip)))
                 (setf (aref pose mid) (joint-pose-with (aref pose mid) :rotation (quat-from-euler .08 (* sign .28) 0f0))
                       (aref pose tip) (joint-pose-with (aref pose tip) :rotation (quat-from-euler .06 (* sign .32) 0f0)))
                 (mesh-pose-skin base binding (skeleton-skin-matrices rig pose)))))
      (let ((left (make-mesh-morph-target :left base (extreme -1f0)))
            (right (make-mesh-morph-target :right base (extreme 1f0))))
        (loop for i below +tanuki-tail-poses+
              for w = (/ (- i 3) 3f0) for key = (tanuki-tail-pose-key i)
              for mesh-key = (if lite (list key :lite) key)
              collect (if (zerop w) (mesh-rekey base mesh-key)
                          (mesh-apply-morphs base (list (list (if (minusp w) left right) (abs w))) :key mesh-key)))))))

(defun tanuki-tail-key (phase wag curl)
  (tanuki-tail-pose-key
   (max 0 (min 6 (round (+ 3 (* 3 (clampf (+ (* wag (sin (- phase .8))) (* .37 curl)) -1f0 1f0))))))))

;;; --- Trees and rocks ---------------------------------------------------------------------------------------------------------------

(defun trunk-mesh ()
  "A trunk one unit tall and one wide, flaring at the root, with a few buttress bumps; the texture wraps round it."
  (mesh-uv-cylinder
   (forge :trunk (lathe (profile-curve '((0.0 0.0) (1.45 0.0 :sharp) (1.15 0.10) (0.93 0.35) (0.86 0.7) (0.8 1.0) (0.0 1.0 :sharp)) :samples 5) :segments 20)
          (subdivide) (noise 0.022 2.0 :seed 11))
   :turns 2.0))

(defun pine-tier-mesh ()
  "One storey of a pine, a unit cone with a ragged hem: darker under the boughs, lighter on top."
  (mesh-paint
   (forge :pine-tier (lathe (profile-curve '((0.0 0.12) (0.7 0.04) (1.0 0.0 :sharp) (0.78 0.20) (0.47 0.49) (0.16 0.83) (0.0 1.0)) :samples 4) :segments 24)
          (subdivide) (noise 0.020 2.2 :seed 5))
   (paint-gradient :y 0.0 1.0 (rgb 0.58 0.66 0.62) (rgb 1.0 1.0 1.0)) :mode :multiply))

(defun crown-mesh (&optional (resolution 44) (key :crown))
  "A leafy crown, unit sized: a cluster of lumps with a knobbly skin, dark in its depths and bright on top."
  (let ((lump (lambda (x y z r) (solid-move (solid-sphere r) x y z))))
    (mesh-paint
     (mesh-occlude
      (geo-solid (solid-displace (solid-smooth-union 0.25 (funcall lump 0.0 0.0 0.0 0.62) (funcall lump 0.45 0.12 0.15 0.45) (funcall lump -0.42 0.18 -0.12 0.48)
                                                    (funcall lump 0.08 0.42 -0.38 0.42) (funcall lump -0.1 0.38 0.4 0.40) (funcall lump 0.15 -0.22 0.42 0.36))
                                (lambda (x y z) (fbm3 (* 1.8 x) (* 1.8 y) (* 1.8 z) :octaves 2 :seed 7)) 0.026)
                :bounds '(-1.2 -1.0 -1.2 1.2 1.1 1.2) :resolution resolution :key key)
      :radius 0.3 :darken 0.80)
     (paint-gradient :y -0.7 0.9 (rgb 0.50 0.58 0.52) (rgb 1.0 1.0 1.0)) :mode :multiply)))

(defun boulder-mesh (key hx hy hz seed &optional (resolution 44))
  "A rounded stone about a unit across, chipped by noise, with moss on the sunny side. Different HX HY HZ and SEED make different stones."
  (let ((stone (solid-displace (solid-round (solid-box hx hy hz) 0.34)
                               (lambda (x y z) (fbm3 (* 1.8 x) (* 1.8 y) (* 1.8 z) :octaves 2 :seed seed)) 0.055)))
    (mesh-occlude
     (mesh-paint (geo-solid stone :bounds '(-1.3 -1.2 -1.3 1.3 1.2 1.3) :resolution resolution :key key)
                 (paint-layers (paint-noise (rgb 0.78 0.78 0.84) (rgb 1.0 1.0 1.0) :scale 2.0 :seed seed)
                               (paint-slope (v3 0.2 1 0.1) (rgb 0.52 0.78 0.46) :threshold 0.62 :softness 0.18))
                 :mode :over)
     :radius 0.3 :darken 0.78)))

(defun lantern-roof-mesh ()
  "The roof of a stone lantern: four curved slopes that sweep out at the eaves, unit sized, base at y = 0."
  (mesh-turn (forge :lantern-roof (lathe (profile-curve '((0.0 0.1) (0.8 0.0) (1.0 0.0 :sharp) (0.45 0.44) (0.12 0.86) (0.0 1.0)) :samples 5) :segments 4)
                    (flat-normals))
             0.0 0.7854 0.0))

(defun crescent-mesh ()
  "A slash of light: a thin crescent in the XY plane, horns up, two units wide."
  (geo-solid (solid-subtract (solid-ellipsoid 1.0 1.0 0.07) (solid-move (solid-ellipsoid 1.0 1.0 0.3) 0.0 0.38 0.0) :blend 0.02)
             :bounds '(-1.1 -1.1 -0.12 1.1 1.1 0.12) :resolution 80 :key :crescent))

(defun rune-ring-mesh ()
  "A magic circle lying flat, one unit in radius: two rings, a fringe of ticks between them and six diamonds inside."
  (let ((turn (lambda (n) (lambda (i) (mat4-rotation-y (* i (/ +tau+ n)))))))
    (mesh-union (mesh-scale (geo-torus 1.0 0.03 :segments 64 :sides 6) 1.0 0.4 1.0)
                (mesh-scale (geo-torus 0.74 0.022 :segments 48 :sides 6) 1.0 0.4 1.0)
                (mesh-copies (mesh-move (geo-box 0.035 0.02 0.16) 0.0 0.0 0.87) 24 (funcall turn 24))
                (mesh-copies (mesh-move (mesh-turn (geo-box 0.11 0.02 0.11) 0.0 0.7854 0.0) 0.0 0.0 0.5) 6 (funcall turn 6)))))

;;; --- Things the tanuki can wear (see wardrobe.lisp) -----------------------------------------------------------------------------------

(defun kasa-mesh ()
  "A straw hat: a shallow cone one unit across with a rolled rim and a little knob at the point, paler at the crown. Its base is at y = 0."
  (mesh-paint
   (forge :kasa (lathe (profile-curve '((0.0 0.03) (0.14 0.05) (0.5 0.02) (1.0 0.0 :sharp) (0.98 0.035 :sharp) (0.6 0.19) (0.2 0.34) (0.07 0.4) (0.0 0.43)) :samples 4)
                      :segments 36)
          (subdivide) (noise 0.012 6.0 :seed 3))
   (paint-gradient :y 0.0 0.43 (rgb 0.72 0.55 0.28) (rgb 0.93 0.78 0.46)) :mode :over))

(defun scarf-mesh ()
  "A scarf wound once round the neck: a thick soft band one unit across and a third of a unit tall, base at y = 0, puckered by noise, with a gold
stripe woven near each edge and the cloth a little darker on the inside."
  (mesh-paint
   (forge :scarf (lathe (profile-curve '((0.80 0.0 :sharp) (1.0 0.0 :sharp) (1.05 0.08) (1.06 0.17) (1.0 0.3 :sharp) (0.82 0.3 :sharp) (0.78 0.15)) :samples 4)
                        :segments 32)
          (subdivide) (noise 0.035 6.0 :seed 9))
   (paint-layers (paint-gradient :y 0.0 0.3 (rgb 0.86 0.78 0.78) (rgb 1.0 1.0 1.0))
                 (paint-stripes :y (rgb 1.0 0.84 0.5) :period 0.3 :duty 0.07 :softness 0.015 :phase 0.1))
   :mode :over))

(defun cord-mesh ()
  "A thin cord laid in a ring one unit across, lying flat: for a bell to hang from."
  (mesh-rekey (geo-torus 1.0 0.045 :segments 40 :sides 6) :cord))

(defun fox-mask-mesh ()
  "A kitsune mask one unit tall, facing +z: a white plate with pointed ears, a long muzzle with a black tip, slanted eye slits, and the red
of the festival painted round the eyes, on the forehead and in whisker lines across the cheeks."
  (let* ((white (rgb 0.95 0.93 0.88)) (red (rgb 0.78 0.1 0.08)) (black (rgb 0.06 0.05 0.06))
         (plate (solid-smooth-union 0.03
                                    (solid-ellipsoid 0.38 0.46 0.13)
                                    (solid-mirror (solid-move (solid-turn (solid-ellipsoid 0.12 0.26 0.05) 0 0 -0.5) 0.27 0.46 0.0))
                                    (solid-round-cone 0 -0.12 0.07 0 -0.5 0.2 0.17 0.06)))
         (mask (solid-subtract plate (solid-mirror (solid-move (solid-turn (solid-ellipsoid 0.12 0.032 0.4) 0 0 0.5) 0.16 0.1 0.0)) :blend 0.01))
         (sq (lambda (a) (* a a))))
    (mesh-paint
     (geo-solid mask :bounds '(-0.62 -0.66 -0.2 0.62 0.84 0.36) :resolution 72 :key :fox-mask)
     (paint-layers (paint-solid white)
                   (paint-where (lambda (x y z nx ny nz) (declare (ignore z nx ny nz))                    ; the red round each eye
                                  (< (+ (funcall sq (/ (- (abs x) 0.17) 0.15)) (funcall sq (/ (- y 0.1) 0.075))) 1.0))
                                (paint-solid red))
                   (paint-where (lambda (x y z nx ny nz) (declare (ignore z nx ny nz))                    ; the mark on the brow
                                  (< (+ (funcall sq (/ x 0.05)) (funcall sq (/ (- y 0.33) 0.09))) 1.0))
                                (paint-solid red))
                   (paint-where (lambda (x y z nx ny nz) (declare (ignore z nx ny nz))                    ; whisker lines on the cheeks
                                  (and (> (abs x) 0.2) (< y -0.02) (> y -0.3)))
                                (paint-stripes :y red :period 0.1 :duty 0.3))
                   (paint-where (lambda (x y z nx ny nz) (declare (ignore x z nx ny nz)) (< y -0.46)) (paint-solid black))               ; the nose
                   (paint-where (lambda (x y z nx ny nz) (declare (ignore x z nx ny nz)) (> y 0.55)) (paint-solid black))))))             ; the ear tips

;;; --- Foundry assets: actual open architecture and curved lantern fixtures -----------------

(defun foundry-gate-mesh ()
  ;; Real empty arch opening, not a dark panel painted on a solid block.
  (forge :foundry-gate
    (extrude-holes (shape-arch 9.6 8.3 :segments 40)
                   (list (shape-arch 6.4 7.1 :bottom 0.18 :segments 40)) 0.72)))

(defun foundry-arch-trim-mesh ()
  (forge :foundry-arch-trim
    (extrude-holes (shape-arch 7.25 7.52 :bottom 0.06 :segments 40)
                   (list (shape-arch 6.4 7.1 :bottom 0.18 :segments 40)) 0.13)))

(defun foundry-glyph-crest ()
  (forge :foundry-crest
    (extrude-holes (shape-circle 0.52 :segments 40)
                   (list (shape-star 5 0.33 0.145)) 0.15)))

(defun foundry-hall-screen ()
  ;; Six genuinely open carved niches; separate rectangular/arched holes.
  (forge :foundry-lattice
    (extrude-holes (shape-rect 3.0 2.12 :radius 0.12)
                   (loop for x in '(-0.9 0.0 0.9) append
                         (loop for y in '(-0.85 0.05) collect
                               (shape-move (shape-arch 0.64 0.78 :segments 18 :bottom y) x 0))) 0.14)))

(defun foundry-lantern-cage (&optional (key :foundry-lantern-cage) (corner-steps 2))
  (let ((panel (geo-extrude-holes (shape-rect 0.43 0.72 :radius 0.045 :steps corner-steps)
                                 (list (shape-star 5 0.145 0.070)
                                       (shape-move (shape-ngon 4 0.074) 0 0.23)
                                       (shape-move (shape-ngon 4 0.074) 0 -0.23))
                                 0.04)))
    (mesh-rekey (mesh-copies panel 6 (lambda (i)
                    (mat4-mul (mat4-rotation-y (* i (/ +tau+ 6)))
                              (mat4-translation (v3 0 0 0.38))))) key)))

(defun foundry-lotus-petals (&optional (key :foundry-lotus) (u-steps 8) (v-steps 10))
  (let* ((rows '((0.035 0.010 0.18) (0.27 0.11 0.43) (0.31 0.31 0.61) (0.025 0.55 0.43)))
         (grid (loop for (width y z) in rows collect
                     (loop for f in '(-1.0 -0.34 0.34 1.0) collect
                           (list (* width f) (+ y (* 0.055 (abs f))) (- z (* 0.07 (expt f 2)))))))
         (petal (geo-bezier-shell grid 0.045 :u-steps u-steps :v-steps v-steps)))
    (mesh-rekey (mesh-copies petal 6 (lambda (i) (mat4-rotation-y (* i (/ +tau+ 6))))) key)))

(defun foundry-stone-foot ()
  (forge :foundry-stone-foot
    (icosahedron 1.0 :detail 0)
    (loop-subdivide :iterations 2 :crease +pi+)
    (noise 0.035 3.0 :seed 23)
    (scale 0.72 0.26 0.72)
    (ground)))


;;; --- Sculptor collection: dimensional carvings and complex silhouettes -----------------

(defun sculptor-ring-line (radius width height)
  (lambda (x y)
    (let ((d (/ (abs (- (sqrt (+ (* x x) (* y y))) radius)) width)))
      (* height (expt (max 0.0 (- 1.0 d)) 2)))))

(defun sculptor-moon-relief (&optional (key :sculptor-moon-relief) (segments 144) (rings 56))
  "A raised crescent, starbursts, cloud scrolls and two gilded bands; not a texture."
  (let* ((crescent (lambda (x y)
                     (let ((outer (- 0.39 (sqrt (+ (expt (+ x 0.065) 2) (expt (- y 0.05) 2)))))
                           (inner (- (sqrt (+ (expt (- x 0.12) 2) (expt (- y 0.16) 2))) 0.34)))
                       (* 0.095 (smoothstep 0.0 0.045 (min outer inner))))))
         (clouds (loop for side in '(-1.0 1.0) collect
                       (relief-stroke (loop for i from 0 to 20 for a = (* +pi+ (/ i 20.0))
                                            collect (list (* side (+ 0.21 (* 0.23 (cos a)))) (+ -0.33 (* 0.07 (sin (* 2 a))))))
                                      0.035 0.052)))
         (stars (loop for (x y r) in '((0.27 0.33 0.085) (0.37 0.08 0.055) (-0.33 0.38 0.045)) append
                      (list (relief-stroke (list (list (- x r) y) (list (+ x r) y)) 0.023 0.055)
                            (relief-stroke (list (list x (- y r)) (list x (+ y r))) 0.023 0.055))))
         (beads (loop for i below 24 for a = (* +tau+ (/ i 24.0)) collect
                      (relief-disc (* 0.48 (cos a)) (* 0.48 (sin a)) 0.035 0.060)))
         (field (relief-combine (append (list crescent (sculptor-ring-line 0.57 0.027 0.065)
                                            (sculptor-ring-line 0.425 0.018 0.025))
                                      clouds stars beads) :mode :max)))
    (forge key
      (relief-medallion 0.62 0.095 field :segments segments :rings rings)
      (paint (paint-ramp :z (list (list -0.10 (rgb 0.23 0.16 0.21))
                                 (list 0.002 (rgb 0.21 0.32 0.34))
                                 (list 0.025 (rgb 0.72 0.47 0.22))
                                 (list 0.095 (rgb 1.0 0.85 0.48))))))))

(defun sculptor-vine-panel (&optional (key :sculptor-vine-panel) (x-steps 42) (y-steps 144))
  "A carved botanical panel with stems, bud knots, leaves and a stepped frame."
  (let* ((vine (loop for i from 0 to 72 for y = (- (* i (/ 2.65 72)) 1.325)
                     collect (list (* 0.145 (sin (* 4.8 y))) y)))
         (border (relief-stroke '((-0.36 -1.45) (0.36 -1.45) (0.36 1.45) (-0.36 1.45) (-0.36 -1.45)) 0.047 0.075))
         (leaf-fields
           (loop for i below 8 for y = (+ -1.07 (* i 0.31)) for side = (if (evenp i) 1.0 -1.0)
                 for x = (* 0.145 (sin (* 4.8 y))) append
                 (let* ((tip (list (+ x (* side 0.22)) (+ y 0.19)))
                        (points (list (list x y) (list (+ x (* side 0.16)) (+ y 0.04)) tip
                                      (list (+ x (* side 0.035)) (+ y 0.16)) (list x y))))
                   (list (relief-stroke points 0.033 0.065)
                         (relief-stroke (list (list x y) tip) 0.026 0.04)
                         (relief-disc (first tip) (second tip) 0.045 0.07)))))
         (field (relief-combine (append (list border (relief-stroke vine 0.044 0.075)) leaf-fields) :mode :max)))
    (forge key
      (relief-panel 0.86 3.05 0.075 field :x-steps x-steps :y-steps y-steps)
      (paint (paint-ramp :z (list (list -0.1 (rgb 0.24 0.13 0.12))
                                 (list 0.003 (rgb 0.35 0.19 0.14))
                                 (list 0.035 (rgb 0.68 0.42 0.20))
                                 (list 0.075 (rgb 0.97 0.77 0.41))))))))

(defun sculptor-lantern-cap (&optional (key :sculptor-lantern-cap) (segments 48) (samples 3))
  ;; Rounded fluted tiled canopy, not a cone. End discs remain closed.
  (forge key
    (lathe (profile-curve '((0.0 0.0 :sharp) (0.48 0.0 :sharp) (0.55 0.065 :sharp)
                           (0.51 0.14) (0.35 0.23) (0.22 0.34) (0.10 0.45)
                           (0.10 0.50 :sharp) (0.0 0.50)) :samples samples) :segments segments)
    (radial-relief (lambda (a y) (* (cos (* 12.0 a)) (smoothstep 0.02 0.12 y)
                                     (- 1.0 (smoothstep 0.33 0.47 y)))) :amount 0.12)
    (clean :epsilon 1f-5)
    (paint (paint-ramp :y (list (list 0.0 (rgb 0.85 0.56 0.25))
                               (list 0.065 (rgb 0.93 0.68 0.33))
                               (list 0.13 (rgb 0.32 0.48 0.44))
                               (list 0.34 (rgb 0.57 0.71 0.62))
                               (list 0.50 (rgb 0.96 0.73 0.34)))))))

(defun sculptor-finial (&optional (key :sculptor-finial) (segments 32) (samples 5))
  ;; The ring sections change shape from rounded stem to pointed petal bulb.
  (let ((rings (loop for (z rx ry flutes) in '((0.0 0.10 0.10 0.0) (0.09 0.16 0.16 0.12)
                     (0.22 0.25 0.22 0.16) (0.43 0.14 0.12 0.09) (0.60 0.024 0.024 0.0))
                    collect (loop for i below segments for a = (* +tau+ (/ i (float segments 1.0)))
                                  for f = (+ 1.0 (* flutes (cos (* 8 a))))
                                  collect (v3 (* rx f (cos a)) (* ry f (sin a)) z)))))
    (forge key
      (morph-loft rings :samples samples)
      (turn (- (/ +pi+ 2)) 0 0)
      (paint (paint-gradient :y 0 0.60 (rgb 0.54 0.32 0.13) (rgb 1.0 0.85 0.42))))))

(defun sculptor-stone-base (&optional (key :sculptor-stone-base) (detail 2) (subdivision 1))
  ;; Subtle seam-safe micro-relief; deformation cage forms a shallow organic plinth.
  (forge key
    (icosahedron 1.0 :detail detail)
    (loop-subdivide :iterations subdivision :crease +pi+)
    (lattice (lambda (i j k)
               (v3 (* 0.05 (- i 1.5) (- 1.0 (/ j 4.0)))
                   (* 0.08 (sin (* k 0.85)) (- (/ j 3.0) 0.5))
                   (* 0.05 (- k 1.5)))))
    (surface-displace (lambda (x y z) (* 0.55 (sin (+ (* 12 x) (* 8 z))) (sin (+ (* 10 y) (* 4 z))))) 0.026 :crease +pi+)
    (scale 0.73 0.22 0.73)
    (ground)
    (paint (paint-noise (rgb 0.44 0.46 0.46) (rgb 0.72 0.69 0.59) :scale 4 :seed 12))))


;;; --- Organic: connected animal anatomy, branch sculptures and weighted skins ---------

(defun organic-hare-body (&optional (resolution 50) (key :organic-hare-body))
  ;; Skull, neck, arched back and muscular haunches share one skin.
  ;; The limbs are animated separately by the hare's real contact rig.
  (let ((body (solid-smooth-union .055
                 (solid-move (solid-ellipsoid .245 .235 .35) 0 .012 -.095)
                 (solid-move (solid-ellipsoid .175 .235 .23) 0 .075 .155)
                 (solid-move (solid-ellipsoid .205 .205 .195) 0 .24 .29)
                 (solid-move (solid-ellipsoid .135 .095 .12) 0 .19 .424)
                 (solid-move (solid-ellipsoid .105 .105 .105) 0 .015 -.405))))
    (forge key
      (implicit body :bounds '(-.38 -.43 -.62 .38 .53 .65) :resolution resolution :edge-margin .05)
      (paint (paint-mix (paint-solid (rgb .78 .67 .52)) (paint-solid (rgb .98 .91 .78))
                         (lambda (x y z) (declare (ignore x))
                            (max (- 1f0 (smoothstep -.22 -.02 y)) (* .95 (smoothstep .38 .51 z))
                                 (- 1f0 (smoothstep -.49 -.37 z)))))))))
(defun organic-hare-ear ()
  (forge :organic-hare-ear
    (flex-sweep (path-through (list (v3 0 0 0) (v3 0.004 0.14 -0.01) (v3 0.009 0.29 -0.035) (v3 0 0.43 -0.055)))
      (lambda (u a) (let ((w (+ 0.012 (* 0.063 (sin (* +pi+ (expt u 0.8))))))
                           (d (+ 0.009 (* 0.035 (sin (* +pi+ u))))))
                      (values (* w (cos a)) (* d (sin a)))))
      :steps 24 :segments 24)
    (paint (paint-mix (paint-solid (rgb 0.78 0.67 0.52)) (paint-solid (rgb 0.93 0.62 0.63))
                      (lambda (x y z)
                        (* (smoothstep -0.032 0.004 z) (smoothstep 0.025 0.10 y)
                           (- 1.0 (smoothstep 0.32 0.40 y))
                           (- 1.0 (smoothstep 0.025 0.055 (abs x)))))))))

(defun organic-bird-body (&optional (resolution 42) (key :organic-bird-body))
  (let ((body (solid-smooth-union 0.045
                 (solid-move (solid-ellipsoid 0.191 0.178 0.315) 0 0 -0.025)
                 (solid-move (solid-ellipsoid 0.133 0.15 0.17) 0 0.055 0.21)
                 (solid-move (solid-ellipsoid 0.144 0.142 0.147) 0 0.092 0.316))))
    (forge key
      (implicit body :bounds '(-0.27 -0.26 -0.43 0.27 0.32 0.54) :resolution resolution :edge-margin 0.055)
      (paint (paint-mix (paint-solid (rgb 0.37 0.53 0.63)) (paint-solid (rgb 0.90 0.91 0.83))
                        (lambda (x y z) (declare (ignore x))
                          (max (* (- 1.0 (smoothstep -0.15 -0.01 y)) 0.9) (smoothstep 0.24 0.40 z))))))))
(defun organic-hawk-body ()
  (let ((shape (solid-smooth-union .045
                     (solid-move (solid-ellipsoid .235 .222 .35) 0 -.02 -.08)
                     (solid-move (solid-ellipsoid .17 .19 .18) 0 .075 .20)
                     (solid-move (solid-ellipsoid .152 .156 .17) 0 .15 .32))))
    (forge :organic-hawk-body
      (implicit shape :bounds '(-.32 -.34 -.50 .32 .40 .59) :resolution 42)
      (paint (paint-mix (paint-solid (rgb .35 .24 .16)) (paint-solid (rgb .91 .77 .57))
                  (lambda (x y z) (declare (ignore z)) (* (- 1f0 (smoothstep -.16 .01 y))
                      (+ .78 (* .22 (cos (* x 53f0)))))))))))
(defun organic-wing-meshes ()
  "Bake nine smooth bend poses for each side; runtime selects a shared mesh.
   Wing stays one skin, wingtip bends instead of rotating as a separate blob."
  (let* ((quills (loop for x in '(0.09 0.17 0.25 0.33 0.41 0.49)
                       for tx in '(0.18 0.31 0.44 0.55 0.63 0.69)
                       for tz in '(-0.19 -0.24 -0.27 -0.25 -0.20 -0.13)
                       collect (solid-round-cone x 0.0 -0.055 tx 0.0 tz 0.075 0.038)))
         (volume (solid-stretch
                   (apply #'solid-smooth-union 0.026
                     (append (list (solid-move (solid-ellipsoid 0.285 0.10 0.135) 0.22 0.0 -0.025)
                                   (solid-round-cone 0.10 0.0 0.012 0.66 0.0 -0.09 0.105 0.04))
                             quills)) 1.0 0.64 1.0))
         (base (forge :organic-wing-rest
                 (implicit volume :bounds '(-0.16 -0.12 -0.39 0.80 0.12 0.23) :resolution 40 :edge-margin 0.05)
                 (paint (paint-mix (paint-solid (rgb 0.34 0.50 0.62)) (paint-solid (rgb 0.64 0.77 0.77))
                                   (lambda (x y z)
                                     (* (smoothstep -0.03 0.02 y)
                                        (+ 0.15 (* 0.7 (- 1.0 (smoothstep 0.22 0.65 x))))
                                        (+ 0.5 (* 0.5 (sin (+ (* 33.0 x) (* 12.0 z)))))))))))
         (pivot (v3 0.31 0.0 -0.035))
         (rig (make-skeleton (list (list :wing-root nil (make-joint-pose))
                                   (list :wing-tip :wing-root (make-joint-pose :translation pivot)))))
         (binding (skeleton-bind-mesh rig base (list pivot (v3- (v3 .64 .02 -.15) pivot))
                                      :influences 2 :falloff 3.2 :softness .07))
         (clip (make-animation-clip rig
                  (list (list :wing-tip :rotation
                              (make-motion-track (list (list 0f0 (quat-axis-angle (v3 0 0 1) -.36))
                                                       (list 1f0 (quat-axis-angle (v3 0 0 1) .36))) :kind :rotation)))))
         (poses (bake-skin-clip base binding clip 9
                               (lambda (i) (intern (format nil "ORGANIC-WING-L-~D" (if (evenp i) (/ i 2) (+ 5 (floor i 2)))) :keyword)))))
    (append
     (loop for m in poses for i from 0
           for index = (if (evenp i) (/ i 2) (+ 5 (floor i 2)))
           append (list m (mesh-mirror m :x :key (intern (format nil "ORGANIC-WING-R-~D" index) :keyword))))
     (list base (mesh-mirror base :x :key :organic-wing-rest-right)))))

(defun organic-wing-key (phase side)
  (let* ((i (max 0 (min 8 (round (+ 4.0 (* 4.0 phase))))))
         (index (if (evenp i) (/ i 2) (+ 5 (floor i 2)))))
    (aref (if (eq side :left)
              #(:organic-wing-l-0 :organic-wing-l-1 :organic-wing-l-2 :organic-wing-l-3 :organic-wing-l-4
                :organic-wing-l-5 :organic-wing-l-6 :organic-wing-l-7 :organic-wing-l-8)
              #(:organic-wing-r-0 :organic-wing-r-1 :organic-wing-r-2 :organic-wing-r-3 :organic-wing-r-4
                :organic-wing-r-5 :organic-wing-r-6 :organic-wing-r-7 :organic-wing-r-8)) index)))

(defun organic-human-head (&optional (resolution 48) (key :organic-human-head))
  ;; A continuous stylized facial sculpt: jawline, chin, brow, nose and ears.
  ;; Cut shallow orbital recesses rather than attaching eyes to a sphere.
  (let* ((head (solid-smooth-union 0.028
                   (solid-move (solid-ellipsoid 0.184 0.222 0.174) 0 0.025 -0.01)
                   (solid-move (solid-ellipsoid 0.148 0.13 0.142) 0 -0.115 0.022)
                   (solid-move (solid-ellipsoid 0.096 0.065 0.101) 0 -0.171 0.047)
                   (solid-move (solid-ellipsoid 0.032 0.065 0.044) 0 0.009 0.167)
                   (solid-move (solid-ellipsoid 0.046 0.042 0.052) 0 -0.040 0.184)
                   (solid-move (solid-ellipsoid 0.044 0.078 0.045) -0.182 -0.018 -0.018)
                   (solid-move (solid-ellipsoid 0.044 0.078 0.045) 0.182 -0.018 -0.018)))
         (sockets (solid-union
                   (solid-move (solid-ellipsoid 0.060 0.034 0.040) -0.079 0.027 0.165)
                   (solid-move (solid-ellipsoid 0.060 0.034 0.040) 0.079 0.027 0.165)))
         (face (solid-subtract head sockets :blend 0.009)))
    (forge key
      (implicit face :bounds '(-0.28 -0.30 -0.24 0.28 0.31 0.30) :resolution resolution :edge-margin 0.06)
      (paint (paint-mix (paint-solid (rgb 1.0 0.98 0.95)) (paint-solid (rgb 0.90 0.76 0.70))
                        (lambda (x y z)
                          (* (smoothstep 0.09 0.16 z) (tanuki-oval (abs x) y 0.105 -0.065 0.07 0.045 0.4))))))))

(defun organic-human-hands (&optional (resolution 62) (left-key :organic-hand-l) (right-key :organic-hand-r))
  ;; Four tapered fingers, palm, thumb and wrist are fused into one mesh.
  ;; Coordinates normalized, so the same asset can be reused at any scale.
  (let* ((palm (solid-move (solid-ellipsoid 0.36 0.40 0.19) 0 -0.20 0.02))
         (finger-nodes
           (loop for x in '(-0.273 -0.093 0.093 0.273)
                 for end in '(-0.80 -0.94 -0.91 -0.78)
                 append (list (list x -0.38 0.025 0.103)
                              (list (* 1.025 x) (- end 0.13) 0.05 0.075)
                              (list (* 1.04 x) end 0.08 0.065))))
         (nodes (append finger-nodes '((-0.27 -0.12 0.03 0.13) (-0.43 -0.35 0.10 0.105) (-0.48 -0.51 0.15 0.090))))
         (edges (loop for i below 5 for j = (* i 3) append (list (list j (1+ j)) (list (1+ j) (+ j 2)))))
         (digits (solid-armature nodes edges :blend 0.021))
         (wrist (solid-round-cone 0 0.23 0 0 -0.04 0 0.15 0.20))
         (solid (solid-smooth-union 0.07 palm digits wrist))
         (left (forge left-key
                  (implicit solid :bounds '(-0.90 -1.40 -0.55 0.74 0.72 0.65) :resolution resolution :edge-margin 0.05)
                  (paint (paint-gradient :y -1.0 0.2 (rgb 0.94 0.86 0.79) (rgb 1.0 1.0 1.0))))))
    (list left (mesh-mirror left :x :key right-key))))

(defun organic-garden-tree ()
  (let* ((nodes '((0 0.14 0 0.25) (0.06 0.75 0.04 0.20) (-0.08 1.41 0.03 0.16)
                  (0.09 2.00 -0.04 0.12) (0.15 2.68 0.02 0.075)
                  (-0.62 1.82 -0.04 0.10) (-1.05 2.15 0.15 0.065)
                  (0.65 1.63 0.13 0.12) (1.01 2.02 0.28 0.075)
                  (0.12 1.84 -0.54 0.10) (0.37 2.13 -0.88 0.066)
                  (0.35 2.27 0.31 0.095) (0.65 2.51 0.64 0.064)
                  (-0.42 2.17 0.26 0.10) (-0.62 2.48 0.49 0.064)))
         (edges '((0 1) (1 2) (2 3) (3 4) (2 5) (5 6) (2 7) (7 8)
                  (2 9) (9 10) (3 11) (11 12) (3 13) (13 14))))
    (forge :organic-garden-tree
      (armature nodes edges :blend 0.075 :resolution 44 :method :tetra)
      (ground)
      (paint (paint-noise (rgb 0.45 0.28 0.18) (rgb 0.75 0.52 0.32) :scale 4.5 :seed 42))
      (uv-cylinder :turns 2.0))))

(defun organic-leaf-mesh ()
  ;; Thin closed skin with a curved centre line and a rounded serrated profile.
  (forge :organic-leaf
    (flex-sweep (path-through (list (v3 0 0 0) (v3 0 0.28 0.035) (v3 0 0.55 0.11) (v3 0 0.78 0.18)))
      (lambda (u a)
        (let ((w (+ 0.012 (* 0.20 (sin (* +pi+ u)) (+ 0.93 (* 0.07 (cos (* 10 +pi+ u)))))))
              (d (+ 0.006 (* 0.022 (sin (* +pi+ u))))))
          (values (* w (cos a)) (* d (sin a)))))
      :steps 32 :segments 16)
    (paint (paint-mix (paint-solid (rgb 0.39 0.61 0.30)) (paint-solid (rgb 0.75 0.85 0.49))
                      (lambda (x y z) (declare (ignore z))
                        (* (smoothstep 0.02 0.08 y)
                           (max (- 1.0 (smoothstep 0.006 0.035 (abs x)))
                                (* 0.46 (- 1.0 (smoothstep 0.09 0.22 (abs (- (sin (+ (* 28 y) (* 18 (abs x)))) 1.0))))))))))))

;;; Connected creature surfaces. These neutral meshes can be tinted by any
;;; creature rig or mod; separate mesh keys keep GPU instancing intact.
(defun creature-beast-body ()
  (mesh-rekey
   (mesh-transform
    (geo-anatomy-loft '((-1.40 .08 .10 0 0) (-1.18 .61 .61 0 0)
                        (-.72 .87 .83 0 .03) (-.16 .71 .76 0 .06)
                        (.40 .86 .91 0 -.035) (.84 .76 .82 0 -.12)
                        (1.13 .49 .54 0 -.26) (1.36 .06 .07 0 -.26))
                      :segments 40 :steps 5 :key :creature-beast-body)
    (mat4-rotation-x (/ +pi+ 2))) :creature-beast-body))
(defun creature-insect-body ()
  (geo-anatomy-loft '((-1 .045 .05 0 0) (-.90 .38 .32 0 0)
                     (-.57 .86 .61 0 .03) (-.28 .82 .64 0 .02)
                     (.02 .49 .37 0 0) (.37 .69 .49 0 .025)
                     (.76 .57 .39 0 .035) (1 .04 .04 0 0))
                    :segments 32 :steps 5 :key :creature-insect-body))
(defun creature-cloth-body ()
  ;; Shoulder girdle, chest cage, waist and pelvis; fabric remains
  ;; continuous and follows the body instead of being a pile of spheres.
  (geo-anatomy-loft '((-1 .07 .07 0 0) (-.91 .82 .68 0 0)
                     (-.67 .96 .74 0 -.04) (-.19 .72 .65 0 0)
                     (.19 .75 .71 0 .035) (.55 .94 .76 0 .045)
                     (.76 .89 .64 0 0) (.92 .52 .42 0 0) (1 .12 .11 0 0))
                    :segments 36 :steps 5 :key :creature-cloth-body))
(defun creature-paw ()
  ;; Four short digits emerge from one fused palm, with a visible wrist
  ;; and narrow, shallow separations between pads.
  (let ((solid (apply #'solid-smooth-union .095
               (solid-move (solid-ellipsoid .73 .60 .61) 0 .03 -.13)
               (solid-move (solid-ellipsoid .47 .48 .39) 0 .14 -.49)
               (loop for x in '(-.51 -.17 .17 .51)
                     for z in '(.45 .63 .63 .45)
                     collect (solid-move (solid-ellipsoid .245 .39 .44) x -.13 z)))))
    (geo-solid solid :bounds '(-1.04 -.81 -1.04 1.04 .81 1.20) :resolution 36 :key :creature-paw)))
(defun creature-fist ()
  (let ((solid (apply #'solid-smooth-union .09
                (solid-move (solid-ellipsoid .70 .70 .68) 0 .05 -.08)
                (solid-move (solid-ellipsoid .31 .46 .42) -.56 -.09 .20)
                (loop for x in '(-.43 -.15 .15 .43)
                      collect (solid-move (solid-ellipsoid .26 .36 .38) x -.22 .40)))))
    (geo-solid solid :bounds '(-1.02 -.90 -.90 1.02 .90 .91) :resolution 34 :key :creature-fist)))
(defun creature-hoof ()
  (geo-anatomy-loft '((-.72 .69 .70 0 .10) (-.57 .79 .82 0 .13)
                      (.08 .61 .62 0 .04) (.52 .44 .46 0 -.10) (.68 .38 .40 0 -.12))
                    :segments 24 :steps 4 :key :creature-hoof))
(defun creature-boot ()
  (geo-solid (solid-smooth-union .10 (solid-move (solid-ellipsoid .64 .53 .88) 0 -.19 .30)
                         (solid-move (solid-ellipsoid .57 .63 .51) 0 .25 -.28))
     :bounds '(-.80 -.90 -1.04 .80 1.02 1.35) :resolution 30 :key :creature-boot))
(defun creature-wing ()
  ;; One thin curved lobe rather than an egg lying on its side. Fine ribs
  ;; are vertices and painted edges, not floating decoration.
  (mesh-deform
   (geo-sculpted-profile :creature-wing
      '((0 0) (.16 .07) (.48 .30) (.68 .60) (.53 .86) (.22 1.10) (0 1.19))
      :depth .12 :folds 5 :fold-depth .05 :segments 44)
   (lambda (x y z) (values x y (+ z (* .16 y y)))) :key :creature-wing))

(defparameter +sculpts+
  (leaf::with-baked-mesh-group :sculpts
      (append (tanuki-head-meshes) (tanuki-tail-meshes) (organic-wing-meshes) (organic-human-hands)
          (organic-human-hands 34 :organic-hand-l-low :organic-hand-r-low)
        (list (creature-beast-body) (creature-insect-body) (creature-cloth-body) (creature-paw) (creature-fist) (creature-hoof) (creature-boot) (creature-wing)
        (tanuki-body-mesh) (tanuki-paw-mesh) (tanuki-ear-mesh)
        (trunk-mesh) (pine-tier-mesh) (crown-mesh)
        (boulder-mesh :boulder-a 0.62 0.46 0.55 3) (boulder-mesh :boulder-b 0.78 0.34 0.6 8) (boulder-mesh :boulder-c 0.5 0.6 0.5 13)
        (lantern-roof-mesh) (crescent-mesh) (mesh-rekey (rune-ring-mesh) :rune-ring)
        (kasa-mesh) (scarf-mesh) (cord-mesh) (fox-mask-mesh)
        (foundry-gate-mesh) (foundry-arch-trim-mesh) (foundry-glyph-crest) (foundry-hall-screen)
        (foundry-lantern-cage) (foundry-lotus-petals) (foundry-stone-foot)
        (sculptor-moon-relief) (sculptor-vine-panel) (sculptor-lantern-cap) (sculptor-finial) (sculptor-stone-base)
        (organic-hare-body) (organic-hare-ear) (organic-bird-body) (organic-hawk-body) (organic-human-head) (organic-garden-tree) (organic-leaf-mesh)
        (organic-hare-body 26 :organic-hare-body-low) (organic-bird-body 22 :organic-bird-body-low) (organic-human-head 25 :organic-human-head-low))))
  "The game's own sculpted meshes, built once at load time. Pure values, like everything else.")

(defun register-tail-skins (meshes &optional lite)
  "Move the tanuki's three-joint weighted tail bends to vertex shaders.
   Each old morph sample interpolates toward one skinned extreme; the GPU
   reproduces both position and *normalized extreme normal* interpolation."
  (flet ((pose-mesh (i)
           (find (if lite (list (tanuki-tail-pose-key i) :lite) (tanuki-tail-pose-key i))
                 meshes :key #'mesh-data-key :test #'equal)))
    (let ((base (pose-mesh 3)))
      (when base
        (let* ((rig (make-skeleton
                      (list (list :root nil (make-joint-pose))
                            (list :mid :root (make-joint-pose :translation (v3 0 .025 -.27)))
                            (list :tip :mid (make-joint-pose :translation (v3 0 .065 -.28))))))
               (binding (skeleton-bind-mesh rig base (list (v3 0 .025 -.27) (v3 0 .065 -.28) (v3 0 .055 -.25))
                                            :influences 3 :falloff 3.4 :softness .045))
               (source (render-skin-source base binding)))
          (labels ((extreme (sign)
                     (let ((pose (skeleton-rest-pose rig)))
                       (setf (aref pose 1) (joint-pose-with (aref pose 1) :rotation (quat-from-euler .08 (* sign .28) 0f0))
                             (aref pose 2) (joint-pose-with (aref pose 2) :rotation (quat-from-euler .06 (* sign .32) 0f0)))
                       (skeleton-skin-matrices rig pose))))
            (let ((left (extreme -1f0)) (right (extreme 1f0)))
              (dotimes (i +tanuki-tail-poses+)
                (let ((baked (pose-mesh i)) (w (/ (- i 3) 3f0)))
                  (when baked
                    (register-render-skin baked source (if (minusp w) left right) :blend (abs w))))))))))))

(defun register-wing-skins (meshes)
  "The stock bird and hawk rigs keep their original nine sampled poses.
   Use a shared rest mesh and two weighted bones on GPU; old mobile caches
   lacking the new rest assets use their zero-angle pose as the bind mesh."
  (loop for side in '(:left :right)
        for sign = (if (eq side :left) 1f0 -1f0)
        for rest-key = (if (eq side :left) :organic-wing-rest :organic-wing-rest-right)
        for base = (or (find rest-key meshes :key #'mesh-data-key)
                       (find (organic-wing-key 0f0 side) meshes :key #'mesh-data-key))
        when base do
          (let* ((pivot (v3 (* sign .31f0) 0f0 -.035f0))
                 (rig (make-skeleton (list (list :wing-root nil (make-joint-pose))
                                           (list :wing-tip :wing-root (make-joint-pose :translation pivot)))))
                 (binding (skeleton-bind-mesh rig base
                            (list pivot (v3- (v3 (* sign .64f0) .02f0 -.15f0) pivot))
                            :influences 2 :falloff 3.2 :softness .07))
                 (source (render-skin-source base binding)))
            (loop for i below 9
                  for angle = (* sign (+ -.36f0 (* .09f0 i)))
                  for key = (organic-wing-key (/ (- i 4) 4f0) side)
                  for baked = (find key meshes :key #'mesh-data-key)
                  when baked do
                    (let ((pose (skeleton-rest-pose rig)))
                      (setf (aref pose 1) (joint-pose-with (aref pose 1) :rotation
                                                          (quat-axis-angle (v3 0 0 1) angle)))
                      (register-render-skin baked source (skeleton-skin-matrices rig pose)))))))
(register-wing-skins +sculpts+)
(register-tail-skins +sculpts+)

(defvar +serpent-hero-meshes+ nil)
(defun game-mesh-catalogue ()
  "A pmap from keyword to every mesh the game's own models may name: Leaf's standard shapes, its effect shapes (see fxgeo.lisp) and the sculpts above."
  (pmap-merge (pmap-merge (unit-mesh-catalogue) (fx-mesh-catalogue))
              (pmap-from-alist (mapcar (lambda (m) (cons (mesh-data-key m) m)) (append +sculpts+ +serpent-hero-meshes+)))))
