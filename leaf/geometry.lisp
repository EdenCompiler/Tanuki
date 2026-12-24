;;;; geometry.lisp — LAYER 2: curves, distance fields and collision helpers.
;;;; Everything is a pure function; the curves are written in the vexpr DSL.

(in-package :leaf)
(declaim-fast)

(export-api bezier3 catmull-rom spline-point smooth-min sdf-sphere sdf-box sdf-capsule
            ray-sphere-hit resolve-circles pack-circles)

;;; --- Curves ---------------------------------------------------------------------------------

(define-vfn bezier3 ((p0 :v3) (p1 :v3) (p2 :v3) (p3 :v3) (u :f)) :v3
  "Cubic Bezier curve through the Bernstein basis."
  (let* ((i (- 1.0 u)))
    (+ (* p0 (* i i i))
       (* p1 (* 3.0 i i u))
       (* p2 (* 3.0 i u u))
       (* p3 (* u u u)))))

(define-vfn catmull-rom ((p0 :v3) (p1 :v3) (p2 :v3) (p3 :v3) (u :f)) :v3
  "Catmull-Rom segment between P1 and P2 (U in 0..1); the spline passes through its points."
  (let ((u2 (* u u)) (u3 (* u u u)))
    (* 0.5 (+ (* p1 2.0)
              (* (- p2 p0) u)
              (* (+ (- (* p0 2.0) (* p1 5.0)) (* p2 4.0) (- p3)) u2)
              (* (+ (- (+ (- p0) (* p1 3.0)) (* p2 3.0)) p3) u3)))))

(defun spline-point (points u)
  "Point on the Catmull-Rom spline through the vector POINTS, U in [0,1] along its length."
  (unless (plusp (length points)) (error "A spline needs at least one point."))
  (let* ((n (length points)) (segments (max 1 (1- n)))
         (s (* (clampf u 0f0 1f0) segments)) (i (min (1- segments) (floor s))) (local (- s i)))
    (flet ((pt (k) (aref points (max 0 (min (1- n) k)))))
      (catmull-rom (pt (1- i)) (pt i) (pt (1+ i)) (pt (+ i 2)) local))))

;;; --- Signed distance functions ----------------------------------------------------------------

(defscalar smooth-min (a b k)
  "Polynomial smooth minimum: blends two distances with a rounded join of width K."
  (let ((h (/ (max (- k (abs (- a b))) 0f0) k)))
    (- (min a b) (* h h k 0.25f0))))

(define-vfn sdf-sphere ((p :v3) (center :v3) (radius :f)) :f (- (length (- p center)) radius))

(define-vfn sdf-box ((p :v3) (center :v3) (half :v3)) :f
  (let* ((q (- (abs (- p center)) half))
         (outside (length (max q 0.0))))
    (+ outside (min (max (.x q) (max (.y q) (.z q))) 0.0))))

(define-vfn sdf-capsule ((p :v3) (a :v3) (b :v3) (radius :f)) :f
  (let* ((pa (- p a)) (ba (- b a))
         (h (saturate (/ (dot pa ba) (max 1.0e-10 (dot ba ba))))))
    (- (length (- pa (* ba h))) radius)))

;;; --- Rays ---------------------------------------------------------------------------------------

(defun ray-sphere-hit (origin direction center radius)
  "Distance along the ray to the sphere, or NIL. DIRECTION must be normalised."
  (declare (type v3 origin direction center) (type f32 radius))
  (let* ((oc (v3- origin center))
         (b (v3-dot oc direction))
         (c (- (v3-len2 oc) (* radius radius)))
         (disc (- (* b b) c)))
    (when (>= disc 0f0)
      (let ((tt (- (- b) (sqrt disc))))
        (cond ((>= tt 0f0) tt)
              (t (let ((t2 (+ (- b) (sqrt disc)))) (and (>= t2 0f0) t2))))))))

;;; --- Circle colliders (trees, rocks, shrines) -----------------------------------------------------
;;; Colliders are packed into one flat float array (cx cz r  cx cz r ...) so the inner loop
;;; is a single pass over contiguous memory.

