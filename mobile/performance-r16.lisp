;;;; R16: avoid repeated world-index sorting and redundant GL uniform lookups.
;;;; Cache local serpent model poses; root and exact ground contacts still update.
(in-package :tanuki)

(defvar *r16-snapshot-index* (make-hash-table :test #'eq :weakness :key))
(defvar *r16-snapshot-kinds* (make-hash-table :test #'eq :weakness :key))

(defun r16-delta-table ()
  (when *world-query-cache*
    (or (gethash :r16-deltas *world-query-cache*)
        (setf (gethash :r16-deltas *world-query-cache*) (make-hash-table :test #'eq)))))
(defun r16-register-delta (before after id entity)
  (let ((table (r16-delta-table)))
    (when (and table (not (eq before after)))
      (setf (gethash after table) (list before id entity)))))
(defun world-put (world entity)
  (let* ((before (world-entities world)) (id (entity-id entity))
         (old (pmap-get before id)))
    (if (eq old entity) world
        (let ((after (pmap-put before id entity)))
          (r16-register-delta before after id entity)
          (world-with world :entities after)))))
(defun world-remove (world id)
  (let* ((before (world-entities world)) (old (pmap-get before id)))
    (if (not old) world
        (let* ((after (pmap-remove before id))
               (w (world-with world :entities after)))
          (r16-register-delta before after id nil)
          (if (eq (entity-kind old) :world-body)
              (world-set-flag w :body-index (remove id (world-flag w :body-index))) w)))))
(defun r16-resolve-world-index (map cache)
  "Lazily apply changes between immutable entity snapshots to the last sorted
   index. No old snapshot is mutated; an untracked map rebuilds canonically."
  (let ((deltas (r16-delta-table)) (changes (make-hash-table :test #'eql))
        (cursor map) (base nil) (found nil))
    (loop for hops fixnum from 0 do
      ;; A very long or cyclic lineage is never allowed to stall the tick.
      ;; The immutable map is authoritative; rebuild from it directly.
      (when (>= hops 512)
        (setf base (sort (pmap-values map) #'< :key #'entity-id))
        (clrhash changes) (return))
      (multiple-value-setq (base found) (gethash cursor cache))
      (unless found (multiple-value-setq (base found) (gethash cursor *r16-snapshot-index*)))
      (when found (return))
      (let ((entry (and deltas (gethash cursor deltas))))
        (unless entry
          (setf base (sort (pmap-values cursor) #'< :key #'entity-id))
          (setf (gethash cursor cache) base (gethash cursor *r16-snapshot-index*) base)
          (return))
        (destructuring-bind (parent id entity) entry
          (unless (nth-value 1 (gethash id changes))
            (setf (gethash id changes) entity))
          (setf cursor parent))))
    (if (zerop (hash-table-count changes)) base
        (let ((result nil) (insertions nil))
          (dolist (e base)
            (let ((id (entity-id e)))
              (multiple-value-bind (value changed) (gethash id changes)
                (if changed
                    (progn (remhash id changes) (when value (push value result)))
                    (push e result)))))
          (maphash (lambda (id e) (declare (ignore id)) (when e (push e insertions))) changes)
          (merge 'list (nreverse result) (sort insertions #'< :key #'entity-id) #'< :key #'entity-id)))))
(defun world-entity-list (world)
  (let ((map (world-entities world)))
    (copy-list
     (multiple-value-bind (value present) (gethash map *r16-snapshot-index*)
       (if present value
           (setf (gethash map *r16-snapshot-index*)
                 (if *world-query-cache*
                     (r16-resolve-world-index map *world-query-cache*)
                     (sort (pmap-values map) #'< :key #'entity-id))))))))

(defun r16-kind-table (map)
  (or (gethash map *r16-snapshot-kinds*)
      (setf (gethash map *r16-snapshot-kinds*) (make-hash-table :test #'eq))))
(defun r16-kind-query (world kind)
  (let* ((map (world-entities world)) (table (r16-kind-table map))
         (deltas nil) (changes nil)
         (cursor map) (base nil) (found nil))
    (multiple-value-setq (base found) (gethash kind table))
    (when (or found (gethash :r16-complete table)) (return-from r16-kind-query base))
    (setf deltas (r16-delta-table))
    (loop for hops fixnum from 0 do
      (when (>= hops 512)
        (setf base (remove-if-not (lambda (e) (eq (entity-kind e) kind))
                                 (sort (pmap-values map) #'< :key #'entity-id)))
        (when changes (clrhash changes)) (return))
      (let ((prior (gethash cursor *r16-snapshot-kinds*)))
        (when prior
          (multiple-value-setq (base found) (gethash kind prior))
          (when (gethash :r16-complete prior) (setf found t))))
      (when found (return))
      (let ((entry (and deltas (gethash cursor deltas))))
        (unless entry
          (let ((index (or (gethash cursor *r16-snapshot-index*)
                           (setf (gethash cursor *r16-snapshot-index*)
                                 (sort (pmap-values cursor) #'< :key #'entity-id))))
                (kinds (r16-kind-table cursor)))
            (unless (gethash :r16-complete kinds)
              ;; Seed every kind in one pass rather than scanning the entire
              ;; immutable world once for each possible foe/actor type.
              (clrhash kinds)
              (dolist (e index) (push e (gethash (entity-kind e) kinds)))
              (maphash (lambda (k es) (setf (gethash k kinds) (nreverse es))) kinds)
              (setf (gethash :r16-complete kinds) t))
            (setf base (gethash kind kinds)))
          (return))
        (destructuring-bind (parent id entity) entry
          ;; Track deletions and kind transitions, but ignore unrelated entity
          ;; changes. Keep the newest value when a single tick writes twice.
          (when (or (and entity (eq (entity-kind entity) kind))
                    (let ((old (pmap-get parent id))) (and old (eq (entity-kind old) kind))))
            (unless changes (setf changes (make-hash-table :test #'eql)))
            (unless (nth-value 1 (gethash id changes))
              (setf (gethash id changes) (and entity (eq (entity-kind entity) kind) entity))))
          (setf cursor parent))))
    (setf (gethash kind table)
          (if (or (null changes) (zerop (hash-table-count changes))) base
              (let ((result nil) (insertions nil))
                (dolist (e base)
                  (multiple-value-bind (value changed) (gethash (entity-id e) changes)
                    (if changed
                        (progn (remhash (entity-id e) changes) (when value (push value result)))
                        (push e result))))
                (maphash (lambda (id e) (declare (ignore id)) (when e (push e insertions))) changes)
                (merge 'list (nreverse result) (sort insertions #'< :key #'entity-id) #'< :key #'entity-id))))))
(defun world-of-kind (world kind)
  (copy-list (r16-kind-query world kind)))

(defun r16-entities-of-kinds (world kinds)
  "Retain exact stable-ID groups for the current immutable world map.
   Room, collision, settlement and camera queries frequently ask for the
   same two or three entity kinds in one tick."
  (let* ((table (r16-kind-table (world-entities world)))
         (groups (gethash :r27-combined table)))
    (when groups
      (multiple-value-bind (cached found) (gethash kinds groups)
        (when found (return-from r16-entities-of-kinds (copy-list cached)))))
    (let ((result (sort (loop for kind in kinds append (world-of-kind world kind)) #'< :key #'entity-id)))
      ;; The first kind query may seed and clear TABLE. Publish after all
      ;; kind lookups so the combined result is never lost during seeding.
      (setf groups (or (gethash :r27-combined table)
                       (setf (gethash :r27-combined table) (make-hash-table :test #'equal))))
      (setf (gethash (copy-list kinds) groups) result)
      (copy-list result))))
;;;; Combat reads only registered foe kinds and projectile/pickup kinds.
;;;; Sorted entity IDs retain the original deterministic effect ordering.
(defvar *r16-combat-cache* (make-hash-table :test #'eq :weakness :key))
(defvar *r16-foe-kinds* (make-hash-table :test #'eq :weakness :key))
(defun r16-combat-entities (registry world)
  (let* ((map (world-entities world)) (foes (registry-foes registry))
         (cached (gethash map *r16-combat-cache*)))
    (if (and cached (eq foes (car cached))) (cdr cached)
        (let* ((kinds (or (gethash foes *r16-foe-kinds*)
                          (setf (gethash foes *r16-foe-kinds*)
                            (remove-duplicates (append '(:blob :moon-shot :drop :kakko) (pmap-keys foes)) :test #'eq))))
               (es (sort (loop for kind in kinds append (world-of-kind world kind)) #'< :key #'entity-id)))
          (setf (gethash map *r16-combat-cache*) (cons foes es))
          es))))
(defun living-foes (registry world)
  (loop for e in (r16-combat-entities registry world)
        when (and (registry-foe registry (entity-kind e)) (foe-alive-p e)) collect e))
(defun nearby-with (g prop range)
  "Same nearest entity/tie-break as the original but reject distance first."
  (let* ((pos (player-pos (game-player g))) (w (game-world g)) (best nil) (d range))
    (dolist (e (world-entity-list w) best)
      (let ((dist (xz-distance (entity-pos e) pos)))
        (when (and (<= dist d) (or (null best) (< dist d))
                   (entity-prop e prop) (not (entity-prop e :civic-planned))
                   (civic-resident-present-p w e))
          (setf best e d dist))))))
;;;; Exact world-space movement using reusable local serpent pose samples.
;;;; Only peaceful grounded locomotion uses cached animation poses. Attacks,
;;;; evasion, casting, talk and airborne motion use the original full rig.
(defvar *r16-serpent-poses* (make-hash-table :test #'equalp))
(defvar *r16-serpent-hits* 0)
(defvar *r16-serpent-misses* 0)
(defun r16-local-serpent-key (p pose time outfit)
  (multiple-value-bind (mode index) (serpent-pose-frame time pose p)
    (list mode index (round (* (player-speed-ratio p) 4f0))
          (round (* (tpose-head-yaw pose) 6f0)) (round (* (tpose-head-pitch pose) 6f0))
          (round (* (tpose-mouth pose) 3f0)) (round (* (tpose-blink pose) 3f0))
          outfit)))
(defun r27-y-root-p (m)
  (declare (type mat4 m))
  (and (= (aref m 1) 0f0) (= (aref m 3) 0f0) (= (aref m 4) 0f0)
       (= (aref m 5) 1f0) (= (aref m 6) 0f0) (= (aref m 7) 0f0)
       (= (aref m 9) 0f0) (= (aref m 11) 0f0) (= (aref m 15) 1f0)))
(defun r27-y-root-mul (root local)
  "Specialized affine root with rotation around Y. Preserve all local
   homogeneous columns, including non-affine mod matrices."
  (declare (type mat4 root local))
  (let ((out (make-array 16 :element-type 'single-float))
        (r00 (aref root 0)) (r20 (aref root 2))
        (r02 (aref root 8)) (r22 (aref root 10))
        (tx (aref root 12)) (ty (aref root 13)) (tz (aref root 14)))
    (declare (type mat4 out) (type single-float r00 r20 r02 r22 tx ty tz))
    (loop for off fixnum from 0 below 16 by 4
          for x single-float = (aref local off)
          for y single-float = (aref local (+ off 1))
          for z single-float = (aref local (+ off 2))
          for w single-float = (aref local (+ off 3))
          do (setf (aref out off) (+ (* r00 x) (* r02 z) (* tx w))
                   (aref out (+ off 1)) (+ y (* ty w))
                   (aref out (+ off 2)) (+ (* r20 x) (* r22 z) (* tz w))
                   (aref out (+ off 3)) w))
    out))
(defun r16-root-parts (root parts)
  (declare (type mat4 root))
  (let ((fast (r27-y-root-p root)))
    (loop for part in parts
          for inst = (model-part-inst part)
          for local = (draw-inst-matrix inst)
          collect (model-part-with part :inst (draw-inst-with inst :matrix
                          (if fast (r27-y-root-mul root local) (mat4-mul root local)))))))
(defun r16-serpent-player-parts (g p root pose outfit)
  (let ((key (r16-local-serpent-key p pose (game-time g) outfit)))
    (let ((local (gethash key *r16-serpent-poses*)))
      (if local (incf *r16-serpent-hits*)
          (progn (incf *r16-serpent-misses*)
                 (when (>= (hash-table-count *r16-serpent-poses*) 192)
                   (clrhash *r16-serpent-poses*))
                 (let ((sample (if (eq (first key) :slither)
                                   (player-with p :stride (* 1.7f0 (serpent-frame-value :slither (second key))))
                                   p)))
                   (setf local (serpent-model (mat4-identity) (game-time g) pose outfit sample)
                         (gethash key *r16-serpent-poses*) local))))
      (r16-root-parts root local))))

(in-package :leaf-gl)
(defstruct r16-uniform
  (location -1 :type fixnum) (seen nil) (value nil))
(defvar *r16-context* nil)
(defvar *r16-program-uniforms* (make-hash-table :test #'eql))
(defvar *r16-pass-index* (make-hash-table :test #'equal))
(defvar *r16-surface-values* (make-hash-table :test #'eq :weakness :key))
(defun r16-uniform-context ()
  (unless (eq *r16-context* *uniform-location-cache*)
    (setf *r16-context* *uniform-location-cache*)
    (clrhash *r16-program-uniforms*) (clrhash *r16-pass-index*)))
(defun r16-uniform-entry (program name)
  (r16-uniform-context)
  (let ((table (or (gethash program *r16-program-uniforms*)
                   (setf (gethash program *r16-program-uniforms*) (make-hash-table :test #'equal)))))
    (or (gethash name table)
        (setf (gethash name table)
              (make-r16-uniform :location (gl-get-uniform-location program name))))))
(defun r16-write-uniform (location value)
  (typecase value
    (single-float (gl-uniform-1f location value))
    (integer (gl-uniform-1i location value))
    (v2 (gl-uniform-2f location (v2-x value) (v2-y value)))
    (v3 (gl-uniform-3f location (v3-x value) (v3-y value) (v3-z value)))
    (v4 (gl-uniform-4f location (v4-x value) (v4-y value) (v4-z value) (v4-w value)))
    (mat4 (cffi:with-pointer-to-vector-data (p value) (gl-uniform-matrix-4fv location 1 0 p)))
    ((simple-array single-float (*))
     (cffi:with-pointer-to-vector-data (p value) (gl-uniform-4fv location (floor (length value) 4) p)))
    (t (error "Cannot set uniform location ~D to ~S" location value))))
(defun r16-set-uniform-entry (entry value)
  (unless (or (minusp (r16-uniform-location entry))
              (and (r16-uniform-seen entry) (equalp (r16-uniform-value entry) value)))
    (r16-write-uniform (r16-uniform-location entry) value)
    (setf (r16-uniform-seen entry) t (r16-uniform-value entry) value)))
(defun set-uniform (program name value)
  (if (and *gles* *uniform-location-cache*)
      (r16-set-uniform-entry (r16-uniform-entry program name) value)
      (let ((location (if *uniform-location-cache*
                         (let ((key (cons program name)))
                           (multiple-value-bind (v found) (gethash key *uniform-location-cache*)
                             (if found v (setf (gethash key *uniform-location-cache*) (gl-get-uniform-location program name)))))
                         (gl-get-uniform-location program name))))
        (unless (minusp location) (r16-write-uniform location value)))))
(defun r16-pass-uniforms (program vector)
  "The scene uniform layout is fixed per renderer. Skip optimized-out shader
   inputs without even visiting their values; reuse the actual GL location."
  (if (not (and *gles* *uniform-location-cache*))
      (apply #'set-uniforms program (coerce vector 'list))
      (progn
        (r16-uniform-context)
        (let* ((key (cons program (length vector)))
               (entries (multiple-value-bind (old found) (gethash key *r16-pass-index*)
                          (if found old
                              (setf (gethash key *r16-pass-index*)
                                    (loop for i from 0 below (length vector) by 2
                                          for entry = (r16-uniform-entry program (uniform-name (aref vector i)))
                                          unless (minusp (r16-uniform-location entry))
                                            collect (cons (1+ i) entry)))))))
          (dolist (entry entries)
            (r16-set-uniform-entry (cdr entry) (aref vector (car entry))))))))
(defun bind-surface (renderer program surface)
  (let ((values (or (gethash surface *r16-surface-values*)
                    (setf (gethash surface *r16-surface-values*) (surface-uniforms surface)))))
    (apply #'set-uniforms program values))
  (set-uniforms program :season-leaf (case (surface-name (or surface (default-surface))) ((:leaf :moss) 1.0) (:bark .18) (otherwise 0.0)))
  (dolist (entry (active-surface-textures renderer surface))
    (destructuring-bind (unit spec) entry
      (bind-texture-unit unit (pmap-get (renderer-textures renderer) (texture-spec-key spec))))))

