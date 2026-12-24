;;;; morph.lisp — relative blend shapes for facial expressions, forms and cloth.
(in-package :leaf)
(export-api mesh-morph-target mesh-morph-target-p mesh-morph-target-name
            make-mesh-morph-target mesh-apply-morphs)

(defstruct (mesh-morph-target (:constructor %mesh-morph-target))
  name base (deltas #() :type (simple-array single-float (*))))

(defun make-mesh-morph-target (name base target)
  "Bake position/normal deltas from meshes of identical indexed topology.
   TARGET's UVs/colors are intentionally ignored; the base owns material data."
  (unless (and (= (mesh-vertex-count base) (mesh-vertex-count target))
               (equalp (mesh-data-indices base) (mesh-data-indices target))
               (null (mesh-problems base)) (null (mesh-problems target)))
    (error "Morph target ~S requires valid, identical indexed topology." name))
  (let ((delta (make-array (* 6 (mesh-vertex-count base)) :element-type 'single-float)))
    (dotimes (i (mesh-vertex-count base))
      (dotimes (k 6)
        (setf (aref delta (+ (* i 6) k)) (- (vertex-float target i k) (vertex-float base i k)))))
    (%mesh-morph-target :name name :base base :deltas delta)))

(defun mesh-apply-morphs (base weighted-targets &key (key (mesh-data-key base)))
  "Apply a list of (target weight) relative deltas, preserving topology, UVs,
   and colors. Weights 0..1 may overlap; negative weights are also allowed.
   Use stable cache keys when baking samples, not one novel key each tick."
  (let ((data (copy-seq (mesh-data-vertices base))))
    (dolist (item weighted-targets)
      (destructuring-bind (target weight) item
        (unless (and (eq base (mesh-morph-target-base target))
                     (realp weight) (<= -4 weight 4))
          (error "Morph must be bound to BASE and weight within [-4,4]."))
        (unless (zerop weight)
          (let ((delta (mesh-morph-target-deltas target)) (w (float weight 1f0)))
            (if (and *native-morph-accumulate* (>= (mesh-vertex-count base) 64))
                (funcall *native-morph-accumulate* (mesh-vertex-count base) data delta w)
                (dotimes (i (mesh-vertex-count base))
                  (dotimes (k 6)
                    (incf (aref data (+ (* i +vertex-floats+) k)) (* w (aref delta (+ (* i 6) k)))))))))))
    (dotimes (i (mesh-vertex-count base))
      (let* ((o (+ (* i +vertex-floats+) 3))
             (n (topo-unit (v3 (aref data o) (aref data (+ o 1)) (aref data (+ o 2)))
                           (vertex-normal base i))))
        (setf (aref data o) (v3-x n) (aref data (+ o 1)) (v3-y n) (aref data (+ o 2)) (v3-z n))))
    (make-mesh-data :key key :vertices data :indices (mesh-data-indices base))))
