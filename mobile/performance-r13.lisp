;;;; R13: work budgets and allocation-free hot-path helpers.
;;;; No screen-size changes; all authoritative world state is retained.
(in-package :leaf)

(defun sequence-group-by (key-fn sequence)
  "Stable first-seen grouping, O(n) expected rather than repeated alist walks."
  (let ((groups (make-hash-table :test #'equal)) (order nil))
    (map nil (lambda (item)
               (let* ((key (funcall key-fn item)) (group (gethash key groups)))
                 (unless group
                   (setf group (list key) (gethash key groups) group)
                   (push group order))
                 (push item (cdr group))))
         sequence)
    (loop for group in (nreverse order)
          do (setf (cdr group) (nreverse (cdr group)))
          collect group)))

(in-package :tanuki)
(defun world-of-kind (world kind)
  "Cache ordered kind queries per immutable entity snapshot, never expose shared list spines."
  (if (not *world-query-cache*)
      (remove-if-not (lambda (e) (eq (entity-kind e) kind)) (world-entity-list world))
      (let* ((entities (world-entities world))
             (index (or (gethash :r13-kind-index *world-query-cache*)
                        (setf (gethash :r13-kind-index *world-query-cache*) (make-hash-table :test #'eq))))
             (kinds (or (gethash entities index)
                        (let ((table (make-hash-table :test #'eq)))
                          (dolist (e (world-entity-list world))
                            (push e (gethash (entity-kind e) table)))
                          (maphash (lambda (k v) (setf (gethash k table) (nreverse v))) table)
                          (setf (gethash entities index) table)))))
        (copy-list (gethash kind kinds)))))

(defun world-set-flag (world key value)
  ;; The same immutable value already installed requires no trie allocation.
  (multiple-value-bind (old present) (pmap-get (world-flags world) key)
    (if (and present (eql old value)) world
        (world-with world :flags (pmap-put (world-flags world) key value)))))

(defun world-put (world entity)
  (if (eq entity (world-entity world (entity-id entity))) world
      (world-with world :entities (pmap-put (world-entities world) (entity-id entity) entity))))

(defun mesh-height-sampler (mesh size cells)
  "Exact collision plane sampler with typed vertex and coordinate math."
  (let* ((vertices (mesh-data-vertices mesh))
         (stride (1+ cells)) (half (* .5f0 (float size 1f0)))
         (end (float cells 1f0)) (scale (/ end (float size 1f0))))
    (declare (type (simple-array single-float (*)) vertices)
             (type fixnum stride cells) (type single-float half end scale))
    (lambda (x z)
      (let* ((gx (max 0f0 (min end (* (+ (float x 1f0) half) scale))))
             (gz (max 0f0 (min end (* (+ (float z 1f0) half) scale))))
             (i (min (1- cells) (floor gx))) (j (min (1- cells) (floor gz)))
             (u (- gx (float i 1f0))) (v (- gz (float j 1f0)))
             (a (* +vertex-floats+ (+ i (* j stride))))
             (b (+ a +vertex-floats+)) (c (+ a (* stride +vertex-floats+)))
             (d (+ c +vertex-floats+))
             (ha (aref vertices (1+ a))) (hb (aref vertices (1+ b)))
             (hc (aref vertices (1+ c))) (hd (aref vertices (1+ d))))
        (declare (type fixnum i j a b c d) (type single-float gx gz u v ha hb hc hd))
        (if (<= (+ u v) 1f0)
            (+ ha (* u (- hb ha)) (* v (- hc ha)))
            (+ hd (* (- 1f0 u) (- hc hd)) (* (- 1f0 v) (- hb hd))))))))

(in-package :leaf-gl)
(defvar *r13-uniform-context* nil)
(defvar *r13-uniform-values* (make-hash-table :test #'equal))
(defun set-uniform (program name value)
  "Skip identical uniform writes within a GL context. No stale values survive a new renderer."
  (let* ((key (cons program name))
         (location (if *uniform-location-cache*
                       (multiple-value-bind (v present) (gethash key *uniform-location-cache*)
                         (if present v (setf (gethash key *uniform-location-cache*) (gl-get-uniform-location program name))))
                       (gl-get-uniform-location program name))))
    (unless (minusp location)
      (when *gles*
        (unless (eq *r13-uniform-context* *uniform-location-cache*)
          (setf *r13-uniform-context* *uniform-location-cache*)
          (clrhash *r13-uniform-values*))
        (when *uniform-location-cache*
          (multiple-value-bind (prior seen) (gethash key *r13-uniform-values*)
            (when (and seen (equalp prior value)) (return-from set-uniform nil)))
          (setf (gethash key *r13-uniform-values*) value)))
      (typecase value
        (single-float (gl-uniform-1f location value))
        (integer (gl-uniform-1i location value))
        (v2 (gl-uniform-2f location (v2-x value) (v2-y value)))
        (v3 (gl-uniform-3f location (v3-x value) (v3-y value) (v3-z value)))
        (v4 (gl-uniform-4f location (v4-x value) (v4-y value) (v4-z value) (v4-w value)))
        (mat4 (cffi:with-pointer-to-vector-data (p value) (gl-uniform-matrix-4fv location 1 0 p)))
        ((simple-array single-float (*))
         (cffi:with-pointer-to-vector-data (p value) (gl-uniform-4fv location (floor (length value) 4) p)))
        (t (error "Cannot set uniform ~A to ~S" name value))))))

(defun stream-buffer (buffer data capacity)
  "On GLES, replace changed dynamic storage instead of waiting for the GPU to read it."
  (let* ((bytes (* 4 (length data)))
         (next (if (>= capacity (max 4 bytes)) capacity
                   (max 256 (ash 1 (integer-length (max 1 (1- bytes))))))))
    (gl-bind-buffer +array-buffer+ buffer)
    (cond (*gles*
           (when (plusp bytes)
             ;; A whole new store permits driver buffer renaming, including
             ;; the UI stream. Draw count, not capacity, describes valid data.
             (cffi:with-pointer-to-vector-data (p data)
               (gl-buffer-data +array-buffer+ bytes p #x88e0)))
           (setf next (max 4 bytes)))
          (t (when (/= capacity next)
               (gl-buffer-data +array-buffer+ next (cffi:null-pointer) +dynamic-draw+))
             (when (plusp bytes)
               (cffi:with-pointer-to-vector-data (p data)
                 (gl-buffer-sub-data +array-buffer+ 0 bytes p)))))
    next))

(defun mobile-visible-emitter-p (e planes)
  "Conservative visibility volume for particle shader motion, no gameplay changes."
  (let* ((life (max 3f0 (emitter-duration e)))
         (extent (+ 3f0 (* 2f0 (emitter-radius e)) (* 4f0 (emitter-size e))
                    (* life (abs (emitter-speed e)))
                    (* .5f0 life life (abs (emitter-gravity e))))))
    (and (plusp (emitter-count e))
         (bounds-visible-p (cons (emitter-origin e) (v3 extent extent extent)) planes))))

(defun nearest-lights (frame count)
  "Select nearest few in one pass, computing each squared distance once."
  (let ((target (camera-target (frame-camera frame))) (ranked nil))
    (dolist (light (frame-lights frame))
      (let* ((p (point-light-position light))
             (x (- (v3-x p) (v3-x target))) (y (- (v3-y p) (v3-y target)))
             (z (- (v3-z p) (v3-z target)))
             (distance (+ (* x x) (* y y) (* z z))))
        (when (or (< (length ranked) count) (< distance (caar (last ranked))))
          (setf ranked (stable-sort (cons (cons distance light) ranked) #'< :key #'car))
          (when (> (length ranked) count) (setf ranked (butlast ranked))))))
    (mapcar #'cdr ranked)))

(in-package :leaf-mobile)
(defun r13-step-budget-p (count start now units)
  "Never start an extra fixed step once CPU budget is consumed."
  (and (< count 2)
       (or (zerop count) (< (* 1000 (- now start)) (* 10 units)))))

;;;; A sharply rendered vector minimap is expensive if thousands of triangles
;;;; enter a general item cache every time the player moves by one centimetre.
;;;; Keep one exact vector backdrop and sample terrain on a moving map anchor.
;;;; Markers and player heading still update independently.
(in-package :tanuki)
(defvar *r13-map-anchor* nil)
(defvar *r13-map-key* nil)
(defvar *r13-map-layer* nil)
(defvar *r16-map-overlay-key* nil)
(defvar *r16-map-overlay* nil)
(defun r16-map-static-overlay (g cx cy radius range)
  (let* ((w (game-world g))
         (buildings (when (fboundp 'r16-entities-of-kinds)
                      (r16-entities-of-kinds w '(:frontier-house :frontier-stall :village-well :village-gate :village-hall :village-garden))))
         (key (list *r13-map-key* *r13-map-anchor* (destructible-colliders g)
                    (civic-growth-p w) (civic-road-plan w) (pilgrimage-p w) buildings)))
    (if (equal key *r16-map-overlay-key*) *r16-map-overlay*
        (setf *r16-map-overlay-key* key
              *r16-map-overlay* (append (atlas-obstacles g cx cy radius range)
                    (atlas-roads g cx cy radius range) (atlas-opening-paths g cx cy radius range)
                    (atlas-village-streets g cx cy radius range) (atlas-railway g cx cy radius range)
                    (atlas-buildings g cx cy radius range))))))

(defun r13-minimap-illustration (g cx cy radius)
  (let* ((range (minimap-range g)) (p (player-pos (game-player g)))
         (scale (/ radius range)) (world (game-world g))
         (key (list (game-terrain g) (world-flag world :fog 0) cx cy radius range
                    (creative-p g) (side-trip-p g)))
         (anchor *r13-map-anchor*))
    (when (or (null anchor) (not (equal key *r13-map-key*))
              (> (xz-distance p anchor) (min 4f0 (* range .10f0))))
      (setf anchor p *r13-map-anchor* p *r13-map-key* key
            *r13-map-layer* (list :atlas-layer (atlas-terrain g cx cy radius range))))
    (let* ((centered (game-with g :player (player-with (game-player g) :pos anchor)))
           (ox (v3-x anchor)) (oz (v3-z anchor))
           (marker (map-project (v3-x p) (v3-z p) ox oz cx cy scale)))
      (append (list (ui-disc (+ cx 2) (+ cy 3) (+ radius 4) (v4 .25 .13 .21 .45))
                    (ui-disc cx cy (+ radius 4) +atlas-ink+)
                    (ui-disc cx cy (+ radius 1.7) +atlas-gold+)
                    (ui-disc cx cy radius +atlas-parchment+)
                    *r13-map-layer*)
              (r16-map-static-overlay centered cx cy radius range)
              (loop for (kind wx wz) in (atlas-landmarks g)
                    for xy = (map-project wx wz ox oz cx cy scale)
                    when (< (atlas-distance (first xy) (second xy) cx cy) (- radius 11))
                      append (atlas-icon kind (first xy) (second xy) (case kind ((:folk :foe) 2.9) (t 5f0))))
              (atlas-rose cx cy radius)
              (atlas-quest-marker centered cx cy radius range)
              (list (ui-disc (first marker) (second marker) 8 (v4 .25 .17 .22 .35)))
              (atlas-arrow (first marker) (second marker) (player-yaw (game-player g)) 9.5 +atlas-parchment+)))))
(when (member :leaf-mobile-build *features*)
  (setf (symbol-function 'minimap-illustration) #'r13-minimap-illustration))

(in-package :leaf-gl)
(defvar *r13-atlas-source* nil)
(defvar *r13-atlas-vertices* nil)
(defun r13-atlas-vertices (item)
  (if (eq item *r13-atlas-source*) *r13-atlas-vertices*
      (setf *r13-atlas-source* item
            *r13-atlas-vertices* (tessellate-ui-items (second item)))))
