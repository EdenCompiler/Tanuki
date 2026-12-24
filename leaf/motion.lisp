;;;; motion.lisp — reusable analytic two-link IK, contact gait and pose helpers.
(in-package :leaf)
(export-api solve-two-bone-ik gait-sample)

(defun solve-two-bone-ik (hip target pole upper lower)
  "Return knee, reachable ankle, and whether TARGET needed clamping. POLE is
   a point selecting the bend plane. Bone lengths stay exact for unreachable
   targets, near-zero separation, and collinear poles. Pure, no skeleton state."
  (let* ((delta (v3- target hip)) (raw (v3-len delta))
         (axis (if (> raw 1f-5) (v3* delta (/ 1.0 raw)) (v3 0 -1 0)))
         (lo (+ (abs (- upper lower)) 1f-5)) (hi (- (+ upper lower) 1f-5))
         (d (clampf raw lo hi))
         (p (v3- pole hip)) (projected (v3- p (v3* axis (v3-dot p axis))))
         (bend (if (> (v3-len2 projected) 1f-8) (v3-norm projected)
                   (v3-norm (v3-cross axis (if (< (abs (v3-z axis)) .8) (v3 0 0 1) (v3 1 0 0))))))
         (along (/ (+ (* upper upper) (* d d) (- (* lower lower))) (* 2.0 d)))
         (height (sqrt (max 0.0 (- (* upper upper) (* along along)))))
         (knee (v3+ hip (v3+ (v3* axis along) (v3* bend height)))))
    (values knee (v3+ hip (v3* axis d)) (> (abs (- d raw)) 1f-4))))

(defun gait-sample (phase duty)
  "Normalized phase -> (values stance? swing-progress). The contact portion
   has no vertical oscillation; swing progress is continuous across recovery."
  (let* ((u (mod phase 1.0)) (d (clampf duty .05 .95)))
    (if (< u d) (values t 0.0) (values nil (/ (- u d) (- 1.0 d))))))

(export-api stride-target secondary-wave)
(defun stride-target (cycle duty stride lift &optional (amount 1.0))
  "A continuous stance-to-swing foot target. CYCLE is travelled distance /
   stride length, not wall time. Forward lift is zero throughout contact."
  (let* ((u (mod cycle 1.0)) (d (clampf duty .1 .9))
         (swing (>= u d)) (p (if swing (/ (- u d) (- 1.0 d)) (/ u d))))
    (v3 0.0 (* amount lift (if swing (expt (sin (* +pi+ p)) 2) 0.0))
        (* amount stride (if swing (lerpf -1.0 1.0 (smoothstep 0.0 1.0 p)) (lerpf 1.0 -1.0 p))))))
(defun secondary-wave (clock amplitude frequency &optional (lag 0.0))
  "Small analytic follow-through for successive joints; phase lag propagates motion down a chain."
  (* amplitude (sin (- (* clock frequency) lag))))

(export-api make-motion-track sample-motion-track motion-track-duration)

(defstruct (motion-track (:constructor %motion-track))
  (times #() :type vector) (values #() :type vector)
  (duration 0f0 :type single-float) (kind :scalar) (looping nil))

(defun make-motion-track (keys &key (kind :scalar) looping)
  "Immutable animation channel of sorted (time value) keys. Supports scalar,
V3 translation/scale and quaternion rotation, with looping or endpoint clamp."
  (unless (and (consp keys) (member kind '(:scalar :vector :rotation)))
    (error "Animation channel needs keys and a supported kind."))
  (let ((times (coerce (mapcar (lambda (k) (float (first k) 1f0)) keys) 'vector))
        (values (coerce (mapcar #'second keys) 'vector)))
    (unless (and (>= (aref times 0) 0f0)
                 (loop for i from 1 below (length times) always (> (aref times i) (aref times (1- i)))))
      (error "Animation key times must be strictly increasing and nonnegative."))
    (%motion-track :times times :values values :duration (aref times (1- (length times)))
                   :kind kind :looping looping)))

(defun sample-motion-track (track seconds &key (easing :linear))
  "Evaluate by binary search, shortest-arc quaternion interpolation, and
optional cubic easing. Loops retain their explicit first/last pose."
  (let* ((times (motion-track-times track)) (values (motion-track-values track))
         (end (motion-track-duration track)) (n (length times))
         (start (aref times 0))
         (x (if (and (motion-track-looping track) (> end start))
                (+ start (mod (- (float seconds 1f0) start) (- end start))) (float seconds 1f0))))
    (cond ((<= x start) (aref values 0))
          ((>= x end) (aref values (1- n)))
          (t (let ((lo 0) (hi (1- n)))
               (loop while (> (- hi lo) 1) for mid = (floor (+ lo hi) 2)
                     do (if (<= (aref times mid) x) (setf lo mid) (setf hi mid)))
               (let* ((u (/ (- x (aref times lo)) (- (aref times hi) (aref times lo))))
                      (u (ecase easing (:linear u) (:smooth (smoothstep 0f0 1f0 u))))
                      (a (aref values lo)) (b (aref values hi)))
                 (ecase (motion-track-kind track)
                   (:scalar (lerpf (float a 1f0) (float b 1f0) u))
                   (:vector (v3-lerp a b u))
                   (:rotation (quat-slerp a b u)))))))))
