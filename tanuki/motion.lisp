;;;; Poko's contact rig: distance-normalized cycle, independent world-space
;;;; paw anchors, terrain sampling, inertial weight shifts. Simulation state
;;;; remains immutable; the renderer solves each fixed-length limb.
(in-package :tanuki)

(define-record paw-contact
  (point (v3 0 0 0)) (origin (v3 0 0 0)) (goal nil)
  ;; Swing progress at lift-off, and floor sample beneath the sole. Neither
  ;; belongs in the saved game: these are transient immutable visual state.
  (swing-start 0f0 :type single-float) (floor 0f0 :type single-float) (stance nil))
(define-record motion-state
  (phase 0.0 :type single-float) (feet nil)
  (turn 0.0 :type single-float) (lean 0.0 :type single-float)
  (slope-pitch 0f0 :type single-float) (slope-roll 0f0 :type single-float)
  (support-offset 0f0 :type single-float)
  (contact-serial 0 :type fixnum) (last-step 0.0 :type single-float))
(defparameter +poko-paw-bases+
  #((.21 .40) (-.21 .40) (.20 -.04) (-.20 -.04)))
(defun motion-ground (terrain x z waterwalk)
  (let ((y (terrain-height terrain x z)))
    (if waterwalk (max y *wade-limit*) y)))
(defun motion-paw-height (terrain x z waterwalk &optional (center (motion-ground terrain x z waterwalk)))
  ;; Contact is a small sole, not an infinitesimal point. Sampling around
  ;; it prevents toes from cutting into the uphill triangle.
  (+ .065f0 (max center
                 (motion-ground terrain (+ x .075f0) z waterwalk)
                 (motion-ground terrain (- x .075f0) z waterwalk)
                 (motion-ground terrain x (+ z .095f0) waterwalk)
                 (motion-ground terrain x (- z .095f0) waterwalk))))
(defun motion-neutral-center (pos yaw i terrain waterwalk)
  (let* ((base (aref +poko-paw-bases+ i))
         (p (v3+ pos (v3-rotate-y (v3 (first base) 0 (second base)) yaw)))
         (floor (motion-ground terrain (v3-x p) (v3-z p) waterwalk)))
    (values (v3 (v3-x p) (+ floor .065f0) (v3-z p)) floor)))
(defun motion-neutral (pos yaw i terrain waterwalk)
  (multiple-value-bind (p floor) (motion-neutral-center pos yaw i terrain waterwalk)
    (motion-on-ground terrain p waterwalk 0f0 floor)))
(defun motion-on-ground (terrain p waterwalk &optional (lift 0f0)
                        (center (motion-ground terrain (v3-x p) (v3-z p) waterwalk)))
  (values (v3 (v3-x p) (+ lift (motion-paw-height terrain (v3-x p) (v3-z p) waterwalk center)) (v3-z p)) center))
(defun motion-delta-angle (a b) (atan (sin (- a b)) (cos (- a b))))

(defun motion-gait-parameters (speed)
  "Shorter contact excursions respect the .32/.39 m physical leg chains.
   Creep/step, then diagonal trot, then two-beat gallop. DISTANCE, not wall
   time, drives all three. The continuous crossfade avoids phase resets."
  (let* ((trot (smoothstep .15f0 .78f0 speed)) (run (smoothstep .88f0 1.60f0 speed)))
    (values (lerpf (lerpf .57f0 .70f0 trot) 1.04f0 run)
            (lerpf (lerpf .54f0 .43f0 trot) .31f0 run) trot run)))
(defun motion-foot-offset (i trot run)
  (case i (0 0f0) (1 (lerpf .50f0 .12f0 run))
          (2 (lerpf .75f0 .50f0 trot)) (3 (lerpf (lerpf .25f0 0f0 trot) .62f0 run))))
(defun motion-clamp-foot (point neutral radius)
  "A safety belt: exceptional turns and blocked movement cannot throw a
   target beyond the useful joint reach. Only horizontal coordinates move."
  (let ((d (xz-distance point neutral)))
    (if (> d radius)
        (v3-lerp neutral point (/ radius d)) point)))
(defun motion-swing-ease (u)
  ;; The clipped linear middle keeps the foot under the moving animal.
  ;; Smooth endpoints remove the sudden reversal without falling so far
  ;; behind the advancing hip as a full cubic easing would.
  (lerpf u (smoothstep 0f0 1f0 u) .55f0))
(defun motion-standing-foot (terrain neutral floor old-foot waterwalk dt)
  "At a stop, keep a comfortably placed paw stationary. Only a raised or
   overextended paw is gently reset; a still animal doesn't ice-skate."
  (let* ((old-point (and old-foot (paw-contact-point old-foot)))
         (hold (and old-foot (paw-contact-stance old-foot) (< (xz-distance old-point neutral) .10f0)))
         (point (cond (hold old-point)
                      (old-point (v3-lerp old-point neutral (- 1f0 (exp (* -20f0 dt)))))
                      (t neutral)))
         (center (if (eq point neutral) floor
                   (motion-ground terrain (v3-x point) (v3-z point) waterwalk))))
    (if (and hold (< (abs (- center (paw-contact-floor old-foot))) .001f0))
        old-foot
        (multiple-value-bind (grounded h) (motion-on-ground terrain point waterwalk 0f0 center)
          (make-paw-contact :point grounded :origin grounded :goal grounded :floor h
                            :stance (or hold (< (xz-distance point neutral) .025f0)))))))
(defun motion-walking-foot (terrain neutral old-foot waterwalk stance swing cycle duty span run forward)
  "The touchdown destination is latched when the foot lifts. A continuing
   contact stores a fixed world anchor. Swing targets re-plan only when a
   sharp direction/stride change makes the original landing unsuitable.
   Returns the contact and whether a genuine touchdown occurred."
  (let* ((previous (and old-foot (paw-contact-point old-foot)))
         (lead (v3+ neutral (v3* forward span))))
    (cond
      (stance
       (let ((hold (and old-foot (paw-contact-stance old-foot)
                        (< (xz-distance previous neutral) .25f0))))
         (if hold
             (let ((center (motion-ground terrain (v3-x previous) (v3-z previous) waterwalk)))
               ;; Most real steps on static terrain need one height query,
               ;; rather than three complete five-point sole samples.
               (if (< (abs (- center (paw-contact-floor old-foot))) .001f0)
                   (values old-foot nil)
                   (multiple-value-bind (point h) (motion-on-ground terrain previous waterwalk 0f0 center)
                     (values (make-paw-contact :point point :origin point :goal point :floor h :stance t) nil))))
             ;; Crossed into stance; snap only the tiny remaining trajectory
             ;; at the actual touchdown. Teleports/turns pick a reachable lead.
             (let* ((goal (and old-foot (paw-contact-goal old-foot)))
                    (point (if (and goal (not (paw-contact-stance old-foot))
                                    (< (xz-distance goal neutral) .22f0))
                               goal lead)))
               (multiple-value-bind (point h) (motion-on-ground terrain point waterwalk)
                 (values (make-paw-contact :point point :origin point :goal point :floor h :stance t)
                         (and old-foot (not (paw-contact-stance old-foot)))))))))
      (t
       (let* ((lift-off (or (null old-foot) (paw-contact-stance old-foot)))
              (origin (if lift-off (or previous neutral) (paw-contact-origin old-foot)))
              (u0 (if lift-off swing (paw-contact-swing-start old-foot)))
              (u (saturate (/ (- swing u0) (max .001f0 (- 1f0 u0)))))
              (predicted (v3+ neutral (v3* forward (+ span (* cycle (- 1f0 duty) (- 1f0 swing))))))
              (old-goal (and (not lift-off) (paw-contact-goal old-foot)))
              (goal (cond ((null old-goal) predicted)
                          ((> (xz-distance old-goal predicted) .22f0)
                           (v3-lerp old-goal predicted .38f0))
                          (t old-goal)))
              (point (motion-clamp-foot (v3-lerp origin goal (motion-swing-ease u)) neutral .24f0))
              (lift (* (lerpf .095f0 .155f0 run) (sin (* +pi+ u)))))
         (multiple-value-bind (point h) (motion-on-ground terrain point waterwalk lift)
           (values (make-paw-contact :point point :origin origin :goal goal :floor h :swing-start u0) nil)))))))

(defun motion-update (old new terrain time dt waterwalk &optional (contacts t))
  "Distance driven, four independent world-space contact anchors. Suspended
   bodies skip all sole queries; stance on an unchanged floor reuses the
   immutable previous record. The visual terrain plane is filtered separately
   from physics, so climbing/landing never jitters the body or its ears."
  (let* ((prior (player-motion old)) (pos (player-pos new)) (yaw (player-yaw new))
         (dist (xz-distance pos (player-pos old)))
         (reset (or (null prior) (> dist 1.20f0) (not (player-grounded old))))
         (prior (if reset
                    (make-motion-state :phase (if prior (motion-state-phase prior) 0f0)
                                       :contact-serial (if prior (motion-state-contact-serial prior) 0)
                                       :last-step (if prior (motion-state-last-step prior) time))
                    prior))
         (speed (player-speed-ratio new))
         (on-floor (and contacts (player-grounded new) (not (eq (player-action new) :roll))))
         (walking (and (player-grounded new) (eq (player-action new) :none) (< (player-cast01 new) .2f0) (> speed .08f0)))
         (turn (clampf (/ (motion-delta-angle yaw (player-yaw old)) (max .001f0 dt)) -8f0 8f0))
         (acceleration (clampf (/ (* *walk-speed* (- speed (player-speed-ratio old))) (max .001f0 dt)) -22f0 22f0))
         (turn (damp (motion-state-turn prior) (/ turn 8f0) 9f0 dt))
         (lean (damp (motion-state-lean prior) (/ acceleration 22f0) 8f0 dt))
         (feet nil) (touch nil) (phase (motion-state-phase prior))
         (front 0f0) (back 0f0) (left 0f0) (right 0f0))
    (multiple-value-bind (cycle duty trot run) (motion-gait-parameters speed)
      (when walking (setf phase (mod (+ phase (/ dist cycle)) 1f0)))
      (when on-floor
        (let* ((forward (if (> speed .08f0) (v3-norm (player-vel new)) (v3-from-yaw yaw)))
               (span (* .5f0 cycle duty)) (old-feet (motion-state-feet prior)))
          (dotimes (i 4)
            (multiple-value-bind (neutral floor) (motion-neutral-center pos yaw i terrain waterwalk)
              (if (< i 2) (incf front floor) (incf back floor))
              (if (evenp i) (incf left floor) (incf right floor))
              (let ((old-foot (pop old-feet)))
                (multiple-value-bind (stance swing) (gait-sample (+ phase (motion-foot-offset i trot run)) duty)
                  (if walking
                      (multiple-value-bind (foot step)
                          (motion-walking-foot terrain neutral old-foot waterwalk stance swing cycle duty span run forward)
                        (when step (setf touch t))
                        (push foot feet))
                      (push (motion-standing-foot terrain neutral floor old-foot waterwalk dt) feet)))))))))
    (let* ((pitch (if on-floor (clampf (- (atan (* .5f0 (- front back)) .44f0)) -.32f0 .32f0) 0f0))
           (roll (if on-floor (clampf (atan (* .5f0 (- left right)) .41f0) -.28f0 .28f0) 0f0))
           (offset (if on-floor (clampf (- (* .25f0 (+ front back)) (v3-y pos)) -.075f0 .075f0) 0f0))
           ;; A diagonal pair is one audible beat, not two simultaneous dust
           ;; bursts. Keep the serial monotonic across a landing/teleport.
           (beat (and walking touch (> (- time (motion-state-last-step prior)) .095f0))))
      (player-with new :motion
        (make-motion-state :phase phase :feet (nreverse feet)
          :turn turn :lean lean
          :slope-pitch (damp (motion-state-slope-pitch prior) pitch 15f0 dt)
          :slope-roll (damp (motion-state-slope-roll prior) roll 15f0 dt)
          :support-offset (damp (motion-state-support-offset prior) offset 15f0 dt)
          :contact-serial (+ (motion-state-contact-serial prior) (if beat 1 0))
          :last-step (if beat time (motion-state-last-step prior)))))))
(defun motion-footfall-p (old new)
  (and (player-motion old) (player-motion new) (player-grounded new)
       (/= (motion-state-contact-serial (player-motion old)) (motion-state-contact-serial (player-motion new)))))
(defun motion-foot-targets (g pose)
  "Actual sampled ankle points and solve weights. Non-striking feet remain
   supports; a claw, drum or cast lifts its acting paw progressively."
  (let* ((p (game-player g)) (motion (player-motion p))
         (feet (and motion (motion-state-feet motion))) (action (player-action p))
         (air (player-air01 p)) (cast (player-cast01 p))
         (progress (player-progress p (game-time g)))
         (combo (player-combo p)) (spin (and (eq action :slash) (= combo 3)))
         (release (window progress 0f0 .12f0 .77f0 1f0))
         (ground (* (- 1f0 air)
                    (case action (:roll 0f0) (:hurt (- 1f0 (* .65f0 release)))
                          (:slash (if spin (- 1f0 release) 1f0)) (otherwise 1f0)))))
    (when (and feet (player-grounded p))
      (loop for f in feet for i from 0
            for front = (< i 2)
            for acting-paw = (and front (eq action :slash) (= i (if (= combo 2) 0 1)))
            for free = (if front
                           (* (- 1f0 cast) (- 1f0 (saturate (tpose-hand-contact pose)))
                              (cond ((eq (game-mode g) :talk) 0f0)
                                    ((eq action :drum) (- 1f0 release))
                                    (acting-paw (- 1f0 release))
                                    (t 1f0))) 1f0)
            collect (cons (paw-contact-point f) (* ground free))))))
