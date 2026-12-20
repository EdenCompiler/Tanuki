;;;; noise.lisp — LAYER 1: hashing, gradient noise and a *pure* random number generator.
;;;;
;;;; There is no global RNG anywhere in Leaf. A generator is just an integer state that
;;;; you pass in and get back:   (rng-next state) => (values float new-state)

(in-package :leaf)
(declaim-fast)

(export-api hash-u32 hash2 unit-float value-noise gradient-noise fbm ridged-fbm
            rng-seed rng-next rng-range rng-gen-list)

(deftype u32 () '(unsigned-byte 32))

(declaim (inline hash-u32 hash2 unit-float))
(defun hash-u32 (x)
  "A well-mixed 32-bit integer hash (the 'lowbias32' constants)."
  (declare (type u32 x))
  (let* ((x (logand #xFFFFFFFF (* (logxor x (ash x -16)) #x7feb352d)))
         (x (logand #xFFFFFFFF (* (logxor x (ash x -15)) #x846ca68b))))
    (declare (type u32 x))
    (logxor x (ash x -16))))

(defun hash2 (ix iy)
  "Hash two integer lattice coordinates to an unsigned 32-bit value."
  (declare (type (signed-byte 32) ix iy))
  (hash-u32 (logand #xFFFFFFFF (+ (* ix 374761393) (* iy 668265263)))))

(defun unit-float (h)
  "Map a 32-bit hash to a float in [0, 1)."
  (declare (type u32 h))
  (* (float (ldb (byte 24 0) h) 1f0) (/ 1f0 16777216f0)))

(declaim (inline quintic))
(defun quintic (s) (declare (type f32 s)) (* s s s (+ (* s (- (* s 6f0) 15f0)) 10f0)))

(defun value-noise (x y)
  "Smooth lattice noise in [0,1]."
  (declare (type f32 x y))
  (let* ((fx (ffloor x)) (fy (ffloor y))
         (ix (truncate fx)) (iy (truncate fy))
         (u (quintic (- x fx))) (v (quintic (- y fy))))
    (declare (type (signed-byte 32) ix iy) (type f32 u v))
    (lerpf (lerpf (unit-float (hash2 ix iy)) (unit-float (hash2 (1+ ix) iy)) u)
           (lerpf (unit-float (hash2 ix (1+ iy))) (unit-float (hash2 (1+ ix) (1+ iy))) u)
           v)))

(sb-ext:define-load-time-global +gradients+
    (let ((a (make-array 16 :element-type 'single-float)) (r (sqrt 0.5f0)))
      (loop for (gx gy) in `((1 0) (-1 0) (0 1) (0 -1) (,r ,r) (,(- r) ,r) (,r ,(- r)) (,(- r) ,(- r)))
            for i from 0 do (setf (aref a (* 2 i)) (float gx 1f0) (aref a (1+ (* 2 i))) (float gy 1f0)))
      a))
(declaim (type (simple-array single-float (16)) +gradients+))

(declaim (inline gradient-dot))
(defun gradient-dot (ix iy dx dy)
  (declare (type (signed-byte 32) ix iy) (type f32 dx dy))
  (let ((g (* 2 (logand (hash2 ix iy) 7))))
    (+ (* dx (aref +gradients+ g)) (* dy (aref +gradients+ (1+ g))))))

(defun gradient-noise (x y)
  "Perlin-style gradient noise, roughly in [-1, 1], zero at lattice points."
  (declare (type f32 x y))
  (let* ((fx (ffloor x)) (fy (ffloor y))
         (ix (truncate fx)) (iy (truncate fy))
         (dx (- x fx)) (dy (- y fy))
         (u (quintic dx)) (v (quintic dy)))
    (declare (type (signed-byte 32) ix iy) (type f32 dx dy u v))
    (* 1.4142f0
       (lerpf (lerpf (gradient-dot ix iy dx dy) (gradient-dot (1+ ix) iy (- dx 1f0) dy) u)
              (lerpf (gradient-dot ix (1+ iy) dx (- dy 1f0)) (gradient-dot (1+ ix) (1+ iy) (- dx 1f0) (- dy 1f0)) u)
              v))))

(defun fbm (x y &key (octaves 5) (lacunarity 2f0) (gain 0.5f0))
  "Fractal Brownian motion: layers of gradient noise, each OCTAVE finer and fainter."
  (declare (type f32 x y lacunarity gain) (type (integer 1 12) octaves))
  (let ((sum 0f0) (amp 1f0) (freq 1f0) (norm 0f0))
    (declare (type f32 sum amp freq norm))
    (dotimes (i octaves)
      (incf sum (* amp (gradient-noise (* x freq) (* y freq))))
      (incf norm amp)
      (setf amp (* amp gain) freq (* freq lacunarity)))
    (/ sum norm)))

(defun ridged-fbm (x y &key (octaves 4))
  "Sharp mountain-ridge noise in [0,1]."
  (declare (type f32 x y) (type (integer 1 12) octaves))
  (let ((sum 0f0) (amp 0.5f0) (freq 1f0))
    (declare (type f32 sum amp freq))
    (dotimes (i octaves)
      (let ((n (- 1f0 (abs (gradient-noise (* x freq) (* y freq))))))
        (incf sum (* amp n n)))
      (setf amp (* amp 0.5f0) freq (* freq 2f0)))
    sum))

;;; --- Pure RNG (SplitMix32): state in, (value, state) out ---------------------------------

(defun rng-seed (n) (hash-u32 (logand #xFFFFFFFF n)))

(declaim (inline rng-next))
(defun rng-next (state)
  "Returns (values float-in-[0,1) new-state)."
  (declare (type u32 state))
  (let ((s (logand #xFFFFFFFF (+ state #x9E3779B9))))
    (values (unit-float (hash-u32 s)) s)))

(defun rng-range (state lo hi)
  "Returns (values float-in-[LO,HI) new-state)."
  (declare (type f32 lo hi))
  (multiple-value-bind (u s) (rng-next state) (values (lerpf lo hi u) s)))

(defun rng-gen-list (state n fn)
  "Call FN (state) -> (values item state') N times, threading the state.
Returns (values items final-state). The higher-order way to generate scatter."
  (let ((items '()))
    (dotimes (i n)
      (multiple-value-bind (item next) (funcall fn state)
        (push item items) (setf state next)))
    (values (nreverse items) state)))
