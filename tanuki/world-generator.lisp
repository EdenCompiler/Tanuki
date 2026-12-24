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
  (push-screen g :world-generator :seed-text (world-seed-text (world-seed-random)) :seed-edit nil))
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
