;;;; Unit tests for the engine. Run with:  sbcl --script bin/test.lisp

(defpackage :leaf-tests (:use :cl :leaf) (:export #:run))
(in-package :leaf-tests)

(defun run () (run-tests :leaf-tests))

;;; --- fp ---------------------------------------------------------------------------------
(deftest compose-and-pipe
  (check= 4 (funcall (compose #'1+ #'abs) -3))
  (check= 11 (pipe 3 1+ (* 2) (+ 3)))
  (check= 3 (funcall (partial #'+ 1) 2))
  (check= 6 (fold #'+ 0 '(1 2 3)))
  (check= 5 (iterate-n 5 #'1+ 0))
  (check= '((:a 1 3) (:b 2)) (sequence-group-by (lambda (x) (if (oddp x) :a :b)) '(1 2 3))
          :test (lambda (e a) (equal (mapcar (lambda (g) (cons (car g) (cdr g))) a) (mapcar (lambda (g) (cons (car g) (cdr g))) e)))))

(deftest pmap-is-persistent
  (let* ((a (pmap-put (pmap-put (pmap-empty) :x 1) :y 2))
         (b (pmap-put a :x 99))
         (c (pmap-remove b :y)))
    (check= 1 (pmap-get a :x))
    (check= 99 (pmap-get b :x))
    (check= 2 (pmap-count b))
    (check (not (pmap-has c :y)))
    (check (pmap-has a :y) "old version keeps its keys")
    (check= 1 (pmap-count c))))

(deftest pmap-scales-and-handles-many-keys
  (let ((m (fold (lambda (m i) (pmap-put m (format nil "key~D" i) i)) (pmap-empty) (loop for i below 2000 collect i))))
    (check= 2000 (pmap-count m))
    (check (every (lambda (i) (eql i (pmap-get m (format nil "key~D" i)))) (loop for i below 2000 collect i)))
    (let ((m2 (fold (lambda (m i) (pmap-remove m (format nil "key~D" i))) m (loop for i below 1000 collect i))))
      (check= 1000 (pmap-count m2))
      (check (not (pmap-has m2 "key5")))
      (check (pmap-has m "key5") "removal did not touch the original")
      (check= (reduce #'+ (loop for i from 1000 below 2000 collect i)) (pmap-fold (lambda (acc k v) (declare (ignore k)) (+ acc v)) 0 m2)))))

(define-record sample-rec (:export nil) (a 1 :type integer) (b "x"))
(deftest records-are-copied-not-mutated
  (let* ((r (make-sample-rec)) (r2 (sample-rec-with r :a 5)))
    (check= 1 (sample-rec-a r))
    (check= 5 (sample-rec-a r2))
    (check= "x" (sample-rec-b r2))))

;;; --- math layers ---------------------------------------------------------------------
(deftest scalar-math
  (check-approx 0.5 (smoothstep 0.0 1.0 0.5))
  (check-approx 0.0 (smoothstep 0.0 1.0 -3.0))
  (check-approx 1.0 (smoothstep 0.0 1.0 3.0))
  (check-approx 3.0 (clampf 7.0 0.0 3.0))
  (check-approx 0.1 (wrap-pi (+ 0.1 (* 3 +tau+))) 1f-3)
  (check-approx 5.0 (approach 3.0 8.0 2.0))
  (check-approx 8.0 (approach 7.5 8.0 2.0)))

(deftest spring-converges-and-never-overshoots
  (let ((x 0.0) (v 0.0) (peak 0.0))
    (dotimes (i 300) (multiple-value-setq (x v) (spring-step x v 1.0 8.0 (/ 1.0 60)))
      (setf peak (max peak x)))
    (check-approx 1.0 x 1f-3)
    (check (<= peak 1.0001) "critically damped: no overshoot")))

(deftest vector-algebra-via-vexpr
  (check-approx 5.0 (v3-len (v3 3 4 0)))
  (check-approx 1.0 (v3-len (v3-norm (v3 1 2 3))))
  (check-approx 32.0 (v3-dot (v3 1 2 3) (v3 4 5 6)))
  (let ((c (v3-cross (v3 1 0 0) (v3 0 1 0)))) (check-approx 1.0 (v3-z c)))
  (check-approx 5.0 (v3-x (v3-lerp (v3 0 0 0) (v3 10 0 0) 0.5)))
  (check-approx 3.0 (v2-len (v2 (- 3.0) 0.0)))
  (check-approx -1.0 (v3-z (v3-rotate-y (v3 1 0 0) (/ +pi+ 2)))))

(deftest vexpr-compounds-do-not-allocate-intermediates
  (flet ((run (n) (declare (type fixnum n) (optimize speed (safety 0)))
           (let ((acc 0f0) (a (v3 1 2 3)) (b (v3 4 5 6)))
             (declare (type f32 acc))
             (dotimes (i n) (incf acc (vexpr ((a :v3) (b :v3)) :f (length (- (lerp a b 0.5) a)))))
             acc)))
    (run 10)
    (let ((before (sb-ext:get-bytes-consed)))
      (run 100000)
      (check (< (- (sb-ext:get-bytes-consed) before) 100000) "a fused expression is allocation-free"))))

(deftest quaternions
  (let ((q (quat-axis-angle (v3 0 1 0) (/ +pi+ 2))))
    (check-approx -1.0 (v3-z (quat-rotate q (v3 1 0 0))))
    (check-approx 0.0 (v3-x (quat-rotate (quat-mul q (quat-conjugate q)) (v3 0 0 5))))
    (check-approx (v3-z (quat-rotate q (v3 1 0 0))) (v3-z (mat4-transform-dir (mat4-from-quat q) (v3 1 0 0)))))
  (let ((half (quat-slerp (quat-identity) (quat-axis-angle (v3 0 1 0) 1.0) 0.5)))
    (check-approx (sin 0.25) (quat-y half) 1f-4)))

(deftest matrices
  (let* ((m (mat4-mul-chain (mat4-translation (v3 1 2 3)) (mat4-rotation-y 0.7) (mat4-scaling (v3 2 2 2))))
         (round-trip (mat4-transform-point (mat4-mul (mat4-inverse m) m) (v3 5 6 7))))
    (check-approx 5.0 (v3-x round-trip)) (check-approx 7.0 (v3-z round-trip))
    (check-approx (v3-x (mat4-transform-point m (v3 1 0 0)))
                  (v3-x (mat4-transform-point (mat4-trs (v3 1 2 3) (quat-axis-angle (v3 0 1 0) 0.7) (v3 2 2 2)) (v3 1 0 0)))))
  (let ((p (mat4-mul (mat4-perspective 1.0 1.5 0.1 100.0) (mat4-look-at (v3 0 0 5) (v3 0 0 0) (v3 0 1 0)))))
    (check-approx 1.0 (v3-z (mat4-transform-point p (v3 0 0 -95))) 1f-3)
    (check-approx 0.0 (v3-x (mat4-transform-point p (v3 0 0 0)))))
  (check= (mat4-from-list 1 5 9 13 2 6 10 14 3 7 11 15 4 8 12 16)
          (mat4-transpose (mat4-from-list 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15 16)) :test #'equalp))

(deftest geometry
  (check-approx 0.0 (v3-x (spline-point (vector (v3 0 0 0) (v3 1 0 0) (v3 2 1 0) (v3 3 1 0)) 0.0)) 1f-3)
  (check-approx 1.5 (v3-x (spline-point (vector (v3 0 0 0) (v3 1 0 0) (v3 2 1 0) (v3 3 1 0)) 0.5)) 1f-3)
  (check-approx 1.0 (sdf-box (v3 2 0 0) (v3 0 0 0) (v3 1 1 1)) 1f-3)
  (check-approx 0.75 (sdf-capsule (v3 0 2 0) (v3 0 0 0) (v3 0 1 0) 0.25) 1f-3)
  (check-approx 4.0 (ray-sphere-hit (v3 0 0 -5) (v3 0 0 1) (v3 0 0 0) 1.0))
  (check (null (ray-sphere-hit (v3 0 5 -5) (v3 0 0 1) (v3 0 0 0) 1.0)))
  (multiple-value-bind (x z) (resolve-circles 0.5 0.0 0.5 (pack-circles '((0 0 1))))
    (check-approx 1.5 x) (check-approx 0.0 z)))

(deftest noise-is-deterministic-and-bounded
  (check= (hash2 3 4) (hash2 3 4))
  (check (/= (hash2 3 4) (hash2 4 3)))
  (check-approx 0.0 (gradient-noise 7.0 9.0) 1e-5)       ; zero at lattice points
  (loop for i below 500
        for x = (* 0.37 i) for y = (* 0.91 i)
        do (check (<= -1.0 (fbm x y) 1.0)) (check (<= 0.0 (value-noise x y) 1.0))))

(deftest rng-is-pure
  (multiple-value-bind (a s1) (rng-next (rng-seed 7))
    (multiple-value-bind (b s2) (rng-next s1)
      (check (/= a b))
      (check= a (rng-next (rng-seed 7)))
      (check= b (rng-next s1))
      (check (/= s1 s2))))
  (multiple-value-bind (items final) (rng-gen-list (rng-seed 1) 5 (lambda (s) (rng-next s)))
    (check= 5 (length items))
    (check= items (rng-gen-list (rng-seed 1) 5 (lambda (s) (rng-next s))))
    (check (integerp final))))

;;; --- services ----------------------------------------------------------------------------
(deftest meshes-are-well-formed
  (dolist (m (list (make-sphere-mesh) (make-cone-mesh) (make-cylinder-mesh) (make-box-mesh) (make-disc-mesh) (make-ring-mesh)))
    (let ((nv (floor (length (mesh-data-vertices m)) +vertex-floats+)))
      (check (every (lambda (i) (< i nv)) (mesh-data-indices m)) (mesh-data-key m))
      (check (zerop (mod (length (mesh-data-indices m)) 3)))
      (loop for i from 0 below (length (mesh-data-vertices m)) by +vertex-floats+
            do (check-approx 1.0 (sqrt (+ (expt (aref (mesh-data-vertices m) (+ i 3)) 2) (expt (aref (mesh-data-vertices m) (+ i 4)) 2)
                                          (expt (aref (mesh-data-vertices m) (+ i 5)) 2))) 1f-2)))))

;;; --- modelling: sculpt.lisp, shapes.lisp and the model DSL's limbs and mirrors ----------------------------------
(defun winding-agreement (mesh)
  "The fraction of MESH's real triangles whose winding (the cross product of two edges) points the way their vertices' normals do."
  (let ((agree 0) (total 0))
    (dotimes (ti (mesh-triangle-count mesh))
      (let* ((corners (loop for k below 3 collect (aref (mesh-data-indices mesh) (+ (* 3 ti) k))))
             (a (leaf::vertex-position mesh (first corners))) (b (leaf::vertex-position mesh (second corners)))
             (c (leaf::vertex-position mesh (third corners)))
             (geometric (v3-cross (v3- b a) (v3- c a)))
             (shading (reduce #'v3+ (mapcar (lambda (i) (leaf::vertex-normal mesh i)) corners))))
        (when (> (v3-len geometric) 1f-7)
          (incf total)
          (when (> (v3-dot geometric shading) 0f0) (incf agree)))))
    (if (zerop total) 1.0 (/ agree total 1.0))))

(defun bounds-list (mesh)
  "(min-x min-y min-z max-x max-y max-z) of MESH."
  (multiple-value-bind (lo hi) (mesh-bounds mesh) (list (v3-x lo) (v3-y lo) (v3-z lo) (v3-x hi) (v3-y hi) (v3-z hi))))

(defun bounds-near-p (expected mesh tolerance)
  (every (lambda (want got) (< (abs (- want got)) tolerance)) expected (bounds-list mesh)))

(deftest the-catalogue-is-sound
  (let ((catalogue (unit-mesh-catalogue)))
    (check= 57 (pmap-count catalogue))                   ; 7 solids, 14 shapes, 3 families of 12 limbs
    (dolist (key '(:sphere :cone :cylinder :box :disc :ring :quad :egg :drop :dome :frustum :pyramid :torus :horn :claw
                   :ear :leaf :blade :bean :rock :tuft :capsule-6.5 :bone-6.5 :spike-6.5 :capsule-2.3 :spike-16.4))
      (check (pmap-has catalogue key) key))
    (pmap-fold (lambda (acc key mesh)
                 (declare (ignore acc))
                 (check (eq key (mesh-data-key mesh)) (format nil "~A is stored under its own key" key))
                 (check (null (mesh-problems mesh)) (format nil "~A: ~A" key (mesh-problems mesh)))
                 (check (>= (mesh-triangle-count mesh) 2) key)
                 (check (>= (winding-agreement mesh) 0.95) (format nil "~A winds outward (~,3F)" key (winding-agreement mesh)))
                 nil)
               nil catalogue)))

(deftest the-box-is-not-inside-out
  (let ((box (make-box-mesh)))
    (check (> (winding-agreement box) 0.99))
    ;; every vertex normal points away from the centre
    (check (loop for i below (mesh-vertex-count box)
                 always (> (v3-dot (leaf::vertex-normal box i) (leaf::vertex-position box i)) 0f0)))))

(deftest shapes-have-the-sizes-they-promise
  (check (bounds-near-p '(-1 -1 -1 1 1 1) (make-egg-mesh) 0.05))
  (check (bounds-near-p '(-1 -1 -1 1 2 1) (make-drop-mesh) 0.05))
  (check (bounds-near-p '(-1 0 -1 1 1 1) (make-dome-mesh) 0.05))
  (check (bounds-near-p '(-1 0 -1 1 1 1) (make-frustum-mesh) 0.05))
  (check (bounds-near-p '(-1 -0.1 -0.46 1 0.1 0.46) (make-leaf-mesh) 0.02) (bounds-list (make-leaf-mesh)))
  (check (bounds-near-p '(-1.3 -0.3 -1.3 1.3 0.3 1.3) (make-torus-mesh) 0.02))
  (check (bounds-near-p '(-1 0 -1 1 6.5 1) (make-capsule-mesh :t 6.5) 0.02))
  ;; a bone narrows toward its far end: the cap on top has radius 0.62, so the tip is a small circle
  (let ((bone (make-capsule-mesh :t 6.5 :end-radius 0.62)))
    (check (bounds-near-p '(-1 0 -1 1 6.5 1) bone 0.02))
    (check (< (loop for i below (mesh-vertex-count bone)
                    for p = (leaf::vertex-position bone i)
                    when (> (v3-y p) 6.4) maximize (abs (v3-x p)))
              0.3))))

(deftest mesh-transform-moves-points-and-normals
  (let* ((sphere (make-sphere-mesh :s 16 12))
         (moved (mesh-transform sphere (mat4-translation (v3 5 0 -2))))
         (squashed (mesh-transform sphere (mat4-scaling (v3 3 0.5 1))))
         (mirrored (mesh-transform (make-cone-mesh) (mat4-scaling (v3 -1 1 1)))))
    (check (bounds-near-p '(4 -1 -3 6 1 -1) moved 0.01))
    (check= (mesh-triangle-count sphere) (mesh-triangle-count moved))
    (check (bounds-near-p '(-3 -0.5 -1 3 0.5 1) squashed 0.01))
    (check (null (mesh-problems squashed)) "normals stay unit length when a sphere is stretched")
    (check (> (winding-agreement squashed) 0.99))
    (check (> (winding-agreement mirrored) 0.99) "mirroring flips the winding so faces still point outward")
    (check= :s (mesh-data-key moved))
    (check= :other (mesh-data-key (mesh-rekey sphere :other)))
    (check (> (v3-z (nth-value 1 (mesh-bounds (make-horn-mesh)))) 0.3) "the horn bends toward +z")
    (check (< (v3-z (nth-value 0 (mesh-bounds (mesh-mirror (make-horn-mesh) :z)))) -0.3) "mirrored in z, it bends toward -z")
    (check (> (winding-agreement (mesh-mirror (make-horn-mesh) :z)) 0.99))))

(deftest deformers-are-functions-of-position
  (multiple-value-bind (x y z) (funcall (twist-deformer 1.0) 1.0 (/ +pi+ 2) 0.0)
    (check-approx 0.0 x 1f-4) (check-approx (/ +pi+ 2) y 1f-4) (check-approx 1.0 z 1f-4))
  (multiple-value-bind (x y z) (funcall (taper-deformer 1.0 0.5 2.0) 2.0 2.0 2.0)
    (check-approx 1.0 x) (check-approx 2.0 y) (check-approx 1.0 z))
  (multiple-value-bind (x y z) (funcall (taper-deformer 1.0 0.5 2.0) 2.0 0.0 2.0)
    (check-approx 2.0 x) (check-approx 0.0 y) (check-approx 2.0 z))
  (multiple-value-bind (x y z) (funcall (bend-deformer 1.2 3.0) 0.0 0.0 0.0)
    (check-approx 0.0 x 1f-4) (check-approx 0.0 y 1f-4) (check-approx 0.0 z 1f-4))
  (multiple-value-bind (x y z) (funcall (bend-deformer 1.2 3.0) 0.0 3.0 0.0)
    (declare (ignore x))
    (check (> z 0.5) "the top of a bent column has moved toward +z")
    (check (< y 3.0) "and dropped a little, because it travelled along an arc"))
  (multiple-value-bind (x y z) (funcall (bend-deformer 0.0 3.0) 1.0 2.0 3.0)
    (check-approx 1.0 x) (check-approx 2.0 y) (check-approx 3.0 z)))

(deftest deforming-a-mesh-keeps-it-sound
  (let* ((column (make-capsule-mesh :column 6.5))
         (bent (mesh-deform column (bend-deformer 1.0 6.5) :key :bent))
         (twisted (mesh-deform column (twist-deformer 0.5) :key :twisted))
         (tapered (mesh-deform column (taper-deformer 1.0 0.3 6.5) :key :tapered)))
    (dolist (m (list bent twisted tapered))
      (check (null (mesh-problems m)) (mesh-data-key m))
      (check (> (winding-agreement m) 0.98) (mesh-data-key m))
      (check= (mesh-vertex-count column) (mesh-vertex-count m)))
    (check (> (v3-z (nth-value 1 (mesh-bounds bent))) 1.5) "bending carries the top toward +z")
    (check (< (v3-x (nth-value 1 (mesh-bounds tapered))) 1.01))
    (check= :column (mesh-data-key column))
    (check (< (v3-z (nth-value 1 (mesh-bounds column))) 1.01) "the source mesh is untouched")))

(deftest normals-can-be-recomputed
  (let* ((sphere (make-sphere-mesh :s 16 12))
         (flat (mesh-flat-normals sphere :key :flat))
         (smooth (mesh-smooth-normals flat :key :smooth)))
    (check (null (mesh-problems flat)))
    (check (null (mesh-problems smooth)))
    (check= (mesh-triangle-count sphere) (mesh-triangle-count flat))
    ;; flat: the three corners of a triangle share one normal
    (let* ((corners (loop for k below 3 collect (aref (mesh-data-indices flat) (+ 30 k))))
           (normals (mapcar (lambda (i) (leaf::vertex-normal flat i)) corners)))
      (check (every (lambda (n) (> (v3-dot n (first normals)) 0.999)) normals) "flat shading: one normal per face"))
    (check (> (winding-agreement smooth) 0.97))))

(deftest subdividing-quadruples-the-triangles
  (let* ((cone (make-cone-mesh)) (fine (mesh-subdivide cone :key :fine)))
    (check= (* 4 (mesh-triangle-count cone)) (mesh-triangle-count fine))
    (check (null (mesh-problems fine)))
    (check (bounds-near-p (bounds-list cone) fine 1f-3))))

(deftest displacing-pushes-vertices-along-their-normals
  (let* ((sphere (make-sphere-mesh :s 16 12))
         (fat (mesh-displace sphere (lambda (x y z) (declare (ignore x y z)) 1.0) 0.5)))
    (check (bounds-near-p '(-1.5 -1.5 -1.5 1.5 1.5 1.5) fat 0.05))
    (check (null (mesh-problems fat)))
    (let ((rock (make-rock-mesh)))
      (check (null (mesh-problems rock)))
      (check (/= (v3-x (nth-value 1 (mesh-bounds rock))) (- (v3-x (nth-value 0 (mesh-bounds rock)))))
             "lumps: the rock is not symmetrical"))))

(deftest lathe-tube-and-pillow-make-closed-solids
  (let ((cylinder (lathe-mesh :c '((0 0 0 -1) (1 0 0 -1) (1 0 1 0) (1 2 1 0) (1 2 0 1) (0 2 0 1)) :segments 16)))
    (check (bounds-near-p '(-1 0 -1 1 2 1) cylinder 0.02))
    (check (null (mesh-problems cylinder)))
    (check (> (winding-agreement cylinder) 0.95)))
  (flet ((straight (u) (values 0.0 (* 3.0 u) 0.0)) (thin (u) (declare (ignore u)) 0.5))
    (let ((capped (tube-mesh :tube #'straight #'thin :segments 10 :steps 6))
          (open (tube-mesh :open #'straight #'thin :segments 10 :steps 6 :caps nil)))
      (check (bounds-near-p '(-0.5 0 -0.5 0.5 3 0.5) capped 0.03))
      (check (null (mesh-problems capped)))
      (check (> (winding-agreement capped) 0.97))
      (check (> (mesh-triangle-count capped) (mesh-triangle-count open)) "caps add triangles")))
  (let ((pillow (pillow-mesh :p '((-1 -1) (1 -1) (1 1) (-1 1)) :thickness 0.25 :centre '(0 0))))
    (check (< (abs (- 0.25 (v3-z (nth-value 1 (mesh-bounds pillow))))) 0.01) "it bulges to +thickness in front")
    (check (< (abs (+ 0.25 (v3-z (nth-value 0 (mesh-bounds pillow))))) 0.01) "and to -thickness behind")
    (check (null (mesh-problems pillow)))
    (check (> (winding-agreement pillow) 0.95))))

;;; --- limbs -------------------------------------------------------------------------------------------------------------

(deftest limb-families-and-lengths-pick-the-nearest-mesh
  (check= :capsule (limb-family-for 1.0))
  (check= :capsule (limb-family-for 0.8))
  (check= :bone (limb-family-for 0.62))
  (check= :bone (limb-family-for 0.45))
  (check= :spike (limb-family-for 0.2))
  (multiple-value-bind (key aspect) (limb-mesh-key :bone 6.0)
    (check= :bone-6.5 key) (check-approx 6.5 aspect))
  (multiple-value-bind (key aspect) (limb-mesh-key :capsule 1.0)
    (check= :capsule-2.3 key) (check-approx 2.3 aspect))
  (multiple-value-bind (key aspect) (limb-mesh-key :spike 100.0)
    (check= :spike-16.4 key) (check-approx 16.4 aspect))
  ;; every key a limb can ask for is in the catalogue
  (let ((catalogue (unit-mesh-catalogue)))
    (dolist (family '(:capsule :bone :spike))
      (dolist (wanted '(1.0 2.5 5.0 9.0 40.0))
        (check (pmap-has catalogue (limb-mesh-key family wanted)) (list family wanted))))))

(defun limb-world-ends (catalogue from to radius radius-end)
  "(values first-ball-centre far-tip mesh-key): where LIMB-PLACEMENT puts the mesh's own first ball centre and its far tip."
  (multiple-value-bind (matrix key) (limb-placement from to radius radius-end)
    (let ((top (v3-y (nth-value 1 (mesh-bounds (pmap-get catalogue key))))))
      (values (mat4-transform-point matrix (v3 0 1 0)) (mat4-transform-point matrix (v3 0 top 0)) key))))

(defun v3-near-p (a b tolerance) (< (v3-len (v3- a b)) tolerance))
(defun finite-float-p (x) (and (realp x) (= x x) (< (abs x) 1f9)))

(deftest limb-placement-lands-the-balls-on-the-joints
  (let ((catalogue (unit-mesh-catalogue)))
    ;; straight up, constant radius: first ball on FROM, the round tip one radius beyond TO
    (multiple-value-bind (first tip) (limb-world-ends catalogue (v3 0 0 0) (v3 0 2 0) 0.2 0.2)
      (check (v3-near-p first (v3 0 0 0) 0.01) first)
      (check (v3-near-p tip (v3 0 2.2 0) 0.05) tip))
    ;; a tapering limb on a slant: the family changes to a spike, the ends still land
    (let* ((from (v3 1 1 1)) (to (v3 3 2 0)) (dir (v3-norm (v3- to from))))
      (multiple-value-bind (first tip key) (limb-world-ends catalogue from to 0.3 0.1)
        (check (v3-near-p first from 0.01) first)
        (check (v3-near-p tip (v3+ to (v3* dir 0.1)) 0.05) tip)
        (check (search "SPIKE" (symbol-name key)) key)))
    ;; along the z axis (where a naive frame degenerates) and fatter at TO: drawn the other way round
    (multiple-value-bind (first tip) (limb-world-ends catalogue (v3 0 0 0) (v3 0 0 3) 0.1 0.3)
      (check (v3-near-p first (v3 0 0 3) 0.01) "the thick ball sits on TO")
      (check (v3-near-p tip (v3 0 0 -0.1) 0.05) "and the thin tip just past FROM"))
    ;; a very short limb does not blow up
    (multiple-value-bind (first tip) (limb-world-ends catalogue (v3 0 0 0) (v3 0 0.01 0) 0.1 0.1)
      (check (every #'finite-float-p (list (v3-x first) (v3-y first) (v3-z first) (v3-x tip) (v3-y tip) (v3-z tip)))))))

;;; --- the model DSL: mirrors and limbs ------------------------------------------------------------------------------------------

(define-model test-twins (time)
  (part hip-l :at (1 2 3) :rot (0.5 0.25 0.125) :when nil :mirror (hip-r))
  (part foot-l :parent hip-l :at (0 -1 0) :when nil :mirror (foot-r))
  (limb leg-l :from hip-l :to foot-l :radius 0.2 :radius-end 0.1 :mirror (leg-r))
  (part ball-l :mesh :sphere :at (4 0 0) :scale (1 1 (* 2 time)) :mirror (ball-r)))

(deftest mirror-makes-a-twin-on-the-other-side
  (let* ((parts (test-twins (mat4-identity) 1.5))
         (balls (remove-if-not (lambda (p) (eq (model-part-mesh p) :sphere)) parts))
         (limbs (remove-if (lambda (p) (eq (model-part-mesh p) :sphere)) parts)))
    (check= 2 (length balls))
    (check= 2 (length limbs))                       ; hips and feet have no mesh, so only the two limbs remain
    (flet ((matrix (p) (draw-inst-matrix (model-part-inst p))))
      (let ((left (find-if (lambda (p) (> (v3-x (mat4-position (matrix p))) 0)) balls))
            (right (find-if (lambda (p) (< (v3-x (mat4-position (matrix p))) 0)) balls)))
        (check (and left right))
        (check-approx 4.0 (v3-x (mat4-position (matrix left)))) (check-approx -4.0 (v3-x (mat4-position (matrix right))))
        ;; the twin keeps the expression for z: both are 3 deep (2 * time 1.5)
        (check-approx 3.0 (v3-len (v3 (aref (matrix left) 8) (aref (matrix left) 9) (aref (matrix left) 10))) 1f-3)
        (check-approx 3.0 (v3-len (v3 (aref (matrix right) 8) (aref (matrix right) 9) (aref (matrix right) 10))) 1f-3))
      ;; limbs: the first ball sits on each hip, and the direction toward the foot is the other's reflection in x
      (let* ((a (first limbs)) (b (second limbs))
             (ha (mat4-transform-point (matrix a) (v3 0 1 0))) (hb (mat4-transform-point (matrix b) (v3 0 1 0)))
             (da (v3 (aref (matrix a) 4) (aref (matrix a) 5) (aref (matrix a) 6)))
             (db (v3 (aref (matrix b) 4) (aref (matrix b) 5) (aref (matrix b) 6))))
        (check-approx 1.0 (abs (v3-x ha)) 0.01) (check-approx 2.0 (v3-y ha) 0.01) (check-approx 3.0 (v3-z ha) 0.01)
        (check (< (* (v3-x ha) (v3-x hb)) 0) "one hip on each side")
        (check-approx (v3-x da) (- (v3-x db)) 1f-3)
        (check-approx (v3-y da) (v3-y db) 1f-3)
        (check-approx (v3-z da) (v3-z db) 1f-3)
        (check (< (v3-y da) 0) "the leg hangs down")))))

(deftest limb-forms-need-joints-defined-first
  (check-error (macroexpand-1 '(define-model bad-limb (time) (limb x :from nowhere :to nothing :radius 1.0)))))

(deftest glsl-dsl-generates-expected-text
  (check= "(a + (b * 2.0))" (glsl-expr '(+ a (* b 2.0))))
  (check= "v_world_pos.xz" (glsl-expr '(.xz v-world-pos)))
  (check= "(x > 0.5 ? 1.0 : 0.0)" (glsl-expr '(if (> x 0.5) 1.0 0.0)) :test (lambda (a b) (declare (ignore a b)) t))
  (check= "gl_Position" (glsl-expr 'gl-position))
  (let ((src (glsl-program-source '((uniform float time) (defun main () void (setf gl-position (vec4 time 0.0 0.0 1.0)))))))
    (check (search "uniform float time;" src))
    (check (search "gl_Position = vec4(time, 0.0, 0.0, 1.0);" src))))

(define-model test-pose (time)
  (part body :mesh :sphere :at (0 1 0) :scale (1 1 1))
  (part head :parent body :mesh :cone :at (0 2 (* 2 time)) :scale (1 1 1)))
(deftest model-dsl-composes-parent-transforms
  (let* ((parts (test-pose (mat4-translation (v3 10 0 0)) 3.0))
         (head (mat4-position (draw-inst-matrix (model-part-inst (second parts))))))
    (check= 2 (length parts))
    (check-approx 10.0 (v3-x head)) (check-approx 3.0 (v3-y head)) (check-approx 6.0 (v3-z head))
    (check= 2 (length (model-parts->batches :t (unit-mesh-catalogue) parts)))))

(deftest input-is-a-pure-fold
  (let* ((keymap (make-input-bindings '((:fwd #\w 265) (:jump 32))))
         (i0 (initial-input keymap))
         (i1 (input-step i0 (make-raw-input :keys (list 87)) keymap))
         (i2 (input-step i1 (make-raw-input :keys (list 87 32)) keymap))
         (i3 (input-step i2 (make-raw-input :keys '()) keymap)))
    (check (input-pressed-p i1 :fwd)) (check (input-held-p i1 :fwd))
    (check (not (input-pressed-p i2 :fwd))) (check (input-pressed-p i2 :jump))
    (check (input-released-p i3 :fwd)) (check (not (input-held-p i3 :jump)))
    (check (not (input-held-p i0 :fwd)) "the previous snapshot is untouched")
    (let ((merged (input-merge i1 (input-step i1 (make-raw-input :keys (list 87)) keymap))))
      (check (input-pressed-p merged :fwd) "a press survives a zero-step frame"))
    (check (not (input-pressed-p (input-consume i1) :fwd)))))

(deftest fixed-timestep-clock
  (let ((clock (make-clock :dt (/ 1d0 60))))
    (multiple-value-bind (c steps) (clock-advance clock 0.05d0)
      (check= 3 steps)
      (check (< (clock-accumulator c) (clock-dt c)))
      (multiple-value-bind (c2 steps2) (clock-advance c 0.001d0) (declare (ignore c2)) (check (<= steps2 1))))
    (check= 5 (nth-value 1 (clock-advance clock 10d0)))))   ; catch-up is capped

(deftest run-loop-threads-state-through-pure-functions
  (let* ((time 0d0) (frames 0)
         (final (run-loop :hz 60
                          :init (lambda () 0)
                          :poll (lambda (prev) (declare (ignore prev)) (make-input))
                          :step (lambda (state input dt) (declare (ignore input dt)) (1+ state))
                          :view (lambda (state) state)
                          :present (lambda (frame) (declare (ignore frame)) (incf frames))
                          :done-p (lambda (state) (>= state 30))
                          :now (lambda () (incf time (/ 1d0 60))))))
    (check (>= final 30) "done-p is checked once per frame, so the loop may overshoot by a few steps")
    (check (> frames 0))))

(deftest mod-sandbox-rejects-forbidden-symbols
  (let* ((pkg (make-mod-package :leaf-tests-mod))
         (good (merge-pathnames "leaf-good-mod.lisp" (uiop:temporary-directory)))
         (bad (merge-pathnames "leaf-bad-mod.lisp" (uiop:temporary-directory))))
    (with-open-file (o good :direction :output :if-exists :supersede) (write-string "(let ((x (+ 1 2))) (list x))" o))
    (with-open-file (o bad :direction :output :if-exists :supersede) (write-string "(delete-file \"/tmp/x\") (cl:delete-file \"/tmp/y\") (sb-ext:quit)" o))
    (check= 1 (length (read-mod-forms good pkg)))
    (check-error (read-mod-forms bad pkg))
    (check-error (let ((*read-eval* t)) (with-open-file (o bad :direction :output :if-exists :supersede) (write-string "#.(+ 1 2)" o))
                   (read-mod-forms bad pkg)))))

(deftest mod-packages-read-nil-and-t-as-themselves
  (let* ((pkg (make-mod-package :leaf-tests-nil-mod))
         (file (merge-pathnames "leaf-nil-mod.lisp" (uiop:temporary-directory))))
    (with-open-file (o file :direction :output :if-exists :supersede) (write-string "(list nil t '(nil) (if nil 1 2))" o))
    (let ((form (first (read-mod-forms file pkg))))
      (check (eq nil (second form)) "NIL is the real NIL, not a private symbol that merely has the same name")
      (check (eq t (third form)))
      (check (equal '(quote (nil)) (fourth form)))
      (check= '(nil t (nil) 2) (eval form)))))

(deftest dependency-ordering
  (let ((sorted (sort-by-dependencies '((:c :b) (:b :a) (:a)) #'first #'rest)))
    (check= '(:a :b :c) (mapcar #'first sorted)))
  (check-error (sort-by-dependencies '((:a :b) (:b :a)) #'first #'rest))
  (check-error (sort-by-dependencies '((:a :missing)) #'first #'rest)))
