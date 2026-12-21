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
  error sim-worker view-worker latest-state (latest-sequence -1))

#+ecl
(defun r17-private-caches (fn)
  "The immutable game values cross lanes. Mutable query caches do not.
   Each worker receives fresh cache tables; existing road geometry, compiled
   registries, meshes and world data are shared read-only."
  (let* ((weak '(leaf::*circle-spatial-cache*
                 *r16-snapshot-index* *r16-snapshot-kinds* *r16-combat-cache* *r16-foe-kinds*
                 *r14-road-data* *civic-collision-cache* *scar-index-cache* *civic-vegetation-cache*
                 *ruin-gate-collider-cache* *room-interior-collider-cache* *built-road-batch-cache*
                 *railway-cache* *scenery-partition-cache* *lite-batch-cache* *terrain-lite-cache*
                 *phone-render-meshes* *phone-render-batches* *static-entity-parts* *support-mesh-bounds*))
         (strong '(*r15-sim-costs* *r14-view-costs* *r14-entity-parts-cache* *r14-entity-batch-cache*
                   *r16-serpent-poses* *architect-house-cache* *room-visual-cache*
                   *culture-house-cache* *civic-road-blueprints* *pt-br-dynamic-cache*))
         (vars (append weak strong '(*r15-view-neighborhood* *r15-view-entities* *r14-resting-hero*
                                     *r13-map-anchor* *r13-map-key* *r13-map-layer*
                                     *r16-map-overlay-key* *r16-map-overlay* *r12-hud-key* *r12-hud-value*
                                     *r12-hud-time* *r16-serpent-hits* *r16-serpent-misses*
                                     *r19-resource-cache* *r19-witness-cache*
                                     leaf-mobile::*phone-step-ms* leaf-mobile::*phone-view-ms*)))
         (vals (append (mapcar (lambda (s) (make-hash-table :test (hash-table-test (symbol-value s)) :weakness :key)) weak)
                       (mapcar (lambda (s) (make-hash-table :test (hash-table-test (symbol-value s)))) strong)
                       (list nil nil nil nil nil nil nil nil nil nil -1f0 0 0 nil nil 0f0 0f0))))
    (progv vars vals (funcall fn))))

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
    (values (r17-pipeline-latest-state p) (r17-pipeline-latest-sequence p))))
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
(defun r17-start-pipeline (initial step view &key latest stop-p)
  "Host fixture and future Android lanes. STEP receives state and command;
   VIEW receives a state. LATEST replaces stale *render* snapshots only."
  (let ((p (make-r17-pipeline :latest-state initial)))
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
                                (setf g (funcall step g command))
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
                            (let* ((start (get-internal-real-time)) (frame (funcall view state)))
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
  (values (r17-pipeline-error p) (r17-pipeline-latest-state p)))

#+ecl
(defun r17-pipeline-marker ()
  (merge-pathnames "r21-parallel-session.txt" (uiop:ensure-directory-pathname (uiop:getenv "HOME"))))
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
  (r17-start-pipeline (mobile-shell-game shell)
      (lambda (game input)
        (perform-requests (game-step game input (/ 1f0 30)) directory :mods-directory mods-directory))
      #'game-frame :latest t :stop-p (lambda (game) (not (eq (game-mode game) :explore)))))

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
  start sync pipeline (sequence 0) (received -1) (last-ready 0) (stall-reported nil) (disabled nil))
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
              (r17-owner-pipeline owner) nil *phone-parallel-active* nil)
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
                    (r17-owner-stall-reported owner) nil *phone-parallel-active* t)
              (setf (r17-owner-disabled owner) t *phone-parallel-active* nil)))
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
                  (r17-owner-stall-reported owner) nil)
            (setf *phone-step-ms* (phone-smooth *phone-step-ms* (/ (* 1000f0 step-ticks) internal-time-units-per-second))
                  *phone-view-ms* (phone-smooth *phone-view-ms* (/ (* 1000f0 view-ticks) internal-time-units-per-second)))
            (tanuki::r17-restore-stage-costs tanuki::*r15-sim-costs* sim-costs)
            (tanuki::r17-restore-stage-costs tanuki::*r14-view-costs* view-costs)
            frame))))))

#+ecl
(defun r20-report-stalled-scene (owner now)
  "Keep the looper responsive and expose which lane stopped delivering."
  (when (and (r17-owner-pipeline owner) (not (r17-owner-stall-reported owner))
             (> (- now (r17-owner-last-ready owner)) (* 2 internal-time-units-per-second)))
    (setf (r17-owner-stall-reported owner) t)
    (multiple-value-bind (state sequence) (tanuki::r17-pipeline-state (r17-owner-pipeline owner))
      (declare (ignore state))
      (let ((detail (format nil "Scene ~D / sim ~D / input ~D"
                          (r17-owner-received owner) sequence (r17-owner-sequence owner))))
        (ignore-errors (startup-log (concatenate 'string "R20 slow scene: " detail)))
        (when *surface* (ignore-errors (show-boot-progress 1f0 "Streaming the world" detail)))))))
