;;;; R12: reactive title pages, bounded input queue, cached UI overlays.
(in-package :leaf-mobile)
(defvar *r12-overlay-key* nil)
(defvar *r12-overlay-value* nil)
(defun touch-overlay (state playing)
  (let* ((keys (touch-keys state))
         (f (and playing (find :move (touch-state-fingers state) :key #'finger-role)))
         (x (if f (finger-start-x f) 138f0)) (y (if f (finger-start-y f) 582f0))
         (dx (if f (max -55f0 (min 55f0 (- (finger-x f) x))) 0f0))
         (dy (if f (max -55f0 (min 55f0 (- (finger-y f) y))) 0f0))
         (key (list playing (touch-state-keyboard state) keys x y dx dy)))
    (if (equal key *r12-overlay-key*) *r12-overlay-value*
        (setf *r12-overlay-key* key
              *r12-overlay-value*
              (let ((paper (v4 .99 .92 .73 .94)) (ink (v4 .13 .10 .17 .69)))
                (append
                 (when playing
                   (list (ui-round (- x 78) (- y 78) 156 156 78 ink)
                         (ui-round (+ x dx -30) (+ y dy -30) 60 60 30 paper)))
                 (loop for (bx by w h code name) in (visible-buttons state playing)
                       append (list (ui-round bx by w h 14 (if (member code keys) (v4 .5 .32 .18 .92) ink))
                                    (ui-text (+ bx (/ (- w (ui-text-width name 1.45)) 2)) (+ by (/ h 2) -7)
                                             1.45 name paper)))))))))
(defvar *r12-combined-hud* nil)
(defvar *r12-combined-touch* nil)
(defvar *r12-combined-ui* nil)
(defvar *r38-hud-packed* nil)
(defvar *r38-hud-source* nil)
(defvar *r38-hud-pack-ms* 0f0)
(defun combine-mobile-ui (hud overlay)
  (if (and (eq hud *r12-combined-hud*) (eq overlay *r12-combined-touch*))
      *r12-combined-ui*
      (let ((base hud))
        (setf *r38-hud-pack-ms* 0f0)
        (when (and *playing* hud leaf-gl::*gles*)
          (unless (eq hud *r38-hud-source*)
            (let ((start (get-internal-real-time)))
              (setf *r38-hud-source* hud
                    *r38-hud-packed* (list (list :packed-ui (leaf-gl::ui-vertices hud)))
                    *r38-hud-pack-ms* (/ (* 1000f0 (- (get-internal-real-time) start)) internal-time-units-per-second))))
          (setf base *r38-hud-packed*))
        (unless *playing* (setf *r38-hud-source* nil *r38-hud-packed* nil))
        (setf *r12-combined-hud* hud *r12-combined-touch* overlay
              *r12-combined-ui* (append base overlay)))))
(defun input-activity-p (input)
  (or (plusp (input-pressed input)) (plusp (input-released input))
      (/= 0f0 (input-mouse-dx input)) (/= 0f0 (input-mouse-dy input))
      (/= 0f0 (input-scroll input))))
(defun pump-input-queue (app)
  "Bound input work per looper wake; high-rate motion cannot starve rendering."
  (let ((queue (app-slot app 'queue)))
    (when (presentp queue)
      (cffi:with-foreign-object (event :pointer)
        (loop repeat 32 while (>= (queue-get queue event) 0) do
          (let ((ptr (cffi:mem-ref event :pointer)))
            (when (zerop (queue-predispatch queue ptr))
              (queue-finish queue ptr (handle-input-event ptr)))))))))

(defun idle-menu-snapshot-p (frame overlay surface width height previous)
  "The title consists of immutable UI items; only changed pages need a swap."
  (and previous (null (frame-batches frame)) (null (frame-emitters frame))
       (eq frame (first previous)) (eq overlay (second previous))
       (eq surface (third previous)) (= width (fourth previous)) (= height (fifth previous))))

(in-package :tanuki)
(defvar *r12-prior-shell-step* (symbol-function 'mobile-shell-step))
(defun mobile-shell-step (shell input dt directory mods-directory)
  ;; The static title and seed selector have no clock-driven behavior.
  ;; With no edges, don't rebuild menu rows and layout 30 times per second.
  (if (and (not (mobile-shell-game shell)) (not (mobile-shell-pending shell))
           (not (leaf-mobile::input-activity-p input)))
      shell
      (funcall *r12-prior-shell-step* shell input dt directory mods-directory)))

;; Native renderer still shows full UI; only non-interactive HUD updates
;; are rate-limited. Combat health/ink/notifications invalidate immediately.
(defvar *r12-game-ui-original* (symbol-function 'game-ui))
(defvar *r12-hud-time* -1f0)
(defvar *r12-hud-key* nil)
(defvar *r12-hud-value* nil)
(defun game-ui (game)
  (if (not (eq (game-mode game) :explore))
      (progn (setf *r12-hud-key* nil) (funcall *r12-game-ui-original* game))
      (let* ((hero (game-hero game)) (now (game-time game))
             (key (list (hero-hp hero) (floor (* 10f0 (hero-ink hero))) (game-toast game)
                        (active-hud-layout game) (settings-language (game-settings game)))))
        (if (and (equal key *r12-hud-key*) (<= *r12-hud-time* now)
                 (< (- now *r12-hud-time*) .20f0))
            *r12-hud-value*
            (setf *r12-hud-time* now *r12-hud-key* key
                  *r12-hud-value* (funcall *r12-game-ui-original* game))))))

(in-package :leaf-mobile)
(defvar *r20-surface-retry-at* 0)
(defun r20-retry-surface (window)
  "Context creation failure is recoverable; do not abandon the Android looper."
  (when (and (presentp window) (not *surface*)
             (>= (get-internal-real-time) *r20-surface-retry-at*))
    (handler-case (create-surface window)
      (error (e)
        (startup-log (format nil "R20 surface retry: ~A" e))
        (setf *r20-surface-retry-at* (+ (get-internal-real-time) internal-time-units-per-second))))))

(defun sync-native-window (app)
  ;; Preserve the NDK lifecycle, but never let an automatic context retry
  ;; bypass its backoff or throw out of the event pump.
  (let* ((window (app-slot app 'window)) (state (app-slot app 'activity-state))
         (stopped (or (plusp (app-slot app 'destroy)) (member state '(13 14 15)))))
    (unless (eql state *last-activity-state*)
      (setf *last-activity-state* state)
      (startup-log (format nil "Activity state ~D" state))
      (when stopped
        (when *touch* (touch-clear *touch*))
        (when (and *resumed* *save-game*) (funcall *save-game*)))
      (setf *resumed* (not stopped)))
    (when (and *surface*
               (or (not (presentp window))
                   (/= (cffi:pointer-address window)
                       (cffi:pointer-address (mobile-surface-window *surface*)))))
      (destroy-surface) (when *touch* (touch-clear *touch*)))
    (when (and (not stopped) (or *booting* *world-ready*) (presentp window) (not *surface*))
      (r20-retry-surface window))))

(defun run-android (app-pointer &key init step view keymap playing-p done-p save parallel-start parallel-sync)
  "INIT/STEP/VIEW are the same game adapters as Leaf's desktop shell."
  #+ecl (ext:trap-fpe t nil)
  (ensure-native-libraries)
  (let* ((*touch* (make-touch-state)) (*surface* *boot-surface*) (*resumed* nil) (*playing* nil) (*world-ready* nil) (*booting* t) (*last-activity-state* nil)
         (leaf-gl::*gles* t) (app (cffi:make-pointer app-pointer))
         (state nil) (previous (initial-input keymap)) (last (get-internal-real-time))
         (accumulator 0f0) (pending nil)
         (next-frame 0) (last-presentation nil) (*r20-surface-retry-at* 0) (title-presented nil) (native-confirmed nil) (frame-period (max 1 (round internal-time-units-per-second 30)))
         (parallel (when (and parallel-start parallel-sync (fboundp 'make-r17-owner))
                     (make-r17-owner :start parallel-start :sync parallel-sync)))
         (*save-game* (lambda ()
                        (when parallel (setf state (r17-owner-stop parallel state)))
                        (when (and state save) (funcall save state)))))
    ;; No CFFI native callbacks: Android security policies on executable
    ;; trampoline pages differ by device. Use native queues and GL polling.
    (setf (cffi:foreign-slot-value app '(:struct app) 'command) (cffi:null-pointer)
          (cffi:foreign-slot-value app '(:struct app) 'input) (cffi:null-pointer))
    ;; Never CPU-lock a window already owned by EGL.
    (unless *surface* (loading-card app 3))
    (setf *boot-surface* nil *resumed* (not (member (app-slot app 'activity-state) '(13 14 15))))
    (unwind-protect
         (loop until (plusp (app-slot app 'destroy)) do
           ;; 30 Hz display cadence; the looper sleeps between frames
           ;; rather than driving the GPU at a high refresh rate.
           (pump (if (and *surface* *resumed*)
                     (max 0 (min 34 (floor (* 1000 (- next-frame (get-internal-real-time)))
                                          internal-time-units-per-second)))
                     100))
           (loop repeat 8 while (>= (pump 0) 0))
           (when (and (not state) *resumed* (presentp (app-slot app 'window)))
             (unless *surface* (loading-card app 3))
             (android-log "Generating the living world")
             (checkpoint 7)
             (setf state (call-while-pumping init app) *world-ready* (not (null state)))
             (when (and state *resumed* (presentp (app-slot app 'window)) (not *surface*))
               (create-surface (app-slot app 'window)))
             (startup-log "Title state initialized")
             (setf last (get-internal-real-time) next-frame last accumulator 0f0))
           (let* ((now (get-internal-real-time)) (elapsed (min .1f0 (/ (float (- now last) 1f0) internal-time-units-per-second))))
             (setf last now)
             (unless (and state *surface* *resumed*)
               (when (and parallel (or (not state) (not *resumed*) (not (presentp (app-slot app 'window)))))
                 (setf state (r17-owner-stop parallel state)))
               (setf accumulator 0f0 pending nil next-frame now last-presentation nil))
             (when (and state *surface* *resumed*)
               (when parallel
                 (let ((was-pipeline (r17-owner-pipeline parallel)))
                   (setf state (r17-owner-refresh parallel state playing-p))
                   (when (and was-pipeline (not (r17-owner-pipeline parallel)))
                     (setf accumulator 0f0 pending nil last-presentation nil))))
               (setf *playing* (funcall playing-p state))
               (when parallel (r17-owner-start-if-ready parallel state playing-p))
               (let ((next (touch-input *touch* previous keymap *playing*)))
                 (setf previous next pending (if pending (input-merge pending next) next))
                 (incf accumulator elapsed)
                 (if (and parallel (r17-owner-pipeline parallel))
                     (when (and (>= accumulator (/ 1f0 30)) (r17-owner-submit parallel pending))
                       (setf pending (input-consume pending))
                       (decf accumulator (/ 1f0 30)))
                     (loop with budget-start = (get-internal-real-time)
                           for count from 0 while (and (>= accumulator (/ 1f0 30))
                             (r13-step-budget-p count budget-start (get-internal-real-time) internal-time-units-per-second)) do
                       (setf state (funcall step state pending (/ 1f0 30))
                             pending (input-consume pending))
                       (decf accumulator (/ 1f0 30))))
                 (setf accumulator (min accumulator (/ 1f0 30))))
               (when (funcall done-p state) (activity-finish (app-slot app 'activity)))
               (when (and *surface* *resumed* (>= now next-frame))
               (let* ((in-pipeline (and parallel (r17-owner-pipeline parallel)))
                      (ready (when in-pipeline (r17-owner-frame parallel))))
                 (if (and in-pipeline (null ready))
                     (progn (r20-report-stalled-scene parallel now)
                            (setf next-frame (+ now (max 1 (round internal-time-units-per-second 500)))))
                     (progn
                       (setf next-frame (+ now frame-period))
               (let* ((w (window-width (mobile-surface-window *surface*)))
                      (h (window-height (mobile-surface-window *surface*))))
                 (when (and (plusp w) (plusp h))
                   (setf (mobile-surface-width *surface*) w (mobile-surface-height *surface*) h)
                   (let* ((original (or ready (funcall view state)))
                          (overlay (touch-overlay *touch* *playing*))
                          (frame (frame-with original :ui (combine-mobile-ui (frame-ui original) overlay)))
                          (r (mobile-surface-renderer *surface*)))
                     (when (and r (not (leaf-gl::renderer-scene r)) (frame-batches frame))
                       (show-boot-progress 1f0 "Preparing 3D graphics" "Loading the mobile shaders")
                       (startup-log "Promoting menu renderer to 3D"))
                     (handler-case
                         (progn
                           (unless title-presented (checkpoint 8))
                           (unless (idle-menu-snapshot-p original overlay *surface* w h last-presentation)
                             (present-mobile-frame frame)
                             (setf last-presentation (list original overlay *surface* w h)))
                           (unless title-presented (clear-checkpoint) (setf title-presented t))
                           (when (and *native-hot-active* (not native-confirmed) (frame-batches frame))
                             (clear-native-hot-marker)
                             (setf native-confirmed t)))
                       (error (e)
                         (let* ((message (princ-to-string e))
                                (detail (subseq message 0 (min (length message) 92))))
                           (startup-log message)
                           ;; A lost context, driver error or memory pressure used
                           ;; to park the entire game here until Android killed it.
                           ;; Release GL resources, retain the world, and retry after
                           ;; a bounded delay while the looper still handles input.
                           (when *surface*
                             (ignore-errors (show-boot-progress 1f0 "Recovering graphics" detail)))
                           (ignore-errors (destroy-surface))
                           (setf last-presentation nil
                                 *r20-surface-retry-at* (+ (get-internal-real-time) internal-time-units-per-second)
                                 next-frame *r20-surface-retry-at*))))))))))))))
      (when parallel (setf state (r17-owner-stop parallel state)))
      (clear-native-hot-marker)
      (when (fboundp 'clear-r12-native-marker) (clear-r12-native-marker))
      (destroy-surface)
      (when (fboundp 'tanuki::r22-shutdown-save-service)
        (tanuki::r22-shutdown-save-service)))))

(in-package :leaf-mobile)
(defvar *r12-gl-check-count* 0)
(defun r12-base-present (frame)
  (when *surface*
    (let* ((s *surface*) (w (mobile-surface-width s)) (h (mobile-surface-height s))
           (old (mobile-surface-renderer s))
           (r (or old (leaf-gl::make-mobile-menu-renderer w h))))
      (setf (mobile-surface-renderer s) r)
      (setf (mobile-surface-renderer s) (leaf-gl:draw-frame (leaf-gl:renderer-resize r w h) frame))
      (when (or (null old) (< *r12-gl-check-count* 3) (zerop (mod *r12-gl-check-count* 30)))
        (let ((err (leaf-gl::gl-get-error)))
          (unless (zerop err) (error "OpenGL frame error 0x~X" err))))
      (incf *r12-gl-check-count*)
      (unless (= 1 (egl-swap-buffers (mobile-surface-display s) (mobile-surface-surface s)))
        (let ((code (leaf-gl::egl-get-error))) (destroy-surface) (error "EGL frame swap error 0x~X" code))))))
(setf *phone-original-present* #'r12-base-present)
