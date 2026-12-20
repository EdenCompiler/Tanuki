;;;; Tests for how the game feels: a button pressed a little early is not lost, a jump has a moment of grace, a blow that connects holds
;;;; the world still, the camera looks ahead and dips, feet raise dust. Same style as tanuki-tests.lisp, whose helpers it uses.

(in-package :tanuki-tests)

;;; --- Helpers -----------------------------------------------------------------------------------------------------------------------

(defun pstep (g player input time &optional (dt 0.016))
  "The PLAYER after one step at clock TIME in the quiet game G."
  (tk-call "PLAYER-STEP" player input 0.0 time dt (tk-call "GAME-TERRAIN" g) (tk-call "GAME-COLLIDERS" g)))

(defun pressing (&rest keys) "An input snapshot in which KEYS were newly pressed." (apply (tk "KEY-INPUT") (keymap) keys))
(defun nothing () "An input snapshot in which nothing is pressed." (tk-call "INITIAL-INPUT" (keymap)))

(defun coast (g player time frames)
  "(values player time) after FRAMES steps of a sixtieth of a second with no key pressed."
  (dotimes (i frames (values player time))
    (incf time 0.016)
    (setf player (pstep g player (nothing) time))))

(defun player-field (name player) (funcall (tk (format nil "PLAYER-~A" name)) player))

;;; --- Buffered presses -----------------------------------------------------------------------------------------------------------

