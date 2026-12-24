;;;; sculpt.lisp — LAYER 3: shaping meshes.
;;;;
;;;; mesh.lisp turns one surface formula into a mesh. This file is the rest of the modelling kit:
;;;; ways to MAKE shapes that are not a single formula, and ways to CHANGE a mesh you already have.
;;;; Every function takes meshes and returns a new mesh; a MESH-DATA is never altered in place.
;;;;
;;;;   making     LATHE-MESH   spin a profile around the Y axis      (vases, eggs, capsules, horns' roots)
;;;;              TUBE-MESH    sweep a circle along a curve           (tails, horns, tentacles, whiskers)
;;;;              PILLOW-MESH  inflate a flat outline into a plump    (ears, leaves, petals, flames)
;;;;                           body, the way a sphere is a circle
;;;;   moving     MESH-TRANSFORM  one matrix        MESH-MIRROR  flip across an axis, winding and all
;;;;              MESH-DEFORM     any (x y z) -> (x y z) function; normals follow
;;;;              BEND-DEFORMER TWIST-DEFORMER TAPER-DEFORMER   ready-made deformers (higher-order:
;;;;                              each is a function that returns the function MESH-DEFORM wants)
;;;;   shading    MESH-SMOOTH-NORMALS (average over shared corners)   MESH-FLAT-NORMALS (every face its own)
;;;;   detail     MESH-SUBDIVIDE  (four triangles for one)            MESH-DISPLACE (push along normals)
;;;;   checking   MESH-BOUNDS  MESH-TRIANGLE-COUNT  MESH-PROBLEMS
;;;;
;;;; All of it is ordinary build-time Lisp: the game makes its meshes once, when it starts. Nothing here
;;;; is on the per-frame path, so it favours clarity over speed.
;;;;
;;;; CONVENTION: triangles wind counter-clockwise seen from outside, so the geometric normal of triangle
;;;; (a b c) is (b-a) x (c-a), and every vertex normal agrees with the faces around it.

(in-package :leaf)

(export-api mesh-vertex-count mesh-triangle-count mesh-bounds mesh-problems mesh-rekey vertex-position vertex-normal vertex-float
            mesh-transform mesh-mirror mesh-deform mesh-displace mesh-smooth-normals mesh-flat-normals mesh-subdivide
            bend-deformer twist-deformer taper-deformer
            lathe-mesh tube-mesh pillow-mesh outline-point)

;;; --- Reading a mesh ------------------------------------------------------------------------------------

(defun mesh-vertex-count (mesh) (floor (length (mesh-data-vertices mesh)) +vertex-floats+))
(defun mesh-triangle-count (mesh) (floor (length (mesh-data-indices mesh)) 3))

(defun vertex-float (mesh i k) (aref (mesh-data-vertices mesh) (+ (* i +vertex-floats+) k)))
(defun vertex-position (mesh i) (v3 (vertex-float mesh i 0) (vertex-float mesh i 1) (vertex-float mesh i 2)))
(defun vertex-normal (mesh i) (v3 (vertex-float mesh i 3) (vertex-float mesh i 4) (vertex-float mesh i 5)))
(defun triangle-corner (mesh t-index k) (aref (mesh-data-indices mesh) (+ (* 3 t-index) k)))

(defun mesh-rekey (mesh key)
  "The same mesh under another KEY (the renderer caches GPU buffers by key, so every distinct shape needs its own)."
  (mesh-data-with mesh :key key))

(defun mesh-bounds (mesh)
  "(values MIN MAX): the corners of the box around every vertex, as V3s."
  (let ((lo (list most-positive-single-float most-positive-single-float most-positive-single-float))
        (hi (list most-negative-single-float most-negative-single-float most-negative-single-float)))
    (dotimes (i (mesh-vertex-count mesh))
      (dotimes (k 3)
        (let ((x (vertex-float mesh i k)))
          (setf (nth k lo) (min (nth k lo) x) (nth k hi) (max (nth k hi) x)))))
    (values (apply #'v3 lo) (apply #'v3 hi))))

(defun mesh-problems (mesh)
  "A list of strings describing what is wrong with MESH; NIL when it is sound. Catches indices that point
outside the vertex array, an index count that is not a whole number of triangles, numbers that are not finite,
and normals that are not unit length. The tests run it over the whole catalogue."
  (let ((problems '()) (nv (mesh-vertex-count mesh)) (vertices (mesh-data-vertices mesh)))
    (unless (zerop (mod (length vertices) +vertex-floats+)) (push "vertex array has incomplete attributes" problems))
    (unless (zerop (mod (length (mesh-data-indices mesh)) 3)) (push "index count is not a multiple of three" problems))
    (when (some (lambda (i) (>= i nv)) (mesh-data-indices mesh)) (push "an index points past the last vertex" problems))
    (when (find-if (lambda (x) (or (/= x x) (> (abs x) 1f9))) vertices) (push "a vertex number is not finite" problems))
    (when (loop for i below nv
                thereis (> (abs (- 1f0 (v3-len (vertex-normal mesh i)))) 0.03f0))
      (push "a normal is not unit length" problems))
    (nreverse problems)))

;;; --- Building a mesh vertex by vertex --------------------------------------------------------------------

(defun collect-mesh (key emit)
  "Build a MESH-DATA. EMIT is called with two functions, ADD-VERTEX (x y z nx ny nz u v) -> its index and
ADD-TRIANGLE (a b c); the growing arrays are local to this call, so from outside it is a pure function. ADD-VERTEX also takes
an optional painted colour (r g b a), white when left out."
  (let ((vertices (make-array 512 :element-type 'single-float :adjustable t :fill-pointer 0))
        (indices (make-array 512 :element-type '(unsigned-byte 32) :adjustable t :fill-pointer 0)))
    (flet ((add-vertex (x y z nx ny nz u v &optional (r 1f0) (g 1f0) (b 1f0) (a 1f0))
             (prog1 (floor (length vertices) +vertex-floats+)
               (dolist (value (list x y z nx ny nz u v r g b a)) (vector-push-extend (float value 1f0) vertices))))
           (add-triangle (a b c)
             (vector-push-extend a indices) (vector-push-extend b indices) (vector-push-extend c indices)))
      (funcall emit #'add-vertex #'add-triangle))
    (make-mesh-data :key key
                    :vertices (coerce vertices '(simple-array single-float (*)))
                    :indices (coerce indices '(simple-array (unsigned-byte 32) (*))))))

(defun normalized (x y z)
  "(values x y z) scaled to unit length; straight up when there is no direction to speak of."
  (let ((len (sqrt (+ (* x x) (* y y) (* z z)))))
    (if (< len 1f-9) (values 0f0 1f0 0f0) (values (/ x len) (/ y len) (/ z len)))))

(defun grid-triangles (add-triangle first-index rings columns)
  "Join a grid of RINGS rows of (COLUMNS + 1) vertices (the last column repeats the first, so the seam has its
own uv) into counter-clockwise triangles, as a lathe or a tube needs: rows run along the shape, columns around."
  (let ((stride (1+ columns)))
    (dotimes (k (1- rings))
      (dotimes (i columns)
        (let ((a (+ first-index i (* k stride))) (b (+ first-index i 1 (* k stride)))
              (c (+ first-index i (* (1+ k) stride))) (d (+ first-index i 1 (* (1+ k) stride))))
          (funcall add-triangle a c b)
          (funcall add-triangle b c d))))))

;;; --- Moving a mesh ----------------------------------------------------------------------------------------

(defun flip-winding (indices)
  (let ((out (copy-seq indices)))
    (loop for i from 0 below (length out) by 3 do (rotatef (aref out (+ i 1)) (aref out (+ i 2))))
    out))

(defun mat4-handedness (m)
  "Positive for a matrix that keeps left and right, negative for one that mirrors (determinant of its 3x3 part)."
  (let ((ax (aref m 0)) (ay (aref m 1)) (az (aref m 2)) (bx (aref m 4)) (by (aref m 5)) (bz (aref m 6))
        (cx (aref m 8)) (cy (aref m 9)) (cz (aref m 10)))
    (+ (* ax (- (* by cz) (* bz cy))) (* ay (- (* bz cx) (* bx cz))) (* az (- (* bx cy) (* by cx))))))

(defun mesh-transform (mesh matrix &key (key (mesh-data-key mesh)))
  "MESH with every position moved by MATRIX and every normal by its inverse transpose (so scaling a sphere into an
egg keeps the shading right). A matrix that mirrors reverses the triangles' winding so they still face outward."
  (let* ((inv (mat4-inverse matrix)) (src (mesh-data-vertices mesh)) (dst (copy-seq src)))
    (if (and *native-affine-mesh* (>= (length src) (* 64 +vertex-floats+))
             (zerop (aref matrix 3)) (zerop (aref matrix 7)) (zerop (aref matrix 11))
             (= 1f0 (aref matrix 15)))
        (funcall *native-affine-mesh* (/ (length src) +vertex-floats+) dst src matrix inv)
    (loop for o from 0 below (length src) by +vertex-floats+
          do (let ((p (mat4-transform-point matrix (v3 (aref src o) (aref src (+ o 1)) (aref src (+ o 2)))))
                   (nx (aref src (+ o 3))) (ny (aref src (+ o 4))) (nz (aref src (+ o 5))))
               (setf (aref dst o) (v3-x p) (aref dst (+ o 1)) (v3-y p) (aref dst (+ o 2)) (v3-z p))
               (multiple-value-bind (x y z)
                   (normalized (+ (* (aref inv 0) nx) (* (aref inv 1) ny) (* (aref inv 2) nz))
                               (+ (* (aref inv 4) nx) (* (aref inv 5) ny) (* (aref inv 6) nz))
                               (+ (* (aref inv 8) nx) (* (aref inv 9) ny) (* (aref inv 10) nz)))
                 (setf (aref dst (+ o 3)) x (aref dst (+ o 4)) y (aref dst (+ o 5)) z))))
    )
    (make-mesh-data :key key :vertices dst
                    :indices (if (minusp (mat4-handedness matrix)) (flip-winding (mesh-data-indices mesh)) (mesh-data-indices mesh)))))

(defun mesh-mirror (mesh axis &key (key (mesh-data-key mesh)))
  "MESH reflected across the plane through the origin that is square to AXIS (:x, :y or :z)."
  (mesh-transform mesh (mat4-scaling (ecase axis (:x (v3 -1 1 1)) (:y (v3 1 -1 1)) (:z (v3 1 1 -1)))) :key key))

;;; --- Deforming a mesh -------------------------------------------------------------------------------------

(defun deformed-normal (deformer x y z nx ny nz)
  "The normal (nx ny nz) at (x y z) after DEFORMER, from the deformer's own slope: n' is proportional to
(J^-T n), and J^-T is the three cross products of J's columns, so no inverse is needed."
  (let ((e 1f-3))
    (flet ((at (dx dy dz) (multiple-value-list (funcall deformer (+ x dx) (+ y dy) (+ z dz)))))
      (flet ((column (dx dy dz)                   ; d(deformer)/d(axis), by central differences
               (mapcar (lambda (hi lo) (/ (- hi lo) (* 2 e))) (at dx dy dz) (at (- dx) (- dy) (- dz)))))
        (let* ((a (apply #'v3 (column e 0 0))) (b (apply #'v3 (column 0 e 0))) (c (apply #'v3 (column 0 0 e)))
               (bc (v3-cross b c)) (ca (v3-cross c a)) (ab (v3-cross a b)))
          (normalized (+ (* nx (v3-x bc)) (* ny (v3-x ca)) (* nz (v3-x ab)))
                      (+ (* nx (v3-y bc)) (* ny (v3-y ca)) (* nz (v3-y ab)))
                      (+ (* nx (v3-z bc)) (* ny (v3-z ca)) (* nz (v3-z ab)))))))))

(defun mesh-deform (mesh deformer &key (key (mesh-data-key mesh)))
  "MESH with every vertex sent through DEFORMER, a function (x y z) -> (values x y z). Normals are carried along
by the deformer's slope, so hard edges stay hard and smooth surfaces stay smooth. DEFORMER should keep left and
right (no reflections; use MESH-MIRROR for those). Deforming moves only existing vertices, so subdivide first
when a bend needs more points to bend with."
  (let* ((src (mesh-data-vertices mesh)) (dst (copy-seq src)))
    (loop for o from 0 below (length src) by +vertex-floats+
          do (let ((x (aref src o)) (y (aref src (+ o 1))) (z (aref src (+ o 2))))
               (multiple-value-bind (px py pz) (funcall deformer x y z)
                 (setf (aref dst o) (float px 1f0) (aref dst (+ o 1)) (float py 1f0) (aref dst (+ o 2)) (float pz 1f0)))
               (multiple-value-bind (nx ny nz) (deformed-normal deformer x y z (aref src (+ o 3)) (aref src (+ o 4)) (aref src (+ o 5)))
                 (setf (aref dst (+ o 3)) nx (aref dst (+ o 4)) ny (aref dst (+ o 5)) nz))))
    (make-mesh-data :key key :vertices dst :indices (mesh-data-indices mesh))))

(defun bend-deformer (angle length)
  "A deformer for a mesh standing along +Y: it curves toward +Z, turning ANGLE radians over LENGTH units of height."
  (if (< (abs angle) 1f-5)
      (lambda (x y z) (values x y z))
      (let ((radius (/ length angle)))
        (lambda (x y z)
          (let ((theta (/ y radius)) (d (- radius z)))
            (values x (* d (sin theta)) (- radius (* d (cos theta)))))))))

(defun twist-deformer (radians-per-unit)
  "A deformer that turns every slice of a mesh about the Y axis by RADIANS-PER-UNIT for each unit of height."
  (lambda (x y z)
    (let* ((a (* radians-per-unit y)) (c (cos a)) (s (sin a)))
      (values (- (* c x) (* s z)) y (+ (* s x) (* c z))))))

(defun taper-deformer (from to length)
  "A deformer that scales the Y axis's cross-section by FROM at y = 0 and by TO at y = LENGTH, linearly between."
  (lambda (x y z)
    (let ((s (lerpf from to (clampf (/ y length) 0f0 1f0))))
      (values (* s x) y (* s z)))))

;;; --- Shading a mesh ---------------------------------------------------------------------------------------

(defun position-key (mesh i)
  "Vertices at the same place (to a ten-thousandth) share a key, whatever their uv."
  (list (round (* 1f4 (vertex-float mesh i 0))) (round (* 1f4 (vertex-float mesh i 1))) (round (* 1f4 (vertex-float mesh i 2)))))

(defun face-normal-sums (mesh)
  "A hash table from position key to the sum of the (area-weighted) normals of every triangle touching it."
  (let ((sums (make-hash-table :test 'equal)))
    (dotimes (tri (mesh-triangle-count mesh) sums)
      (let* ((ia (triangle-corner mesh tri 0)) (ib (triangle-corner mesh tri 1)) (ic (triangle-corner mesh tri 2))
             (pa (vertex-position mesh ia))
             (n (v3-cross (v3- (vertex-position mesh ib) pa) (v3- (vertex-position mesh ic) pa))))
        (dolist (i (list ia ib ic))
          (let ((sum (or (gethash (position-key mesh i) sums) (v3 0 0 0))))
            (setf (gethash (position-key mesh i) sums) (v3+ sum n))))))))

(defun mesh-smooth-normals (mesh &key (key (mesh-data-key mesh)))
  "MESH with each normal replaced by the average of the faces around that spot, so a faceted mesh shades as one
smooth skin. Corners that coincide in space share a normal even when their uv differ (a seam stays invisible)."
  (let ((sums (face-normal-sums mesh)) (dst (copy-seq (mesh-data-vertices mesh))))
    (dotimes (i (mesh-vertex-count mesh))
      (let ((sum (gethash (position-key mesh i) sums)) (o (* i +vertex-floats+)))
        (when (and sum (> (v3-len2 sum) 1f-14))
          (multiple-value-bind (x y z) (normalized (v3-x sum) (v3-y sum) (v3-z sum))
            (setf (aref dst (+ o 3)) x (aref dst (+ o 4)) y (aref dst (+ o 5)) z)))))
    (make-mesh-data :key key :vertices dst :indices (mesh-data-indices mesh))))

(defun mesh-flat-normals (mesh &key (key (mesh-data-key mesh)))
  "MESH with its vertices unshared and each triangle given its own face normal: crystals, cut gems, faceted rock."
  (collect-mesh key
    (lambda (add-vertex add-triangle)
      (dotimes (tri (mesh-triangle-count mesh))
        (let* ((corners (list (triangle-corner mesh tri 0) (triangle-corner mesh tri 1) (triangle-corner mesh tri 2)))
               (pa (vertex-position mesh (first corners)))
               (n (v3-cross (v3- (vertex-position mesh (second corners)) pa) (v3- (vertex-position mesh (third corners)) pa))))
          (multiple-value-bind (nx ny nz) (normalized (v3-x n) (v3-y n) (v3-z n))
            (let ((new (mapcar (lambda (i)
                                 (funcall add-vertex (vertex-float mesh i 0) (vertex-float mesh i 1) (vertex-float mesh i 2)
                                          nx ny nz (vertex-float mesh i 6) (vertex-float mesh i 7)
                                          (vertex-float mesh i 8) (vertex-float mesh i 9) (vertex-float mesh i 10) (vertex-float mesh i 11)))
                               corners)))
              (funcall add-triangle (first new) (second new) (third new)))))))))

;;; --- Adding detail ----------------------------------------------------------------------------------------

(defun mesh-subdivide (mesh &key (key (mesh-data-key mesh)))
  "MESH with every triangle cut into four at its edges' midpoints. The shape does not change (the new points lie on
the old edges); what you gain is more vertices for MESH-DEFORM to bend and MESH-DISPLACE to push."
  (let ((midpoints (make-hash-table :test 'equal)))
    (collect-mesh key
      (lambda (add-vertex add-triangle)
        (dotimes (i (mesh-vertex-count mesh))
          (apply add-vertex (loop for k below +vertex-floats+ collect (vertex-float mesh i k))))
        (flet ((midpoint (i j)
                 (let ((edge (cons (min i j) (max i j))))
                   (or (gethash edge midpoints)
                       (setf (gethash edge midpoints)
                             (multiple-value-bind (nx ny nz)
                                 (normalized (* 0.5 (+ (vertex-float mesh i 3) (vertex-float mesh j 3)))
                                             (* 0.5 (+ (vertex-float mesh i 4) (vertex-float mesh j 4)))
                                             (* 0.5 (+ (vertex-float mesh i 5) (vertex-float mesh j 5))))
                               (flet ((mid (k) (* 0.5 (+ (vertex-float mesh i k) (vertex-float mesh j k)))))
                                 (funcall add-vertex (mid 0) (mid 1) (mid 2) nx ny nz (mid 6) (mid 7) (mid 8) (mid 9) (mid 10) (mid 11)))))))))
          (dotimes (tri (mesh-triangle-count mesh))
            (let* ((a (triangle-corner mesh tri 0)) (b (triangle-corner mesh tri 1)) (c (triangle-corner mesh tri 2))
                   (ab (midpoint a b)) (bc (midpoint b c)) (ca (midpoint c a)))
              (funcall add-triangle a ab ca) (funcall add-triangle ab b bc)
              (funcall add-triangle ca bc c) (funcall add-triangle ab bc ca))))))))

(defun mesh-displace (mesh fn amount &key (key (mesh-data-key mesh)))
  "MESH with each vertex pushed along its normal by AMOUNT * (FN x y z), FN being a pure function to about -1..1
(noise, usually). Normals are then recomputed smooth, so run it on a subdivided, smooth mesh: rock, bark, a lumpy blob."
  (let ((moved (copy-seq (mesh-data-vertices mesh))))
    (dotimes (i (mesh-vertex-count mesh))
      (let* ((o (* i +vertex-floats+)) (d (* amount (funcall fn (aref moved o) (aref moved (+ o 1)) (aref moved (+ o 2))))))
        (incf (aref moved o) (* d (aref moved (+ o 3))))
        (incf (aref moved (+ o 1)) (* d (aref moved (+ o 4))))
        (incf (aref moved (+ o 2)) (* d (aref moved (+ o 5))))))
    (mesh-smooth-normals (make-mesh-data :key key :vertices moved :indices (mesh-data-indices mesh)))))

;;; --- LATHE: spin a profile around the Y axis -------------------------------------------------------------

(defun profile-normal (from to)
  "Outward unit normal (values r y) of the profile segment FROM -> TO, both (r y), for a profile that rises with y."
  (let* ((dr (- (first to) (first from))) (dy (- (second to) (second from))) (len (sqrt (+ (* dr dr) (* dy dy)))))
    (if (< len 1f-9) (values 1f0 0f0) (values (/ dy len) (/ (- dr) len)))))

(defun profile-rings (profile)
  "Expand a lathe PROFILE into rings (r y nr ny arclength). Each entry is (r y), (r y :sharp), or (r y nr ny).
A plain entry's normal averages the segments on either side (so the surface is smooth there); a :SHARP entry becomes
two rings at one place, one per side, so the edge between a cylinder and its cap stays crisp."
  (let* ((points (mapcar (lambda (e) (list (float (first e) 1f0) (float (second e) 1f0))) profile))
         (n (length points)) (rings '()) (arc 0f0))
    (flet ((segment-normal (i)           ; normal of the segment from point i to point i+1
             (multiple-value-list (profile-normal (nth i points) (nth (1+ i) points)))))
      (dotimes (i n)
        (let* ((entry (nth i profile)) (point (nth i points))
               (before (and (> i 0) (segment-normal (1- i)))) (after (and (< i (1- n)) (segment-normal i))))
          (when (> i 0)
            (incf arc (let ((p (nth (1- i) points)))
                        (sqrt (+ (expt (- (first point) (first p)) 2) (expt (- (second point) (second p)) 2))))))
          (flet ((ring (normal) (push (list (first point) (second point) (first normal) (second normal) arc) rings)))
            (cond ((and (= (length entry) 4) (numberp (third entry)))
                   (ring (list (float (third entry) 1f0) (float (fourth entry) 1f0))))
                  ((and (eq (third entry) :sharp) before after) (ring before) (ring after))
                  ((and before after)
                   (multiple-value-bind (x y) (normalized (+ (first before) (first after)) (+ (second before) (second after)) 0f0)
                     (ring (list x y))))
                  (t (ring (or before after (list 1f0 0f0)))))))))
    (let ((total (max 1f-9 arc)))
      (mapcar (lambda (ring) (list (first ring) (second ring) (third ring) (fourth ring) (/ (fifth ring) total))) (nreverse rings)))))

(defun lathe-mesh (key profile &key (segments 24))
  "Spin PROFILE, a list of (r y) points running from the bottom of the shape to the top, around the Y axis in SEGMENTS
steps. Normals come from the profile's own slope, so a sphere made this way is as smooth as a formula could make it,
and a (r y :sharp) point gives a crisp edge. Start or end on r = 0 to close the ends:
  (lathe-mesh :cone '((0 0) (1 0 :sharp) (0 1)))   ; a base disc, then the side"
  (let ((rings (profile-rings profile)))
    (collect-mesh key
      (lambda (add-vertex add-triangle)
        (dolist (ring rings)
          (destructuring-bind (r y nr ny v) ring
            (dotimes (i (1+ segments))
              (let* ((u (/ (float i 1f0) segments)) (a (* +tau+ u)))
                (funcall add-vertex (* r (cos a)) y (* r (sin a)) (* nr (cos a)) ny (* nr (sin a)) u v)))))
        (grid-triangles add-triangle 0 (length rings) segments)))))

;;; --- TUBE: sweep a circle along a curve ------------------------------------------------------------------

(defun path-sample (path radius u)
  "At U along the curve: (values position tangent radius slope), the slope being d(radius)/d(arc length)."
  (let* ((h 1f-3) (u0 (max 0f0 (- u h))) (u1 (min 1f0 (+ u h))))
    (multiple-value-bind (x0 y0 z0) (funcall path u0)
      (multiple-value-bind (x1 y1 z1) (funcall path u1)
        (let* ((d (v3 (- x1 x0) (- y1 y0) (- z1 z0))) (len (max 1f-9 (v3-len d))))
          (multiple-value-bind (x y z) (funcall path u)
            (values (v3 x y z) (v3* d (/ 1f0 len)) (float (funcall radius u) 1f0)
                    (/ (- (funcall radius u1) (funcall radius u0)) len))))))))

(defun any-perpendicular (tangent)
  "A unit vector square to TANGENT: the world axis it is least aligned with, made square."
  (let* ((axis (cond ((and (<= (abs (v3-x tangent)) (abs (v3-y tangent))) (<= (abs (v3-x tangent)) (abs (v3-z tangent)))) (v3 1 0 0))
                     ((<= (abs (v3-y tangent)) (abs (v3-z tangent))) (v3 0 1 0))
                     (t (v3 0 0 1))))
         (n (v3- axis (v3* tangent (v3-dot axis tangent)))))
    (v3-norm n)))

(defun tube-frames (tangents)
  "Normals for each tangent, carried along the curve by parallel transport so the tube never twists on itself."
  (let ((frames '()) (normal nil))
    (dolist (tangent tangents (nreverse frames))
      (setf normal (if normal
                       (v3-norm (v3- normal (v3* tangent (v3-dot normal tangent))))
                       (any-perpendicular tangent)))
      (push normal frames))))

(defun tube-mesh (key path radius &key (segments 12) (steps 16) (caps t))
  "A tube swept along PATH, a function u -> (values x y z) for u in [0,1], whose thickness at u is (RADIUS u).
STEPS rings along the way and SEGMENTS around. CAPS closes the ends with flat discs; a radius that falls to 0 at
an end closes it to a point instead (a horn, a claw). Tilted cross-sections stay square to the curve, and normals lean
with the radius, so a tapering tube shades like a cone, not a cylinder."
  (let* ((samples (loop for i from 0 to steps collect (multiple-value-list (path-sample path radius (/ (float i 1f0) steps)))))
         (tangents (mapcar #'second samples)) (frames (tube-frames tangents)))
    (collect-mesh key
      (lambda (add-vertex add-triangle)
        (loop for (position tangent r slope) in samples for normal in frames for i from 0
              do (let ((binormal (v3-cross normal tangent)) (v (/ (float i 1f0) steps)))
                   (dotimes (j (1+ segments))
                     (let* ((u (/ (float j 1f0) segments)) (a (* +tau+ u))
                            (dir (v3+ (v3* normal (cos a)) (v3* binormal (sin a))))
                            (p (v3+ position (v3* dir r))) (n (v3-norm (v3- dir (v3* tangent slope)))))
                       (funcall add-vertex (v3-x p) (v3-y p) (v3-z p) (v3-x n) (v3-y n) (v3-z n) u v)))))
        (grid-triangles add-triangle 0 (1+ steps) segments)
        (when caps
          (loop for end in '(:start :end)
                do (destructuring-bind (position tangent r slope) (if (eq end :start) (first samples) (car (last samples)))
                     (declare (ignore slope))
                     (let* ((normal (if (eq end :start) (first frames) (car (last frames)))) (binormal (v3-cross normal tangent))
                            (out (if (eq end :start) (v3-neg tangent) tangent))
                            (centre (funcall add-vertex (v3-x position) (v3-y position) (v3-z position)
                                             (v3-x out) (v3-y out) (v3-z out) 0.5 0.5))
                            (ring (loop for j from 0 to segments
                                        collect (let* ((a (* +tau+ (/ (float j 1f0) segments)))
                                                       (p (v3+ position (v3* (v3+ (v3* normal (cos a)) (v3* binormal (sin a))) r))))
                                                  (funcall add-vertex (v3-x p) (v3-y p) (v3-z p) (v3-x out) (v3-y out) (v3-z out)
                                                           (+ 0.5 (* 0.5 (cos a))) (+ 0.5 (* 0.5 (sin a))))))))
                       (loop for (a b) on ring while b
                             do (if (eq end :start) (funcall add-triangle centre a b) (funcall add-triangle centre b a)))))))))))

;;; --- PILLOW: inflate a flat outline ------------------------------------------------------------------------

(defun outline-point (points u)
  "The point at U in [0,1) around the closed smooth outline through POINTS, a list of (x y); returns (values x y).
Catmull-Rom, so the outline passes through every point and rounds off the corners between them."
  (let* ((vec (coerce (mapcar (lambda (p) (v3 (first p) (second p) 0)) points) 'vector)) (n (length vec))
         (s (* (- u (floor u)) n)) (i (floor s)))
    (flet ((pt (k) (aref vec (mod k n))))
      (let ((p (catmull-rom (pt (1- i)) (pt i) (pt (1+ i)) (pt (+ i 2)) (- s i))))
        (values (v3-x p) (v3-y p))))))

(defun pillow-mesh (key outline &key (thickness 0.5f0) (segments 32) (rings 10) centre)
  "Inflate OUTLINE, a closed list of (x y) points in the XY plane, into a plump body THICKNESS deep in Z (it bulges
to +THICKNESS at the front and -THICKNESS at the back). It is the sphere's construction with the circle swapped for
your outline: each ring is the outline shrunk toward CENTRE (the average of the points unless given) and slid along Z,
which makes ears, leaves, petals and flames in one call. Choose a CENTRE the whole outline can be seen from."
  (let* ((n (length outline))
         (cx (if centre (first centre) (/ (reduce #'+ outline :key #'first) n)))
         (cy (if centre (second centre) (/ (reduce #'+ outline :key #'second) n))))
    (parametric-mesh key
                     (lambda (u v)
                       (multiple-value-bind (ox oy) (outline-point outline u)
                         (let* ((phi (* +pi+ v)) (s (sin phi)))
                           (values (+ cx (* s (- ox cx))) (+ cy (* s (- oy cy))) (* thickness (cos phi))))))
                     segments rings :normal-eps 2f-3)))
