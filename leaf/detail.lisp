;;;; detail.lisp — sculpting tools for silhouette, carved detail and complex forms.
;;;; All operations emit ordinary indexed Leaf meshes. No renderer dependency.
(in-package :leaf)
(export-api relief-stroke relief-disc relief-combine geo-relief-panel geo-relief-medallion
            geo-morph-loft mesh-lattice mesh-radial-relief mesh-surface-displace)

(defun relief-falloff (distance radius)
  (let ((s (clampf (- 1f0 (/ (float distance 1f0) (float radius 1f0))) 0f0 1f0)))
    (* s s (- 3f0 (* 2f0 s)))))

(defun relief-stroke (points width height)
  "A smooth engraving/raised stroke along a polyline of XY points.
   WIDTH is the distance from centre to edge. HEIGHT may be negative."
  (unless (and (>= (length points) 2) (> width 0)) (error "Stroke needs two points and positive width."))
  (let ((segments (loop for (a b) on points while b collect (list a b))))
    (lambda (x y)
      (let ((d2 most-positive-single-float))
        (dolist (s segments)
          (destructuring-bind ((ax ay) (bx by)) s
            (let* ((dx (- bx ax)) (dy (- by ay))
                   (t0 (clampf (float (/ (+ (* (- x ax) dx) (* (- y ay) dy)) (max 1f-12 (+ (* dx dx) (* dy dy)))) 1f0) 0f0 1f0)))
              (setf d2 (min d2 (+ (expt (- x ax (* t0 dx)) 2) (expt (- y ay (* t0 dy)) 2)))))))
        (* height (relief-falloff (sqrt d2) width))))))

(defun relief-disc (cx cy radius height)
  "Circular stamp with smooth falloff."
  (unless (> radius 0) (error "Stamp radius must be positive."))
  (lambda (x y) (* height (relief-falloff (sqrt (+ (expt (- x cx) 2) (expt (- y cy) 2))) radius))))

