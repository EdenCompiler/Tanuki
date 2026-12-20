;;;; visibility.lisp — conservative CPU visibility for independent scene/shadow passes.
(in-package :leaf-gl)

(defvar *mesh-bounds-cache* (make-hash-table :test #'eq :weakness :key))
(defvar *batch-bounds-cache* (make-hash-table :test #'eq :weakness :key))

(defun local-mesh-bounds (mesh)
  (or (gethash mesh *mesh-bounds-cache*)
      (setf (gethash mesh *mesh-bounds-cache*)
            (multiple-value-bind (lo hi) (mesh-bounds mesh)
              (cons (v3* (v3+ lo hi) .5f0) (v3* (v3- hi lo) .5f0))))))

(defun packed-batch-bounds (b)
  "A conservative world-space AABB for all affine instances; includes sway and outline margin."
  (when (zerop (batch-count b)) (return-from packed-batch-bounds (cons (v3 0 0 0) (v3 0 0 0))))
  (or (let ((entry (gethash (batch-data b) *batch-bounds-cache*)))
        (when (and entry (eq (first entry) (batch-mesh b))) (second entry)))
      (let ((bounds
            (let* ((shape (local-mesh-bounds (batch-mesh b)))
                   (c (car shape)) (e (cdr shape)) (data (batch-data b))
                   (lo (make-array 3 :element-type 'single-float :initial-element most-positive-single-float))
                   (hi (make-array 3 :element-type 'single-float :initial-element most-negative-single-float)))
              (declare (type (simple-array single-float (*)) data))
              (loop for off fixnum from 0 below (length data) by 24
                    do (dotimes (row 3)
                         (let* ((a (aref data (+ off row))) (d (aref data (+ off row 4)))
                                (f (aref data (+ off row 8)))
                                (mid (+ (aref data (+ off row 12)) (* a (v3-x c)) (* d (v3-y c)) (* f (v3-z c))))
                                (rad (+ (* (abs a) (v3-x e)) (* (abs d) (v3-y e)) (* (abs f) (v3-z e)) 2f0)))
                           (setf (aref lo row) (min (aref lo row) (- mid rad))
                                 (aref hi row) (max (aref hi row) (+ mid rad))))))
              (let ((center (v3* (v3+ (v3 (aref lo 0) (aref lo 1) (aref lo 2)) (v3 (aref hi 0) (aref hi 1) (aref hi 2))) .5f0))
                    (extent (v3* (v3- (v3 (aref hi 0) (aref hi 1) (aref hi 2)) (v3 (aref lo 0) (aref lo 1) (aref lo 2))) .5f0)))
                (cons center extent)))))
        (setf (gethash (batch-data b) *batch-bounds-cache*) (list (batch-mesh b) bounds))
        bounds)))

(defun frustum-planes (m)
  "Planes extracted from column-major view-projection. No perspective divide."
  (loop for (axis sign) in '((0 1f0) (0 -1f0) (1 1f0) (1 -1f0) (2 1f0) (2 -1f0))
        collect (v4 (+ (aref m 3) (* sign (aref m axis)))
                    (+ (aref m 7) (* sign (aref m (+ axis 4))))
                    (+ (aref m 11) (* sign (aref m (+ axis 8))))
                    (+ (aref m 15) (* sign (aref m (+ axis 12)))))))

(defun bounds-visible-p (bounds planes)
  (let ((c (car bounds)) (e (cdr bounds)))
    (every (lambda (p)
             (>= (+ (* (v4-x p) (v3-x c)) (* (v4-y p) (v3-y c))
                    (* (v4-z p) (v3-z c)) (v4-w p)
                    (* (abs (v4-x p)) (v3-x e)) (* (abs (v4-y p)) (v3-y e))
                    (* (abs (v4-z p)) (v3-z e))) 0f0))
           planes)))

(defun visible-opaque-p (b planes)
  (and (plusp (batch-count b)) (bounds-visible-p (packed-batch-bounds b) planes)))

(defun visible-pass-batches (batches matrix &key shadow)
  (let ((planes (frustum-planes matrix)))
    (remove-if-not (lambda (b)
                     (if (member (batch-material b) '(:toon :terrain))
                         (visible-opaque-p b planes)
                         (not shadow)))
                   batches)))
