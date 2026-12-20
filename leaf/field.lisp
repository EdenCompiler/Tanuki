;;;; field.lisp — LAYER 1: noise in three dimensions, and noise that tiles.
;;;;
;;;; noise.lisp gives flat noise for terrain. Sculpting and painting want noise IN SPACE (a point of a rock has a
;;;; value whichever way its mesh is cut up), and textures want noise that repeats seamlessly. Both are pure
;;;; functions of their arguments and a SEED; nothing here remembers anything.
;;;;
;;;;   (noise3 x y z)             smooth value noise, about -1..1
;;;;   (fbm3 x y z :octaves 4)    layers of it, each finer and fainter, about -1..1
;;;;   (worley3 x y z)            distance to the nearest of a scatter of points (cells, scales, cracks), 0..~1
;;;;   (tile-noise u v period)    noise over the unit square that wraps: the texture's edges meet
;;;;   (tile-fbm u v period)      the same, in octaves
;;;;   (tile-worley u v period)   cells that wrap

(in-package :leaf)
(declaim-fast)

(export-api noise3 fbm3 worley3 tile-noise tile-fbm tile-worley lattice3)

(declaim (inline lattice3))
(defun lattice3 (ix iy iz seed)
  "A float in [0,1) for one lattice point of three-dimensional space; SEED picks a different universe."
  (declare (type fixnum ix iy iz seed))
  (unit-float (hash-u32 (logand #xFFFFFFFF (+ (* ix 374761393) (* iy 668265263) (* iz 1274126177) (* seed 2246822519))))))

(defun noise3 (x y z &optional (seed 0))
  "Smooth value noise in space, about -1..1."
  (declare (type f32 x y z) (type fixnum seed))
  (let* ((fx (ffloor x)) (fy (ffloor y)) (fz (ffloor z))
         (ix (truncate fx)) (iy (truncate fy)) (iz (truncate fz))
         (u (quintic (- x fx))) (v (quintic (- y fy))) (w (quintic (- z fz))))
    (declare (type fixnum ix iy iz) (type f32 u v w))
    (flet ((c (dx dy dz) (lattice3 (+ ix dx) (+ iy dy) (+ iz dz) seed)))
      (declare (inline c))
      (- (* 2f0 (lerpf (lerpf (lerpf (c 0 0 0) (c 1 0 0) u) (lerpf (c 0 1 0) (c 1 1 0) u) v)
                       (lerpf (lerpf (c 0 0 1) (c 1 0 1) u) (lerpf (c 0 1 1) (c 1 1 1) u) v)
                       w))
         1f0))))

(defun fbm3 (x y z &key (octaves 4) (lacunarity 2f0) (gain 0.5f0) (seed 0))
  "Fractal noise in space, about -1..1: OCTAVES layers, each LACUNARITY times finer and GAIN times fainter."
  (declare (type f32 x y z lacunarity gain) (type (integer 1 10) octaves) (type fixnum seed))
  (let ((sum 0f0) (amp 1f0) (freq 1f0) (norm 0f0))
    (declare (type f32 sum amp freq norm))
    (dotimes (i octaves)
      (incf sum (* amp (noise3 (* x freq) (* y freq) (* z freq) (+ seed i))))
      (incf norm amp)
      (setf amp (* amp gain) freq (* freq lacunarity)))
    (/ sum norm)))

(defun worley3 (x y z &optional (seed 0))
  "Distance from (x y z) to the nearest of a jittered point in each unit cell: 0 at a point, about 1 between them."
  (declare (type f32 x y z) (type fixnum seed))
  (let* ((ix (floor x)) (iy (floor y)) (iz (floor z)) (best 4f0))
    (declare (type fixnum ix iy iz) (type f32 best))
    (loop for dx from -1 to 1
          do (loop for dy from -1 to 1
                   do (loop for dz from -1 to 1
                            do (let* ((cx (+ ix dx)) (cy (+ iy dy)) (cz (+ iz dz))
                                      (px (+ cx (lattice3 cx cy cz (+ seed 11)))) (py (+ cy (lattice3 cx cy cz (+ seed 23))))
                                      (pz (+ cz (lattice3 cx cy cz (+ seed 37))))
                                      (d (+ (expt (- x px) 2) (expt (- y py) 2) (expt (- z pz) 2))))
                                 (declare (type f32 d))
                                 (when (< d best) (setf best d))))))
    (min 1f0 (sqrt best))))

;;; --- Noise that wraps, for textures ---------------------------------------------------------------------------

(defun wrap-lattice (i period) (declare (type fixnum i period)) (mod i period))

(defun tile-noise (u v period &optional (seed 0))
  "Value noise over the unit square with PERIOD cells across, about -1..1, that repeats: (tile-noise 0 v) = (tile-noise 1 v)."
  (declare (type f32 u v) (type (integer 1 512) period) (type fixnum seed))
  (let* ((x (* u period)) (y (* v period)) (fx (ffloor x)) (fy (ffloor y))
         (ix (truncate fx)) (iy (truncate fy)) (s (quintic (- x fx))) (tt (quintic (- y fy))))
    (declare (type fixnum ix iy) (type f32 s tt))
    (flet ((c (dx dy) (lattice3 (wrap-lattice (+ ix dx) period) (wrap-lattice (+ iy dy) period) 0 seed)))
      (declare (inline c))
      (- (* 2f0 (lerpf (lerpf (c 0 0) (c 1 0) s) (lerpf (c 0 1) (c 1 1) s) tt)) 1f0))))

(defun tile-fbm (u v period &key (octaves 4) (seed 0))
  "TILE-NOISE in octaves (each twice as fine as the last), about -1..1."
  (declare (type f32 u v) (type (integer 1 512) period) (type (integer 1 8) octaves))
  (let ((sum 0f0) (amp 1f0) (norm 0f0) (p period))
    (declare (type f32 sum amp norm) (type fixnum p))
    (dotimes (i octaves)
      (incf sum (* amp (tile-noise u v p (+ seed i))))
      (incf norm amp) (setf amp (* amp 0.5f0) p (* p 2)))
    (/ sum norm)))

(defun tile-worley (u v period &optional (seed 0))
  "Cell distance over the unit square, PERIOD cells across, wrapping at the edges: 0 at a cell's point, about 1 between."
  (declare (type f32 u v) (type (integer 1 512) period) (type fixnum seed))
  (let* ((x (* u period)) (y (* v period)) (ix (floor x)) (iy (floor y)) (best 4f0))
    (declare (type f32 x y best) (type fixnum ix iy))
    (loop for dx from -1 to 1
          do (loop for dy from -1 to 1
                   do (let* ((cx (+ ix dx)) (cy (+ iy dy)) (wx (wrap-lattice cx period)) (wy (wrap-lattice cy period))
                             (px (+ cx (lattice3 wx wy 5 seed))) (py (+ cy (lattice3 wx wy 9 seed)))
                             (d (+ (expt (- x px) 2) (expt (- y py) 2))))
                        (declare (type f32 d))
                        (when (< d best) (setf best d)))))
    (min 1f0 (sqrt best))))
