;;;; Seeded geography on a canonical 10m grid; exact collision and lazy render chunks.
(in-package :tanuki)
;;;; One bounded worker only prepares immutable render data. Simulation's
;;;; full height field and collider authority remain synchronous; visibility
;;;; never waits for the worker or substitutes placeholder geometry.
(defvar *r32-prefetch-enabled* (not (uiop:getenv "LEAF_DISABLE_STREAM_PREFETCH")))
(defconstant +r32-stream-capacity+ 8)
(defvar *r33-prefetch-budget* +r32-stream-capacity+)
(defun r33-set-prefetch-budget (budget)
  (setf *r33-prefetch-budget* (max 0 (min +r32-stream-capacity+ budget))))
(defstruct r32-work key thunk cancelled)
(defstruct r32-stream
  (lock #+sb-thread (sb-thread:make-mutex :name "Leaf chunk jobs")
        #+ecl (mp:make-lock :name "Leaf chunk jobs")
        #-(or sb-thread ecl) nil)
  (changed #+sb-thread (sb-thread:make-waitqueue :name "Leaf chunk jobs")
           #+ecl (mp:make-condition-variable)
           #-(or sb-thread ecl) nil)
  process queue active ready stopped
  (submitted 0) (completed 0) (consumed 0) (misses 0) (errors 0))

(defmacro r32-stream-locked ((state) &body body)
  #+sb-thread `(sb-thread:with-mutex ((r32-stream-lock ,state)) ,@body)
  #+ecl `(mp:with-lock ((r32-stream-lock ,state)) ,@body)
  #-(or sb-thread ecl) `(progn ,@body))
(defun r32-stream-wake (state)
  #+sb-thread (sb-thread:condition-broadcast (r32-stream-changed state))
  #+ecl (mp:condition-variable-broadcast (r32-stream-changed state))
  #-(or sb-thread ecl) (declare (ignore state)))
(defun r32-stream-next (state)
  (r32-stream-locked (state)
    (loop while (and (null (r32-stream-queue state)) (not (r32-stream-stopped state)))
          do #+sb-thread (sb-thread:condition-wait (r32-stream-changed state) (r32-stream-lock state))
             #+ecl (mp:condition-variable-wait (r32-stream-changed state) (r32-stream-lock state))
             #-(or sb-thread ecl) (return-from r32-stream-next nil))
    (unless (r32-stream-stopped state)
      (setf (r32-stream-active state) (pop (r32-stream-queue state))))))

(defun r32-stream-worker (state)
  (loop for work = (r32-stream-next state) while work do
    (let ((ok nil) (value nil))
      (handler-case
          (setf value (funcall (r32-work-thunk work)) ok t)
        (error () nil))
      (r32-stream-locked (state)
        (setf (r32-stream-active state) nil)
        (cond ((not ok) (incf (r32-stream-errors state)))
              ((and (not (r32-work-cancelled work)) (not (r32-stream-stopped state)))
               (incf (r32-stream-completed state))
               (push (cons (r32-work-key work) value) (r32-stream-ready state))))))))

(defvar *r32-stream-state* nil)
(defvar *r32-stream-init-lock*
  #+sb-thread (sb-thread:make-mutex :name "Leaf stream init")
  #+ecl (mp:make-lock :name "Leaf stream init")
  #-(or sb-thread ecl) nil)
(defmacro r32-stream-init-locked (&body body)
  #+sb-thread `(sb-thread:with-mutex (*r32-stream-init-lock*) ,@body)
  #+ecl `(mp:with-lock (*r32-stream-init-lock*) ,@body)
  #-(or sb-thread ecl) `(progn ,@body))
(defun r32-ensure-stream ()
  (when *r32-prefetch-enabled*
    (or *r32-stream-state*
        (r32-stream-init-locked
          (or *r32-stream-state*
              #+(or sb-thread ecl)
              (handler-case
                  (let ((s (make-r32-stream)))
                    (setf (r32-stream-process s)
                          #+sb-thread (sb-thread:make-thread (lambda () (r32-stream-worker s)) :name "Leaf terrain prefetch")
                          #+ecl (mp:process-run-function "Leaf terrain prefetch" (lambda () (r32-stream-worker s))))
                    (setf *r32-stream-state* s))
                (error () (setf *r32-prefetch-enabled* nil) nil)))))))

(defun r32-stop-streaming ()
  "Discard speculative work and join on a session's shutdown, never mid-frame."
  (r32-stream-init-locked
    (let ((state *r32-stream-state*))
      (when state
        (r32-stream-locked (state)
          (setf (r32-stream-stopped state) t (r32-stream-queue state) nil (r32-stream-ready state) nil)
          (r32-stream-wake state))
        #+sb-thread (sb-thread:join-thread (r32-stream-process state))
        #+ecl (mp:process-join (r32-stream-process state))
        (setf *r32-stream-state* nil)))))

(defun r32-prefetch-offer (key thunk)
  "Nonblocking speculative request. Equal keys include exact world/asset
   identity; pending + active + ready <= capacity. Old ready payloads evict
   before newer requests; no queue can accumulate across a teleport."
  (let ((s (r32-ensure-stream)))
    (when s
      (r32-stream-locked (s)
        (let ((active (r32-stream-active s)))
          (unless (or (r32-stream-stopped s)
                      (and active (equal (r32-work-key active) key))
                      (find key (r32-stream-queue s) :test #'equal :key #'r32-work-key)
                      (assoc key (r32-stream-ready s) :test #'equal))
            (let ((busy (+ (length (r32-stream-queue s)) (if active 1 0))))
              (when (< busy *r33-prefetch-budget*)
                (loop while (and (r32-stream-ready s) (>= (+ busy (length (r32-stream-ready s))) *r33-prefetch-budget*))
                      do (setf (r32-stream-ready s) (butlast (r32-stream-ready s))))
                (setf (r32-stream-queue s)
                      (nconc (r32-stream-queue s) (list (make-r32-work :key key :thunk thunk))))
                (incf (r32-stream-submitted s))
                (r32-stream-wake s)
                t))))))))

(defun r32-prefetch-take (key)
  "Take a finished payload, or cancel queued work and compute exactly on the
   caller. If a worker has started it may finish, but cannot publish stale data."
  (let ((s *r32-stream-state*))
    (when s
      (r32-stream-locked (s)
        (let ((entry (assoc key (r32-stream-ready s) :test #'equal)))
          (if entry
              (progn (setf (r32-stream-ready s) (remove entry (r32-stream-ready s) :test #'eq))
                     (incf (r32-stream-consumed s))
                     (values (cdr entry) t))
              (progn
                (setf (r32-stream-queue s)
                      (remove key (r32-stream-queue s) :test #'equal :key #'r32-work-key))
                (when (and (r32-stream-active s)
                           (equal key (r32-work-key (r32-stream-active s))))
                  (setf (r32-work-cancelled (r32-stream-active s)) t))
                (incf (r32-stream-misses s))
                (values nil nil))))))))

(defun r32-stream-stats ()
  (let ((s *r32-stream-state*))
    (when s
      (r32-stream-locked (s)
        (list :queued (length (r32-stream-queue s))
              :active (if (r32-stream-active s) 1 0) :ready (length (r32-stream-ready s))
              :submitted (r32-stream-submitted s) :completed (r32-stream-completed s)
              :consumed (r32-stream-consumed s) :misses (r32-stream-misses s)
              :errors (r32-stream-errors s))))))

(defvar *world-generation-cell-step* nil)
(defvar *seeded-terrain-info* (make-hash-table :test #'eq :weakness :key))
(defvar *generated-template-cache* nil)
(defstruct generated-info seed base height tile-cache scenery-cache)
(defun generated-info-of (terrain) (gethash (terrain-mesh terrain) *seeded-terrain-info*))
(defun generated-world-seed (terrain) (let ((info (generated-info-of terrain))) (if info (generated-info-seed info) 0)))
(defun seed-site-grid (sites)
  (let ((grid (make-hash-table :test #'equal)))
    (dolist (s sites)
      (let ((r (+ (site-radius s) (site-ramp s) 15f0)))
        (loop for i from (floor (- (site-x s) r) 64) to (floor (+ (site-x s) r) 64) do
          (loop for j from (floor (- (site-z s) r) 64) to (floor (+ (site-z s) r) 64) do
            (push s (gethash (cons i j) grid))))))
    grid))
(defun seed-site-mask (grid x z)
  (declare (type single-float x z))
  (let ((mask 1f0))
    (dolist (s (gethash (cons (floor x 64) (floor z 64)) grid) mask)
      (let* ((dx (- x (site-x s))) (dz (- z (site-z s)))
             (r (+ (site-radius s) (site-ramp s)))
             (d2 (+ (* dx dx) (* dz dz))))
        (when (< d2 (* (+ r 15f0) (+ r 15f0)))
          (setf mask (min mask (smoothstep r (+ r 15f0) (sqrt d2)))))))))
(defun seed-terrain-mesh (terrain seed)
  "Change terrain heights deterministically, preserve authored sites and
   recalculate normals. A single mesh remains the collision authority."
  (let* ((source (mesh-data-vertices (terrain-mesh terrain)))
         (v (copy-seq source)) (stride (isqrt (/ (length source) +vertex-floats+)))
         (cells (1- stride)) (step (/ (terrain-size terrain) (float cells 1f0)))
         (grid (seed-site-grid (terrain-sites terrain))))
    (declare (type (simple-array single-float (*)) v source) (type fixnum stride cells seed))
    (loop for k fixnum from 0 below (length v) by +vertex-floats+
          for x = (aref v k) for y = (aref v (+ k 1)) for z = (aref v (+ k 2))
          for m = (seed-site-mask grid x z)
          ;; Shallow coasts and lakes remain traversable; high country gains
          ;; broader ridges and depressions. Settlement pads are protected.
          for amplitude = (+ 3f0 (* 12f0 (smoothstep 20f0 105f0 y)))
          do (setf (aref v (+ k 1))
                   (+ y (* m amplitude (smoothstep 0f0 8f0 (abs (- y *water-level*)))
                           (world-seed-field seed x z)))))
    (labels ((height (x z) (aref v (+ 1 (* +vertex-floats+ (+ x (* z stride)))))))
      (dotimes (z stride)
        (dotimes (x stride)
          (let* ((i (* +vertex-floats+ (+ x (* z stride))))
                 (dx (- (height (max 0 (1- x)) z) (height (min cells (1+ x)) z)))
                 (dz (- (height x (max 0 (1- z))) (height x (min cells (1+ z)))))
                 (ny (* 2f0 step)) (norm (/ 1f0 (sqrt (+ (* dx dx) (* ny ny) (* dz dz))))))
            (setf (aref v (+ i 3)) (* dx norm) (aref v (+ i 4)) (* ny norm)
                  (aref v (+ i 5)) (* dz norm))))))
    (mesh-data-with (terrain-mesh terrain) :key (list :generated-land seed) :vertices v)))
(defun generate-world-terrain (base seed)
  (if (zerop seed) base
      (let* ((mesh (seed-terrain-mesh base seed))
             (cells (1- (isqrt (/ (length (mesh-data-vertices mesh)) +vertex-floats+))))
             (sample (mesh-height-sampler mesh (terrain-size base) cells))
             (terrain (terrain-with base :mesh mesh :visual-height-fn sample
                        :height-fn (lambda (x z) (max (+ (funcall sample x z) (roadbed-height-offset x z))
                                                    (or (ruin-floor-level-at x z) most-negative-single-float))))))
        (setf (gethash mesh *seeded-terrain-info*)
              (make-generated-info :seed seed :base base :height sample
                :tile-cache (make-hash-table :test #'eq) :scenery-cache (make-hash-table :test #'eq)))
        terrain)))
(defun r32-generated-tile-payload (terrain b seed)
  (destructuring-bind (tag cells x z) (batch-key b)
    (declare (ignore tag))
    (let* ((cols (1+ (min 32 (- cells x)))) (rows (1+ (min 32 (- cells z))))
           (full (mesh-data-vertices (terrain-mesh terrain)))
           (v (make-array (* cols rows +vertex-floats+) :element-type 'single-float))
           (key (list :terrain-tile cells x z)))
      (dotimes (r rows)
        (let ((i (* +vertex-floats+ (+ x (* (+ z r) (1+ cells))))))
          (replace v full :start1 (* r cols +vertex-floats+) :start2 i
                     :end2 (+ i (* cols +vertex-floats+)))))
      (batch-with b :mesh (mesh-data-with (batch-mesh b) :key (list key seed) :vertices v)))))

(defun r32-retain-render-payload (table key value limit)
  ;; Avoid previous full-cache flush, which discarded even the current frame.
  ;; Hash iteration order is irrelevant to geometry, only retention.
  (when (>= (hash-table-count table) limit)
    (loop for victim being the hash-keys of table do (remhash victim table) (return)))
  (setf (gethash key table) value))

(defun generated-terrain-tile (terrain b)
  (let ((info (generated-info-of terrain)))
    (if (not info) b
        (let ((table (generated-info-tile-cache info)) (seed (generated-info-seed info)))
          (or (gethash b table)
              (r32-retain-render-payload
               table b
               (or (r32-prefetch-take (list :generated-terrain (terrain-mesh terrain) b))
                   (r32-generated-tile-payload terrain b seed)) 48))))))

(defun r32-offer-generated-tile (terrain info b)
  (unless (gethash b (generated-info-tile-cache info))
    (let ((seed (generated-info-seed info)))
      (r32-prefetch-offer (list :generated-terrain (terrain-mesh terrain) b)
                          (lambda () (r32-generated-tile-payload terrain b seed))))))

(defvar *r32-stock-tile-cache* (make-hash-table :test #'eq :weakness :key))
(defun r32-layout-visible-terrain (terrain pos radius info)
  (let* ((mesh (terrain-mesh terrain))
         (seed (and info (generated-info-seed info)))
         (table (if info (generated-info-tile-cache info)
                    (or (gethash mesh *r32-stock-tile-cache*)
                        (setf (gethash mesh *r32-stock-tile-cache*) (make-hash-table :test #'eq)))))
         (out nil) (ahead nil))
    (dolist (tile (terrain-render-tiles terrain))
      (let ((distance (r32-terrain-layout-distance tile pos)))
        (cond ((<= distance radius)
               (push (or (gethash tile table)
                         (r32-retain-render-payload table tile
                           (or (r32-prefetch-take (list :layout-tile mesh tile))
                               (r32-terrain-tile-payload mesh tile seed)) (if (member :leaf-mobile-build *features*) 48 96))) out))
              ((and *r32-prefetch-enabled* (< distance (+ radius 64f0)) (not (gethash tile table)))
               (push (cons distance tile) ahead)))))
    (loop for entry in (sort ahead #'< :key #'car) repeat 2
          do (let ((tile (cdr entry)))
               (r32-prefetch-offer (list :layout-tile mesh tile)
                                   (lambda () (r32-terrain-tile-payload mesh tile seed)))))
    (nreverse out)))

(defun visible-generated-terrain (terrain pos radius)
  ;; An intro/export may have requested the whole terrain; release that cache
  ;; on entering the visibility-streamed view. Base mesh remains authoritative.
  (setf *r32-all-terrain-payloads* nil)
  (let ((info (generated-info-of terrain)) (out nil) (ahead nil))
    (when (and (terrain-render-tiles terrain) (r32-terrain-tile-p (first (terrain-render-tiles terrain))))
      (return-from visible-generated-terrain (r32-layout-visible-terrain terrain pos radius info)))
    (dolist (b (terrain-render-batches terrain))
      (let ((distance (terrain-tile-dist b pos)))
        (cond ((<= distance radius) (push (generated-terrain-tile terrain b) out))
              ((and info *r32-prefetch-enabled* (< distance (+ radius 64f0))
                    (not (gethash b (generated-info-tile-cache info))))
               (push (cons distance b) ahead)))))
    (loop for entry in (sort ahead #'< :key #'car)
          repeat 2 do (r32-offer-generated-tile terrain info (cdr entry)))
    (nreverse out)))

(defun r32-generated-scenery-payload (b base sample seed)
  (let ((data (copy-seq (batch-data b))))
    (loop for k from 0 below (length data) by 24
          for x = (aref data (+ k 12)) for z = (aref data (+ k 14))
          do (incf (aref data (+ k 13))
                   (- (funcall sample x z) (terrain-visual-height base x z))))
    (batch-with b :key (list (batch-key b) :seed seed) :data data)))

(defun generated-scenery (terrain batches)
  "Reproject only visible scenery onto the exact seeded surface. A completed
   speculative payload is reused; misses use the original exact calculation."
  (let ((info (generated-info-of terrain)))
    (if (not info) batches
        (let ((table (generated-info-scenery-cache info)) (base (generated-info-base info))
              (sample (generated-info-height info)) (seed (generated-info-seed info)))
          (loop for b in batches collect
                (or (gethash b table)
                    (r32-retain-render-payload
                      table b
                      (or (r32-prefetch-take (list :generated-scenery (terrain-mesh terrain) b))
                          (r32-generated-scenery-payload b base sample seed)) 850)))))))

(defvar *r32-scenery-anchor* nil)
(defun r32-prefetch-generated-scenery (terrain scenery pos profile)
  "Look one small position cell ahead using existing LOD rules. Recompute the
   speculative candidate list only on a boundary crossing; offer at most four
   immutable batches per view. No physics or scenery placement changes."
  (let ((info (generated-info-of terrain)))
    (when (and *r32-prefetch-enabled* info (scenery-chunks scenery))
      (let ((key (list (terrain-mesh terrain) scenery profile (floor (v3-x pos) 4) (floor (v3-z pos) 4)))
            (table (generated-info-scenery-cache info)))
        (unless (equal key (car *r32-scenery-anchor*))
          ;; Do not continuously regenerate candidates while the camera stands
          ;; still: at most six not-yet-resident batches per 4-metre anchor.
          (let ((seen (make-hash-table :test #'eq)) (candidates nil))
            (block candidate-limit
              (dolist (offset '((6f0 0f0) (-6f0 0f0) (0f0 6f0) (0f0 -6f0)))
                (destructuring-bind (dx dz) offset
                  (dolist (b (visible-scenery-batches scenery
                              (v3 (+ dx (v3-x pos)) (v3-y pos) (+ dz (v3-z pos))) profile))
                    (unless (or (gethash b table) (gethash b seen))
                      (setf (gethash b seen) t)
                      (push b candidates)
                      (when (>= (length candidates) 6) (return-from candidate-limit nil)))))))
            (setf *r32-scenery-anchor* (cons key (nreverse candidates)))))
        (let ((base (generated-info-base info)) (sample (generated-info-height info))
              (seed (generated-info-seed info)) (offered 0))
          (loop while (and (cdr *r32-scenery-anchor*) (< offered 4))
                for b = (pop (cdr *r32-scenery-anchor*))
                unless (gethash b table) do
                  (when (r32-prefetch-offer (list :generated-scenery (terrain-mesh terrain) b)
                                            (let ((batch b))
                                              (lambda () (r32-generated-scenery-payload batch base sample seed))))
                    (incf offered))))))))

(defun r32-visible-generated-scenery (terrain scenery pos profile)
  (prog1 (generated-scenery terrain (visible-scenery-batches scenery pos profile))
    (r32-prefetch-generated-scenery terrain scenery pos profile)))

(defun generate-seeded-chart (terrain base-chart)
  (let ((chart (copy-seq base-chart)))
    (dotimes (z +chart-cells+ chart)
      (dotimes (x +chart-cells+)
        (multiple-value-bind (wx wz) (chart-center x z (terrain-size terrain))
          (let* ((i (+ x (* z +chart-cells+))) (biome (floor (aref base-chart i) 5)))
            (setf (aref chart i) (+ (* biome 5) (tile-class (terrain-visual-height terrain wx wz))))))))))
(defun world-seed-template (seed)
  (let ((seed (normalize-world-seed seed)))
    (if (and *generated-template-cache* (= seed (car *generated-template-cache*)))
        (cdr *generated-template-cache*)
        (let* ((*terrain-sampling-step* 10f0) (*world-generation-cell-step* 10f0)
               (base (world-template nil 360))
               (terrain (generate-world-terrain (second base) seed))
               (result (list (first base) terrain (third base) (fourth base)
                             (if (zerop seed) (fifth base) (generate-seeded-chart terrain (fifth base))))))
          (setf *generated-template-cache* (cons seed result))
          result))))
(defun seeded-world-game (g seed)
  (let ((seed (normalize-world-seed seed)))
    (if (= seed (generated-world-seed (game-terrain g))) g
      (destructuring-bind (registry terrain scenery colliders chart) (world-seed-template seed)
        (declare (ignore registry))
        (game-with g :terrain terrain :scenery scenery :colliders colliders :chart chart
                     :player (fresh-player terrain)
                     :world (world-set-flag (game-world g) :world-seed seed))))))
(defun open-world-generator (g)
  (open-new-game g))
(defun world-generator-seed (g) (let ((text (getf (game-scene g) :seed-text "00000000"))) (if (zerop (length text)) 0 (normalize-world-seed text))))
(defun change-generator-seed (g text &optional editing)
  (game-with g :scene (list* :seed-text text :seed-edit editing
                                (remove-key (remove-key (game-scene g) :seed-text) :seed-edit))))
(defun world-generator-rows (g)
  (list
   (make-menu-row :label "World Seed" :value (getf (game-scene g) :seed-text)
     :hint "Use Keys to enter 1 to 8 digits. Left/Right adjusts it. Share this number."
     :adjust (lambda (g direction) (change-generator-seed g (world-seed-text (mod (+ (world-generator-seed g) direction) 100000000))))
     :action (lambda (g) (change-generator-seed g "" t)))
   (make-menu-row :label "Random Seed" :hint "Pick another deterministic world." :action (lambda (g) (change-generator-seed g (world-seed-text (world-seed-random)))))
   (make-menu-row :label "Generate World" :enabled (plusp (length (getf (game-scene g) :seed-text "")))
     :hint "Generate the landscape; then select difficulty and character."
     :action (lambda (g) (open-new-game (seeded-world-game g (world-generator-seed g)))))
   (make-menu-row :label "Classic Valley" :hint "Seed 00000000, the original valley."
     :action (lambda (g) (open-new-game (seeded-world-game g 0))))
   (back-row)))
(defun world-generator-entry (g input)
  (when (and (eq (menu-screen g) :world-generator) (zerop (game-menu g)))
    (let* ((text (getf (game-scene g) :seed-text "")) (edit (getf (game-scene g) :seed-edit))
           (digit (loop for n from 0 to 9 when (input-pressed-p input (digit-action n)) return (digit-char n))))
      (cond (digit (let ((prefix (if edit text "")))
                     (change-generator-seed g (if (< (length prefix) 8) (concatenate 'string prefix (string digit)) (string digit)) t)))
            ((input-pressed-p input :backspace) (change-generator-seed g (subseq text 0 (max 0 (1- (length text)))) t))
            ((and edit (advance-pressed-p input)) (change-generator-seed g (if (plusp (length text)) (world-seed-text (normalize-world-seed text)) "00000000")))))))

(defun seeded-ecology-start (g)
  "Seed the original habitat populations' starting locations, without moving
   protected settlements or changing the simulation's predation rules."
  (let* ((w (game-world g)) (seed (world-flag w :world-seed 0)) (terrain (game-terrain g)))
    (unless (or (zerop seed) (world-flag w :seeded-wildlife-start))
      (dolist (e (eco-animals w))
        (let* ((p (entity-pos e)) (a (* +tau+ (unit-float (hash2 seed (entity-id e)))))
               (r (+ 2f0 (* 5f0 (unit-float (hash2 (entity-id e) seed)))))
               (q (eco-land-point terrain (+ (v3-x p) (* r (cos a))) (+ (v3-z p) (* r (sin a))) 10f0)))
          (when q (setf w (world-put w (entity-with e :pos q))))))
      (setf w (world-set-flag w :seeded-wildlife-start t)))
    (game-with g :world w)))

;;; R40 gameplay streaming. The old exact 32-cell path remains available to
;;; exporters and compatibility fixtures. Render tiles are independent of the
;;; collision mesh, and near/actor-covered terrain is always exact.
(defstruct r40-terrain-resident batch age)
(defvar *r40-terrain-payload-cache* (make-hash-table :test #'eq :weakness :key))
(defvar *r40-terrain-indices* (make-hash-table :test #'equal))
(defvar *r40-terrain-epoch* 0)
(defvar *r40-terrain-prefetch-anchor* (make-hash-table :test #'eq :weakness :key))
(defvar *r40-terrain-stream-stats* nil)

(defun r40-terrain-profile (profile)
  ;; 80m tiles, matching the C native 8x10m grid. Low profile keeps a
  ;; 5x5-ish window; further profiles retain a fog-covered horizon.
  (case profile
    (:low-end (values 160f0 32f0 48))
    (:performance (values 230f0 60f0 96))
    (:quality (values 400f0 150f0 160))
    (otherwise (values 305f0 90f0 112))))

(defun r40-terrain-key (tile lod)
  (list :terrain-tile (r32-terrain-tile-cells tile)
        (r32-terrain-tile-x tile) (r32-terrain-tile-z tile)
        (r32-terrain-tile-width tile) (r32-terrain-tile-height tile) lod))

(defun r40-terrain-payload (mesh tile lod)
  "Direct exact/full or edge-stitched coarse extraction from the authoritative
   world grid. Never allocate a dense intermediate mesh for a coarse tile."
  (let* ((key (r40-terrain-key tile lod))
         (source-key (list key (mesh-data-key mesh)))
         (cells (r32-terrain-tile-cells tile))
         (w (r32-terrain-tile-width tile)) (h (r32-terrain-tile-height tile))
         (x (r32-terrain-tile-x tile)) (z (r32-terrain-tile-z tile))
         (stride (1+ cells)) (source (mesh-data-vertices mesh)))
    (if (or (= lod 1) (< w lod) (< h lod))
        (let ((b (r32-terrain-tile-payload mesh tile)))
          (batch-with b :key key :mesh (mesh-data-with (batch-mesh b) :key source-key)))
        (let ((lookup (make-array (* (1+ w) (1+ h)) :element-type 'fixnum :initial-element -1))
              (vertices (make-array 0 :element-type 'single-float :adjustable t :fill-pointer 0))
              (indices (make-array 0 :element-type '(unsigned-byte 32) :adjustable t :fill-pointer 0)))
          (labels ((vertex (xx zz)
                     (let* ((slot (+ xx (* zz (1+ w)))) (prior (aref lookup slot)))
                       (if (>= prior 0) prior
                           (let ((old (* +vertex-floats+ (+ x xx (* (+ z zz) stride))))
                                 (index (floor (length vertices) +vertex-floats+)))
                             (setf (aref lookup slot) index)
                             (dotimes (lane +vertex-floats+)
                               (vector-push-extend (aref source (+ old lane)) vertices))
                             index))))
                   (triangle (a b c)
                     (vector-push-extend a indices) (vector-push-extend b indices) (vector-push-extend c indices)))
            ;; Non-divisible edge tiles still get the correct final cell.
            (loop for z0 from 0 below h by lod for z1 = (min h (+ z0 lod)) do
              (loop for x0 from 0 below w by lod for x1 = (min w (+ x0 lod)) do
                (if (or (= (- x1 x0) 1) (= (- z1 z0) 1))
                    (loop for zz from z0 below z1 do
                      (loop for xx from x0 below x1 do
                        (triangle (vertex xx zz) (vertex xx (1+ zz)) (vertex (1+ xx) zz))
                        (triangle (vertex (1+ xx) zz) (vertex xx (1+ zz)) (vertex (1+ xx) (1+ zz)))))
                    (let ((center (vertex (floor (+ x0 x1) 2) (floor (+ z0 z1) 2)))
                          (ring (append
                                  (if (= x0 0) (loop for zz from z0 below z1 collect (vertex x0 zz)) (list (vertex x0 z0)))
                                  (if (or (= z1 h) (= (- h z1) 1)) (loop for xx from x0 below x1 collect (vertex xx z1)) (list (vertex x0 z1)))
                                  (if (or (= x1 w) (= (- w x1) 1)) (loop for zz downfrom z1 above z0 collect (vertex x1 zz)) (list (vertex x1 z1)))
                                  (if (= z0 0) (loop for xx downfrom x1 above x0 collect (vertex xx z0)) (list (vertex x1 z0))))))
                      (loop for (a b) on ring do (triangle center a (or b (first ring))))))))
            ;; Bounds stored by all callers use all positions; put source
            ;; corners at the extrema separately rather than relying on the
            ;; vertex visitation order of the fan.
            (batch-of key
                      (make-mesh-data :key source-key
                        :vertices (coerce vertices '(simple-array single-float (*)))
                        :indices (coerce indices '(simple-array (unsigned-byte 32) (*))))
                      :terrain (list (make-draw-inst))))))))

(defun r40-terrain-candidates (terrain pos radius)
  "Enumerate only the bounded grid window. Exact world edge divisibility and
   negative positions use integer source grid coordinates."
  (let* ((mesh (terrain-mesh terrain))
         (cells (1- (isqrt (floor (length (mesh-data-vertices mesh)) +vertex-floats+))))
         (size (terrain-size terrain)) (step (/ size cells))
         (tile-cells (max 4 (min 32 (round 80f0 step))))
         (span (* tile-cells step)) (half (* .5f0 size))
         (x (+ half (v3-x pos))) (z (+ half (v3-z pos)))
         (out nil) (shared *r40-terrain-indices*))
    (loop for tz from (max 0 (floor (- z radius) span)) to (min (floor (1- cells) tile-cells) (floor (+ z radius) span)) do
      (loop for tx from (max 0 (floor (- x radius) span)) to (min (floor (1- cells) tile-cells) (floor (+ x radius) span))
            for gx = (* tx tile-cells) for gz = (* tz tile-cells)
            for w = (min tile-cells (- cells gx)) for h = (min tile-cells (- cells gz))
            for xmin = (- (* gx step) half) for zmin = (- (* gz step) half)
            for xmax = (+ xmin (* w step)) for zmax = (+ zmin (* h step))
            for dx = (max 0f0 (- xmin (v3-x pos)) (- (v3-x pos) xmax))
            for dz = (max 0f0 (- zmin (v3-z pos)) (- (v3-z pos) zmax))
            for distance = (sqrt (+ (* dx dx) (* dz dz)))
            when (<= distance radius) do
              (let ((dim (cons w h)))
                (push (cons distance
                            (make-r32-terrain-tile :cells cells :x gx :z gz :width w :height h
                              :min-x xmin :min-z zmin :max-x xmax :max-z zmax
                              :indices (or (gethash dim shared)
                                           (setf (gethash dim shared) (r32-grid-tile-indices w h)))))
                      out))))
    (stable-sort (nreverse out) #'< :key #'car)))

(defun r40-terrain-touch-p (tile contacts)
  (some (lambda (p) (<= (r32-terrain-layout-distance tile p) 4f0)) contacts))

(defvar *r55-terrain-resident-meshes* nil)
(defun r55-terrain-map-enter (mesh)
  "Keep at most two terrain maps' render payloads. A district transfer must
not build obsolete queued chunks, even though old geometry remains safe."
  (unless (eq mesh (car *r55-terrain-resident-meshes*))
    (setf *r55-terrain-resident-meshes*
          (cons mesh (remove mesh *r55-terrain-resident-meshes* :test #'eq)))
    (dolist (old (cddr *r55-terrain-resident-meshes*))
      (remhash old *r40-terrain-payload-cache*)
      (remhash old *r40-terrain-prefetch-anchor*))
    (when (cddr *r55-terrain-resident-meshes*)
      (setf *r55-terrain-resident-meshes* (subseq *r55-terrain-resident-meshes* 0 2)))
    (let ((state *r32-stream-state*))
      (when state
        (r32-stream-locked (state)
          (flet ((obsolete (key)
                   (and (consp key) (member (first key) '(:r40-terrain :generated-scenery))
                        (not (eq (second key) mesh)))))
            (setf (r32-stream-queue state)
                  (remove-if (lambda (job) (obsolete (r32-work-key job))) (r32-stream-queue state))
                  (r32-stream-ready state)
                  (remove-if (lambda (item) (obsolete (car item))) (r32-stream-ready state)))
            (let ((active (r32-stream-active state)))
              (when (and active (obsolete (r32-work-key active)))
                (setf (r32-work-cancelled active) t)))))))))

(defun r40-visible-terrain (terrain pos profile &optional contacts)
  (setf *r32-all-terrain-payloads* nil)
  (multiple-value-bind (radius near capacity) (r40-terrain-profile profile)
    (let* ((mesh (terrain-mesh terrain))
           (entered (r55-terrain-map-enter mesh))
           (table (or (gethash mesh *r40-terrain-payload-cache*)
                      (setf (gethash mesh *r40-terrain-payload-cache*) (make-hash-table :test #'equal))))
           (candidates (r40-terrain-candidates terrain pos radius))
           (now (incf *r40-terrain-epoch*)) (misses 0) (fine 0) (triangles 0) (out nil))
      (declare (ignore entered))
      (dolist (candidate candidates)
        (let* ((distance (car candidate)) (tile (cdr candidate))
               (lod (cond ((or (<= distance near) (r40-terrain-touch-p tile contacts)) 1)
                          ((< distance (* 1.6f0 near)) 2) (t 4)))
               (key (r40-terrain-key tile lod))
               (cached (gethash key table)))
          (when (= lod 1) (incf fine))
          (unless cached
            (incf misses)
            (setf cached (make-r40-terrain-resident
                           :batch (or (r32-prefetch-take (list :r40-terrain mesh key))
                                      (r40-terrain-payload mesh tile lod)))
                  (gethash key table) cached))
          (setf (r40-terrain-resident-age cached) now)
          (let ((batch (r40-terrain-resident-batch cached)))
            (incf triangles (mesh-triangle-count (batch-mesh batch)))
            (push batch out))))
      ;; The active selection is never evicted. Retain previous neighbors only
      ;; within the per-profile memory bound, oldest-first across teleport.
      (let ((limit (max capacity (length out))))
        (when (> (hash-table-count table) limit)
          (loop for entry in (sort (loop for key being the hash-keys of table using (hash-value value)
                                         when (< (r40-terrain-resident-age value) now)
                                           collect (cons key (r40-terrain-resident-age value))) #'< :key #'cdr)
                while (> (hash-table-count table) limit) do (remhash (car entry) table))))
      (when *r32-prefetch-enabled*
        (let ((anchor (list profile (floor (v3-x pos) 24f0) (floor (v3-z pos) 24f0))))
          (unless (equal anchor (gethash mesh *r40-terrain-prefetch-anchor*))
            (setf (gethash mesh *r40-terrain-prefetch-anchor*) anchor)
            (loop for candidate in (r40-terrain-candidates terrain pos (+ radius 60f0))
                  for tile = (cdr candidate) for tile-key = (r40-terrain-key tile 4)
                  with offered = 0
                  when (and (> (car candidate) radius) (not (gethash tile-key table))) do
                    (when (r32-prefetch-offer (list :r40-terrain mesh tile-key)
                              (let ((immutable tile)) (lambda () (r40-terrain-payload mesh immutable 4))))
                      (incf offered))
                  when (= offered 2) do (return)))))
      (setf *r40-terrain-stream-stats* (list :tiles (length out) :fine fine :triangles triangles
                                          :misses misses :resident (hash-table-count table)))
      (nreverse out))))

(defun r40-terrain-contacts (g pos)
  "Protect actual actor/building contact zones, not decorative vegetation."
  (loop for e in (or (and (boundp '*r15-view-entities*) *r15-view-entities*) (world-entity-list (game-world g)))
        when (and (or (entity-prop e :npc) (military-soldier-p e)
                      (registry-foe (game-registry g) (entity-kind e))
                      (member (entity-kind e) '(:border-camp :frontier-house :frontier-stall :village-hall :village-gate :witness)))
                  (< (xz-distance (entity-pos e) pos) (min 140f0 (gameplay-draw-distance g e))))
          collect (entity-pos e)))

(defun r40-game-terrain-batches (g &optional (pos (player-pos (game-player g))) (profile (settings-graphics (game-settings g))))
  (r40-visible-terrain (game-terrain g) pos profile (r40-terrain-contacts g pos)))

(defun r40-terrain-batch-p (b)
  (let ((key (batch-key b)))
    (and (consp key) (eq (first key) :terrain-tile) (= (length key) 7))))

;;; R42 canonical campaign geography. The atlas is a finite continental map;
;;; exploration occurs in authored regional districts, never a 480 km dense
;;; heightfield. The original 3.6km valley is the complete central district.
(defparameter +campaign-atlas-extent-km+ 480)
(defparameter +campaign-atlas-regions+
  ;; id / title / geographic km east,north / source climate / relief / landmarks
  '((:quoted-valley "The Quoted Valley" 0 0 :hollow :valley
     ((:lantern-court "Lantern Court" 0 8 :gate)
      (:bell-court "Bell Court" 23 43 :shrine)))
    (:moonpetal-marches "Moonpetal Marches" -88 82 :moonpetal-orchard :orchard
     ((:blossom-gate "Blossom Gate" 0 0 :gate) (:paper-bridge "Paper Bridge" -340 -220 :pier)
      (:petal-archive "Petal Archive" 420 280 :shrine)))
    (:amber-steppe "Amber Steppe" 104 70 :amber-steppe :dunes
     ((:brass-gate "Brass Gate" 0 0 :gate) (:sun-road-market "Sun Road Market" 380 -180 :market)
      (:copper-obelisk "Copper Obelisk" -470 230 :tower)))
    (:whitepine-crown "Whitepine Crown" -46 184 :whitepine-tundra :peaks
     ((:snow-gate "Snow Gate" 0 0 :gate) (:frost-watch "Frost Watch" 280 -420 :tower)
      (:hearth-of-stars "Hearth of Stars" -520 180 :shrine)))
    (:lotus-fen "Lotus Fen" -110 -66 :lotus-fen :fen
     ((:reed-gate "Reed Gate" 0 0 :gate) (:lotus-boardwalk "Lotus Boardwalk" 370 -280 :pier)
      (:memory-pool "Memory Pool" -430 310 :shrine)))
    (:golden-basin "Golden Basin" 48 -86 :golden-basin :basin
     ((:grain-gate "Grain Gate" 0 0 :gate) (:golden-market "Golden Market" 480 150 :market)
      (:first-loaf "First Loaf Shrine" -330 -380 :shrine)))
    (:ironwood-reach "Ironwood Reach" 176 -28 :ironwood-crags :crags
     ((:forge-gate "Forge Gate" 0 0 :gate) (:iron-watch "Iron Watch" 330 370 :tower)
      (:old-smeltery "Old Smeltery" -380 -250 :ruin)))
    (:jade-coast "Jade Coast" 132 -180 :jade-coast :coast
     ((:harbor-gate "Harbor Gate" 0 0 :gate) (:jade-quay "Jade Quay" 390 260 :pier)
      (:sea-lantern "Sea Lantern" -360 -290 :tower)))
    (:sable-reach "Sable Reach" -194 -144 :sable-reach :sands
     ((:shadow-gate "Shadow Gate" 0 0 :gate) (:black-stone-market "Black Stone Market" -420 210 :market)
      (:silent-ruin "Silent Ruin" 350 -390 :ruin)))
    (:crownlands "Crownlands" 204 174 :crownlands :woodland
     ((:crown-gate "Crown Gate" 0 0 :gate) (:high-council "High Council Hall" 430 -240 :market)
      (:moonwatch "Moonwatch" -360 330 :tower)))))

(defparameter +campaign-atlas-roads+
  '((:quoted-valley :moonpetal-marches "Blossom Road")
    (:quoted-valley :amber-steppe "Brass Road")
    (:quoted-valley :lotus-fen "Reed Road")
    (:quoted-valley :golden-basin "Grain Road")
    (:moonpetal-marches :whitepine-crown "Pine Pass")
    (:moonpetal-marches :lotus-fen "West Road")
    (:whitepine-crown :crownlands "Crown High Road")
    (:amber-steppe :crownlands "North Brass Road")
    (:amber-steppe :ironwood-reach "Forge Road")
    (:ironwood-reach :golden-basin "Iron Grain Road")
    (:ironwood-reach :jade-coast "Harbor Road")
    (:golden-basin :jade-coast "Southern Road")
    (:lotus-fen :sable-reach "Marsh Road")
    (:golden-basin :sable-reach "Old Salt Road")))

(defun campaign-atlas-region (id) (assoc id +campaign-atlas-regions+))
(defun campaign-atlas-region-id (world)
  (let ((id (world-flag world :campaign-atlas-region :quoted-valley)))
    (if (campaign-atlas-region id) id :quoted-valley)))
(defun campaign-atlas-remote-p (world) (not (eq (campaign-atlas-region-id world) :quoted-valley)))
(defun campaign-atlas-title (id) (second (campaign-atlas-region id)))
(defun campaign-atlas-landmark (region landmark)
  (assoc landmark (seventh (campaign-atlas-region region))))
(defun campaign-atlas-known-p (world id)
  (or (eq id :quoted-valley) (eq id (campaign-atlas-region-id world))
      (world-flag world (list :campaign-atlas-visited id))))
(defun campaign-atlas-road (a b)
  (find-if (lambda (r) (or (and (eq a (first r)) (eq b (second r)))
                           (and (eq b (first r)) (eq a (second r))))) +campaign-atlas-roads+))
(defun campaign-atlas-distance (a b)
  (let ((aa (campaign-atlas-region a)) (bb (campaign-atlas-region b)))
    (sqrt (+ (expt (- (third aa) (third bb)) 2) (expt (- (fourth aa) (fourth bb)) 2)))))
(defun campaign-atlas-route (world target)
  "Direct road to an undiscovered district; discovered districts may be
   revisited along shortest known roads. No teleport across unknown territory."
  (let* ((origin (campaign-atlas-region-id world))
         (frontier (list (list 0f0 origin (list origin)))) (settled nil))
    (unless (and (campaign-atlas-region target) (not (eq origin target)))
      (return-from campaign-atlas-route nil))
    (loop while frontier do
      (destructuring-bind (distance node path) (pop frontier)
        (unless (member node settled)
          (push node settled)
          (when (eq node target) (return-from campaign-atlas-route (list distance (nreverse path))))
          (dolist (road +campaign-atlas-roads+)
            (let ((next (cond ((eq node (first road)) (second road))
                              ((eq node (second road)) (first road)))))
              (when (and next (not (member next settled))
                         (or (campaign-atlas-known-p world next) (and (eq node origin) (eq next target))))
                (push (list (+ distance (campaign-atlas-distance node next)) next (cons next path)) frontier))))
          (setf frontier (stable-sort frontier #'< :key #'first)))))
    nil))

(defun campaign-atlas-local-roads (region)
  (let ((landmarks (seventh region)))
    (loop for landmark in (rest landmarks)
          for x = (float (third landmark) 1f0) for z = (float (fourth landmark) 1f0)
          for bend = (list (* .52f0 x) (+ (* .38f0 z) (if (plusp x) 45f0 -45f0)))
          append (list (list '(0f0 0f0) bend) (list bend (list x z))))))
(defun campaign-atlas-road-distance (roads x z)
  (loop for (a b) in roads minimize (opening-segment-distance x z a b)))
(defun campaign-atlas-height-fn (region)
  (let ((style (sixth region)) (roads (campaign-atlas-local-roads region)) (sites (seventh region))
        (phase (* .013f0 (+ (third region) (* 2 (fourth region))))))
    (lambda (x z)
      (let* ((u (+ (* x .005f0) phase)) (v (+ (* z .006f0) (* phase .6f0)))
             (wave (+ (* .55f0 (sin u)) (* .32f0 (cos v)) (* .13f0 (sin (+ u v)))))
             (base
               (case style
                 (:orchard (+ 4.2f0 (* 3.2f0 wave)))
                 (:dunes (+ 3.2f0 (* 3.5f0 (sin (+ (* x .009f0) (* z .003f0) phase))) (* 1.5f0 wave)))
                 (:peaks (+ 5f0 (* 9f0 (abs wave)) (* 12f0 (smoothstep 230f0 1500f0 (abs x)))))
                 (:fen (+ 1.2f0 (* 2.7f0 wave)))
                 (:basin (+ 2.8f0 (* 2.2f0 wave) (* 4f0 (smoothstep 400f0 1600f0 (abs z)))))
                 (:crags (+ 5.4f0 (* 8f0 (abs wave)) (* 9f0 (smoothstep 300f0 1600f0 (abs z)))))
                 (:coast (+ 3.1f0 (* 2.8f0 wave) (* -9f0 (smoothstep 350f0 1600f0 x))))
                 (:sands (+ 3f0 (* 4f0 wave) (* 2.7f0 (sin (+ u (* 1.7f0 v))))))
                 (otherwise (+ 4f0 (* 4.5f0 wave)))))
             (road (campaign-atlas-road-distance roads x z))
             (graded (if (< road 15f0) (lerpf 3.0f0 base (smoothstep 3f0 15f0 road)) base)))
        (dolist (landmark sites)
          (let* ((dx (- x (third landmark))) (dz (- z (fourth landmark)))
                 (r (sqrt (+ (* dx dx) (* dz dz)))))
            (when (< r 25f0) (setf graded (lerpf 3f0 graded (smoothstep 12f0 25f0 r))))))
        (float graded 1f0)))))

(defun campaign-atlas-build-terrain (registry region)
  (let* ((size 3600f0) (cells 360)
         (source (find (fifth region) (registry-regions registry) :key #'region-id))
         (climate (if source (region-with source :id (first region) :title (second region)
                                          :x 0f0 :z 0f0 :radius 2600f0)
                      (make-region :id (first region) :title (second region) :radius 2600f0)))
         (fn (campaign-atlas-height-fn region))
         (mesh (mesh-data-with (world-grid-mesh fn size cells
                                      (lambda (x z) (declare (ignore x z))
                                        (values (float (first (region-ground climate)) 1f0)
                                                (float (second (region-ground climate)) 1f0))))
                                :key (list :campaign-atlas-land (first region))))
         (height (mesh-height-sampler mesh size cells)))
    (make-terrain :size size :height-fn height :visual-height-fn height :regions (list climate)
                  :mesh mesh :render-tiles (r32-terrain-grid-layout mesh cells))))

(defun campaign-atlas-road-batches (terrain region surfaces)
  (loop for (a b) in (campaign-atlas-local-roads region) for i from 0 append
    (let* ((dx (- (first b) (first a))) (dz (- (second b) (second a)))
           (len (sqrt (+ (* dx dx) (* dz dz)))) (nx (/ dz len)) (nz (/ (- dx) len))
           (n (max 1 (ceiling len 24f0))))
      (loop for j below n for t0 = (/ j (float n 1f0)) for t1 = (/ (1+ j) (float n 1f0))
            for x = (+ (first a) (* dx t0)) for z = (+ (second a) (* dz t0))
            for key = (list :campaign-road (first region) i j)
            for mesh = (parametric-mesh key
                         (lambda (u v)
                           (let* ((t2 (lerpf t0 t1 v)) (side (* 3.2f0 (- (* 2f0 u) 1f0)))
                                  (wx (+ (first a) (* dx t2) (* nx side)))
                                  (wz (+ (second a) (* dz t2) (* nz side))))
                             (values (- wx x) (+ .075f0 (terrain-height terrain wx wz)) (- wz z))))
                         3 16)
            collect (batch-of key mesh :toon
                            (list (make-draw-inst :matrix (mat4-translation (v3 x 0f0 z))
                                                 :color (rgb .79f0 .62f0 .38f0) :params (v4 0 1 0 0)))
                            :surface (pmap-get surfaces :stone-road))))))

(defun campaign-atlas-landmark-models (terrain region meshes surfaces)
  (let ((parts nil) (colliders nil))
    (dolist (site (seventh region))
      (destructuring-bind (id title x z type) site
        (declare (ignore id title))
        (let* ((h (terrain-height terrain x z))
               (tone (case (sixth region) (:dunes (rgb .72 .48 .28)) (:peaks (rgb .62 .75 .84))
                                        (:coast (rgb .32 .71 .61)) (otherwise (rgb .65 .57 .47)))))
          (labels ((part (mesh ox oy oz sx sy sz color surface)
                     (push (make-model-part :mesh mesh :surface surface
                                            :inst (make-draw-inst
                                              :matrix (mat4-mul (mat4-translation (v3 (+ x ox) (+ h oy) (+ z oz)))
                                                                (mat4-scaling (v3 sx sy sz)))
                                              :color color :params (v4 0 1 0 0))) parts))
                   (pillar (ox oz height)
                     (part :cylinder ox 0 oz .65f0 height .65f0 tone :stone)
                     (part :cylinder ox height oz .88f0 .3f0 .88f0 (rgb .83 .66 .32) :bronze)
                     (push (list (+ x ox) (+ z oz) .75f0) colliders)))
            (part :disc 0 .035f0 0 7.0f0 1f0 7.0f0 (rgb .68 .59 .49) :stone)
            (case type
              (:gate
               (pillar -3f0 0f0 4.9f0) (pillar 3f0 0f0 4.9f0)
               (part :box 0f0 5f0 0f0 4.6f0 .36f0 .8f0 tone :timber)
               (part :box 0f0 5.7f0 0f0 4f0 .22f0 .9f0 (rgb .78 .37 .23) :timber))
              (:tower
               (pillar 0f0 0f0 9f0)
               (part :cylinder 0f0 9f0 0f0 2.8f0 2f0 2.8f0 tone :stone)
               (part :cone 0f0 11f0 0f0 3.7f0 3.2f0 3.7f0 (rgb .3 .19 .28) :stone))
              (:shrine
               (loop for a from 0 below 8 for angle = (* +tau+ (/ a 8f0))
                     do (pillar (* 4.7f0 (sin angle)) (* 4.7f0 (cos angle)) 2.7f0))
               (part :cylinder 0 0 0 1.6f0 1.1f0 1.6f0 tone :stone)
               (part :sphere 0 2.2f0 0 .85f0 .85f0 .85f0 (rgb .93 .75 .41) :gold))
              (:market
               (dolist (ox '(-4f0 4f0)) (dolist (oz '(-3f0 3f0)) (pillar ox oz 3.1f0)))
               (part :box 0 3.4f0 0 5.4f0 .35f0 4.2f0 (rgb .54 .26 .19) :timber)
               (part :box 0 .7f0 3f0 3.4f0 .55f0 .8f0 tone :timber))
              (:pier
               (dolist (ox '(-4f0 4f0)) (pillar ox -3f0 2.2f0))
               (part :box 0 .15f0 0 4.3f0 .12f0 5f0 tone :timber))
              (:ruin
               (loop for i below 5 do (pillar (- (* i 2.2f0) 4.4f0) 3f0 (+ .8f0 (* .75f0 (mod i 3)))))
               (part :box 0 .65f0 0 1.8f0 .55f0 1.3f0 tone :stone)))
            ))))
    (values (model-parts->batches (list :campaign-landmarks (first region)) meshes (nreverse parts) :outline 1.8f0 :surfaces surfaces)
            colliders)))

(defun campaign-atlas-build-scenery (registry terrain region)
  (let* ((meshes (registry-catalogue registry)) (surfaces (registry-surface-table registry))
         (roads (campaign-atlas-local-roads region)) (style (sixth region))
         (salt (+ 9001 (* 129 (position region +campaign-atlas-regions+ :test #'equal))))
         (kinds (case style
                  (:peaks '((:snow-pine 450) (:ice-rock 180) (:frost-grass 550)))
                  ((:dunes :sands) '((:cactus 300) (:sandstone 220) (:dry-grass 700)))
                  (:fen '((:willow 260) (:reed 500) (:fen-grass 850) (:rock 150)))
                  (:coast '((:round 300) (:rock 240) (:reed 400)))
                  (:crags '((:pine 450) (:rock 350) (:dry-grass 500)))
                  (otherwise '((:round 420) (:pine 220) (:rock 160) (:grass 950) (:mushroom 220)))))
         (plants nil) (circles nil))
    (loop for (kind count) in kinds for k from 0 do
      (destructuring-bind (name maker margin low high radius) (plant-kind kind)
        (declare (ignore name margin))
        (let ((positions nil))
          (dotimes (i count)
            (let* ((id (+ salt (* 772 k) i))
                   (x (- (* 3400f0 (roll-of id 1)) 1700f0))
                   (z (- (* 3400f0 (roll-of id 2)) 1700f0))
                   (h (terrain-height terrain x z)))
              (when (and (< (+ (* x x) (* z z)) (* 1700f0 1700f0))
                         (<= low h high)
                         (> (campaign-atlas-road-distance roads x z) 7f0)
                         (notany (lambda (s) (< (+ (expt (- x (third s)) 2) (expt (- z (fourth s)) 2)) 144f0))
                                 (seventh region)))
                (push (list x z h) positions)
                (when (plusp radius) (push (list x z radius) circles)))))
          (setf plants (nconc plants (funcall maker (nreverse positions) (+ salt k)))))))
    (multiple-value-bind (landmarks colliders) (campaign-atlas-landmark-models terrain region meshes surfaces)
      (chunk-scenery
        (make-scenery :natural-colliders circles :colliders (append circles colliders)
                      :batches (append (mapcar (lambda (b) (batch-with b :key (list :vegetation :campaign-atlas (batch-key b))))
                                               (group-pieces plants meshes surfaces))
                                       (campaign-atlas-road-batches terrain region surfaces) landmarks))
        (registry-meshes registry)))))

(defvar *campaign-atlas-home-template* nil)
(defvar *campaign-atlas-remote-template* nil)
(defun campaign-atlas-install-map (g id)
  "Keep only home and one remote district's geometry resident. Game snapshots
   contain local entities, never terrain arrays; each remote map is rebuilt
   deterministically from its authored region ID."
  (let ((region (campaign-atlas-region id)))
    (unless region (return-from campaign-atlas-install-map g))
    (when (not (campaign-atlas-remote-p (game-world g)))
      (setf *campaign-atlas-home-template*
            (list (game-terrain g) (game-scenery g) (game-colliders g) (game-chart g))))
    (if (eq id :quoted-valley)
        (if *campaign-atlas-home-template*
            (destructuring-bind (terrain scenery colliders chart) *campaign-atlas-home-template*
              (game-with g :terrain terrain :scenery scenery :colliders colliders :chart chart))
            g)
        (let* ((cached (and *campaign-atlas-remote-template*
                            (eq id (first *campaign-atlas-remote-template*))
                            (eq (game-registry g) (second *campaign-atlas-remote-template*))))
               (template
                 (if cached (cddr *campaign-atlas-remote-template*)
                     (let* ((terrain (campaign-atlas-build-terrain (game-registry g) region))
                            (scenery (campaign-atlas-build-scenery (game-registry g) terrain region))
                            (result (list terrain scenery (pack-circles (scenery-colliders scenery)) (build-chart terrain))))
                       (setf *campaign-atlas-remote-template* (list* id (game-registry g) result))
                       result))))
          (destructuring-bind (terrain scenery colliders chart) template
            (game-with g :terrain terrain :scenery scenery :colliders colliders :chart chart))))))

(defparameter +campaign-atlas-local-flags+
  '(:fog :fog-cell :region :body-index :body-installed :weaves :ground-doses :air-cells :air-vortex
    :air-vortex-ready :weave-id :frontier-active :room-level :room-building :open-building-doors
    :living-world :founding-world :pilgrimage-demo :demo-campaign :witness-demo))
(defun campaign-atlas-snapshot-region (g)
  (let ((w (game-world g)))
    (list :entities (mapcar #'encode-entity (world-entity-list w)) :zones (world-zones w)
          :flags (loop for key in +campaign-atlas-local-flags+ collect (cons key (world-flag w key)))
          :last-position (player-pos (game-player g)))))
(defparameter +campaign-atlas-local-npcs+
  '((:moonpetal-marches ("Hana" "Petal archivist" "The petals above the archive still remember their original color.")
                         ("Ren" "Orchard keeper" "Follow the road north. The orchard changes after every rain.")
                         ("Yori" "Road keeper" "From this district the Crown Road and Amber Road connect the old provinces."))
    (:amber-steppe ("Koh" "Stone reader" "The Copper Obelisk casts a strange shadow at noon.")
                   ("Aya" "Well keeper" "Carry water if you leave the road.")
                   ("Miki" "Salt trader" "Caravans used to meet beneath the copper stones."))
    (:whitepine-crown ("Fuyu" "Watch keeper" "The Frost Watch has stood empty since the colors faded.")
                      ("Naoki" "Woodwright" "The white pines shelter travelers when the mountain winds rise.")
                      ("Yui" "Caravan keeper" "Keep to the road between the passes."))
    (:lotus-fen ("Nami" "Pool keeper" "The Memory Pool is beyond the boardwalk, where the reeds grow tall.")
                ("Sui" "Reed gatherer" "The water tells a different story every dusk.")
                ("Kai" "Ferryman" "Travel by dry roads when the fen floods."))
    (:golden-basin ("Aki" "Farm keeper" "The basin's harvest once fed the northern towns.")
                   ("Mao" "Mill keeper" "Follow the road to the old fields.")
                   ("Haru" "Herbalist" "The yellow blossoms hold their color longest."))
    (:ironwood-reach ("Sota" "Foundry keeper" "The Old Smeltery was abandoned after the first smoke storm.")
                     ("Hina" "Blacksmith" "Ironwood roots grow deep beneath the crags.")
                     ("Kiyo" "Waykeeper" "The Harbor Road leads toward Jade Coast."))
    (:jade-coast ("Umi" "Harbor keeper" "The green tide runs beyond the dunes.")
                 ("Mina" "Shell gatherer" "The shore remembers every traveler.")
                 ("Tomo" "Road merchant" "The southern commons are open to all."))
    (:sable-reach ("Kuro" "Night watch" "There are old stories beneath these dark hills.")
                  ("Shin" "Mason" "Stone and memory survive the harshest weather.")
                  ("Nao" "Trail keeper" "The salt road joins the basin."))
    (:crownlands ("Rei" "Courtyard keeper" "These gates belonged to every province.")
                 ("Sora" "Scribe" "The old council left empty pages for future witnesses.")
                 ("Rin" "Waykeeper" "The roads of the continent gather here."))))
(defun campaign-atlas-npc-id (region index)
  (intern (format nil "ATLAS-~A-~D" region index) :keyword))
(defun campaign-atlas-npc-info (world id)
  (let* ((region (campaign-atlas-region-id world))
         (records (cdr (assoc region +campaign-atlas-local-npcs+))))
    (loop for info in records for index from 0
          when (eq id (campaign-atlas-npc-id region index)) return info)))
(defun campaign-atlas-npc (world id position)
  (let ((info (campaign-atlas-npc-info world id)))
    (when info
      (make-npc :id id :kind :frontier-folk :name (first info) :pos position
                :dialogue (lambda (w solved)
                            (declare (ignore w solved))
                            (values (list (list (first info) (third info))) nil nil))))))
(defun campaign-atlas-plant-residents (g world region)
  (loop for info in (cdr (assoc region +campaign-atlas-local-npcs+))
        for index from 0 for x in '(-6f0 6f0 0f0) for z in '(5f0 5f0 -6f0)
        do (setf world (world-add world :frontier-folk
                                   (v3 x (terrain-height (game-terrain g) x z) z)
                                   :npc (campaign-atlas-npc-id region index)
                                   :name (first info) :yaw (atan (- x) (- 8f0 z))
                                   :theme :petalbrook)))
  world)
(defun campaign-atlas-restore-region (g id snapshots)
  (let* ((w (game-world g)) (saved (cdr (assoc id snapshots)))
         (base (world-with w :entities (pmap-empty) :zones nil :vfx nil :events nil :echoes nil :notes nil)))
    (dolist (key +campaign-atlas-local-flags+)
      (setf base (world-set-flag base key (or (cdr (assoc key (getf saved :flags))) (case key (:fog 0) (:weave-id 0))))))
    (when saved
      (setf base (world-with base :zones (getf saved :zones)))
      (dolist (data (getf saved :entities))
        (let ((entity (decode-entity data))) (setf base (world-put base entity)))))
    (unless (or saved (eq id :quoted-valley))
      ;; Local guardians are real stock foes, not visual-only decoration; the
      ;; regional map has its own persistent combat and discovery state.
      (setf base (campaign-atlas-plant-residents g base id))
      (loop for landmark in (rest (seventh (campaign-atlas-region id))) for i from 0
            for kind = (nth (mod i 2) (adventure-region-foes id))
            do (let ((x (+ 12f0 (third landmark))) (z (+ 10f0 (fourth landmark))))
                 (setf base (apply-effects (game-registry g) base
                                           (list (foe-spawn-effect (game-registry g) kind x z (world-clock w))))))))
    (setf base (world-set-flag (world-set-flag (world-set-flag base :campaign-atlas-region id)
                                              :campaign-atlas-snapshots snapshots)
                                (list :campaign-atlas-visited id) t))
    (when saved (setf base (repair-lantern-pigment base)))
    (let* ((position (or (getf saved :last-position) (v3 0f0 0f0 8f0)))
           (x (v3-x position)) (z (v3-z position)) (ground (terrain-height (game-terrain g) x z)))
      (game-with g :world (reveal-around (physics-clear-player base) x z) :player (make-player :pos (v3 x ground z) :yaw 2.44f0)
                   :rig (rig-with (start-rig) :focus (v3 x (+ ground 1.5f0) z))
                   :mode :explore :scene nil :queue nil :snapshot nil :casts nil :menu 0))))

(defun campaign-atlas-travel (g id)
  (let* ((w (game-world g)) (route (campaign-atlas-route w id)))
    (cond ((or (dungeon-active-p w) (side-trip-p g) (active-arena w) (game-casts g)) (game-say g "Regional travel is unavailable during an encounter." 3f0))
          ((null route) (game-say g "No known road connects to that district." 3f0))
          (t (let* ((snapshots (acons (campaign-atlas-region-id w) (campaign-atlas-snapshot-region g)
                                     (remove (campaign-atlas-region-id w) (world-flag w :campaign-atlas-snapshots) :key #'car)))
                    (g (campaign-atlas-install-map g id))
                    (g (campaign-atlas-restore-region g id snapshots))
                    (w (game-world g))
                    (w (world-with w :clock (+ (world-clock w) (* 2f0 (first route))))))
               (game-request (presentation-say (game-with g :world w) :arrival (campaign-atlas-title id)
                                       (message-format "Arrived at ~A after ~D km of road travel." (campaign-atlas-title id) (round (first route))) 5f0)
                             '(:save :auto)))))))

(defun campaign-atlas-near-landmark (g)
  (when (and (campaign-atlas-remote-p (game-world g)) (not (dungeon-active-p (game-world g))))
    (find-if (lambda (site) (< (xz-distance (player-pos (game-player g))
                                            (v3 (third site) 0 (fourth site))) 8f0))
             (seventh (campaign-atlas-region (campaign-atlas-region-id (game-world g)))))))
(defun campaign-atlas-discover-landmark (g site)
  (let* ((w (game-world g)) (key (list :campaign-atlas-landmark (campaign-atlas-region-id w) (first site))))
    (if (world-flag w key) (game-say g (second site) 3f0)
        (game-request (game-say (game-with g :world (world-set-flag (world-hero-update w (lambda (h) (hero-with h :praise (1+ (hero-praise h))))) key t))
                  (message-format "Discovered ~A. +1 praise." (second site)) 4f0) '(:save :auto)))))

(defun campaign-atlas-open (g)
  (push-screen (open-screen g :pause) :campaign-atlas))
(defun campaign-atlas-rows (g)
  (let ((w (game-world g)))
    (append (loop for region in +campaign-atlas-regions+ for id = (first region)
                  for route = (campaign-atlas-route w id)
                  collect (make-menu-row :label (if (if (eq id :quoted-valley) (opening-recovered-p w)
                                           (world-flag w (list :regional-recovery id :restored)))
                                       (message-format "~A [Restored]" (second region)) (second region))
                            :value (cond ((eq id (campaign-atlas-region-id w)) "Here")
                                         (route (format nil "~D km" (round (first route)))) (t "Uncharted"))
                            :enabled (and route t)
                            :hint (message-format "Danger ~D/5: ~A. ~D km E / ~D km N. ~A"
                                          (adventure-region-tier id) (adventure-region-label id) (third region) (fourth region)
                                          (if route (message-format "~A; +~D world-clock seconds. Local district loads on arrival."
                                                            (or (third (campaign-atlas-road (campaign-atlas-region-id w) id)) "Known connected roads")
                                                            (round (* 2f0 (first route))))
                                                    "Find a connecting road first."))
                            :action (let ((target id)) (lambda (game) (campaign-atlas-travel game target)))))
            (remove nil (list (exploration-camp-row g) (make-menu-row :label "Local Map" :action (lambda (game) (game-with game :mode :journal :tab +map-tab+ :menu 0)))
                  (back-row))))))

(defun campaign-atlas-step (g input dt)
  (if (frozen-p g) (freeze-step g input dt)
      (let* ((g (advance-clock g dt))
             (g (game-with g :world (air-step (game-registry g) (game-world g) (player-pos (game-player g)) dt (game-terrain g) (ruin-colliders g))))
             (before (game-player g))
             (g (move-player g input dt))
             (g (body-player-contact g before))
             (g (land-blows g dt))
             (g (run-foes (body-live-step g dt) dt))
             (g (react-to-events (regen-ink g dt)))
             (g (if (and (not (dungeon-active-p (game-world g))) (eco-habitats (game-world g)))
                    (game-with g :world (eco-motion (game-world g) (player-pos (game-player g))
                                                    (world-clock (game-world g)) dt (game-terrain g) (ruin-colliders g)))
                    g))
             (pos (player-pos (game-player g)))
             (g (game-with g :world (reveal-around (game-world g) (v3-x pos) (v3-z pos)))))
        (cond ((<= (hero-hp (game-hero g)) 0) (begin-defeat g))
              ((and (input-pressed-p input :confirm) (dungeon-interaction g)) (dungeon-interact g))
              ((and (input-pressed-p input :confirm) (exploration-prompt g)) (exploration-interact g))
              ((and (input-pressed-p input :confirm) (nearby-npc g)) (begin-talk g (nearby-npc g)))
              ((and (input-pressed-p input :confirm) (campaign-atlas-near-landmark g))
               (campaign-atlas-discover-landmark g (campaign-atlas-near-landmark g)))
              ((and (input-pressed-p input :confirm) (adventure-prompt g)) (adventure-interact g))
              ((and (or (input-pressed-p input :letter-y) (input-pressed-p input :confirm))
                    (gear-near-node g)) (gear-harvest g))
              ((input-pressed-p input :letter-m)
               (if (dungeon-active-p (game-world g))
                   (game-say g "Return through the entrance before continental travel." 3f0)
                   (campaign-atlas-open g)))
              ((input-pressed-p input :escape) (open-screen g :pause))
              ((input-pressed-p input :journal) (open-objectives g))
              ((input-pressed-p input :letter-i) (open-gear g))
              ((input-pressed-p input :letter-k) (open-grimoire g))
              ((input-pressed-p input :mandala) (game-with g :mode :draw))
              ((input-pressed-p input :backspace) (if (game-snapshot g) (rewind g) g))
              ((input-pressed-p input :letter-q) (eat-rice g))
              ((input-pressed-p input :letter-z) (drink-ink g))
              ((pressed-book-key input) (open-book-spell g (pressed-book-key input)))
              ((book-digit input) (quick-cast g (book-digit input)))
              ((input-pressed-p input :letter-g) (travel-shortcut g :tidewalk))
              ((input-pressed-p input :letter-r) (travel-shortcut g :windstep))
              ((input-pressed-p input :hint) (cho-hint g))
              ((input-pressed-p input :letter-t) (if (dungeon-active-p (game-world g)) (cho-hint g) (travel-shortcut g :seekpath)))
              ((input-pressed-p input :letter-p) (enter-photo g))
              (t g)))))
