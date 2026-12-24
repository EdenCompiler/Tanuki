;;;; scalar.lisp — LAYER 1: single-float math, easing and springs.
;;;;
;;;; Every function here is pure, inlined and declared F32 -> F32, so the compiler emits
;;;; straight-line float code with no boxing. DEFSCALAR is the tiny DSL that does the
;;;; declaring for us.

(in-package :leaf)
(declaim-fast)

(export-api defscalar +pi+ +tau+ +half-pi+ deg->rad rad->deg
            clampf lerpf saturate remap smoothstep smootherstep fract signf approach wrap-pi
            lerp-angle damp ease-in-quad ease-out-cubic ease-in-out-cubic ease-out-back
            ease-out-elastic pulse spring-step)

(defconstant +pi+ (coerce pi 'single-float))
(defconstant +tau+ (* 2f0 +pi+))
(defconstant +half-pi+ (* 0.5f0 +pi+))

(defmacro defscalar (name (&rest args) &body body)
  "Define an inline function whose ARGS and result are all single-floats."
  (let ((doc (when (stringp (car body)) (pop body))))
    `(progn
       (declaim (inline ,name))
       (defun ,name ,args
         ,@(when doc (list doc))
         (declare (type f32 ,@args))
         (the f32 (progn ,@body))))))

(defscalar deg->rad (d) (* d (/ +pi+ 180f0)))
(defscalar rad->deg (r) (* r (/ 180f0 +pi+)))
(defscalar clampf (x lo hi) "Limit X to [LO, HI]." (max lo (min hi x)))
(defscalar lerpf (a b s) "Linear interpolation from A to B." (+ a (* (- b a) s)))
(defscalar saturate (x) (max 0f0 (min 1f0 x)))
(defscalar remap (x a b c d) "Map X from range [A,B] to range [C,D]." (lerpf c d (/ (- x a) (- b a))))
(defscalar fract (x) (- x (ffloor x)))
(defscalar signf (x) (cond ((> x 0f0) 1f0) ((< x 0f0) -1f0) (t 0f0)))

(defscalar smoothstep (e0 e1 x)
  "Hermite ease between E0 and E1 — the workhorse of every shader and gameplay curve."
  (let ((s (saturate (/ (- x e0) (- e1 e0))))) (* s s (- 3f0 (* 2f0 s)))))

(defscalar smootherstep (e0 e1 x)
  (let ((s (saturate (/ (- x e0) (- e1 e0))))) (* s s s (+ (* s (- (* s 6f0) 15f0)) 10f0))))

(defscalar approach (current target max-delta)
  "Move CURRENT toward TARGET by at most MAX-DELTA."
  (let ((d (- target current)))
    (if (<= (abs d) max-delta) target (+ current (* (signf d) max-delta)))))

(defscalar wrap-pi (a) "Wrap an angle into [-pi, pi)." (- a (* +tau+ (ffloor (/ (+ a +pi+) +tau+)))))
(defscalar lerp-angle (a b s) "Interpolate along the short way round the circle." (+ a (* (wrap-pi (- b a)) s)))

(defscalar damp (a b rate dt)
  "Frame-rate independent exponential smoothing of A toward B."
  (lerpf a b (- 1f0 (exp (- (* rate dt))))))

(defscalar pulse (time period)
  "0..1 sine pulse, handy for glows and bobbing."
  (* 0.5f0 (+ 1f0 (sin (* +tau+ (/ time period))))))

;;; Easing curves (input and output in 0..1)
(defscalar ease-in-quad (x) (* x x))
(defscalar ease-out-cubic (x) (let ((i (- 1f0 x))) (- 1f0 (* i i i))))
(defscalar ease-in-out-cubic (x)
  (if (< x 0.5f0) (* 4f0 x x x) (let ((i (+ (* -2f0 x) 2f0))) (- 1f0 (/ (* i i i) 2f0)))))
(defscalar ease-out-back (x)
  (let* ((c1 1.70158f0) (c3 (+ c1 1f0)) (i (- x 1f0)))
    (+ 1f0 (* c3 i i i) (* c1 i i))))
(defscalar ease-out-elastic (x)
  (cond ((<= x 0f0) 0f0) ((>= x 1f0) 1f0)
        (t (+ 1f0 (* (expt 2f0 (* -10f0 x)) (sin (* (- (* x 10f0) 0.75f0) (/ +tau+ 3f0))))))))

(declaim (inline spring-step))
(defun spring-step (position velocity target omega dt)
  "Exact solution of a critically damped spring after DT seconds.
Returns (values new-position new-velocity). Stable at any DT; OMEGA is stiffness (rad/s)."
  (declare (type f32 position velocity target omega dt))
  (let* ((d0 (- position target))
         (c2 (+ velocity (* omega d0)))
         (decay (exp (- (* omega dt))))
         (d (* (+ d0 (* c2 dt)) decay))
         (v (* (- c2 (* omega (+ d0 (* c2 dt)))) decay)))
    (declare (type f32 d0 c2 decay d v))
    (values (+ target d) v)))

;;; Optional validated native batch kernels. The engine remains dependency-free;
;;; the platform installs a function only after checking the shared library ABI.
(defvar *native-distance-map* nil)
(defvar *native-near-query* nil "Optional stable native spatial filter with exact distances.")
(defvar *native-blend-map* nil)

(defvar *native-affine-mesh* nil)
(defvar *native-morph-accumulate* nil)