(defun pack-circles (circles)
  "CIRCLES: list of (x z radius). Returns the packed float vector."
  (let ((a (make-array (* 3 (length circles)) :element-type 'single-float)) (i 0))
    (dolist (c circles a)
      (destructuring-bind (x z r) c
        (setf (aref a i) (float x 1f0) (aref a (+ i 1)) (float z 1f0) (aref a (+ i 2)) (float r 1f0))
        (incf i 3)))))

(defun resolve-circles (x z radius packed)
  "Push the disc out of every packed circle in original order. Requery after
   each push so a newly reached obstacle cannot be missed by the broadphase."
  (declare (type f32 x z radius) (type (simple-array single-float (*)) packed))
  (labels ((nearby () (circle-candidates packed (- x radius) (- z radius) (+ x radius) (+ z radius))))
    (let ((ids (nearby)))
      (loop for i of-type fixnum = (if ids (pop ids) -1) while (>= i 0)
            do (let* ((dx (- x (aref packed i))) (dz (- z (aref packed (+ i 1))))
                      (min-dist (+ radius (aref packed (+ i 2))))
                      (d2 (+ (* dx dx) (* dz dz))))
                 (when (< d2 (* min-dist min-dist))
                   (if (> d2 1f-10)
                       (let ((scale (/ min-dist (sqrt d2))))
                         (setf x (+ (aref packed i) (* dx scale)) z (+ (aref packed (+ i 1)) (* dz scale))))
                       (setf x (+ (aref packed i) min-dist) z (aref packed (+ i 1))))
                   (setf ids (remove-if (lambda (k) (<= k i)) (nearby))))))))
  (values x z))

(export-api sweep-disc-slide ray-aabb-hit arc-length-sampler)

(defun ray-aabb-hit (origin direction lo hi &optional (max-distance most-positive-single-float))
  "Slab intersection, including rays parallel to a slab. Return entry and
exit distance, or NIL. Origin inside the box returns entry zero."
  (let ((enter 0f0) (exit (float max-distance 1f0)))
    (loop for o in (list (v3-x origin) (v3-y origin) (v3-z origin))
          for d in (list (v3-x direction) (v3-y direction) (v3-z direction))
          for a in (list (v3-x lo) (v3-y lo) (v3-z lo))
          for b in (list (v3-x hi) (v3-y hi) (v3-z hi))
          do (if (< (abs d) 1f-7)
                 (unless (<= a o b) (return-from ray-aabb-hit nil))
                 (let* ((u (/ (- a o) d)) (v (/ (- b o) d)))
                   (setf enter (max enter (min u v)) exit (min exit (max u v)))
                   (when (> enter exit) (return-from ray-aabb-hit nil)))))
    (values enter exit)))

(defun sweep-disc-slide (x z dx dz radius packed &key (iterations 3))
  "Continuous swept-circle contact against packed static discs. Earliest
impact, then project remaining displacement onto the tangent. Returns final
X, Z and whether a collision occurred. No velocity tunnelling."
  (declare (type (simple-array single-float (*)) packed))
  (let ((x (float x 1f0)) (z (float z 1f0)) (dx (float dx 1f0)) (dz (float dz 1f0))
        (radius (float radius 1f0)) (hit nil))
    (multiple-value-bind (rx rz) (resolve-circles x z radius packed)
      (when (or (/= rx x) (/= rz z)) (setf hit t x rx z rz)))
    (dotimes (pass iterations)
      (let ((a (+ (* dx dx) (* dz dz))) (best 1f0) (cx 0f0) (cz 0f0) (contact nil))
        (when (< a 1f-10) (return))
        (loop for i fixnum in (circle-candidates packed
                                      (- (min x (+ x dx)) radius) (- (min z (+ z dz)) radius)
                                      (+ (max x (+ x dx)) radius) (+ (max z (+ z dz)) radius))
              for px = (aref packed i) for pz = (aref packed (+ i 1))
              for r = (+ radius (aref packed (+ i 2)))
              when (and (<= (- (min x (+ x dx)) r) px (+ (max x (+ x dx)) r))
                        (<= (- (min z (+ z dz)) r) pz (+ (max z (+ z dz)) r)))
                do (let* ((ox (- x px)) (oz (- z pz))
                          (qb (+ (* ox dx) (* oz dz)))
                          (qc (- (+ (* ox ox) (* oz oz)) (* r r)))
                          (disc (- (* qb qb) (* a qc))))
                     (when (and (< qb 0f0) (>= disc 0f0))
                       (let ((u (max 0f0 (/ (- (- qb) (sqrt disc)) a))))
                         (when (< u best)
                           (setf best u cx px cz pz contact t))))))
        (if (not contact)
            (progn (incf x dx) (incf z dz) (return))
            (let* ((u (max 0f0 (- best (/ .001f0 (sqrt a)))))
                   (hx (+ x (* best dx))) (hz (+ z (* best dz)))
                   (nx (- hx cx)) (nz (- hz cz))
                   (len (max .0001f0 (sqrt (+ (* nx nx) (* nz nz)))))
                   (kx (/ nx len)) (kz (/ nz len)))
              (setf x (+ x (* u dx)) z (+ z (* u dz)) hit t)
              (setf dx (* dx (- 1f0 best)) dz (* dz (- 1f0 best)))
              (let ((inward (min 0f0 (+ (* dx kx) (* dz kz)))))
                (decf dx (* inward kx)) (decf dz (* inward kz)))))))
    (values x z hit)))

(defun arc-length-sampler (path &key (samples 128))
  "Make a reusable equal-distance parameterization of a procedural PATH.
Returns sampler u -> x,y,z, and its approximate length. The lookup is
binary searched and preserves both exact endpoints."
  (unless (<= 2 samples 4096) (error "Arc-length table needs 2..4096 samples."))
  (let* ((n (1+ samples)) (points (make-array n))
         (distances (make-array n :element-type 'single-float :initial-element 0f0))
         (length 0f0))
    (dotimes (i n)
      (setf (aref points i) (multiple-value-bind (x y z) (funcall path (/ (float i 1f0) samples)) (v3 x y z)))
      (when (plusp i)
        (incf length (v3-len (v3- (aref points i) (aref points (1- i)))))
        (setf (aref distances i) length)))
    (values (lambda (u)
              (let* ((target (* length (clampf (float u 1f0) 0f0 1f0)))
                     (lo 0) (hi samples))
                (loop while (> (- hi lo) 1)
                      for mid = (floor (+ hi lo) 2)
                      do (if (< (aref distances mid) target) (setf lo mid) (setf hi mid)))
                (let* ((d (- (aref distances hi) (aref distances lo)))
                       (f (if (> d 1f-8) (/ (- target (aref distances lo)) d) 0f0))
                       (p (v3-lerp (aref points lo) (aref points hi) (clampf f 0f0 1f0))))
                  (values (v3-x p) (v3-y p) (v3-z p)))))
            length)))
