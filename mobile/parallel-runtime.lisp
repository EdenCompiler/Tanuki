;;;; R17 experimental execution pipeline.
;;;; The authoritative simulation produces values; the scene worker builds
;;;; immutable frame descriptions. EGL and every GL object stay on the UI
;;;; owner thread. Queue capacity is one, preventing a backlog of old frames.
;;;; No changes to the portable game loop until host and device validation.
(in-package :tanuki)

#+ecl
(defstruct r17-mailbox
  (lock (mp:make-lock :name "Leaf stage mailbox"))
  (changed (mp:make-condition-variable))
  item (full nil) (closed nil))

#+ecl
(defun r17-mailbox-send (box item &key replace)
  "Publish to a bounded mailbox. REPLACE is for visual snapshots only."
  (mp:with-lock ((r17-mailbox-lock box))
    (loop while (and (r17-mailbox-full box) (not replace) (not (r17-mailbox-closed box)))
          do (mp:condition-variable-wait (r17-mailbox-changed box) (r17-mailbox-lock box)))
    (unless (r17-mailbox-closed box)
      (setf (r17-mailbox-item box) item (r17-mailbox-full box) t)
      (mp:condition-variable-broadcast (r17-mailbox-changed box))
      t)))

#+ecl
(defun r17-mailbox-try-send (box item)
  "Never block the Android looper. The caller retains input if full."
  (mp:with-lock ((r17-mailbox-lock box))
    (unless (or (r17-mailbox-closed box) (r17-mailbox-full box))
      (setf (r17-mailbox-item box) item (r17-mailbox-full box) t)
      (mp:condition-variable-broadcast (r17-mailbox-changed box))
      t)))

#+ecl
(defun r17-mailbox-receive (box &key poll)
  "Return a value and present-p. Never retain a consumed snapshot."
  (mp:with-lock ((r17-mailbox-lock box))
    (unless poll
      (loop until (or (r17-mailbox-full box) (r17-mailbox-closed box))
            do (mp:condition-variable-wait (r17-mailbox-changed box) (r17-mailbox-lock box))))
    (when (r17-mailbox-full box)
      (let ((item (r17-mailbox-item box)))
        (setf (r17-mailbox-item box) nil (r17-mailbox-full box) nil)
        (mp:condition-variable-broadcast (r17-mailbox-changed box))
        (values item t)))))

#+ecl
(defun r17-mailbox-close (box)
  (mp:with-lock ((r17-mailbox-lock box))
    (setf (r17-mailbox-closed box) t)
    (mp:condition-variable-broadcast (r17-mailbox-changed box))))

#+ecl
(defstruct r17-pipeline
  (commands (make-r17-mailbox))
  (snapshots (make-r17-mailbox))
  (frames (make-r17-mailbox))
  (error-lock (mp:make-lock :name "Leaf stage errors"))
  error sim-worker view-worker latest-state (latest-sequence -1) (stage :idle) player-lane)

