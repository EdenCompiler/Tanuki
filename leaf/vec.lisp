;;;; vec.lisp — LAYER 2: vectors, quaternions, colours.
;;;;
;;;; Notice how little code there is: DEFINE-VECTOR-OPS stamps out the whole algebra for
;;;; V2, V3 and V4 from one template, and each operation is a one-line vexpr body that the
;;;; compiler turns into unboxed float code.

(in-package :leaf)
(declaim-fast)

(define-micro v2 (x y))
(define-micro v3 (x y z))
(define-micro v4 (x y z w))
(define-micro quat (x y z w))

(defmacro define-vector-ops (prefix shape)
  "Stamp out the vector algebra for one vector type: PREFIX+ PREFIX- PREFIX* ..."
  (flet ((name (suffix) (intern (format nil "~A~A" prefix suffix))))
    (let ((names (mapcar #'name '("+" "-" "*" "-HADAMARD" "-DOT" "-LEN" "-LEN2" "-NORM" "-LERP" "-DIST"
                                  "-NEG" "-MIN" "-MAX" "-ABS" "-DIV"))))
      `(progn
         (define-vfn ,(name "+") ((a ,shape) (b ,shape)) ,shape (+ a b))
         (define-vfn ,(name "-") ((a ,shape) (b ,shape)) ,shape (- a b))
         (define-vfn ,(name "*") ((a ,shape) (s :f)) ,shape (* a s))
         (define-vfn ,(name "-DIV") ((a ,shape) (s :f)) ,shape (/ a s))
         (define-vfn ,(name "-HADAMARD") ((a ,shape) (b ,shape)) ,shape (* a b))
         (define-vfn ,(name "-DOT") ((a ,shape) (b ,shape)) :f (dot a b))
         (define-vfn ,(name "-LEN") ((a ,shape)) :f (length a))
         (define-vfn ,(name "-LEN2") ((a ,shape)) :f (length2 a))
         (define-vfn ,(name "-NORM") ((a ,shape)) ,shape (normalize a))
         (define-vfn ,(name "-LERP") ((a ,shape) (b ,shape) (s :f)) ,shape (lerp a b s))
         (define-vfn ,(name "-DIST") ((a ,shape) (b ,shape)) :f (length (- a b)))
         (define-vfn ,(name "-NEG") ((a ,shape)) ,shape (- a))
         (define-vfn ,(name "-MIN") ((a ,shape) (b ,shape)) ,shape (min a b))
         (define-vfn ,(name "-MAX") ((a ,shape) (b ,shape)) ,shape (max a b))
         (define-vfn ,(name "-ABS") ((a ,shape)) ,shape (abs a))
         (eval-when (:compile-toplevel :load-toplevel :execute) (export ',names))))))

(define-vector-ops v2 :v2)
(define-vector-ops v3 :v3)
(define-vector-ops v4 :v4)

(export-api v3-cross v3-reflect v3-from-yaw v3-yaw v3-with-y v3-xz-dist v3-rotate-y v3-spring-step
            v3-zero v3-up v3-near-p v2-perp v2-rotate v3-smoothstep
            +v3-zero+ +v3-up+ +v3-one+
            rgba rgb color-with-alpha hsv->rgb hex-color
            quat-identity quat-mul quat-axis-angle quat-rotate quat-slerp quat-normalize
            quat-conjugate quat-from-euler quat-dot)

(sb-ext:define-load-time-global +v3-zero+ (v3 0 0 0))
(sb-ext:define-load-time-global +v3-up+ (v3 0 1 0))
(sb-ext:define-load-time-global +v3-one+ (v3 1 1 1))
(defun v3-zero () +v3-zero+)
(defun v3-up () +v3-up+)

(define-vfn v3-cross ((a :v3) (b :v3)) :v3 (cross a b))
(define-vfn v3-reflect ((v :v3) (n :v3)) :v3 (- v (* n (* 2.0 (dot v n)))))
(define-vfn v3-with-y ((a :v3) (y :f)) :v3 (v3 (.x a) y (.z a)))
(define-vfn v3-from-yaw ((yaw :f)) :v3 (v3 (sin yaw) 0.0 (cos yaw)))
(define-vfn v3-xz-dist ((a :v3) (b :v3)) :f (length (- (.xz a) (.xz b))))
(define-vfn v3-rotate-y ((a :v3) (angle :f))
  :v3 (let ((c (cos angle)) (s (sin angle)))
        (v3 (+ (* (.x a) c) (* (.z a) s)) (.y a) (- (* (.z a) c) (* (.x a) s)))))
(define-vfn v2-perp ((a :v2)) :v2 (v2 (- (.y a)) (.x a)))
(define-vfn v2-rotate ((a :v2) (angle :f))
  :v2 (let ((c (cos angle)) (s (sin angle)))
        (v2 (- (* (.x a) c) (* (.y a) s)) (+ (* (.x a) s) (* (.y a) c)))))
(define-vfn v3-smoothstep ((a :v3) (b :v3) (s :f))
  :v3 (let ((k (smoothstep 0.0 1.0 s))) (+ a (* (- b a) k))))

(declaim (inline v3-yaw v3-near-p))
(defun v3-yaw (v)
  "Heading angle of V on the ground plane (inverse of V3-FROM-YAW)."
  (declare (type v3 v))
  (atan (v3-x v) (v3-z v)))
(defun v3-near-p (a b radius)
  (declare (type v3 a b) (type f32 radius))
  (< (v3-len2 (v3- a b)) (* radius radius)))

(defun v3-spring-step (position velocity target omega dt)
  "Critically damped spring on a whole vector. Returns (values new-position new-velocity)."
  (declare (type v3 position velocity target) (type f32 omega dt))
  (multiple-value-bind (x vx) (spring-step (v3-x position) (v3-x velocity) (v3-x target) omega dt)
    (multiple-value-bind (y vy) (spring-step (v3-y position) (v3-y velocity) (v3-y target) omega dt)
      (multiple-value-bind (z vz) (spring-step (v3-z position) (v3-z velocity) (v3-z target) omega dt)
        (values (%make-v3 x y z) (%make-v3 vx vy vz))))))

;;; --- Colours: just V4 with a few friendly constructors --------------------------------------
(declaim (inline rgba rgb))
(defun rgba (r g b a) (v4 r g b a))
(defun rgb (r g b) (v4 r g b 1))
(define-vfn color-with-alpha ((c :v4) (a :f)) :v4 (v4 (.xyz c) a))

(defun hsv->rgb (h s v &optional (a 1f0))
  "H in turns (0..1). Returns an opaque-by-default V4."
  (declare (type f32 h s v a))
  (let* ((h6 (* 6f0 (- h (ffloor h)))) (i (floor h6)) (f (- h6 i))
         (p (* v (- 1f0 s))) (q (* v (- 1f0 (* s f)))) (u (* v (- 1f0 (* s (- 1f0 f))))))
    (declare (type f32 h6 f p q u))
    (multiple-value-bind (r g b)
        (ecase (mod i 6) (0 (values v u p)) (1 (values q v p)) (2 (values p v u))
          (3 (values p q v)) (4 (values u p v)) (5 (values v p q)))
      (v4 r g b a))))

(defun hex-color (hex &optional (alpha 1f0))
  "(hex-color #xE8B04B) => a V4. Colours are authored in sRGB and stay that way."
  (v4 (/ (ldb (byte 8 16) hex) 255f0) (/ (ldb (byte 8 8) hex) 255f0) (/ (ldb (byte 8 0) hex) 255f0) alpha))

;;; --- Quaternions (x y z w) ---------------------------------------------------------------------
(sb-ext:define-load-time-global +quat-identity+ (quat 0 0 0 1))
(defun quat-identity () +quat-identity+)

(defun quat-mul (a b)
  "Hamilton product: apply B first, then A."
  (declare (type quat a b))
  (with-quat (ax ay az aw) a
    (with-quat (bx by bz bw) b
      (%make-quat (+ (* aw bx) (* ax bw) (* ay bz) (- (* az by)))
                  (+ (* aw by) (- (* ax bz)) (* ay bw) (* az bx))
                  (+ (* aw bz) (* ax by) (- (* ay bx)) (* az bw))
                  (- (* aw bw) (* ax bx) (* ay by) (* az bz))))))

(defun quat-conjugate (q)
  (declare (type quat q))
  (%make-quat (- (quat-x q)) (- (quat-y q)) (- (quat-z q)) (quat-w q)))

(defun quat-dot (a b)
  (declare (type quat a b))
  (+ (* (quat-x a) (quat-x b)) (* (quat-y a) (quat-y b)) (* (quat-z a) (quat-z b)) (* (quat-w a) (quat-w b))))

(defun quat-normalize (q)
  (declare (type quat q))
  (let ((inv (/ 1f0 (sqrt (max 1f-20 (quat-dot q q))))))
    (%make-quat (* inv (quat-x q)) (* inv (quat-y q)) (* inv (quat-z q)) (* inv (quat-w q)))))

(defun quat-axis-angle (axis angle)
  "Rotation of ANGLE radians about the unit vector AXIS."
  (declare (type v3 axis) (type f32 angle))
  (let* ((half (* 0.5f0 angle)) (s (sin half)) (n (v3-norm axis)))
    (%make-quat (* s (v3-x n)) (* s (v3-y n)) (* s (v3-z n)) (cos half))))

(defun quat-from-euler (pitch yaw roll)
  "Yaw about Y, then pitch about X, then roll about Z (applied in that order to a vector)."
  (declare (type f32 pitch yaw roll))
  (quat-mul (quat-axis-angle (v3 0 1 0) yaw)
            (quat-mul (quat-axis-angle (v3 1 0 0) pitch) (quat-axis-angle (v3 0 0 1) roll))))

(defun quat-rotate (q v)
  "Rotate vector V by unit quaternion Q (the t = 2 q.xyz x v form: two cross products)."
  (declare (type quat q) (type v3 v))
  (let* ((qv (v3 (quat-x q) (quat-y q) (quat-z q)))
         (tv (v3* (v3-cross qv v) 2f0)))
    (v3+ (v3+ v (v3* tv (quat-w q))) (v3-cross qv tv))))

(defun quat-slerp (a b s)
  "Spherical interpolation along the shortest arc."
  (declare (type quat a b) (type f32 s))
  (let* ((d (quat-dot a b))
         (b (if (< d 0f0) (%make-quat (- (quat-x b)) (- (quat-y b)) (- (quat-z b)) (- (quat-w b))) b))
         (d (abs d)))
    (declare (type f32 d))
    (if (> d 0.9995f0)
        (quat-normalize (%make-quat (lerpf (quat-x a) (quat-x b) s) (lerpf (quat-y a) (quat-y b) s)
                                    (lerpf (quat-z a) (quat-z b) s) (lerpf (quat-w a) (quat-w b) s)))
        (let* ((theta (acos d)) (sin-theta (sin theta))
               (wa (/ (sin (* (- 1f0 s) theta)) sin-theta)) (wb (/ (sin (* s theta)) sin-theta)))
          (%make-quat (+ (* wa (quat-x a)) (* wb (quat-x b))) (+ (* wa (quat-y a)) (* wb (quat-y b)))
                      (+ (* wa (quat-z a)) (* wb (quat-z b))) (+ (* wa (quat-w a)) (* wb (quat-w b))))))))
