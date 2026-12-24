;;;; player.lisp — movement, actions and camera as pure functions of (state, input, dt).
;;;; Nothing here touches the world's entities; the terrain and colliders arrive as arguments.
;;;;
;;;; The tanuki is always in one ACTION: nothing, a claw SLASH (three in a combo), the belly
;;;; DRUM, a dodge ROLL or a HURT flinch. An action is just (name, start time): how far through
;;;; it we are is (time - start) / duration, so there is no timer to tick and the animation and
;;;; the hit detection read the very same numbers.

(in-package :tanuki)

(define-record player
  "The tanuki. POS has an absolute height (y). STRIDE advances with distance, driving leg swing.
ACTION/ACTION-AT say what it is doing and since when. CAST01, AIR01 and GLIDE01 are eased 0..1 blends that
the animation reads; IDLE-FOR is how long it has stood still. BUFFERED is a button pressed a moment too early (:attack :drum :dodge or
:jump) and BUFFERED-AT when: the press is kept for a few hundredths of a second and carried out the moment the tanuki can. GROUNDED-AT
is when its feet last touched the ground, which is what gives a jump a moment of grace after walking off a ledge."
  (pos (v3 0 0 8) :type v3) (vel (v3 0 0 0) :type v3) (yaw 3.14159 :type single-float)
  (vy 0.0 :type single-float) (grounded t) (stride 0.0 :type single-float)
  (action :none) (action-at -10.0 :type single-float)
  (combo 0 :type fixnum) (combo-until -1.0 :type single-float)
  (roll-dir (v3 0 0 1) :type v3) (invuln-until -1.0 :type single-float) (drum-ready-at 0.0 :type single-float)
  (landed-at -10.0 :type single-float) (idle-for 0.0 :type single-float)
  (cast01 0.0 :type single-float) (air01 0.0 :type single-float) (glide01 0.0 :type single-float)
  (motion nil)
  (kinetic-drift (v3 0 0 0) :type v3)
  (buffered :none) (buffered-at -10.0 :type single-float) (grounded-at 0.0 :type single-float))

(define-record rig
  "The orbit camera. CLOSENESS eases toward 1 while the mandala is open."
  (yaw 0.0 :type single-float) (pitch 0.38 :type single-float) (closeness 0.0 :type single-float)
  (focus (v3 0 1 8) :type v3))

(defparameter *walk-speed* 7.0)
(defparameter *run-speed* 11.5)
(defparameter *roll-speed* 13.5)
(defparameter *gravity* -26.0)
(defparameter *jump-speed* 8.5)
(defparameter *glide-fall* 1.7 "The fastest the tanuki sinks while the leaf is open.")
(defparameter *glide-speed* 11.0 "How fast it sails while gliding.")
(defparameter *wade-limit* -1.2 "Terrain below this height is water the tanuki will not enter.")
(defparameter *drum-cooldown* 3.2 "Seconds before the belly can be drummed again.")
(defparameter *roll-iframes* 0.33 "Seconds of invulnerability a dodge roll gives.")
(defparameter *action-buffer* 0.22 "How long a claw, drum or roll pressed too early waits to be carried out.")
(defparameter *jump-buffer* 0.14 "How long a jump pressed just before landing waits for the ground.")
(defparameter *coyote-time* 0.10 "How long after leaving the ground the tanuki can still jump.")

(defun move-wish (input cam-yaw)
  "Input + camera yaw -> a world-space (values wx wz) of length <= 1."
  (let* ((fwd (- (if (input-held-p input :forward) 1.0 0.0) (if (input-held-p input :back) 1.0 0.0)))
         (rgt (- (if (input-held-p input :strafe-right) 1.0 0.0) (if (input-held-p input :strafe-left) 1.0 0.0)))
         (fx (- (sin cam-yaw))) (fz (- (cos cam-yaw)))      ; where the camera looks
         (rx (cos cam-yaw)) (rz (- (sin cam-yaw)))          ; camera's right
         (wx (+ (* fx fwd) (* rx rgt))) (wz (+ (* fz fwd) (* rz rgt)))
         (len (sqrt (+ (* wx wx) (* wz wz)))))
    (if (> len 1.0) (values (/ wx len) (/ wz len)) (values wx wz))))