#+ecl
(defun r17-private-caches (fn)
  "The immutable game values cross lanes. Mutable query caches do not.
   Each worker receives fresh cache tables; existing road geometry, compiled
   registries, meshes and world data are shared read-only."
  (let* ((weak '(leaf::*circle-spatial-cache*
                 *r16-snapshot-index* *r16-snapshot-kinds* *r16-combat-cache* *r16-foe-kinds*
                 *r14-road-data* *support-position-cache* *civic-collision-cache* *scar-index-cache* *civic-vegetation-cache*
                 *ruin-gate-collider-cache* *room-interior-collider-cache* *built-road-batch-cache*
                 *railway-cache* *scenery-partition-cache* *lite-batch-cache* *terrain-lite-cache*
                 *opening-recovery-collision-cache* *regional-recovery-collider-cache* *dungeon-gate-cache*
                 *phone-render-meshes* *phone-render-batches* *static-entity-parts* *support-mesh-bounds*))
         (strong '(*r15-sim-costs* *r14-view-costs* *r14-entity-parts-cache* *r14-entity-batch-cache* *r24-static-prop-cache* *r24-opaque-prop-batches*
                   *r16-serpent-poses* *architect-house-cache* *room-visual-cache*
                   *culture-house-cache* *civic-road-blueprints* *pt-br-dynamic-cache*
                   *generated-resident-profiles*))
         (vars (append weak strong '(*r15-view-neighborhood* *r15-view-entities* *r14-resting-hero*
                                     *r13-map-anchor* *r13-map-key* *r13-map-layer*
                                     *r16-map-overlay-key* *r16-map-overlay* *r12-hud-key* *r12-hud-value*
                                     *r12-hud-time* *r16-serpent-hits* *r16-serpent-misses*
                                     *r19-resource-cache* *r19-witness-cache*
                                     leaf-mobile::*phone-step-ms* leaf-mobile::*phone-view-ms*)))
         (vals (append (mapcar (lambda (s) (make-hash-table :test (hash-table-test (symbol-value s)))) weak)
                       (mapcar (lambda (s) (make-hash-table :test (hash-table-test (symbol-value s)))) strong)
                       (list nil nil nil nil nil nil nil nil nil nil -1f0 0 0 nil nil 0f0 0f0))))
    (progv vars vals (funcall fn))))

#+ecl
(defun r22-trim-lane-caches ()
  "Bound worker-local strong caches explicitly. Weak-key probing and collector
   locks are unnecessary for immutable snapshots in a bounded frame pipeline."
  (dolist (spec '((*r16-snapshot-index* . 32) (*r16-snapshot-kinds* . 48)
                  (*r16-combat-cache* . 32) (*r16-foe-kinds* . 16)
                  (leaf::*circle-spatial-cache* . 96) (*r14-road-data* . 2048)
                  (*civic-collision-cache* . 96) (*scar-index-cache* . 96)
                  (*civic-vegetation-cache* . 96) (*ruin-gate-collider-cache* . 96)
                  (*room-interior-collider-cache* . 96) (*built-road-batch-cache* . 96)
                  (*opening-recovery-collision-cache* . 16) (*regional-recovery-collider-cache* . 16)
                  (*dungeon-gate-cache* . 16)
                  (*railway-cache* . 96) (*scenery-partition-cache* . 32)
                  (*lite-batch-cache* . 512) (*terrain-lite-cache* . 128)
                  (*phone-render-meshes* . 384) (*phone-render-batches* . 512)
                  (*static-entity-parts* . 256) (*support-mesh-bounds* . 512) (*support-position-cache* . 192)))
    (let ((table (symbol-value (car spec))))
      (when (> (hash-table-count table) (cdr spec))
        (clrhash table)))))

#+ecl
(defstruct r27-player-lane
  (requests (make-r17-mailbox)) (results (make-r17-mailbox)) process
  (enabled t) (calibration :forced) (count 0) (samples nil) (baseline nil))
