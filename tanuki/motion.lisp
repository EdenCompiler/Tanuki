;;;; Poko's contact rig: distance-normalized cycle, independent world-space
;;;; paw anchors, terrain sampling, inertial weight shifts. Simulation state
;;;; remains immutable; the renderer solves each fixed-length limb.
(in-package :tanuki)

(define-record paw-contact
  (point (v3 0 0 0)) (origin (v3 0 0 0)) (stance nil))
(define-record motion-state
  (phase 0.0 :type single-float) (feet nil)
  (turn 0.0 :type single-float) (lean 0.0 :type single-float)
  (contact-serial 0 :type fixnum) (last-step 0.0 :type single-float))
(defparameter +poko-paw-bases+
  #((.21 .40) (-.21 .40) (.20 -.04) (-.20 -.04)))
(defun motion-ground (terrain x z waterwalk)
  (let ((y (terrain-height terrain x z)))
    (if waterwalk (max y *wade-limit*) y)))
(defun motion-paw-height (terrain x z waterwalk)
  ;; Contact is a small sole, not an infinitesimal point. Sampling around
  ;; it prevents toes from cutting into the uphill triangle.
  (+ .065f0 (max (motion-ground terrain x z waterwalk)
                 (motion-ground terrain (+ x .075f0) z waterwalk)
                 (motion-ground terrain (- x .075f0) z waterwalk)
                 (motion-ground terrain x (+ z .095f0) waterwalk)
                 (motion-ground terrain x (- z .095f0) waterwalk))))
(defun motion-neutral (pos yaw i terrain waterwalk)
  (let* ((base (aref +poko-paw-bases+ i))
         (p (v3+ pos (v3-rotate-y (v3 (first base) 0 (second base)) yaw))))
    (v3 (v3-x p) (motion-paw-height terrain (v3-x p) (v3-z p) waterwalk) (v3-z p))))
(defun motion-on-ground (terrain p waterwalk &optional (lift 0.0))
  (v3 (v3-x p) (+ lift (motion-paw-height terrain (v3-x p) (v3-z p) waterwalk)) (v3-z p)))
(defun motion-delta-angle (a b) (atan (sin (- a b)) (cos (- a b))))
(defun motion-update (old new terrain time dt waterwalk)
  "Plant four paws at contact, hold the absolute point throughout stance.
A swing returns the paw through a lifted curve. A large turn, teleport or
unreachable target releases it rather than stretching limbs unnaturally."
  (let* ((prior (player-motion old)) (pos (player-pos new)) (yaw (player-yaw new))
         (dist (xz-distance pos (player-pos old)))
         (reset (or (null prior) (> dist 1.20) (not (player-grounded old))))
         (prior (if reset (make-motion-state :last-step time) prior))
         (speed (player-speed-ratio new)) (run (saturate (/ (- speed .85) .8)))
         (cycle (lerpf 1.02 1.68 run)) (duty (lerpf .36 .22 run))
         (phase (mod (+ (motion-state-phase prior) (/ dist cycle)) 1.0))
         (walking (and (player-grounded new) (eq (player-action new) :none) (< (player-cast01 new) .2) (> speed .08)))
         (forward (if (> speed .08) (v3-norm (player-vel new)) (v3-from-yaw yaw)))
         (span (* .5 cycle duty)) (feet nil) (touch nil))
    (dotimes (i 4)
      (let* ((neutral (motion-neutral pos yaw i terrain waterwalk))
             (old-foot (and (motion-state-feet prior) (nth i (motion-state-feet prior))))
             (offset (case i (0 0.0) (1 (lerpf .5 .14 run)) (2 .5) (3 (lerpf 0.0 .64 run))))
             (u (mod (+ phase offset) 1.0)))
        (multiple-value-bind (stance swing) (gait-sample u duty)
          (let* ((lead (motion-on-ground terrain (v3+ neutral (v3* forward span)) waterwalk))
                 (point
                   (cond
                     ((not walking)
                      ;; settle promptly, with no residual airborne paw at rest
                      (motion-on-ground terrain
                        (if (and old-foot (player-grounded new))
                            (v3-lerp (paw-contact-point old-foot) neutral (- 1.0 (exp (* -24.0 dt))))
                            neutral) waterwalk))
                     (stance
                      (let ((previous (and old-foot (paw-contact-point old-foot))))
                        (cond ((and old-foot (paw-contact-stance old-foot) (< (xz-distance previous neutral) .25)) previous)
                              (t (setf touch t)
                                 (motion-on-ground terrain
                                   (if (and previous (< (xz-distance previous lead) .15)) previous lead) waterwalk)))))
                     (t (let* ((start (if old-foot
                                         (if (paw-contact-stance old-foot) (paw-contact-point old-foot) (paw-contact-origin old-foot))
                                         (v3- neutral (v3* forward span))))
                               (p (v3-smoothstep start lead swing)))
                          (motion-on-ground terrain p waterwalk (* (lerpf .105 .17 run) (sin (* +pi+ swing))))))))
                 (origin (if (or (not walking) stance (null old-foot)) point
                             (if (paw-contact-stance old-foot) (paw-contact-point old-foot) (paw-contact-origin old-foot)))))
            (push (make-paw-contact :point point :origin origin :stance (and walking stance)) feet)))))
    (let* ((turn (clampf (/ (motion-delta-angle yaw (player-yaw old)) (max .001 dt)) -8.0 8.0))
           (acceleration (clampf (/ (- (v3-len (player-vel new)) (v3-len (player-vel old))) (max .001 dt)) -22.0 22.0))
           ;; Several diagonal feet can contact in the same frame; coalesce
           ;; footfall sounds/dust into at most one beat every .13 seconds.
           (beat (and walking touch (> (- time (motion-state-last-step prior)) .13))))
      (player-with new :motion (make-motion-state :phase phase :feet (nreverse feet)
                                :turn (damp (motion-state-turn prior) (/ turn 8.0) 9.0 dt)
                                :lean (damp (motion-state-lean prior) (/ acceleration 22.0) 8.0 dt)
                                :contact-serial (+ (motion-state-contact-serial prior) (if beat 1 0))
                                :last-step (if beat time (motion-state-last-step prior)))))))
(defun motion-footfall-p (old new)
  (and (player-motion old) (player-motion new) (player-grounded new)
       (/= (motion-state-contact-serial (player-motion old)) (motion-state-contact-serial (player-motion new)))))
(defun motion-foot-targets (g pose)
  "Return actual sampled ankle points and solve weights for the posed model.
Actions own the forepaws; planted hind paws support rear-up motions."
  (let* ((p (game-player g)) (motion (player-motion p))
         (feet (and motion (motion-state-feet motion)))
         (action (player-action p)) (air (player-air01 p)) (cast (player-cast01 p))
         (spin (and (eq action :slash) (= (player-combo p) 3)))
         (goal (case action (:roll 0.0) (:hurt .45) (:slash .75) (:drum 1.0) (otherwise 1.0)))
         (ground (* (- 1.0 air) (if spin 0.0 goal))))
    (when (and feet (player-grounded p))
      (loop for f in feet for i from 0
            collect (cons (paw-contact-point f)
                          (* ground (if (< i 2)
                                        (* (- 1.0 cast) (- 1.0 (tpose-hand-contact pose))
                                           (if (or (eq action :slash) (eq action :drum) (eq (game-mode g) :talk)) 0.0 1.0))
                                        1.0)))))))
