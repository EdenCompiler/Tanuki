;;;; spatial.lisp — persistent scene snapshots and coarse spatial queries.
;;;; The horizontal grid is deliberately independent of rendering and entity
;;;; schemas. Entries are emitted in source order, with no duplicate results.
(in-package :leaf)
(export-api make-spatial-grid spatial-grid-p spatial-grid-count spatial-grid-query
            spatial-grid-circle-query spatial-entry spatial-entry-p make-spatial-entry
            spatial-entry-min-x spatial-entry-min-z spatial-entry-max-x spatial-entry-max-z
            spatial-entry-payload spatial-entry-layer
            circle-candidates segment-circle-candidates distance-to-rectangle
            screen-relative-size select-screen-lod)

(defstruct (spatial-entry (:constructor make-spatial-entry (&key min-x min-z max-x max-z payload (layer #xffffffff))))
  min-x min-z max-x max-z payload (layer #xffffffff :type (unsigned-byte 32)))

(defstruct (spatial-grid (:constructor %spatial-grid))
  (entries #() :type vector) (cells (make-hash-table :test #'equal))
  (cell-size 8f0 :type single-float) (spill nil)
  ;; Lower cell coordinates indexed by entry ID, held in immutable vectors.
  ;; These permit a unique canonical intersection cell with no per-query set.
  (min-cell-x #() :type simple-vector) (min-cell-z #() :type simple-vector))

(defun spatial-grid-count (grid) (length (spatial-grid-entries grid)))

(declaim (inline spatial-cell-key))
(defun spatial-cell-key (x z)
  ;; 28-bit keys fit even narrow 32-bit fixnum implementations. Exotic
  ;; coordinates use a cons instead; INTEGER and CONS keys never alias.
  (if (and (typep x '(signed-byte 14)) (typep z '(signed-byte 14)))
      (+ (ash (+ x 8192) 14) (+ z 8192))
      (cons x z)))

(defun make-spatial-grid (entries &key (cell-size 8f0))
  "Build once from closed XZ bounds. Huge entries go in a spill list instead
   of filling thousands of cells; negative and boundary coordinates work."
  (unless (and (realp cell-size) (> cell-size 0)) (error "Invalid cell size."))
  (let* ((data (coerce entries 'vector)) (size (float cell-size 1f0))
         (cells (make-hash-table :test #'equal)) (spill nil)
         (min-x (make-array (length data))) (min-z (make-array (length data))))
    (loop for e across data for i from 0 do
      (unless (and (spatial-entry-p e)
                   (<= (spatial-entry-min-x e) (spatial-entry-max-x e))
                   (<= (spatial-entry-min-z e) (spatial-entry-max-z e)))
        (error "Invalid spatial bounds at index ~D." i))
      (let ((x0 (floor (spatial-entry-min-x e) size)) (x1 (floor (spatial-entry-max-x e) size))
            (z0 (floor (spatial-entry-min-z e) size)) (z1 (floor (spatial-entry-max-z e) size)))
        (setf (svref min-x i) x0 (svref min-z i) z0)
        (if (> (* (1+ (- x1 x0)) (1+ (- z1 z0))) 64)
            (push i spill)
            (loop for x from x0 to x1 do
              (loop for z from z0 to z1 do (push i (gethash (spatial-cell-key x z) cells)))))))
    (%spatial-grid :entries data :cells cells :cell-size size :spill spill :min-cell-x min-x :min-cell-z min-z)))

(defun rectangle-overlap-p (e x0 z0 x1 z1 mask)
  (and (not (zerop (logand mask (spatial-entry-layer e))))
       (<= (spatial-entry-min-x e) x1) (>= (spatial-entry-max-x e) x0)
       (<= (spatial-entry-min-z e) z1) (>= (spatial-entry-max-z e) z0)))

(defun spatial-grid-query (grid x0 z0 x1 z1 &key (mask #xffffffff))
  "Exact closed AABB overlap in XZ. Values: payloads in insertion order,
   number of unique candidates examined. MASK is an optional layer bitset.
   A huge query falls back to a single exact linear scan."
  (unless (and (<= x0 x1) (<= z0 z1)) (error "Invalid query bounds."))
  (let* ((size (spatial-grid-cell-size grid)) (cells (spatial-grid-cells grid))
         (entries (spatial-grid-entries grid))
         (cx0 (floor x0 size)) (cx1 (floor x1 size))
         (cz0 (floor z0 size)) (cz1 (floor z1 size))
         (tested 0) (out nil))
    (flet ((check-entry (i)
             (incf tested)
             (let ((e (aref entries i)))
               (when (rectangle-overlap-p e x0 z0 x1 z1 mask) (push (spatial-entry-payload e) out)))))
      (if (> (* (1+ (- cx1 cx0)) (1+ (- cz1 cz0))) (max 32 (* 2 (hash-table-count cells))))
          (dotimes (i (length entries)) (check-entry i))
          (let ((ids (copy-list (spatial-grid-spill grid)))
                (min-x (spatial-grid-min-cell-x grid))
                (min-z (spatial-grid-min-cell-z grid)))
            (loop for x from cx0 to cx1 do
              (loop for z from cz0 to cz1 do
                (dolist (i (gethash (spatial-cell-key x z) cells))
                  ;; Intersection of the entry and query cell rectangles
                  ;; has exactly one lower-left cell. Emit only there.
                  (when (and (= x (max cx0 (svref min-x i)))
                             (= z (max cz0 (svref min-z i))))
                    (push i ids)))))
            (dolist (i (sort ids #'<)) (check-entry i)))))
    (values (nreverse out) tested)))

(defun distance-to-rectangle (x z x0 z0 x1 z1)
  (let ((dx (max 0f0 (- x0 x) (- x x1))) (dz (max 0f0 (- z0 z) (- z z1))))
    (sqrt (+ (* dx dx) (* dz dz)))))

(defun spatial-grid-circle-query (grid x z radius &key (mask #xffffffff))
  "Conservative circle candidate query: exact overlap with its bounding square.
   Caller supplies the shape-specific narrow phase."
  (unless (>= radius 0) (error "Negative query radius."))
  (spatial-grid-query grid (- x radius) (- z radius) (+ x radius) (+ z radius) :mask mask))

;;; The existing packed circle ABI is kept intact. Weak keys prevent retaining
;;; stale worlds; the grid stores offsets only, never its original vector.
(defvar *circle-spatial-cache* (make-hash-table :test #'eq :weakness :key))
(defun packed-circle-index (packed)
  (or (gethash packed *circle-spatial-cache*)
      (setf (gethash packed *circle-spatial-cache*)
            (make-spatial-grid
             (loop for i from 0 below (length packed) by 3
                   for x = (aref packed i) for z = (aref packed (+ i 1)) for r = (max 0f0 (aref packed (+ i 2)))
                   collect (make-spatial-entry :min-x (- x r) :min-z (- z r) :max-x (+ x r) :max-z (+ z r) :payload i))
             :cell-size 8f0))))

(defun circle-candidates (packed x0 z0 x1 z1)
  "Offsets into PACKED for all possible circle overlaps with a rectangle.
   PACKED must be immutable after first use. Small sets skip index building."
  (if (< (length packed) 96)
      (loop for i from 0 below (length packed) by 3 collect i)
      (spatial-grid-query (packed-circle-index packed) x0 z0 x1 z1)))

(defun segment-circle-candidates (packed from to clearance)
  "Conservative swept capsule candidates for projectile and navigation queries."
  (circle-candidates packed (- (min (v3-x from) (v3-x to)) clearance) (- (min (v3-z from) (v3-z to)) clearance)
                     (+ (max (v3-x from) (v3-x to)) clearance) (+ (max (v3-z from) (v3-z to)) clearance)))

;;; Screen-space LOD utilities. Thresholds descend, previous index optional.
(defun screen-relative-size (diameter distance fov)
  "Approximate vertical screen fraction for a bounding diameter at view depth.
   Objects intersecting the near plane conservatively select the finest level."
  (unless (and (>= diameter 0) (< 0 fov +pi+)) (error "Invalid projection parameters."))
  (if (<= distance .0001f0) 1f0
      (min 1f0 (/ diameter (* 2f0 distance (tan (* .5f0 fov)))))))

(defun select-screen-lod (fraction thresholds &key previous (hysteresis .10f0))
  "THRESHOLDS is descending (screen fraction . mesh key), final threshold 0.
   Return key and index; PREVIOUS index provides asymmetric transition bands."
  (unless (and thresholds (zerop (caar (last thresholds))) (<= 0 hysteresis .49)
               (loop for a on thresholds while (cdr a) always (> (caar a) (caadr a))))
    (error "LOD thresholds must descend to zero."))
  (let ((chosen (or (position-if (lambda (pair) (>= fraction (car pair))) thresholds) (1- (length thresholds)))))
    (when (and previous (<= 0 previous (1- (length thresholds))))
      (cond ((and (> chosen previous) (>= fraction (* (car (nth previous thresholds)) (- 1f0 hysteresis))))
             (setf chosen previous))
            ((and (< chosen previous) (< fraction (* (car (nth chosen thresholds)) (+ 1f0 hysteresis))))
             (setf chosen previous))))
    (values (cdr (nth chosen thresholds)) chosen)))