(deftest a-claw-pressed-too-early-is-kept
  (let* ((g (fresh-game)) (first-claw (pstep g (tk-call "GAME-PLAYER" g) (pressing #\F) 1.0))
         (early (pstep g first-claw (pressing #\F) 1.05)))
    (check= :slash (player-field "ACTION" early))
    (check= 1 (player-field "COMBO" early))                       ; the second press could not chain yet ...
    (check= :attack (player-field "BUFFERED" early))              ; ... so the tanuki remembers it
    (let ((later (coast g early 1.05 20)))                         ; no key is pressed again, and the second claw still follows
      (check= 2 (player-field "COMBO" later))
      (check= :none (player-field "BUFFERED" later)))))

(deftest a-press-from-long-ago-is-forgotten
  (let* ((g (fresh-game)) (drumming (pstep g (tk-call "GAME-PLAYER" g) (pressing #\V) 1.0))
         (early (pstep g drumming (pressing #\F) 1.1)))
    (check= :drum (player-field "ACTION" early))
    (check= :attack (player-field "BUFFERED" early))
    (let ((over (coast g early 1.1 80)))                          ; the drum ends at 1.95: the press is a second old by then
      (check= :none (player-field "ACTION" over))
      (check= 0 (player-field "COMBO" over)))))

(deftest a-roll-pressed-during-a-claw-comes-out-as-soon-as-it-may
  (let* ((g (fresh-game)) (claw (pstep g (tk-call "GAME-PLAYER" g) (pressing #\F) 1.0))
         (early (pstep g claw (pressing #\C) 1.02)))             ; a roll may not cut a claw short until it is nearly a third through
    (check= :slash (player-field "ACTION" early))
    (let ((later (coast g early 1.02 12)))
      (check= :roll (player-field "ACTION" later)))))

(deftest keys-pressed-while-the-keys-are-off-are-not-kept
  (let* ((g (fresh-game)) (p (tk-call "PLAYER-STEP" (tk-call "GAME-PLAYER" g) (pressing #\F) 0.0 1.0 0.016
                                      (tk-call "GAME-TERRAIN" g) (tk-call "GAME-COLLIDERS" g) :enabled nil)))
    (check= :none (player-field "BUFFERED" p))))

;;; --- Jumping --------------------------------------------------------------------------------------------------------------------

(defun airborne (g height vy grounded-at)
  "The quiet game's tanuki HEIGHT paces above the ground, moving at VY, whose feet last touched the ground at GROUNDED-AT."
  (let* ((p (tk-call "GAME-PLAYER" g)) (pos (player-field "POS" p)))
    (tk-call "PLAYER-WITH" p :pos (v3 (v3-x pos) (+ (v3-y pos) height) (v3-z pos)) :grounded nil :vy vy :grounded-at grounded-at)))

(deftest a-jump-has-a-moment-of-grace-after-the-edge
  (let ((g (fresh-game)))
    (check (> (player-field "VY" (pstep g (airborne g 0.4 -2.0 4.95) (pressing 32) 5.0)) 5.0))    ; fifty milliseconds off the ground: it jumps
    (check (< (player-field "VY" (pstep g (airborne g 0.4 -2.0 4.70) (pressing 32) 5.0)) 0.0))))  ; three tenths: too late

(deftest a-jump-pressed-just-before-landing-waits-for-the-ground
  (let* ((g (fresh-game)) (falling (airborne g 0.3 -8.0 4.0)) (p (pstep g falling (pressing 32) 5.0)) (time 5.0) (best 0.0))
    (check= :jump (player-field "BUFFERED" p))
    (dotimes (i 10)
      (incf time 0.016) (setf p (pstep g p (nothing) time)) (setf best (max best (player-field "VY" p))))
    (check (> best 5.0))))

(deftest there-is-no-double-jump
  (let* ((g (fresh-game)) (p (pstep g (tk-call "GAME-PLAYER" g) (pressing 32) 5.0)) (time 5.0))
    (check (> (player-field "VY" p) 8.0))
    (dotimes (i 3) (incf time 0.016) (setf p (pstep g p (nothing) time)))
    (let ((rising (player-field "VY" p)))
      (setf p (pstep g p (pressing 32) (+ time 0.016)))
      (check (< (player-field "VY" p) rising)))))

;;; --- Hit-stop -------------------------------------------------------------------------------------------------------------------

(deftest hit-stop-holds-the-tanuki-exactly
  (let* ((g (fresh-game))
         (p (tk-call "PLAYER-WITH" (tk-call "GAME-PLAYER" g) :action :slash :action-at 1.0 :combo 1 :vel (v3 5.0 0.0 0.0) :invuln-until 1.3))
         (held (tk-call "PLAYER-HOLD" p (nothing) 1.1 0.05)))
    (check-approx (v3-x (player-field "POS" p)) (v3-x (player-field "POS" held)))        ; it did not slide
    (check-approx 5.0 (v3-x (player-field "VEL" held)))                                    ; and it did not slow down
    (check-approx (tk-call "PLAYER-PROGRESS" p 1.1) (tk-call "PLAYER-PROGRESS" held 1.15)) ; the blow is exactly where it was
    (check-approx 1.35 (player-field "INVULN-UNTIL" held))                                 ; invulnerability that is still to run is not eaten
    (check= :attack (player-field "BUFFERED" (tk-call "PLAYER-HOLD" p (pressing #\F) 1.1 0.05)))))

(deftest hit-stop-does-not-grant-invulnerability-that-had-run-out
  (let* ((g (fresh-game)) (p (tk-call "PLAYER-WITH" (tk-call "GAME-PLAYER" g) :invuln-until 1.08))
         (held (tk-call "PLAYER-HOLD" p (nothing) 1.1 0.05)))
    (check-approx 1.08 (player-field "INVULN-UNTIL" held))))

(deftest the-game-holds-the-tanuki-still-during-hit-stop
  (let* ((g (fresh-game)) (time (tk-call "GAME-TIME" g))
         (p (tk-call "PLAYER-WITH" (tk-call "GAME-PLAYER" g) :action :slash :action-at time :combo 1 :vel (v3 5.0 0.0 0.0)))
         (frozen (tk-call "GAME-WITH" g :player p :freeze-until (+ time 0.5)))
         (after (idle frozen 0.1 0.05)))
    (check (tk-call "FROZEN-P" after))
    (check-approx (tk-call "PLAYER-PROGRESS" p time) (tk-call "PLAYER-PROGRESS" (tk-call "GAME-PLAYER" after) (tk-call "GAME-TIME" after)) 1f-3)
    (check-approx 5.0 (v3-x (player-field "VEL" (tk-call "GAME-PLAYER" after))) 1f-3)
    (check-approx (v3-x (player-field "POS" p)) (v3-x (player-field "POS" (tk-call "GAME-PLAYER" after))) 1f-3)))

(defun key-with-mouse (dx dy)
  (input-with (nothing) :mouse-dx dx :mouse-dy dy))

(deftest the-camera-can-still-be-turned-during-hit-stop
  (let* ((rig (tk-call "MAKE-RIG" :yaw 0.0)) (turned (tk-call "RIG-LOOK" rig (key-with-mouse 100.0 0.0) 0.016 nil)))
    (check (/= (tk-call "RIG-YAW" rig) (tk-call "RIG-YAW" turned)))))

(deftest a-blow-that-connects-holds-the-world-a-moment
  (multiple-value-bind (world ids) (fight-world '(:imp 2.0 0.0))
    (declare (ignore ids))
    (let ((spin (tk-call "MAKE-PLAYER" :pos (v3 0.0 0.0 0.0) :combo 3)) (swipe (tk-call "MAKE-PLAYER" :pos (v3 0.0 0.0 0.0) :combo 1 :yaw 1.5708)))
      (flet ((stop-of (effects) (second (find :freeze effects :key #'first))))
        (check-approx 0.075 (stop-of (tk-call "SLASH-EFFECTS" (registry) world spin 0)))      ; the spin, the heaviest claw
        (check-approx 0.045 (stop-of (tk-call "SLASH-EFFECTS" (registry) world swipe 0)))     ; a swipe is lighter
        (check-approx 0.085 (stop-of (tk-call "DRUM-EFFECTS" (registry) world swipe)))))))    ; the belly drum is heaviest of all

(deftest a-blow-in-the-air-holds-nothing
  (let ((empty (world-of (fresh-game))) (spin (tk-call "MAKE-PLAYER" :pos (v3 0.0 0.0 0.0) :combo 3)))
    (check (null (find :freeze (tk-call "SLASH-EFFECTS" (registry) empty spin 0) :key #'first)))
    (check (find :shake (tk-call "SLASH-EFFECTS" (registry) empty spin 0) :key #'first))))      ; a swing still shakes the screen a little

;;; --- The camera -----------------------------------------------------------------------------------------------------------------

(deftest the-camera-looks-where-the-tanuki-is-going
  (flet ((lead (&rest vel) (multiple-value-list (tk-call "CAMERA-LEAD" (tk-call "MAKE-PLAYER" :vel (apply #'v3 vel))))))
    (check-approx 0.0 (first (lead 0.0 0.0 0.0)))
    (check-approx 0.0 (second (lead 0.0 0.0 0.0)))
    (destructuring-bind (dx dz) (lead 0.0 0.0 -4.0)
      (check-approx 0.0 dx) (check-approx -0.8 dz))                                           ; a short way ahead, along the velocity
    (destructuring-bind (dx dz) (lead 11.5 0.0 0.0)
      (check-approx (symbol-value (tk "*CAMERA-LEAD-LIMIT*")) dx) (check-approx 0.0 dz))))   ; and never more than the limit

(deftest speed-opens-the-lens
  (let* ((g (fresh-game)) (terrain (tk-call "GAME-TERRAIN" g)) (rig (tk-call "MAKE-RIG")))
    (flet ((fov (speed) (camera-fov (tk-call "RIG-CAMERA" rig terrain :speed speed))))
      (check-approx (symbol-value (tk "*BASE-FOV*")) (fov 1.0))                                ; walking: the plain lens
      (check (> (fov 1.9) (+ (fov 1.0) 0.05)))                                                 ; a roll: noticeably wider
      (check (<= (fov 5.0) (+ (symbol-value (tk "*BASE-FOV*")) (symbol-value (tk "*FOV-KICK*")) 0.001))))))

(deftest a-hard-landing-dips-the-camera-and-it-comes-back
  (check (> (tk-call "LANDING-DIP" 0.05) 0.15))
  (check (< (tk-call "LANDING-DIP" 0.7) 0.01))
  (check-approx 0.0 (tk-call "LANDING-DIP" 99.0))
  (let* ((g (fresh-game)) (terrain (tk-call "GAME-TERRAIN" g)) (rig (tk-call "MAKE-RIG")))
    (check (< (v3-y (camera-target (tk-call "RIG-CAMERA" rig terrain :since-landing 0.05)))
              (v3-y (camera-target (tk-call "RIG-CAMERA" rig terrain :since-landing 99.0)))))))

(deftest the-game-camera-is-the-rig-with-the-tanuki-s-speed
  (let* ((g (fresh-game)) (p (tk-call "PLAYER-WITH" (tk-call "GAME-PLAYER" g) :vel (v3 0.0 0.0 13.5)))
         (fast (tk-call "GAME-WITH" g :player p)))
    (check (> (camera-fov (tk-call "GAME-CAMERA" fast)) (camera-fov (tk-call "GAME-CAMERA" g))))))

;;; --- Dust -----------------------------------------------------------------------------------------------------------------------

(deftest running-feet-raise-dust-and-walking-feet-do-not
  (let* ((world (world-of (fresh-game)))
         (old (tk-call "MAKE-PLAYER" :stride 2.3 :vel (v3 11.5 0.0 0.0)))
         (new (tk-call "MAKE-PLAYER" :stride 2.5 :vel (v3 11.5 0.0 0.0)))
         (still (tk-call "MAKE-PLAYER" :stride 2.35 :vel (v3 11.5 0.0 0.0)))
         (walking (tk-call "MAKE-PLAYER" :stride 2.5 :vel (v3 7.0 0.0 0.0)))
         (flying (tk-call "MAKE-PLAYER" :stride 2.5 :vel (v3 11.5 0.0 0.0) :grounded nil)))
    (check (tk-call "FOOTFALL-P" old new))
    (check (not (tk-call "FOOTFALL-P" old still)))                                              ; the stride has not crossed a step
    (check (not (tk-call "FOOTFALL-P" old walking)))
    (check (not (tk-call "FOOTFALL-P" old flying)))
    (let ((dusty (tk-call "RAISE-DUST" world old new)))
      (check= 1 (- (length (tk-call "WORLD-VFX" dusty)) (length (tk-call "WORLD-VFX" world))))
      (check= :dust (tk-call "VFX-HUE" (first (tk-call "WORLD-VFX" dusty)))))
    (check (eq world (tk-call "RAISE-DUST" world old still)))))

(deftest a-hard-landing-raises-a-cloud-and-a-ring
  (let* ((world (world-of (fresh-game))) (old (tk-call "MAKE-PLAYER")) (landed (tk-call "MAKE-PLAYER" :landed-at 5.0))
         (dusty (tk-call "RAISE-DUST" world old landed)))
    (check (tk-call "LANDING-P" old landed))
    (check (not (tk-call "LANDING-P" landed landed)))
    (check (subsetp '(:burst :ring) (vfx-kinds-in dusty)))))

(deftest the-player-step-stamps-a-hard-landing-and-not-a-soft-one
  (let* ((g (fresh-game)) (hard (pstep g (airborne g 0.1 -9.0 4.0) (nothing) 5.0 0.05)) (soft (pstep g (airborne g 0.01 -1.0 4.0) (nothing) 5.0 0.05)))
    (check-approx 5.0 (player-field "LANDED-AT" hard))
    (check (< (player-field "LANDED-AT" soft) 0.0))))

;;; --- A dodge is rewarded --------------------------------------------------------------------------------------------------------

(defun rolling-game (&key (action :roll) (until 0.4))
  "The quiet game with the tanuki mid-ACTION and invulnerable until UNTIL."
  (let* ((g (fresh-game)) (p (tk-call "PLAYER-WITH" (tk-call "GAME-PLAYER" g) :action action :action-at (tk-call "GAME-TIME" g) :invuln-until until)))
    (tk-call "GAME-WITH" g :player p)))

(defun hit-on-the-tanuki (g)
  (let ((pos (player-field "POS" (tk-call "GAME-PLAYER" g))))
    (tk-call "PLAYER-STRUCK" g (v3-x pos) (v3-z pos) 1.5 2)))

(deftest rolling-clear-of-a-blow-is-rewarded
  (let* ((g (rolling-game)) (hearts (tk-call "HERO-HP" (hero-of g))) (after (hit-on-the-tanuki g)))
    (check= hearts (tk-call "HERO-HP" (hero-of after)))                                        ; nothing hurt it ...
    (check (find "DODGED" (tk-call "WORLD-VFX" (world-of after)) :key (tk "VFX-TEXT") :test #'string=))   ; ... and the valley says so
    (check= 1 (tk-call "WORLD-FLAG" (world-of after) :dodges 0))))

(deftest one-blow-is-one-dodge
  (let* ((g (rolling-game)) (once (hit-on-the-tanuki g)) (twice (hit-on-the-tanuki once)))
    (check= 1 (tk-call "WORLD-FLAG" (world-of twice) :dodges 0))))

(deftest a-flinch-is-not-a-dodge
  (let* ((g (rolling-game :action :hurt :until 5.0)) (after (hit-on-the-tanuki g)))
    (check= 0 (tk-call "WORLD-FLAG" (world-of after) :dodges 0))
    (check (null (find "DODGED" (tk-call "WORLD-VFX" (world-of after)) :key (tk "VFX-TEXT") :test #'string=)))))

(deftest a-vulnerable-tanuki-is-still-hurt
  (let* ((g (rolling-game :action :none :until -1.0)) (hearts (tk-call "HERO-HP" (hero-of g))) (after (hit-on-the-tanuki g)))
    (check (< (tk-call "HERO-HP" (hero-of after)) hearts))
    (check= 0 (tk-call "WORLD-FLAG" (world-of after) :dodges 0))))

;;; --- Painted Valley combat pass -------------------------------------------------------------------------------------------

(deftest dodge-has-a-fast-tumble-and-a-vulnerable-recovery
  (let* ((g (fresh-game)) (p (pstep g (tk-call "GAME-PLAYER" g) (pressing #\C) 1.0)))
    (check= :roll (player-field "ACTION" p))
    (check (not (tk-call "PLAYER-VULNERABLE-P" p 1.20)))
    (check (tk-call "PLAYER-VULNERABLE-P" p 1.41))
    (check (< (tk-call "ROLL-PACE" 0.9) (* 0.5 (tk-call "ROLL-PACE" 0.2))))
    (check (not (tk-call "ACTION-DONE-P" p 1.41)))
    (check (tk-call "ACTION-DONE-P" p 1.51))))

(deftest roll-does-not-cancel-the-actual-claw-impact
  (let* ((g (fresh-game)) (p (pstep g (tk-call "GAME-PLAYER" g) (pressing #\F) 1.0))
         (queued (pstep g p (pressing #\C) 1.12)))
    (check= :slash (player-field "ACTION" queued))
    (check= :dodge (player-field "BUFFERED" queued))
    (check= :slash (tk-call "ACTION-STRIKE" queued 1.14 0.03))
    (check= :roll (player-field "ACTION" (pstep g queued (nothing) 1.19)))))

(deftest directional-claw-assist-does-not-steal-an-attack-from-behind
  (multiple-value-bind (world ids) (fight-world '(:imp 0.0 -1.5) '(:imp 1.0 3.0))
    (declare (ignore ids))
    (let ((yaw (tk-call "AIM-YAW" (registry) world (v3 0.0 0.0 0.0) 0.0)))
      (check (numberp yaw))
      (check (< (abs yaw) 0.5)))
    (check (null (tk-call "AIM-YAW" (registry) world (v3 0.0 0.0 0.0) 1.6)))))

(deftest claw-trail-has-the-attack-facing-and-even-misses-show-it
  (let* ((world (world-of (fresh-game)))
         (p (tk-call "MAKE-PLAYER" :pos (v3 0.0 0.0 0.0) :yaw 1.5707963 :combo 2))
         (effects (tk-call "SLASH-EFFECTS" (registry) world p 0))
         (after (tk-call "APPLY-EFFECTS" (registry) world effects))
         (trail (find :claw-trail (tk-call "WORLD-VFX" after) :key (tk "VFX-KIND"))))
    (check trail)
    (check-approx 1.0 (tk-call "VFX-TO-X" trail))
    (check-approx 0.0 (tk-call "VFX-TO-Z" trail))
    (check= "left" (tk-call "VFX-TEXT" trail))
    (check (null (find :freeze effects :key #'first)))))

(deftest one-swept-charge-contact-not-one-hit-every-frame
  (let* ((world (spawn (world-of (fresh-game)) :dash 0.0 0.0))
         (e (foe-of world :dash)) (def (tk-call "REGISTRY-FOE" (registry) :dash))
         (move (list :move (tk-call "ENTITY-ID" e) (v3 5.0 0.0 0.0)))
         (target (v3 2.5 0.0 0.0))
         (effects (tk-call "MOVING-CONTACT" def e target move 1.0)))
    (check= 1 (count :hit effects :key #'first))
    (let ((after (tk-call "APPLY-EFFECTS" (registry) world effects)))
      (check (null (tk-call "MOVING-CONTACT" def (foe-of after :dash) target move 1.0))))
    (check (null (tk-call "MOVING-CONTACT" def e (v3 2.5 0.0 3.0) move 1.0)))))

(deftest a-shellbacks-impact-is-timed-and-happens-once
  (let* ((g (fresh-game)) (w (spawn (world-of g) :shell 0.0 0.0))
         (e (tk-call "ENTITY-WITH-PROPS" (foe-of w :shell) '(:phase :strike :phase-at 0.0 :contact nil)))
         (def (tk-call "REGISTRY-FOE" (registry) :shell))
         (terrain (tk-call "GAME-TERRAIN" g)) (colliders (pack-circles '())) (pp (v3 0.0 0.0 1.0)))
    (check (null (tk-call "MELEE-BRAIN" def e pp 0.05 0.016 terrain colliders)))
    (let ((fx (tk-call "MELEE-BRAIN" def e pp 0.15 0.016 terrain colliders)))
      (check= 1 (count :hit fx :key #'first))
      (check= 1 (count :vfx fx :key #'first))
      (check (null (tk-call "MELEE-BRAIN" def (tk-call "ENTITY-WITH-PROP" e :contact t) pp 0.18 0.016 terrain colliders))))))

(deftest a-boss-head-spits-once-regardless-of-frame-rate
  (let* ((g (fresh-game)) (w (spawn (world-of g) :head 0.0 0.0))
         (e (tk-call "ENTITY-WITH-PROPS" (foe-of w :head) '(:phase :strike :phase-at 0.0 :attack :spit :contact nil)))
         (def (tk-call "REGISTRY-FOE" (registry) :head))
         (terrain (tk-call "GAME-TERRAIN" g)) (colliders (pack-circles '())) (pp (v3 0.0 0.0 10.0)))
    (check (null (tk-call "HEAD-BRAIN" def e pp 0.05 0.016 terrain colliders)))
    (check= 1 (count :spawn (tk-call "HEAD-BRAIN" def e pp 0.15 0.016 terrain colliders) :key #'first))
    (check (null (tk-call "HEAD-BRAIN" def (tk-call "ENTITY-WITH-PROP" e :contact t) pp 0.18 0.016 terrain colliders)))))

(deftest a-crowd-only-commits-two-ordinary-attacks-at-once
  (multiple-value-bind (world ids) (fight-world '(:imp 1.0 0.0) '(:imp -1.0 0.0) '(:imp 0.0 1.0) '(:imp 0.0 -1.0))
    (let* ((g (fresh-game))
           (ready (reduce (lambda (w id) (tk-call "WORLD-UPDATE" w id
                                                  (lambda (e) (tk-call "ENTITY-WITH-PROP" e :phase :chase))))
                          ids :initial-value world))
           (pp (v3 0.0 0.0 0.0))
           (after (tk-call "COMBAT-STEP" (registry) ready pp 1.0 0.016 (tk-call "GAME-TERRAIN" g) (pack-circles '()))))
      (check= 2 (length (tk-call "ATTACK-PERMITS" (registry) ready pp)))
      (check= 2 (count :windup (tk-call "LIVING-FOES" (registry) after) :key (tk "FOE-PHASE")))
      (check= 0 (length (tk-call "ATTACK-PERMITS" (registry) after pp))))))

(deftest a-roll-and-tail-spin-do-not-unwind-in-recovery
  (flet ((pose (action time &optional (combo 0))
           (tk-call "PLAYER-POSE" (tk-call "MAKE-PLAYER" :action action :action-at 0.0 :combo combo) time)))
    (check (> (tk-call "TPOSE-SPIN" (pose :roll 0.49)) 6.0))
    (check (> (tk-call "TPOSE-TWIST" (pose :slash 0.35 3)) 6.0))))