#+ecl
(defun r27-lane-quantile (samples index fraction)
  (let* ((values (sort (mapcar (lambda (row) (nth index row)) samples) #'<))
         (n (length values)))
    (nth (min (1- n) (floor (* fraction n))) values)))
#+ecl
(defun r27-lane-score (samples)
  ;; Each frame records stage wall times, not CPU sums, because the lanes
  ;; overlap. Preserve the CPU budget of simulation and measure tail latency.
  (let ((critical (mapcar (lambda (row) (list (apply #'max row))) samples)))
    (list (r27-lane-quantile critical 0 .50f0)
          (r27-lane-quantile critical 0 .90f0)
          (r27-lane-quantile samples 0 .90f0))))
#+ecl
(defun r27-lane-calibrate (lane step view draw)
  "Owner-only calibration: warm up, compare two short windows, keep the
   additional lane only when its critical path improves on this device."
  (when (and lane (member (r27-player-lane-calibration lane) '(:baseline :trial)))
    (incf (r27-player-lane-count lane))
    (when (> (r27-player-lane-count lane) 30)
      (push (list step view draw) (r27-player-lane-samples lane)))
    (when (>= (length (r27-player-lane-samples lane)) 90)
      (let ((score (r27-lane-score (r27-player-lane-samples lane))))
        (setf (r27-player-lane-samples lane) nil (r27-player-lane-count lane) 0)
        (if (eq (r27-player-lane-calibration lane) :baseline)
            (setf (r27-player-lane-baseline lane) score
                  (r27-player-lane-enabled lane) t
                  (r27-player-lane-calibration lane) :trial)
            (let ((old (r27-player-lane-baseline lane)))
              (setf (r27-player-lane-enabled lane)
                    (and (or (<= (first score) (* .95f0 (first old)))
                             (<= (second score) (* .90f0 (second old))))
                         (<= (third score) (max 33.33f0 (* 1.15f0 (third old)))))
                    (r27-player-lane-calibration lane) :selected)
              (ignore-errors (leaf-mobile::android-log
                (format nil "R27 player lane ~A, baseline ~S trial ~S"
                        (r27-player-lane-enabled lane) old score))))))))
  (and lane (r27-player-lane-enabled lane)))
(defvar *r27-player-lane* nil)
#+ecl
(defun r27-start-player-lane (&optional (policy :forced))
  (let ((lane (make-r27-player-lane :enabled (not (eq policy :auto))
                                    :calibration (if (eq policy :auto) :baseline :forced))))
    (setf (r27-player-lane-process lane)
          (mp:process-run-function "Leaf player geometry"
            (lambda ()
              (unwind-protect
                   (handler-case
                       (r17-private-caches
                        (lambda ()
                          (loop
                            (multiple-value-bind (game present) (r17-mailbox-receive (r27-player-lane-requests lane))
                              (unless present (return))
                              (let* ((*world-query-cache* (make-hash-table :test #'eq))
                                     (start (get-internal-real-time))
                                     (answer (handler-case
                                               (list :ok (r14-idle-hero-batches game))
                                               (error (e) (list :failed (princ-to-string e))))))
                                (unless (r17-mailbox-send (r27-player-lane-results lane)
                                                         (list answer (- (get-internal-real-time) start)))
                                  (return)))))))
                     (error (e) (ignore-errors (leaf-mobile::android-log (format nil "Player lane fallback: ~A" e)))))
                ;; A worker error must release the waiting view lane.
                (r17-mailbox-close (r27-player-lane-requests lane))
                (r17-mailbox-close (r27-player-lane-results lane))))))
    lane))
#+ecl
(defun r27-stop-player-lane (lane)
  (r17-mailbox-close (r27-player-lane-requests lane))
  (r17-mailbox-close (r27-player-lane-results lane))
  (mp:process-join (r27-player-lane-process lane)))
#+ecl
(defun r27-player-job (g)
  (and *r27-player-lane* (r27-player-lane-enabled *r27-player-lane*) (eq (game-mode g) :explore)
       (r17-mailbox-try-send (r27-player-lane-requests *r27-player-lane*) g)))
#+ecl
(defun r27-player-result (g submitted)
  (if (not submitted) (r14-timed :player (r14-idle-hero-batches g))
      (multiple-value-bind (entry present) (r17-mailbox-receive (r27-player-lane-results *r27-player-lane*))
        (if (and present (eq (first (first entry)) :ok))
            (progn (incf (gethash :player *r14-view-costs* 0) (second entry))
                   (second (first entry)))
            (progn (setf (r27-player-lane-enabled *r27-player-lane*) nil
                         (r27-player-lane-calibration *r27-player-lane*) :failed)
                   (r14-timed :player (r14-idle-hero-batches g)))))))

#+ecl
(defun r27-player-lane-allowed-p ()
  (and (not (uiop:getenv "LEAF_DISABLE_PLAYER_LANE"))
       (or (uiop:getenv "LEAF_R27_PLAYER_LANE")
           (and (member :android *features*)
                (ignore-errors
                  (cffi:with-foreign-object (mask :unsigned-char 128)
                    (when (zerop (cffi:foreign-funcall-pointer (cffi:foreign-symbol-pointer "sched_getaffinity") ()
                                  :int 0 :size 128 :pointer mask :int))
                      (>= (loop for i below 128 sum (logcount (cffi:mem-aref mask :unsigned-char i))) 4))))))))

#+ecl
(defun r17-stage-error (pipeline stage condition)
  (mp:with-lock ((r17-pipeline-error-lock pipeline))
    (unless (r17-pipeline-error pipeline)
      (setf (r17-pipeline-error pipeline) (list stage (princ-to-string condition)))))
  (r17-mailbox-close (r17-pipeline-commands pipeline))
  (r17-mailbox-close (r17-pipeline-snapshots pipeline))
  (r17-mailbox-close (r17-pipeline-frames pipeline)))

#+ecl
(defun r17-pipeline-state (p)
  (mp:with-lock ((r17-pipeline-error-lock p))
    (values (r17-pipeline-latest-state p) (r17-pipeline-latest-sequence p) (r17-pipeline-stage p))))
#+ecl
(defun r17-pipeline-failure (p)
  (mp:with-lock ((r17-pipeline-error-lock p))
    (r17-pipeline-error p)))
#+ecl
(defun r17-pipeline-publish-state (p sequence state)
  (mp:with-lock ((r17-pipeline-error-lock p))
    (setf (r17-pipeline-latest-state p) state (r17-pipeline-latest-sequence p) sequence)))
#+ecl
(defun r17-copy-stage-costs (table)
  (loop for key being the hash-keys of table using (hash-value value) collect (cons key value)))
#+ecl
(defun r17-restore-stage-costs (table alist)
  (clrhash table)
  (dolist (entry alist) (setf (gethash (car entry) table) (cdr entry))))
#+ecl
(defun r17-start-pipeline (initial step view &key latest stop-p player-lane)
  "Host fixture and future Android lanes. STEP receives state and command;
   VIEW receives a state. LATEST replaces stale *render* snapshots only."
  ;; Authored dialogue profile initialization writes to the shared localization
  ;; catalog. Do that on the owner before either worker is launched.
  (when (and (boundp '+campaign-atlas-local-npcs+) (fboundp 'speech-atlas-profile))
    (dolist (region +campaign-atlas-local-npcs+)
      (loop for i below (length (cdr region))
            do (speech-atlas-profile (campaign-atlas-npc-id (car region) i)))))
  (let ((p (make-r17-pipeline :latest-state initial
                               :player-lane (when player-lane (ignore-errors (r27-start-player-lane player-lane))))))
    (setf (r17-pipeline-sim-worker p)
          (mp:process-run-function "Leaf simulation"
            (lambda ()
              (handler-case
                  (r17-private-caches
                    (lambda ()
                      (let ((g initial))
                        (loop
                          (multiple-value-bind (entry present) (r17-mailbox-receive (r17-pipeline-commands p))
                            (unless present (return))
                            (destructuring-bind (sequence command) entry
                              (let ((start (get-internal-real-time)))
                                (r22-trim-lane-caches)
                                (let ((*r22-progress-hook*
                                        (lambda (phase)
                                          (mp:with-lock ((r17-pipeline-error-lock p))
                                            (setf (r17-pipeline-stage p) phase)))))
                                  (r22-mark-stage :simulation)
                                  (setf g (funcall step g command))
                                  (r22-mark-stage :publish))
                                (r17-pipeline-publish-state p sequence g)
                                (unless (r17-mailbox-send (r17-pipeline-snapshots p)
                                     (list sequence g (- (get-internal-real-time) start)
                                           (r17-copy-stage-costs *r15-sim-costs*)) :replace latest)
                                  (return))
                                ;; Leave exploration immediately. Never run a
                                ;; menu/load/mod command while another lane
                                ;; might still be reading the prior world.
                                (when (and stop-p (funcall stop-p g))
                                  (r17-mailbox-close (r17-pipeline-commands p))
                                  (return)))))))))
                (error (e) (r17-stage-error p :simulation e)))
              (r17-mailbox-close (r17-pipeline-snapshots p))))
          (r17-pipeline-view-worker p)
          (mp:process-run-function "Leaf scene preparation"
            (lambda ()
              (handler-case
                  (r17-private-caches
                    (lambda ()
                      (loop
                        (multiple-value-bind (entry present) (r17-mailbox-receive (r17-pipeline-snapshots p))
                          (unless present (return))
                          (destructuring-bind (sequence state step-ticks sim-costs) entry
                            (r22-trim-lane-caches)
                            (let* ((*r27-player-lane* (r17-pipeline-player-lane p))
                                   (start (get-internal-real-time)) (frame (funcall view state)))
                              (unless (r17-mailbox-send (r17-pipeline-frames p)
                                      (list sequence state frame step-ticks (- (get-internal-real-time) start)
                                            sim-costs (r17-copy-stage-costs *r14-view-costs*)) :replace latest)
                                (return))))))))
                (error (e) (r17-stage-error p :view e)))
              (r17-mailbox-close (r17-pipeline-frames p)))))
    p))

#+ecl
(defun r17-stop-pipeline (p)
  ;; Closing all queues releases blocked producers before joining.
  (r17-mailbox-close (r17-pipeline-commands p))
  (r17-mailbox-close (r17-pipeline-snapshots p))
  (r17-mailbox-close (r17-pipeline-frames p))
  (when (r17-pipeline-sim-worker p) (mp:process-join (r17-pipeline-sim-worker p)))
  (when (r17-pipeline-view-worker p) (mp:process-join (r17-pipeline-view-worker p)))
  (when (r17-pipeline-player-lane p) (r27-stop-player-lane (r17-pipeline-player-lane p)))
  (values (r17-pipeline-error p) (r17-pipeline-latest-state p)))

#+ecl
(defun r17-pipeline-marker ()
  (merge-pathnames "r27-parallel-session.txt" (uiop:ensure-directory-pathname (uiop:getenv "HOME"))))
#+ecl
(defun r17-clear-marker ()
  (ignore-errors (delete-file (r17-pipeline-marker))))
#+ecl
(defun r17-parallel-available-p ()
  ;; An interrupted prior session may mean a native/threading crash. Use
  ;; the safe synchronous runtime for this launch instead of a crash loop.
  (let ((marker (r17-pipeline-marker)))
    (if (probe-file marker)
        (progn (r17-clear-marker)
               (ignore-errors (leaf-mobile::startup-log "R17: safe sequential mode after interrupted session"))
               nil)
        t)))
#+ecl
(defun r17-mobile-start (shell directory mods-directory)
  ;; Third-party mods may own unsynchronized mutable globals. Keep their
  ;; existing execution contract until they explicitly support worker lanes.
  (unless (equal (registry-mods (game-registry (mobile-shell-game shell)))
                 (registry-mods (base-mod-registry)))
    (return-from r17-mobile-start nil))
  (with-open-file (out (r17-pipeline-marker) :direction :output :if-exists :supersede :if-does-not-exist :create)
    (write-line "Leaf parallel session" out))
  (r22-ensure-save-service directory)
  (r17-start-pipeline (mobile-shell-game shell)
      (lambda (game input)
        (let ((next (game-step game input (/ 1f0 30))))
          (r22-mark-stage :requests)
          (perform-requests next directory :mods-directory mods-directory)))
      #'game-frame :latest t :player-lane (when (r27-player-lane-allowed-p) :auto)
      :stop-p (lambda (game) (not (eq (game-mode game) :explore)))))

#+ecl
(defun r17-mobile-sync (shell game directory)
  ;; Only the owner looper updates the mutable shell. Game is an immutable
  ;; snapshot published by the worker, not a mutable object shared with it.
  (when game
    (if (and (eq (game-mode game) :menu) (eq (menu-screen game) :title))
        (setf (mobile-shell-title shell) (mobile-title directory)
              (mobile-shell-game shell) nil (mobile-shell-result shell) nil)
        (setf (mobile-shell-game shell) game)))
  shell)

(in-package :leaf-mobile)
#+ecl
(defstruct r17-owner
  start sync pipeline (sequence 0) (received -1) (last-ready 0) last-frame (stall-reported nil) (disabled nil))
#+ecl
(defun r17-owner-stop (owner shell)
  (let ((p (r17-owner-pipeline owner)))
    (when p
      (multiple-value-bind (failure final) (tanuki::r17-stop-pipeline p)
        (when failure
          ;; A worker failure falls back to the previous synchronous loop
          ;; without resetting character progress or requiring a restart.
          (setf (r17-owner-disabled owner) t)
          (ignore-errors (android-log (format nil "R17 pipeline fallback: ~S" failure))))
        (setf shell (funcall (r17-owner-sync owner) shell final)
              (r17-owner-pipeline owner) nil *phone-parallel-active* nil *phone-player-lane-active* nil)
        (tanuki::r17-clear-marker))))
  shell)
#+ecl
(defun r17-owner-refresh (owner shell playing-p)
  (let ((p (r17-owner-pipeline owner)))
    (when p
      (setf shell (funcall (r17-owner-sync owner) shell (tanuki::r17-pipeline-state p)))
      (when (or (not (funcall playing-p shell)) (tanuki::r17-pipeline-failure p))
        (setf shell (r17-owner-stop owner shell)))))
  shell)
#+ecl
(defun r17-owner-start-if-ready (owner shell playing-p)
  (when (and (r17-owner-start owner) (not (r17-owner-disabled owner))
             (not (r17-owner-pipeline owner)) (funcall playing-p shell))
    (handler-case
        (let ((pipeline (funcall (r17-owner-start owner) shell)))
          (if pipeline
              (setf (r17-owner-pipeline owner) pipeline
                    (r17-owner-sequence owner) 0 (r17-owner-received owner) -1
                    (r17-owner-last-ready owner) (get-internal-real-time)
                    (r17-owner-last-frame owner) nil
                    (r17-owner-stall-reported owner) nil *phone-parallel-active* t
                    *phone-player-lane-active* (and (tanuki::r17-pipeline-player-lane pipeline)
                                                   (tanuki::r27-player-lane-enabled (tanuki::r17-pipeline-player-lane pipeline))))
              (setf (r17-owner-disabled owner) t *phone-parallel-active* nil *phone-player-lane-active* nil)))
      (error (e)
        (setf (r17-owner-disabled owner) t)
        (tanuki::r17-clear-marker)
        (ignore-errors (android-log (format nil "R17 start fallback: ~A" e))))))
  owner)
#+ecl
(defun r17-owner-submit (owner input)
  (let ((p (r17-owner-pipeline owner)))
    ;; Keep the simulation at most three commands ahead of scene delivery.
    ;; A cold chunk or expensive scene cannot make the player run off-screen
    ;; while the render worker repeatedly throws old snapshots away.
    (when (and p (<= (- (r17-owner-sequence owner) (r17-owner-received owner)) 3)
               (tanuki::r17-mailbox-try-send (tanuki::r17-pipeline-commands p)
                         (list (r17-owner-sequence owner) input)))
      (incf (r17-owner-sequence owner))
      t)))
#+ecl
(defun r17-owner-frame (owner)
  (let ((p (r17-owner-pipeline owner)))
    (when p
      (multiple-value-bind (entry present) (tanuki::r17-mailbox-receive (tanuki::r17-pipeline-frames p) :poll t)
        (when present
          (destructuring-bind (sequence state frame step-ticks view-ticks sim-costs view-costs) entry
            (declare (ignore state))
            (setf (r17-owner-received owner) sequence
                  (r17-owner-last-ready owner) (get-internal-real-time)
                  (r17-owner-last-frame owner) frame
                  (r17-owner-stall-reported owner) nil)
            (setf *phone-step-ms* (phone-smooth *phone-step-ms* (/ (* 1000f0 step-ticks) internal-time-units-per-second))
                  *phone-view-ms* (phone-smooth *phone-view-ms* (/ (* 1000f0 view-ticks) internal-time-units-per-second)))
            (tanuki::r17-restore-stage-costs tanuki::*r15-sim-costs* sim-costs)
            (tanuki::r17-restore-stage-costs tanuki::*r14-view-costs* view-costs)
            (setf *phone-player-lane-active*
                  (tanuki::r27-lane-calibrate (tanuki::r17-pipeline-player-lane p)
                     (/ (* 1000f0 step-ticks) internal-time-units-per-second)
                     (/ (* 1000f0 view-ticks) internal-time-units-per-second)
                     *phone-present-ms*))
            frame))))))

#+ecl
(defun r20-report-stalled-scene (owner now)
  "Keep the looper responsive and expose which lane stopped delivering."
  (when (and (r17-owner-pipeline owner) (not (r17-owner-stall-reported owner))
             (> (- now (r17-owner-last-ready owner)) (* 2 internal-time-units-per-second)))
    (setf (r17-owner-stall-reported owner) t)
    (multiple-value-bind (state sequence phase) (tanuki::r17-pipeline-state (r17-owner-pipeline owner))
      (declare (ignore state))
      (let ((detail (format nil "Scene ~D / sim ~D / ~A / input ~D"
                          (r17-owner-received owner) sequence phase (r17-owner-sequence owner))))
        (ignore-errors (startup-log (concatenate 'string "R22 stalled lane: " detail)))
        (when *surface*
          (ignore-errors
            (let ((last (r17-owner-last-frame owner)))
              (if last
                  (present-mobile-frame
                   (frame-with last :ui (append (frame-ui last)
                       (list (ui-round 320 48 640 70 8 (v4 .12 .09 .16 .92))
                             (ui-text 340 62 1.5 "Simulation paused" (v4 1 .90 .72 1))
                             (ui-text 340 89 1.15 detail (v4 1 .90 .72 1))))))
                  (show-boot-progress 1f0 "Waiting for simulation" detail)))))))))

(in-package :tanuki)
;;;; R22: disk serialization is not part of an exploration tick.
#+ecl
(defstruct r22-save-service
  directory
  (lock (mp:make-lock :name "Leaf autosave"))
  (changed (mp:make-condition-variable))
  pending busy result worker closing finished (phase :idle))
#+ecl
(defvar *r22-save-service* nil)

#+ecl
(defun r22-save-worker (service)
  ;; Immutable game snapshots are safe to share. Writer-owned query indexes
  ;; must never share mutable weak hash tables with simulation/scene workers.
  (let ((*r16-snapshot-index* (make-hash-table :test #'eq))
        (*r16-snapshot-kinds* (make-hash-table :test #'eq))
        (*world-query-cache* nil))
    (loop
      (let ((job (mp:with-lock ((r22-save-service-lock service))
                   (loop until (or (r22-save-service-pending service) (r22-save-service-closing service))
                         do (mp:condition-variable-wait (r22-save-service-changed service)
                                                        (r22-save-service-lock service)))
                   (when (and (r22-save-service-closing service) (null (r22-save-service-pending service)))
                     (setf (r22-save-service-finished service) t)
                     (return-from r22-save-worker nil))
                   (prog1 (r22-save-service-pending service)
                     (setf (r22-save-service-pending service) nil
                           (r22-save-service-busy service) t
                           (r22-save-service-phase service) :snapshot)))))
        (destructuring-bind (game stamp) job
          (clrhash *r16-snapshot-index*)
          (clrhash *r16-snapshot-kinds*)
          (let ((result
                  (handler-case
                      (let* ((data (snapshot-game game :stamp stamp))
                             (header (getf (cddr data) :header)))
                        (mp:with-lock ((r22-save-service-lock service))
                          (setf (r22-save-service-phase service) :encode-text))
                        (let ((text (write-text data)))
                          (mp:with-lock ((r22-save-service-lock service))
                            (setf (r22-save-service-phase service) :write-file))
                          (write-text-file (slot-path (r22-save-service-directory service) :auto) text))
                        (list :ok header))
                    (error (e) (list :error (princ-to-string e))))))
            (mp:with-lock ((r22-save-service-lock service))
              (setf (r22-save-service-result service) result
                    (r22-save-service-busy service) nil
                    (r22-save-service-phase service) :idle))))))))

#+ecl
(defun r22-ensure-save-service (directory)
  (or *r22-save-service*
      (let ((service (make-r22-save-service :directory directory)))
        (setf (r22-save-service-worker service)
              (mp:process-run-function "Leaf autosave writer" (lambda () (r22-save-worker service))))
        (setf *r22-save-service* service))))

#+ecl
(defun r22-queue-autosave (service game stamp)
  (mp:with-lock ((r22-save-service-lock service))
    ;; Pending work is replaceable, but an in-progress atomic write is not.
    (setf (r22-save-service-pending service) (list game stamp))
    (mp:condition-variable-broadcast (r22-save-service-changed service)))
  game)

#+ecl
(defun r22-save-busy-p (service)
  (mp:with-lock ((r22-save-service-lock service))
    (or (r22-save-service-busy service) (r22-save-service-pending service))))

#+ecl
(defun r22-save-result (game service)
  (let ((result (mp:with-lock ((r22-save-service-lock service))
                  (prog1 (r22-save-service-result service)
                    (setf (r22-save-service-result service) nil)))))
    (case (car result)
      (:ok (save-success-notification
            (game-with game :slots
                       (acons :auto (second result) (remove :auto (game-slots game) :key #'car))) :auto))
      (:error (game-say game (format nil "Autosave failed: ~A" (second result)) 6f0))
      (otherwise game))))

#+ecl
(defun r22-shutdown-save-service ()
  ;; Only the application shutdown path waits for a save; ordinary frames do
  ;; not. Preserve the last atomically completed file even if disk is stuck.
  (let ((service *r22-save-service*))
    (when service
      (mp:with-lock ((r22-save-service-lock service))
        (setf (r22-save-service-closing service) t)
        (mp:condition-variable-broadcast (r22-save-service-changed service)))
      (loop repeat 200
            until (mp:with-lock ((r22-save-service-lock service)) (r22-save-service-finished service))
            do (sleep .01))
      (when (mp:with-lock ((r22-save-service-lock service)) (r22-save-service-finished service))
        (mp:process-join (r22-save-service-worker service))
        (setf *r22-save-service* nil)))))

#+ecl
(defun perform-requests (g directory &key (stamp (get-universal-time)) mods-directory)
  (let ((g (if *r22-save-service* (r22-save-result g *r22-save-service*) g)))
    (if (null (game-outbox g)) g
        (fold (lambda (game request)
                (cond ((and (equal request '(:save :auto)) (not (side-trip-p game)))
                       (r22-queue-autosave (r22-ensure-save-service directory) game stamp))
                      ((and (equal request '(:load :auto)) *r22-save-service*
                            (r22-save-busy-p *r22-save-service*))
                       (game-say game "Autosave still writing. Try again in a moment." 3f0))
                      (t (perform-request game request directory stamp mods-directory))))
              (game-with g :outbox nil) (reverse (game-outbox g))))))
