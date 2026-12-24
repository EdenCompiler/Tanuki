;;;; topology.lisp — geometry-aware inspection, repair, crease normals and
;;;; subdivision. Geometry and rendering vertices are deliberately distinct:
;;;; positions can be welded for topology while UV/normal/color seams survive.
(in-package :leaf)
(export-api mesh-topology mesh-clean mesh-weld mesh-crease-normals mesh-loop-subdivide mesh-write-obj)

(defun topo-position-key (mesh i epsilon)
  (loop for k below 3 collect (round (/ (vertex-float mesh i k) epsilon))))

(defun topo-weld-ids (mesh epsilon)
  "Spatial buckets with a neighbour search. Unlike quantizing alone, points
   a tiny distance apart on opposite sides of a bucket boundary are welded."
  (unless (> epsilon 0) (error "Weld epsilon must be positive."))
  (let ((ids (make-array (mesh-vertex-count mesh) :element-type 'fixnum))
        (table (make-hash-table :test #'equal)) (positions (make-array 0 :adjustable t :fill-pointer 0))
        (limit (* epsilon epsilon)))
    (dotimes (i (length ids))
      (let* ((p (vertex-position mesh i))
             (x (floor (/ (v3-x p) epsilon))) (y (floor (/ (v3-y p) epsilon))) (z (floor (/ (v3-z p) epsilon)))
             (id (block match
                   (loop for dx from -1 to 1 do
                     (loop for dy from -1 to 1 do
                       (loop for dz from -1 to 1 do
                         (dolist (j (gethash (list (+ x dx) (+ y dy) (+ z dz)) table))
                           (when (<= (v3-len2 (v3- p (aref positions j))) limit)
                             (return-from match j))))))
                   nil)))
        (setf (aref ids i)
              (or id (let ((n (length positions)))
                       (vector-push-extend p positions)
                       (push n (gethash (list x y z) table)) n)))))
    (values ids positions)))

(defun topo-edge-key (a b) (cons (min a b) (max a b)))
(defun topo-face (mesh triangle)
  (list (triangle-corner mesh triangle 0) (triangle-corner mesh triangle 1) (triangle-corner mesh triangle 2)))
(defun topo-geometric-normal (mesh face)
  (destructuring-bind (a b c) face
    (let ((p (vertex-position mesh a)) (q (vertex-position mesh b)) (r (vertex-position mesh c)))
      (v3-cross (v3- q p) (v3- r p)))))
(defun topo-unit (v &optional (fallback (v3 0 1 0)))
  (if (< (v3-len2 v) 1f-15) fallback (v3-norm v)))

(defun topo-valid-faces (mesh ids)
  (loop for tri below (mesh-triangle-count mesh) for face = (topo-face mesh tri)
        for a = (aref ids (first face)) for b = (aref ids (second face)) for c = (aref ids (third face))
        when (and (/= a b) (/= b c) (/= c a) (> (v3-len2 (topo-geometric-normal mesh face)) 1f-15))
          collect face))

(defun mesh-topology (mesh &key (epsilon 1f-5))
  "Inspectable plist. Geometric edges are counted across normal/UV seams using
   epsilon-near position keys. Degenerate and duplicate triangles are reported,
   winding and component count tested. Volume is a signed quantity, meaningful
   for consistently wound closed surfaces."
  (multiple-value-bind (ids positions) (topo-weld-ids mesh epsilon)
    (let* ((faces (topo-valid-faces mesh ids)) (edges (make-hash-table :test #'equal))
           (used (make-hash-table)) (seen (make-hash-table :test #'equal)) (dups 0)
           (parent (make-array (length positions))) (volume 0.0))
      (dotimes (i (length parent)) (setf (aref parent i) i))
      (labels ((root (i) (if (= i (aref parent i)) i
                             (setf (aref parent i) (root (aref parent i)))))
               (join (i j) (setf (aref parent (root i)) (root j)))
               (edge (a b)
                 (let* ((k (topo-edge-key a b)) (entry (gethash k edges (cons 0 0))))
                   (setf (gethash k edges) (cons (1+ (car entry)) (+ (cdr entry) (if (< a b) 1 -1)))))))
        (dolist (face faces)
          (destructuring-bind (a b c) (mapcar (lambda (i) (aref ids i)) face)
            (let ((key (sort (list a b c) #'<)))
              (if (gethash key seen) (incf dups) (setf (gethash key seen) t)))
            (setf (gethash a used) t (gethash b used) t (gethash c used) t)
            (join a b) (join b c)
            (edge a b) (edge b c) (edge c a)
            (incf volume (/ (v3-dot (aref positions a) (v3-cross (aref positions b) (aref positions c))) 6.0))))
        (let ((boundaries 0) (nonmanifold 0) (winding 0) (components (make-hash-table)))
          (maphash (lambda (k info) (declare (ignore k))
                     (cond ((= (car info) 1) (incf boundaries))
                           ((> (car info) 2) (incf nonmanifold))
                           ((/= (cdr info) 0) (incf winding)))) edges)
          (maphash (lambda (i value) (declare (ignore value)) (setf (gethash (root i) components) t)) used)
          (list :vertices (mesh-vertex-count mesh) :welded-vertices (hash-table-count used)
                :triangles (mesh-triangle-count mesh) :faces (length faces)
                :edges (hash-table-count edges) :boundary-edges boundaries
                :nonmanifold-edges nonmanifold :inconsistent-edges winding
                :degenerate-triangles (- (mesh-triangle-count mesh) (length faces))
                :duplicate-triangles dups :components (hash-table-count components)
                :euler (- (+ (hash-table-count used) (length faces)) (hash-table-count edges))
                :signed-volume volume
                :watertight (and (plusp (length faces)) (zerop boundaries) (zerop nonmanifold)
                                 (zerop winding) (zerop dups))))))))

(defun topo-emit-vertex (emit mesh i &optional pos normal)
  (let ((p (or pos (vertex-position mesh i))) (n (or normal (vertex-normal mesh i))))
    (apply emit (append (list (v3-x p) (v3-y p) (v3-z p) (v3-x n) (v3-y n) (v3-z n))
                        (loop for k from 6 below +vertex-floats+ collect (vertex-float mesh i k))))))

(defun mesh-clean (mesh &key (epsilon 1f-4) (weld nil) (key (mesh-data-key mesh)))
  "Remove degenerate/duplicate faces and unused vertices. WELD additionally
   deduplicates equivalent rendering vertices, retaining different UVs, colors
   and normals across intentional seams."
  (multiple-value-bind (ids positions) (topo-weld-ids mesh epsilon)
    (let ((mapped (make-hash-table :test #'equal)) (faces (make-hash-table :test #'equal)))
      (collect-mesh key
        (lambda (vertex triangle)
          (labels ((map-index (i)
                     (let ((k (if weld (cons (aref ids i) (loop for j from 3 below +vertex-floats+ collect
                                                                   (round (/ (vertex-float mesh i j) 1f-5)))) i)))
                       (multiple-value-bind (index found) (gethash k mapped)
                         (if found index (setf (gethash k mapped) (topo-emit-vertex vertex mesh i (when weld (aref positions (aref ids i))))))))))
            (dolist (face (topo-valid-faces mesh ids))
              (let ((fkey (sort (mapcar (lambda (i) (aref ids i)) face) #'<)))
                (unless (gethash fkey faces)
                  (setf (gethash fkey faces) t)
                  (apply triangle (mapcar #'map-index face)))))))))))

(defun mesh-weld (mesh &key (epsilon 1f-4) (key (mesh-data-key mesh)))
  (mesh-clean mesh :epsilon epsilon :weld t :key key))

 
(defun mesh-crease-normals (mesh &key (angle (deg 45)) (epsilon 1f-4) (key (mesh-data-key mesh)))
  "Angle-aware corner normals weighted by actual triangle area. Faces with
   normals outside ANGLE stay sharp. UV/color seams remain intact."
  (multiple-value-bind (ids positions) (topo-weld-ids mesh epsilon)
    (let* ((faces (topo-valid-faces mesh ids)) (normals (make-array (length positions) :initial-element nil))
           (cutoff (cos (float angle 1f0))))
      (dolist (face faces)
        (let ((n (topo-geometric-normal mesh face)))
          (dolist (i face) (push n (aref normals (aref ids i))))))
      (mesh-weld
       (collect-mesh key
         (lambda (vertex triangle)
           (dolist (face faces)
             (let* ((n (topo-unit (topo-geometric-normal mesh face)))
                    (indices (loop for i in face collect
                               (let* ((sum (reduce #'v3+ (remove-if (lambda (other) (< (v3-dot n (topo-unit other)) cutoff))
                                                                       (aref normals (aref ids i))) :initial-value (v3 0 0 0))))
                                 (topo-emit-vertex vertex mesh i nil (topo-unit sum n))))))
               (apply triangle indices))))) :epsilon epsilon :key key))))

(defun topo-midpoint (a b) (v3* (v3+ a b) 0.5f0))
(defun topo-edge-data (mesh faces ids)
  (let ((edges (make-hash-table :test #'equal)))
    (dolist (face faces)
      (let ((n (topo-unit (topo-geometric-normal mesh face))))
        (destructuring-bind (a b c) (mapcar (lambda (i) (aref ids i)) face)
          (push (cons c n) (gethash (topo-edge-key a b) edges))
          (push (cons a n) (gethash (topo-edge-key b c) edges))
          (push (cons b n) (gethash (topo-edge-key c a) edges)))))
    edges))

(defun topo-sharp-p (adjacent cutoff)
  (or (/= (length adjacent) 2)
      (< (v3-dot (cdr (first adjacent)) (cdr (second adjacent))) cutoff)))

(defun mesh-loop-step (mesh crease epsilon)
  (multiple-value-bind (ids positions) (topo-weld-ids mesh epsilon)
    (let* ((faces (topo-valid-faces mesh ids)) (edges (topo-edge-data mesh faces ids))
           (n (length positions)) (neighbours (make-array n :initial-element nil))
           (creases (make-array n :initial-element nil)) (newpos (make-array n))
           (edgepos (make-hash-table :test #'equal)) (cutoff (cos (float crease 1f0)))
           (render-mid (make-hash-table :test #'equal)) (render-old (make-hash-table)))
      (maphash (lambda (edge adjacent)
                 (let* ((a (car edge)) (b (cdr edge)) (pa (aref positions a)) (pb (aref positions b))
                        (sharp (topo-sharp-p adjacent cutoff)))
                   (push b (aref neighbours a)) (push a (aref neighbours b))
                   (when sharp (push b (aref creases a)) (push a (aref creases b)))
                   (setf (gethash edge edgepos)
                         (if sharp (topo-midpoint pa pb)
                             (v3+ (v3* (v3+ pa pb) 0.375f0)
                                  (v3* (v3+ (aref positions (car (first adjacent)))
                                                 (aref positions (car (second adjacent)))) 0.125f0))))))
               edges)
      (dotimes (i n)
        (let* ((p (aref positions i)) (near (aref neighbours i)) (sharp (aref creases i)) (degree (length near)))
          (setf (aref newpos i)
                (cond ((= (length sharp) 2)
                       (v3+ (v3* p 0.75f0)
                            (v3* (v3+ (aref positions (first sharp)) (aref positions (second sharp))) 0.125f0)))
                      ((or sharp (< degree 3)) p)
                      (t (let* ((beta (if (= degree 3) 0.1875f0 (/ 0.375f0 degree)))
                                (sum (reduce #'v3+ (mapcar (lambda (j) (aref positions j)) near) :initial-value (v3 0 0 0))))
                           (v3+ (v3* p (- 1f0 (* degree beta))) (v3* sum beta))))))))
      (mesh-crease-normals
       (collect-mesh (mesh-data-key mesh)
         (lambda (vertex triangle)
           (labels ((old (i) (or (gethash i render-old)
                                 (setf (gethash i render-old) (topo-emit-vertex vertex mesh i (aref newpos (aref ids i))))))
                    (mid (i j)
                      (let ((k (topo-edge-key i j)))
                        (or (gethash k render-mid)
                            (setf (gethash k render-mid)
                                  (let* ((p (gethash (topo-edge-key (aref ids i) (aref ids j)) edgepos))
                                         (n (topo-unit (v3+ (vertex-normal mesh i) (vertex-normal mesh j)))))
                                    (apply vertex (append (list (v3-x p) (v3-y p) (v3-z p) (v3-x n) (v3-y n) (v3-z n))
                                                          (loop for k from 6 below +vertex-floats+ collect
                                                                (* 0.5f0 (+ (vertex-float mesh i k) (vertex-float mesh j k))))))))))))
             (dolist (face faces)
               (destructuring-bind (a b c) face
                 (let ((x (old a)) (y (old b)) (z (old c)) (ab (mid a b)) (bc (mid b c)) (ca (mid c a)))
                   (funcall triangle x ab ca) (funcall triangle ab y bc) (funcall triangle ca bc z) (funcall triangle ab bc ca)))))))
       :angle crease :epsilon epsilon))))

(defun mesh-loop-subdivide (mesh &key (iterations 1) (crease (deg 50)) (epsilon 1f-4) (key (mesh-data-key mesh)))
  "Loop surface subdivision: real smoothed geometry, not just edge midpoint
   tessellation. Boundary and crease rules keep the silhouette of hard edges;
   rendering UVs/colors interpolate independently on each seam."
  (unless (<= 0 iterations 4) (error "Subdivision iterations must be 0..4."))
  (mesh-rekey (loop with m = mesh repeat iterations do (setf m (mesh-loop-step m crease epsilon)) finally (return m)) key))

(defun mesh-write-obj (mesh stream)
  "Write standard portable Wavefront OBJ geometry with UVs and normals.
   STREAM is supplied by the application; engine functions never choose paths."
  (format stream "# Leaf procedural mesh~%o ~A~%" (mesh-data-key mesh))
  (dotimes (i (mesh-vertex-count mesh))
    (format stream "v ~,6F ~,6F ~,6F~%" (vertex-float mesh i 0) (vertex-float mesh i 1) (vertex-float mesh i 2)))
  (dotimes (i (mesh-vertex-count mesh))
    (format stream "vt ~,6F ~,6F~%" (vertex-float mesh i 6) (vertex-float mesh i 7)))
  (dotimes (i (mesh-vertex-count mesh))
    (format stream "vn ~,6F ~,6F ~,6F~%" (vertex-float mesh i 3) (vertex-float mesh i 4) (vertex-float mesh i 5)))
  (dotimes (i (mesh-triangle-count mesh))
    (let ((a (1+ (triangle-corner mesh i 0))) (b (1+ (triangle-corner mesh i 1))) (c (1+ (triangle-corner mesh i 2))))
      (format stream "f ~D/~D/~D ~D/~D/~D ~D/~D/~D~%" a a a b b b c c c))) mesh)
