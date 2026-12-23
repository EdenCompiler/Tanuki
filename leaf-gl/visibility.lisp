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

(defconstant +hierarchy-min-batches+ 768)
(defvar *hierarchical-visibility* t
  "Adaptive tile hierarchy for dense scenes; NIL forces the original flat
   culler and :FORCE forces hierarchy for differential verification.")
(defvar *visibility-tile-cache* (make-hash-table :test #'equal))
(defvar *visibility-parent-tests* 0)
(defvar *visibility-leaf-tests* 0)
(defvar *visibility-skipped-leaves* 0)

(defun visibility-tile-coordinate (batch)
  "Only immutable static tile keys participate; LOD/seed wrappers preserve the tile."
  (when (and (member (batch-material batch) '(:toon :terrain)) (plusp (batch-count batch)))
    (loop with key = (batch-key batch)
          while (consp key)
          when (eq (car key) :tile) return (second key)
          do (setf key (car key)))))

(defun visibility-parent-bounds (coordinate first end)
  "Union actual child bounds, not nominal tile dimensions: trees, houses and
   modded mesh instances may extend arbitrarily beyond their tile. FIRST through
   END is an immutable contiguous run ordered as in the original render list."
  (let ((cached (gethash coordinate *visibility-tile-cache*)))
    (when cached
      (let ((prior (car cached)) (cursor first))
        (loop while (and (not (eq cursor end)) prior (eq (car cursor) (car prior)))
              do (setf cursor (cdr cursor) prior (cdr prior)))
        (when (and (eq cursor end) (null prior))
          (return-from visibility-parent-bounds (cdr cached)))))
    ;; Use double endpoints to avoid shrinking the union through float rounding.
    (let ((aabb (make-array 6 :element-type 'double-float)))
      (loop for cursor = first then (cdr cursor)
            until (eq cursor end)
            for first-p = t then nil
            do (let* ((bounds (packed-batch-bounds (car cursor)))
                      (c (car bounds)) (e (cdr bounds)))
                 (flet ((axis (idx center extent)
                          (let* ((m (float center 1d0)) (r (float extent 1d0))
                                 (lo (- m r)) (hi (+ m r)))
                            (setf (aref aabb idx) (if first-p lo (min lo (aref aabb idx)))
                                  (aref aabb (+ idx 3)) (if first-p hi (max hi (aref aabb (+ idx 3))))))))
                   (axis 0 (v3-x c) (v3-x e))
                   (axis 1 (v3-y c) (v3-y e))
                   (axis 2 (v3-z c) (v3-z e)))))
      ;; A global but strictly bounded CPU cache contains no GL handles.
      (when (>= (hash-table-count *visibility-tile-cache*) 256)
        (clrhash *visibility-tile-cache*))
      (setf (gethash coordinate *visibility-tile-cache*)
            (cons (loop for cursor = first then (cdr cursor)
                        until (eq cursor end) collect (car cursor)) aabb))
      aabb)))

(defun visibility-parent-relation (bounds planes)
  "Return :OUTSIDE, :INSIDE or :INTERSECT. A generous scaled error band
   sends boundary cases back to the original single-float leaf tests, preserving
   both near-plane edges and legacy order, even at large coordinates."
  (declare (type (simple-array double-float (6)) bounds))
  (let ((all-inside t))
    (dolist (plane planes)
      (let* ((x (float (v4-x plane) 1d0))
             (y (float (v4-y plane) 1d0))
             (z (float (v4-z plane) 1d0))
             (w (float (v4-w plane) 1d0))
             (minx (* x (aref bounds (if (minusp x) 3 0))))
             (maxx (* x (aref bounds (if (minusp x) 0 3))))
             (miny (* y (aref bounds (if (minusp y) 4 1))))
             (maxy (* y (aref bounds (if (minusp y) 1 4))))
             (minz (* z (aref bounds (if (minusp z) 5 2))))
             (maxz (* z (aref bounds (if (minusp z) 2 5))))
             (error-band (* 4d-6 (+ 1d0 (abs w)
                                    (max (abs minx) (abs maxx))
                                    (max (abs miny) (abs maxy))
                                    (max (abs minz) (abs maxz)))))
             (min-value (+ w minx miny minz))
             (max-value (+ w maxx maxy maxz)))
        (when (< max-value (- error-band))
          (return-from visibility-parent-relation :outside))
        (unless (> min-value error-band) (setf all-inside nil))))
    (if all-inside :inside :intersect)))

(defun visible-pass-batches (batches matrix &key shadow)
  (let* ((planes (frustum-planes matrix)) (result nil)
         (hierarchy (and *hierarchical-visibility*
                         (or (eq *hierarchical-visibility* :force)
                             (nthcdr (1- +hierarchy-min-batches+) batches))))
         (parent-tests 0) (leaf-tests 0) (skipped 0))
    (declare (type fixnum parent-tests leaf-tests skipped))
    ;; Avoid extra tile-key decoding and parent-cache bookkeeping when the
    ;; flat scan is already cheap. Dense forests/villages amortize hierarchy.
    (unless hierarchy
      (setf *visibility-parent-tests* 0 *visibility-skipped-leaves* 0)
      (let ((visible (remove-if-not
                       (lambda (b)
                         (if (member (batch-material b) '(:toon :terrain))
                             (progn (incf leaf-tests) (visible-opaque-p b planes))
                             (not shadow)))
                       batches)))
        (setf *visibility-leaf-tests* leaf-tests)
        (return-from visible-pass-batches visible)))
    (labels ((leaf (b)
               (if (member (batch-material b) '(:toon :terrain))
                   (progn (incf leaf-tests)
                          (when (visible-opaque-p b planes) (push b result)))
                   (unless shadow (push b result)))))
      (loop for cursor = batches then end
            while cursor
            for b = (car cursor)
            for coordinate = (visibility-tile-coordinate b)
            for end = (cdr cursor)
            do (if (not coordinate)
                   (leaf b)
                   (let ((count 1))
                     (loop while (and end (equal coordinate (visibility-tile-coordinate (car end))))
                           do (incf count) (setf end (cdr end)))
                     ;; A parent is cheaper only if it amortizes several child tests.
                     (let ((relation (if (< count 4) :intersect
                                         (progn (incf parent-tests)
                                                (visibility-parent-relation
                                                 (visibility-parent-bounds coordinate cursor end) planes)))))
                       (ecase relation
                         (:outside (incf skipped count))
                         (:inside
                          (incf skipped count)
                          (loop for p = cursor then (cdr p) until (eq p end)
                                do (push (car p) result)))
                         (:intersect
                          (loop for p = cursor then (cdr p) until (eq p end)
                                do (leaf (car p)))))))))
      (setf *visibility-parent-tests* parent-tests *visibility-leaf-tests* leaf-tests
            *visibility-skipped-leaves* skipped)
      (nreverse result))))