;;; --- Actions -------------------------------------------------------------------------------------------------------

(defparameter +action-seconds+ '(:slash 0.36 :drum 0.95 :roll 0.50 :hurt 0.38 :none 0.0)
  "How long each player action lasts.")
(defparameter +strike-points+ '(:slash 0.38 :drum 0.62) "How far through an action its blow lands.")

(defun action-seconds (action) (getf +action-seconds+ action 0.0))

(defun player-vulnerable-p (player time) (> time (player-invuln-until player)))
(defun player-busy-p (player) (not (eq (player-action player) :none)))

(defun action-done-p (player time)
  (and (player-busy-p player) (>= (- time (player-action-at player)) (action-seconds (player-action player)))))

(defun player-progress (player time)
  (let ((d (action-seconds (player-action player))))
    (if (<= d 0.0) 1.0 (saturate (/ (- time (player-action-at player)) d)))))

(defun action-strike (player time dt)
  "PURE: :SLASH or :DRUM on the one step in which the blow lands, else NIL."
  (let* ((action (player-action player)) (point (getf +strike-points+ action)) (d (action-seconds action)))
    (when (and point (> d 0.0))
      (let ((now (/ (- time (player-action-at player)) d)) (before (/ (- time dt (player-action-at player)) d)))
        (and (< before point) (>= now point) action)))))

(defun facing-vector (yaw) (values (sin yaw) (cos yaw)))

(defun start-action (player action time &rest changes)
  (apply #'player-with player :action action :action-at time changes))

(defun next-combo (player time)
  "The slash number (1, 2 or 3) that follows the current one, or 1 if the combo has lapsed."
  (if (or (eq (player-action player) :slash) (< time (player-combo-until player)))
      (1+ (mod (player-combo player) 3))
      1))

(defun fresh-wish (input)
  "The action key pressed on this very step, the most urgent first: :DODGE, :DRUM, :ATTACK, :JUMP. NIL if none was."
  (cond ((input-pressed-p input :dodge) :dodge) ((input-pressed-p input :drum) :drum)
        ((input-pressed-p input :attack) :attack) ((input-pressed-p input :jump) :jump)))

(defun buffer-window (kind) (if (eq kind :jump) *jump-buffer* *action-buffer*))

(defun buffered-wish (player time)
  "The action asked for a moment ago and not yet carried out, or NIL once the press has gone stale."
  (let ((kind (player-buffered player)))
    (and (not (eq kind :none)) (< (- time (player-buffered-at player)) (buffer-window kind)) kind)))

(defun current-wish (player input time)
  "What the player wants to do now: the key pressed this step, or else the one kept from a moment ago."
  (or (fresh-wish input) (buffered-wish player time)))

(defun try-start-action (player wish time wish-x wish-z aim)
  "Begin a roll, drum or slash if WISH (see CURRENT-WISH) asks for one and the current action allows it."
  (let* ((action (player-action player)) (progress (player-progress player time))
         (free (eq action :none)) (cancelable (and (eq action :slash) (> progress 0.5))))
    (cond ((and (eq wish :dodge) (and (player-grounded player) (or free cancelable)))
           (let* ((len (sqrt (+ (* wish-x wish-x) (* wish-z wish-z))))
                  (dir (if (> len 0.2) (v3 (/ wish-x len) 0.0 (/ wish-z len))
                           (multiple-value-bind (fx fz) (facing-vector (player-yaw player)) (v3 fx 0.0 fz)))))
             (start-action player :roll time :roll-dir dir :invuln-until (max (player-invuln-until player) (+ time *roll-iframes*))
                                             :yaw (atan (v3-x dir) (v3-z dir)))))
          ((and (eq wish :drum) free (player-grounded player) (>= time (player-drum-ready-at player)))
           (start-action player :drum time :drum-ready-at (+ time *drum-cooldown*)))
          ((and (eq wish :attack) (or free cancelable))
           (let ((index (next-combo player time)))
             (multiple-value-bind (fx fz) (facing-vector (or aim (player-yaw player)))
               (start-action player :slash time :combo index :yaw (or aim (player-yaw player))
                                                :vel (v3 (* 5.5 fx) 0.0 (* 5.5 fz)) :kinetic-drift (v3 0 0 0)))))
          (t player))))

(defun remember-wish (player input time consumed)
  "PURE: the player with its buffer brought up to date. A wish that was carried out is forgotten; a key pressed now that could not be
carried out yet is kept, stamped with TIME; anything older stays as it was until it goes stale."
  (let ((fresh (fresh-wish input)))
    (cond (consumed (player-with player :buffered :none))
          (fresh (player-with player :buffered fresh :buffered-at time))
          (t player))))

(defun can-jump-p (player time)
  "On the ground, or only just off it (the coyote moment), and not already rising."
  (and (or (player-grounded player) (< (- time (player-grounded-at player)) *coyote-time*))
       (<= (player-vy player) 0.5)))

(defun player-hurt (player time from-x from-z &key (knock 9.0) (invulnerable 1.1))
  "PURE: the tanuki flinches away from (FROM-X, FROM-Z)."
  (let* ((pos (player-pos player)) (dx (- (v3-x pos) from-x)) (dz (- (v3-z pos) from-z))
         (len (max 0.05 (sqrt (+ (* dx dx) (* dz dz))))))
    (start-action player :hurt time :invuln-until (+ time invulnerable)
                                    :vel (v3 (* knock (/ dx len)) 0.0 (* knock (/ dz len))) :kinetic-drift (v3 0 0 0))))

;;; --- Stepping ----------------------------------------------------------------------------------------------------------

(defun clamp-to-circle (x z cx cz radius)
  "Keep (X,Z) inside the circle; returns (values x' z')."
  (let* ((dx (- x cx)) (dz (- z cz)) (d (sqrt (+ (* dx dx) (* dz dz)))))
    (if (> d radius) (values (+ cx (* dx (/ radius d))) (+ cz (* dz (/ radius d)))) (values x z))))

(defun gliding-p (player input glide enabled)
  "Is the tanuki sailing on its leaf? It must have learned how (GLIDE), be past the top of a leap or fall, and hold JUMP."
  (and glide enabled (not (player-grounded player)) (eq (player-action player) :none)
       (input-held-p input :jump) (< (player-vy player) 1.0)))

(defun roll-pace (progress)
  "A committed roll accelerates into the tumble, then brakes on its feet.
The vulnerable recovery is slow enough to make repeated rolls a choice."
  (* *roll-speed* (lerpf .84f0 1f0 (smoothstep 0f0 .10f0 progress))
     (+ .15f0 (* .85f0 (- 1f0 (smoothstep .50f0 .96f0 progress))))))

(defun %player-step (player input cam-yaw time dt terrain colliders &key (enabled t) (casting nil) (aim nil) (arena nil) (glide nil) (waterwalk nil) (windstep nil) (gravity-scale 1.0) (mass-scale 1.0) (friction-scale 1.0) (drift (v3 0 0 0)) (contact-rig t))
  "PURE. TIME is the clock after this step. COLLIDERS is the packed circle array from PACK-CIRCLES.
ENABLED: the keys may move and act. CASTING: the tanuki is rearing up at the mandala. AIM: a yaw to
face when a claw swings. ARENA: (x z radius) the tanuki may not leave while a fight is on. GLIDE: the leaf has
been learned, so holding JUMP in the air opens it. The map's edge is a wall of mountains the tanuki cannot cross."
  (declare (ignore contact-rig))
  (multiple-value-bind (wx wz) (if enabled (move-wish input cam-yaw) (values 0.0 0.0))
    (let* ((player (if (action-done-p player time)
                       (player-with player :action :none :combo-until (if (eq (player-action player) :slash) (+ time 0.5) (player-combo-until player)))
                       player))
           (wish (and enabled (current-wish player input time)))
           (began (player-action-at player))
           (player (if enabled (try-start-action player wish time wx wz aim) player))
           (started (/= (player-action-at player) began))
           (action (player-action player))
           (sailing (gliding-p player input (or glide windstep) enabled))
           (top (cond (sailing *glide-speed*) ((input-held-p input :run) *run-speed*) (t *walk-speed*)))
           (scale (ecase action (:none 1.0) (:slash 0.2) (:drum 0.0) (:roll 0.0) (:hurt 0.0)))
           (vel (player-vel player))
           (rolling (eq action :roll))
           (pace (if rolling (roll-pace (player-progress player time)) 0.0))
           (target-x (if rolling (* pace (v3-x (player-roll-dir player))) (* wx top scale)))
           (target-z (if rolling (* pace (v3-z (player-roll-dir player))) (* wz top scale)))
           (rate (case action (:roll 38.0) (:hurt 8.0) (:slash 10.0)
                   (t (cond ((not (player-grounded player)) 7.0)
                            ((< (+ (* wx wx) (* wz wz)) .01f0) 28f0)
                            ;; Snappy reversal without an instant velocity flip;
                            ;; ordinary acceleration keeps its existing pace.
                            ((< (+ (* wx (v3-x vel)) (* wz (v3-z vel))) -0.25f0) 27f0)
                            (t 21f0)))))
           (old-drift (player-kinetic-drift player))
           (rate (/ (* rate (if (player-grounded player) friction-scale 1.0)) mass-scale))
           (vx (+ (damp (- (v3-x vel) (v3-x old-drift)) target-x rate dt) (v3-x drift)))
           (vz (+ (damp (- (v3-z vel) (v3-z old-drift)) target-z rate dt) (v3-z drift)))
           (pos (player-pos player))
           (nx (+ (v3-x pos) (* vx dt))) (nz (+ (v3-z pos) (* vz dt)))
           (wish-x nx) (wish-z nz))
      (if (> (+ (expt (v3-x drift) 2) (expt (v3-z drift) 2)) .0001)
          ;; Extra momentum may exceed the normal movement step. Sweep
          ;; in short segments rather than testing only the final position.
          (let* ((x (v3-x pos)) (z (v3-z pos))
                 (steps (max 1 (ceiling (/ (xz-distance pos (v3 nx 0 nz)) .30))))
                 (dx (/ (- nx x) steps)) (dz (/ (- nz z) steps)))
            (dotimes (i steps)
              (multiple-value-bind (rx rz) (sweep-disc-slide x z dx dz .5 colliders)
                (when (or (< (terrain-height terrain rx rz) (if waterwalk -1e6 *wade-limit*))
                          (and (travel-crag-near-p rx rz)
                               (> (terrain-height terrain rx rz) (+ (v3-y pos) .15))))
                  (return))
                (let ((hit (> (+ (expt (- rx (+ x dx)) 2) (expt (- rz (+ z dz)) 2)) .0025)))
                  (setf x rx z rz)
                  (when hit (return)))))
            (setf nx x nz z))
          (multiple-value-setq (nx nz) (sweep-disc-slide (v3-x pos) (v3-z pos) (- nx (v3-x pos)) (- nz (v3-z pos)) 0.5 colliders)))
      (when arena (multiple-value-setq (nx nz) (clamp-to-circle nx nz (first arena) (second arena) (third arena))))
      (multiple-value-setq (nx nz) (clamp-to-circle nx nz 0.0 0.0 (world-radius terrain)))
      (let* ((next-ground (terrain-height terrain nx nz))
             (jumping-now (and enabled (eq wish :jump) (eq action :none) (can-jump-p player time)))
             ;; At the authored crag, no walking up a vertical wall. A rising
             ;; leap can pass only after the feet clear the next surface.
             (next-y (+ (v3-y pos) (* dt (if jumping-now (if windstep 19.0 *jump-speed*) (player-vy player)))))
             (cliff (and (travel-crag-near-p nx nz)
                         (or (> next-ground (+ next-y .15))
                             (and (player-grounded player) (not jumping-now)
                                  (> (- next-ground (terrain-height terrain (v3-x pos) (v3-z pos)))
                                     (+ .005 (* .82 (xz-distance pos (v3 nx 0 nz)))))))))
             (blocked (or cliff (and (not waterwalk) (< next-ground *wade-limit*)))))
        (when blocked (setf nx (v3-x pos) nz (v3-z pos) vx 0.0 vz 0.0))
        ;; Collision/arena clamps may cancel movement. Use the distance actually travelled,
        ;; not the desired velocity, so feet never run in place against a wall.
        (when (> dt 0.0)
          (setf vx (/ (- nx (v3-x pos)) dt) vz (/ (- nz (v3-z pos)) dt)))
        (let* ((ground (if waterwalk (max *wade-limit* (terrain-height terrain nx nz)) (terrain-height terrain nx nz)))
               (jumping (and enabled (eq wish :jump) (eq action :none) (can-jump-p player time)))
               (vy (cond (jumping (if windstep 19.0 *jump-speed*))
                         (sailing (max (- *glide-fall*) (+ (player-vy player) (* *gravity* (if windstep (max 1.0 gravity-scale) gravity-scale) dt))))
                         (t (+ (player-vy player) (* *gravity* (if windstep (max 1.0 gravity-scale) gravity-scale) dt)))))
               (y (+ (v3-y pos) (* vy dt)))
               (on-ground (<= y ground))
               (speed2 (+ (* vx vx) (* vz vz)))
               (moving (> speed2 0.25))
               (turn-free (member action '(:none)))
               (landing (and on-ground (not (player-grounded player)) (< (player-vy player) -3.0))))
          (player-with (if enabled (remember-wish player input time (or started jumping)) player)
                       :pos (v3 nx (max y ground) nz) :vel (v3 vx 0.0 vz)
                       :kinetic-drift (if (or blocked (> (+ (expt (- nx wish-x) 2) (expt (- nz wish-z) 2)) .0025))
                                          (v3 0 0 0) drift)
                       :vy (if on-ground 0.0 vy) :grounded on-ground
                       :yaw (if (and moving turn-free)
                                (lerp-angle (player-yaw player) (atan vx vz) (- 1.0 (exp (* -23.0 dt))))
                                (player-yaw player))
                       :stride (+ (player-stride player) (* dt (sqrt speed2)))
                       :landed-at (if landing time (player-landed-at player))
                       :grounded-at (cond (jumping -10.0) (on-ground time) (t (player-grounded-at player)))
                       :idle-for (if (and enabled (not casting) on-ground (eq action :none) (not moving)) (+ (player-idle-for player) dt) 0.0)
                       :cast01 (damp (player-cast01 player) (if casting 1.0 0.0) 7.0 dt)
                        :air01 (damp (player-air01 player) (if on-ground 0f0 1f0)
                                    (cond (on-ground 22f0) ((> vy 1f0) 26f0) (t 19f0)) dt)
                       :glide01 (damp (player-glide01 player) (if (and sailing (not on-ground)) 1.0 0.0) 9.0 dt)))))))

(defun player-step (player input cam-yaw time dt terrain colliders &rest options)
  "Physics first; then update immutable contact points from realized displacement."
  (let ((next (apply #'%player-step player input cam-yaw time dt terrain colliders options)))
    (motion-update player next terrain time dt (getf options :waterwalk)
                   (getf options :contact-rig t))))

(defun player-hold (player input time dt)
  "PURE: hit-stop. The tanuki holds its breath for DT seconds: it neither moves nor slows down, and everything it is timing (the blow it is
swinging, the roll's invulnerability, the combo window, the drum's cooldown, the buffered key, its feet on the ground) is carried
forward by DT, so when the world moves again the tanuki carries on exactly where it stopped. A key pressed meanwhile is kept in the buffer."
  (flet ((later (stamp) (+ stamp dt)) (still-to-come (stamp) (if (> stamp time) (+ stamp dt) stamp)))
    (remember-wish (player-with player
                                :action-at (later (player-action-at player)) :landed-at (later (player-landed-at player))
                                :buffered-at (later (player-buffered-at player)) :grounded-at (later (player-grounded-at player))
                                :invuln-until (still-to-come (player-invuln-until player)) :combo-until (still-to-come (player-combo-until player))
                                :drum-ready-at (still-to-come (player-drum-ready-at player)))
                   input time nil)))

(defun player-speed-ratio (player)
  "Ground speed as a multiple of walking speed (1 = walking, ~1.6 = running)."
  (/ (sqrt (+ (expt (v3-x (player-vel player)) 2) (expt (v3-z (player-vel player)) 2))) *walk-speed*))

;;; --- The camera --------------------------------------------------------------------------------------------------------

(defun rig-look (rig input dt casting)
  "PURE: the rig turned by the mouse and the arrow keys, and nothing else. It is what still works while the world is held in hit-stop."
  (let ((turn (+ (* -0.0042 (input-mouse-dx input))
                 (if casting 0.0 (* dt 1.8 (- (if (input-held-p input :left) 1.0 0.0) (if (input-held-p input :right) 1.0 0.0))))))
        (tilt (+ (* 0.0035 (input-mouse-dy input))
                 (if casting 0.0 (* dt 1.0 (- (if (input-held-p input :down) 1.0 0.0) (if (input-held-p input :up) 1.0 0.0)))))))
    (rig-with rig :yaw (+ (rig-yaw rig) turn) :pitch (clampf (+ (rig-pitch rig) tilt) 0.08 1.1))))

(defun rig-step (rig input dt player-pos casting terrain)
  "PURE. Orbit with mouse or arrow keys, follow the player with a critically damped spring-ish ease.
TERRAIN is accepted so a mod's camera could keep clear of hills; the stock rig does not need it."
  (declare (ignore terrain))
  (let* ((rig (rig-look rig input dt casting))
         (c (damp (rig-closeness rig) (if casting 1.0 0.0) 4.0 dt))
         (target (v3 (v3-x player-pos) (+ (v3-y player-pos) (lerpf 1.5 2.3 c)) (v3-z player-pos))))
    (rig-with rig :closeness c
                  :focus (v3 (damp (v3-x (rig-focus rig)) (v3-x target) 8.0 dt) (damp (v3-y (rig-focus rig)) (v3-y target) 6.0 dt)
                             (damp (v3-z (rig-focus rig)) (v3-z target) 8.0 dt)))))

(defparameter *base-fov* 0.85 "The lens, in radians, when the tanuki walks or stands.")
(defparameter *fov-kick* 0.07 "How much wider the lens opens at a full dash, so speed is felt in the edges of the picture.")
(defparameter *landing-dip* 0.30 "How far the camera sinks, in paces, when the tanuki lands hard.")

(defun speed-kick (ratio)
  "0..1: how much of the dash the tanuki is in, from PLAYER-SPEED-RATIO (1 is a walk, nothing; about 1.9, a roll, everything)."
  (smoothstep 1.1 1.9 ratio))

(defun landing-dip (since)
  "How far (in paces) the camera is sunk SINCE seconds after a hard landing: a quick dip that eases back."
  (if (< -0.01 since 0.7) (* *landing-dip* (exp (* -11.0 (max 0.0 since))) (smoothstep 0.0 0.04 since)) 0.0))

(defun rig-camera (rig terrain &key (shake 0.0) (time 0.0) (speed 1.0) (since-landing 99.0))
  "PURE: the rig as a Leaf CAMERA, kept above the ground. SHAKE (0..1) jostles it for hits. SPEED (the tanuki's speed as a multiple of a
walk) opens the lens a little; SINCE-LANDING (seconds) makes the camera dip when the tanuki lands."
  (let* ((c (rig-closeness rig)) (dist (lerpf 11.0 11.5 c)) (pitch (lerpf (rig-pitch rig) 0.2 (* 0.8 c)))
         (f (let ((f (rig-focus rig))) (v3 (v3-x f) (- (v3-y f) (landing-dip since-landing)) (v3-z f))))
         (jx (* 0.35 shake (sin (* time 71.0)))) (jy (* 0.25 shake (sin (* time 97.0 ))))
         (eye (v3 (+ (v3-x f) (* dist (cos pitch) (sin (rig-yaw rig))) jx)
                  (+ (v3-y f) (* dist (sin pitch)) jy)
                  (+ (v3-z f) (* dist (cos pitch) (cos (rig-yaw rig)))))))
    (make-camera :eye (v3 (v3-x eye) (max (v3-y eye) (+ 0.8 (terrain-height terrain (v3-x eye) (v3-z eye)))) (v3-z eye))
                 :target f :fov (+ *base-fov* (* *fov-kick* (speed-kick speed))))))