(defun relief-combine (fields &key (mode :sum))
  "Combine height fields by sum, maximum or minimum. Empty lists yield zero."
  (unless (member mode '(:sum :max :min)) (error "Unknown relief blend mode."))
  (lambda (x y)
    (if fields (reduce (ecase mode (:sum #'+) (:max #'max) (:min #'min))
                      fields :key (lambda (fn) (funcall fn x y))) 0f0)))

(defun relief-skin (key points triangles boundary thickness field)
  "Close a tessellated XY height field with a planar back and side walls.
   POINTS are XY; TRIANGLES and BOUNDARY are CCW. Normals derived from
   actual slopes, with hard side/back seams."
  (let* ((ps (coerce points 'vector)) (n (length ps))
         (z (map 'vector (lambda (p) (max (* -0.98f0 thickness) (float (apply field p) 1f0))) ps))
         (minx (reduce #'min points :key #'first)) (maxx (reduce #'max points :key #'first))
         (miny (reduce #'min points :key #'second)) (maxy (reduce #'max points :key #'second))
         (normals (make-array n :initial-element nil)))
    ;; Area-weighted vertex normals, shared across the front grid.
    (dolist (tri triangles)
      (destructuring-bind (a b c) tri
        (flet ((p (i) (v3 (first (aref ps i)) (second (aref ps i)) (aref z i))))
          (let ((normal (v3-cross (v3- (p b) (p a)) (v3- (p c) (p a)))))
            (dolist (i tri) (setf (aref normals i) (if (aref normals i) (v3+ (aref normals i) normal) normal)))))))
    (collect-mesh key
      (lambda (vertex triangle)
        (labels ((emit (i depth normal)
                   (destructuring-bind (x y) (aref ps i)
                     (funcall vertex x y depth (v3-x normal) (v3-y normal) (v3-z normal)
                              (/ (- x minx) (- maxx minx)) (/ (- y miny) (- maxy miny))))))
          (dotimes (i n) (emit i (aref z i) (topo-unit (aref normals i) (v3 0 0 1))))
          ;; Back is planar and convex: triangulate a boundary fan instead
          ;; of duplicating the dense relief grid on an invisible flat face.
          (let* ((count (length boundary))
                 (cx (/ (reduce #'+ boundary :key (lambda (i) (first (aref ps i)))) count))
                 (cy (/ (reduce #'+ boundary :key (lambda (i) (second (aref ps i)))) count))
                 (hub (funcall vertex cx cy (- thickness) 0 0 -1 0.5 0.5))
                 (back (mapcar (lambda (i) (emit i (- thickness) (v3 0 0 -1))) boundary)))
            (loop for (a b) on (append back (list (first back))) while b do (funcall triangle hub b a)))
          (dolist (tri triangles) (apply triangle tri))
          (loop for (a b) on (append boundary (list (first boundary))) while b do
            (destructuring-bind (ax ay) (aref ps a)
              (destructuring-bind (bx by) (aref ps b)
                (let* ((normal (v3-norm (v3 (- by ay) (- ax bx) 0)))
                       (p (emit a (- thickness) normal)) (q (emit b (- thickness) normal))
                       (r (emit b (aref z b) normal)) (s (emit a (aref z a) normal)))
                  (funcall triangle p q r) (funcall triangle p r s))))))))))

(defun geo-relief-panel (width height thickness field &key (x-steps 32) (y-steps 32) (key :relief-panel))
  "Closed XY plaque with a true carved or embossed front height field.
   FIELD takes local x,y and returns offset along +Z; back lies at -THICKNESS."
  (unless (and (> width 0) (> height 0) (> thickness 0)
               (<= 1 x-steps 256) (<= 1 y-steps 256))
    (error "Positive dimensions and 1..256 grid steps required."))
  (let* ((stride (1+ x-steps))
         (points (loop for j to y-steps append
                       (loop for i to x-steps collect
                             (list (* width (- (/ (float i 1f0) x-steps) 0.5f0))
                                   (* height (- (/ (float j 1f0) y-steps) 0.5f0))))))
         (triangles (loop for j below y-steps append
                          (loop for i below x-steps for a = (+ i (* j stride))
                                append (list (list a (1+ a) (+ a stride 1)) (list a (+ a stride 1) (+ a stride))))))
         (boundary (append (loop for i below x-steps collect i)
                           (loop for j below y-steps collect (+ x-steps (* j stride)))
                           (loop for i from x-steps downto 1 collect (+ i (* y-steps stride)))
                           (loop for j from y-steps downto 1 collect (* j stride)))))
    (relief-skin key points triangles boundary thickness field)))

(defun geo-relief-medallion (radius thickness field &key (segments 96) (rings 30) (key :relief-medallion))
  "Closed circular relief with concentric topology and a single centre vertex."
  (unless (and (> radius 0) (> thickness 0) (<= 3 segments 256) (<= 1 rings 128))
    (error "Positive dimensions, 3..256 segments and 1..128 rings required."))
  (let* ((points (cons (list 0f0 0f0)
                       (loop for j from 1 to rings append
                             (loop for i below segments for a = (* +tau+ (/ (float i 1f0) segments))
                                   for r = (* radius (/ (float j 1f0) rings))
                                   collect (list (* r (cos a)) (* r (sin a)))))))
         (triangles nil)
         (boundary (loop for i below segments collect (+ 1 (* (1- rings) segments) i))))
    (flet ((idx (j i) (+ 1 (* (1- j) segments) (mod i segments))))
      (dotimes (i segments) (push (list 0 (idx 1 i) (idx 1 (1+ i))) triangles))
      (loop for j from 1 below rings do
        (dotimes (i segments)
          (let ((a (idx j i)) (b (idx (1+ j) i)) (c (idx (1+ j) (1+ i))) (d (idx j (1+ i))))
            (push (list a b c) triangles) (push (list a c d) triangles)))))
    (relief-skin key points (nreverse triangles) boundary thickness field)))

(defun geo-morph-loft (rings &key (samples 5) (caps t) (key :morph-loft))
  "Interpolate corresponding points of ordered profile rings with Catmull-Rom
   curves before lofting. Ring counts must agree; end caps require convex
   planar rings. Prefer moderate spacing to avoid spline overshoot."
  (unless (and (>= (length rings) 2) (<= 1 samples 32)
               (>= (length (first rings)) 3)
               (every (lambda (r) (= (length r) (length (first rings)))) rings))
    (error "At least two equal-length rings and 1..32 samples required."))
  (let* ((n (length (first rings))) (steps (* samples (1- (length rings))))
         (columns (loop for i below n collect (coerce (mapcar (lambda (r) (nth i r)) rings) 'vector)))
         (sections (loop for i from 0 to steps for u = (/ (float i 1f0) steps)
                         collect (loop for col in columns collect
                                       (if (= i steps) (aref col (1- (length col))) (spline-point col u))))))
    (mesh-rekey (geo-loft sections :caps caps) key)))

(defun mesh-lattice (mesh offsets &key (key (mesh-data-key mesh)))
  "Cubic free-form deformation cage. OFFSETS is (i j k)->V3, where
   i,j,k are 0..3 across the bounding box. Offsets are in model units.
   Continuous position mapping keeps UV/normal seams joined."
  (multiple-value-bind (lo hi) (mesh-bounds mesh)
    (let* ((span (v3- hi lo)) (grid (make-array '(4 4 4))))
      (dotimes (i 4) (dotimes (j 4) (dotimes (k 4) (setf (aref grid i j k) (funcall offsets i j k)))))
      (mesh-deform mesh
        (lambda (x y z)
          (let* ((u (if (> (v3-x span) 1f-6) (/ (- x (v3-x lo)) (v3-x span)) 0.5f0))
                 (v (if (> (v3-y span) 1f-6) (/ (- y (v3-y lo)) (v3-y span)) 0.5f0))
                 (w (if (> (v3-z span) 1f-6) (/ (- z (v3-z lo)) (v3-z span)) 0.5f0))
                 (bu (foundry-bernstein u)) (bv (foundry-bernstein v)) (bw (foundry-bernstein w))
                 (dx 0f0) (dy 0f0) (dz 0f0))
            (dotimes (i 4) (dotimes (j 4) (dotimes (k 4)
              (let* ((p (aref grid i j k)) (weight (* (aref bu i) (aref bv j) (aref bw k))))
                (incf dx (* weight (v3-x p))) (incf dy (* weight (v3-y p))) (incf dz (* weight (v3-z p)))))))
            (values (+ x dx) (+ y dy) (+ z dz)))) :key key))))

(defun mesh-radial-relief (mesh field &key (amount 0.1f0) (key (mesh-data-key mesh)))
  "Flute, rib or twist a Y-axis sculpt. FIELD(angle,y) gives a signed
   dimensionless radial multiplier; AMOUNT controls its strength.
   Use a periodic angle field and preserve positive radial scale."
  (mesh-deform mesh
    (lambda (x y z)
      (let* ((radius (sqrt (+ (* x x) (* z z))))
             (s (if (< radius 1f-7) 1f0 (max 0.05f0 (+ 1f0 (* amount (funcall field (atan z x) y)))))))
        (values (* x s) y (* z s)))) :key key))

(defun mesh-surface-displace (mesh field amount &key (epsilon 1f-5) (crease (deg 45)) (key (mesh-data-key mesh)))
  "Seam-safe sculpt displacement. FIELD(x,y,z) controls signed displacement
   along the shared geometric normal; seam duplicates move together.
   Subdivide first for fine details. Large excursions can self-intersect."
  (multiple-value-bind (ids positions) (topo-weld-ids mesh epsilon)
    (let ((normals (make-array (length positions) :initial-element nil))
          (out (make-array (length positions))))
      (dolist (face (topo-valid-faces mesh ids))
        (let ((n (topo-geometric-normal mesh face)))
          (dolist (i face)
            (let ((j (aref ids i)))
              (setf (aref normals j) (if (aref normals j) (v3+ (aref normals j) n) n))))))
      (dotimes (i (length out))
        (let* ((p (aref positions i)) (normal (and (aref normals i) (topo-unit (aref normals i))))
               (d (* amount (funcall field (v3-x p) (v3-y p) (v3-z p)))))
          (setf (aref out i) (if normal (v3+ p (v3* normal d)) p))))
      (mesh-crease-normals
       (collect-mesh key
         (lambda (vertex triangle)
           (dotimes (i (mesh-vertex-count mesh)) (topo-emit-vertex vertex mesh i (aref out (aref ids i))))
           (dotimes (i (mesh-triangle-count mesh))
             (funcall triangle (triangle-corner mesh i 0) (triangle-corner mesh i 1) (triangle-corner mesh i 2)))))
       :angle crease :epsilon epsilon :key key))))
