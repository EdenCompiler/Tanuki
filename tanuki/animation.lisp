;;;; animation.lisp — the tanuki's body language, as pure functions.
;;;;
;;;; A POSE is an immutable record of single-floats ("how high is the body, how far is the
;;;; left foreleg swung, how open is the mouth ..."). The tanuki MODEL (models.lisp) is a
;;;; function of one pose, so animating is only a matter of computing poses:
;;;;
;;;;   locomotion-pose   idle breathing, blinking, tail wag, trot, run, jump, land, sit
;;;;   cast-pose         rear up on the hind legs and hold the leaf-brush to the moon
;;;;   slash-pose        the three-hit claw combo (right claw, left claw, tail-spin)
;;;;   drum-pose         TANUKI-BAYASHI: stand up and pound the belly, then roar
;;;;   roll-pose         curl into a ball and somersault away from danger
;;;;   hurt-pose         flinch
;;;;
;;;; Every state pose is built FROM the locomotion pose with TPOSE-WITH, and states are
;;;; joined by POSE-LERP (which blends every slot), so there are no hard cuts and no mutable
;;;; skeleton to get out of sync. PLAYER-POSE picks and blends; it reads only the player
;;;; record and the clock.
;;;;
;;;; Conventions (they match the model DSL): the tanuki faces +Z, its left is +X.
;;;;   PITCH > 0 tips the nose DOWN, < 0 rears up.     HIP > 0 swings a foot FORWARD.
;;;;   KNEE > 0 folds a foot back and up.               TAIL-PITCH > 0 raises the tail.

(in-package :tanuki)

(defmacro define-pose (name &body slots)
  "A record of single-float SLOTS (name default) plus NAME-LERP, which blends two poses slot by slot."
  (let* ((make (intern (format nil "MAKE-~A" name))) (lerp (intern (format nil "~A-LERP" name))))
    `(progn
       (define-record ,name (:export t) ,@(mapcar (lambda (s) `(,(first s) ,(second s) :type single-float)) slots))
       (defun ,lerp (a b s)
         ,(format nil "Blend two ~A poses: 0 gives A, 1 gives B." name)
         (let ((s (saturate s)))
           (,make ,@(mapcan (lambda (s)
                              (let ((acc (intern (format nil "~A-~A" name (first s)))))
                                (list (intern (symbol-name (first s)) :keyword) `(lerpf (,acc a) (,acc b) s))))
                            slots)))))))

(define-pose tpose
  (bob 0.0) (lunge 0.0) (pitch 0.0) (roll 0.0) (twist 0.0) (squash 1.0) (spin 0.0) (curl 0.0)
  (head-pitch 0.0) (head-yaw 0.0) (head-roll 0.0) (blink 0.0) (mouth 0.0)
  (ear-l 0.0) (ear-r 0.0) (ear-back 0.0)
  (tail-pitch 0.3) (tail-wag 0.3) (tail-t 0.0) (tail-curl 0.0) (tail-yaw-offset 0f0)
  (ground-pitch 0f0) (ground-roll 0f0)
  (hip-fl 0.0) (hip-fr 0.0) (hip-bl 0.0) (hip-br 0.0)
  (knee-fl 0.0) (knee-fr 0.0) (knee-bl 0.0) (knee-br 0.0)
  (paw-in-l 0.0) (paw-in-r 0.0)
  (hand-contact 0.0) (hand-tap-l 0.0) (hand-tap-r 0.0)
  (belly 1.0) (gourd 0.0)
  (leaf-lift 0.0) (leaf-tilt 0.0) (leaf-spin 0.0) (leaf-size 1.0)
  (glow 0.15) (flash 0.0))

;;; --- Little curves ---------------------------------------------------------------------------------------

(defun window (x rise-start rise-end fall-start fall-end)
  "0 -> 1 over [rise-start, rise-end], back to 0 over [fall-start, fall-end] (all smooth)."
  (* (smoothstep rise-start rise-end x) (- 1.0 (smoothstep fall-start fall-end x))))

(defun blip (time period width seed)
  "A short smooth 0..1..0 bump of WIDTH seconds once every PERIOD, offset by SEED. Blinks, ear flicks."
  (let ((phase (mod (+ time (* seed 1.7)) period)))
    (if (< phase width)
        (let ((s (sin (* +pi+ (/ phase width))))) (* s s))
        0f0)))


;;; --- On the ground and in the air ----------------------------------------------------------------------

(defun locomotion-pose (&key (time 0f0) (stride 0f0) (speed 0f0) (air 0f0) (vy 0f0)
                              (since-land 9f0) (rest 0f0) cycle-phase)
  "Distance-synchronized animal gait with body compression, asymmetric
   listening ears, breathing and follow-through. The live contact rig shares
   its actual phase; NPCs/gallery use the same distance-normalized fallback."
  (let* ((move (smoothstep .03f0 1f0 speed))
         (run (smoothstep .90f0 1.60f0 speed))
         (ph (* +tau+ (or cycle-phase (/ stride (lerpf .70f0 1.04f0 run)))))
         (s1 (sin ph)) (c1 (cos ph)) (beat (sin (* 2f0 ph)))
         (amp (* move (lerpf .43f0 .78f0 run))) (lift (* move (lerpf .70f0 1.10f0 run)))
         (still (- 1f0 move))
         (breath (sin (* time 2.1f0)))
         ;; Tiny investigatory nose lifts and independent ear flicks. The
         ;; breath remains perceptible when standing rather than rigid idle.
         (sniff (* still (blip time 7.1f0 1.15f0 1.1f0)))
         (blink (max (blip time 3.7f0 .16f0 0f0)
                     (* .76f0 (blip time 10.1f0 .12f0 2.9f0))))
         (compress (if (< since-land .27f0)
                       (* (- 1f0 (smoothstep .05f0 .27f0 since-land))
                          (lerpf .42f0 1f0 (smoothstep 0f0 .055f0 since-land))) 0f0))
         (rebound (window since-land .12f0 .20f0 .23f0 .40f0))
         (base (make-tpose
                :bob (+ (* .008f0 breath) (* move (lerpf .016f0 .040f0 run) (abs beat))
                        (* -.070f0 compress) (* .012f0 rebound))
                :pitch (+ (* .025f0 move) (* .105f0 run) (* .026f0 move beat) (* .045f0 sniff))
                :roll (* .045f0 move s1) :twist (* .055f0 move s1)
                :squash (+ 1f0 (* .014f0 breath) (* -.16f0 compress) (* .035f0 rebound)
                           (* -.055f0 move (abs beat)))
                :head-pitch (+ (* -.11f0 run) (* -.035f0 move (sin (+ 1f0 (* 2f0 ph))))
                                (* still .045f0 (sin (* time .9f0))) (* -.125f0 sniff))
                :head-yaw (* .29f0 still (sin (* time .47f0)) (cos (* time .19f0)))
                :head-roll (+ (* .072f0 still (sin (* time .7f0))) (* .10f0 sniff))
                :blink blink :mouth (* .06f0 sniff)
                :ear-l (+ (* .47f0 (blip time 5.3f0 .28f0 1f0) still) (* .12f0 move s1) (* -.17f0 sniff))
                :ear-r (+ (* .47f0 (blip time 7.1f0 .26f0 2f0) still) (* -.12f0 move s1) (* -.10f0 sniff))
                :ear-back (+ (* .55f0 run) (* .08f0 move) (* -.10f0 sniff))
                :tail-pitch (+ (lerpf .44f0 .15f0 move) (* -.12f0 run) (* .06f0 still breath))
                :tail-wag (lerpf .37f0 .23f0 move) :tail-t (+ (* time 2.1f0) (* ph .5f0))
                :hip-fl (* amp s1) :hip-br (* amp s1) :hip-fr (* amp (- s1)) :hip-bl (* amp (- s1))
                :knee-fl (* lift (max 0f0 c1)) :knee-br (* lift (max 0f0 c1))
                :knee-fr (* lift (max 0f0 (- c1))) :knee-bl (* lift (max 0f0 (- c1)))
                :gourd (+ (* .23f0 move (sin (- ph .45f0))) (* .045f0 (sin (* time 1.3f0))))
                :leaf-tilt (+ (* .11f0 move (sin (- ph .60f0))) (* -.22f0 run))
                :leaf-lift (* .018f0 breath))))
    (let ((base (if (> rest .001f0) (tpose-lerp base (sit-pose base time) rest) base)))
      (if (> air .001f0) (tpose-lerp base (air-pose base vy) air) base))))

(defun sit-pose (base time)
  "Settled on the haunches, looking around, yawning now and then."
  (let ((yawn (blip time 9.0 1.6 3.0)))
    (tpose-with base :bob -0.20 :pitch -0.62 :squash 1.02
                     :hip-bl 1.35 :hip-br 1.35 :knee-bl 1.7 :knee-br 1.7 :hip-fl 0.0 :hip-fr 0.0 :knee-fl 0.0 :knee-fr 0.0
                     :head-pitch (+ 0.35 (* -0.5 yawn)) :mouth (* 0.95 yawn) :blink (max (tpose-blink base) (* 0.8 yawn))
                     :tail-pitch 0.0 :tail-curl 0.9 :tail-wag 0.18 :belly 1.04 :gourd 0.0)))

(defun air-pose (base vy)
  "Leaping (VY > 0): stretched, forelegs reaching, hindlegs trailing. Falling: legs splayed, ears and tail up."
  (let* ((rise (smoothstep -2f0 6f0 vy))
         (fall (- 1f0 (smoothstep -7f0 -1f0 vy))))
    (tpose-with base :bob 0.0 :squash (lerpf 0.97 1.12 rise) :pitch (lerpf 0.08 -0.22 rise)
                     :hip-fl (lerpf 0.45 1.0 rise) :hip-fr (lerpf 0.55 0.9 rise) :knee-fl (lerpf .14f0 .70f0 rise) :knee-fr (lerpf .20f0 .82f0 rise)
                     :hip-bl (lerpf -0.25 -0.75 rise) :hip-br (lerpf -0.15 -0.7 rise) :knee-bl (lerpf 0.1 0.5 rise) :knee-br (lerpf 0.1 0.5 rise)
                     :ear-back (lerpf -0.4 0.9 rise) :tail-pitch (lerpf 0.9 -0.1 rise) :tail-wag 0.15
                      :head-pitch (lerpf .19f0 -.17f0 rise) :mouth (lerpf .18f0 .44f0 rise) :head-yaw 0f0
                     :ear-l (* -.18f0 fall) :ear-r (* -.12f0 fall) :tail-yaw-offset (* .08f0 fall)
                     :leaf-tilt (lerpf 0.6 -0.5 rise) :leaf-lift (lerpf 0.12 0.0 rise))))

;;; --- Gliding ------------------------------------------------------------------------------------------------

(defun glide-pose (base time)
  "Legs and arms spread like a flying squirrel's, ears back, the leaf blown wide above the head like a parasol."
  (let ((sway (sin (* time 2.3))))
    (tpose-with base :bob 0.0 :squash 0.97 :pitch 0.18 :roll (* 0.06 sway)
                     :hip-fl 1.05 :hip-fr 1.05 :knee-fl 0.1 :knee-fr 0.1 :hip-bl -0.75 :hip-br -0.75 :knee-bl 0.15 :knee-br 0.15
                     :ear-back 0.9 :tail-pitch 0.05 :tail-wag 0.2 :tail-curl 0.0 :head-pitch -0.18 :head-yaw 0.0 :mouth 0.35 :blink 0.0
                     :leaf-lift 0.62 :leaf-tilt (* 0.08 sway) :leaf-spin (* time 0.7) :leaf-size 3.3 :glow 0.55)))

;;; --- Casting --------------------------------------------------------------------------------------------------

(defun cast-pose (base time)
  "Rear up, paws together, face the mandala; the leaf lifts, spins and shines."
  (let ((sway (sin (* time 2.0))))
    (tpose-with base :pitch -0.78 :bob -0.04 :squash 1.04
                     :hip-fl 1.2 :hip-fr 1.2 :knee-fl 1.0 :knee-fr 1.0 :paw-in-l 0.55 :paw-in-r 0.55 :hand-contact 1.0
                     :hip-bl 0.1 :hip-br 0.1 :knee-bl 0.25 :knee-br 0.25
                     :head-pitch (+ -0.50 (* 0.04 sway)) :head-yaw 0.0 :head-roll (* 0.05 sway) :blink 0.3 :mouth 0.0
                     :ear-back -0.2 :tail-pitch 0.85 :tail-wag 0.5 :tail-curl 0.0
                     :leaf-lift (+ 0.32 (* 0.05 (sin (* time 3.0)))) :leaf-spin (* time 2.4) :leaf-tilt 0.0
                     :glow (+ 0.9 (* 0.1 (sin (* time 7.0)))) :gourd (* 0.15 sway))))

;;; --- Combat -------------------------------------------------------------------------------------------------------

(defun slash-pose (base p index)
  "The claw combo. P is progress 0..1. INDEX 1 = right claw, 2 = left claw, 3 = tail-spin."
  (let* ((wind (smoothstep 0.0 0.24 p)) (strike (smoothstep 0.24 0.38 p)) (rec (smoothstep 0.60 1.0 p))
         (out (* strike (- 1.0 rec))) (dir (if (= index 2) -1.0 1.0)))
    (if (= index 3)
        (tpose-with base :twist (* +tau+ (smoothstep 0.12 0.82 p)) :lunge (* 0.30 out) :pitch (* 0.12 out) :roll (* -0.30 (sin (* +pi+ p)))
                         :hip-fl (* 1.2 out) :hip-fr (* 1.2 out) :knee-fl 0.3 :knee-fr 0.3 :paw-in-l (* -0.5 out) :paw-in-r (* -0.5 out)
                         :tail-pitch (+ 0.35 (* 0.2 out)) :tail-wag (+ 0.3 (* 0.9 out)) :tail-t (* p 14.0)
                         :mouth (* 0.8 out) :blink (* 0.5 out) :ear-back 0.9 :head-pitch (* -0.1 out))
        (let ((claw (- (* 1.55 out) (* 0.65 wind (- 1.0 strike))))
              (other (* -0.35 out)))
          (tpose-with base :twist (* dir (+ (* 0.45 wind) (* -1.25 strike) (* 0.85 rec))) :lunge (+ (* -.085 wind (- 1.0 strike)) (* 0.28 out)) :pitch (+ (* -.17 wind (- 1.0 strike)) (* .25 out))
                           :hip-fr (if (= index 1) claw other) :hip-fl (if (= index 2) claw other)
                           :knee-fr (if (= index 1) (* 0.25 out) 0.0) :knee-fl (if (= index 2) (* 0.25 out) 0.0)
                           :paw-in-r (if (= index 1) (* 0.5 out) 0.0) :paw-in-l (if (= index 2) (* 0.5 out) 0.0)
                            :mouth (* .7f0 out) :blink (* .55f0 out) :ear-back (+ .24f0 (* .55f0 wind (- 1f0 rec)))
                           :ear-l (* dir -.22f0 wind (- 1f0 strike)) :ear-r (* dir .18f0 wind (- 1f0 strike))
                           :tail-wag (+ .28f0 (* .42f0 out)) :tail-pitch (+ .22f0 (* .18f0 wind (- 1f0 rec)))
                           :tail-yaw-offset (* dir (+ (* -.27f0 wind) (* .46f0 strike) (* -.19f0 rec)))
                           :head-yaw (* dir 0.2 out) :roll (* dir (+ (* .12 wind (- 1.0 strike)) (* -.19 out))))))))

(defun drum-pose (base p)
  "Tanuki-bayashi: stand up, drum the belly with alternating paws, then roar. P is progress 0..1."
  (let* ((up (window p 0.0 0.22 0.86 1.0))
         (q (* 31.0 (- p 0.2))) (drumming (window p 0.2 0.26 0.56 0.62))
         (hit-l (* drumming (max 0.0 (sin q)))) (hit-r (* drumming (max 0.0 (- (sin q)))))
         (thump (* drumming (abs (sin q))))
         (blast (window p 0.58 0.66 0.68 0.84)))
    (tpose-with base :pitch (* -1.02 up) :bob (* -0.05 up) :squash (+ 1.0 (* 0.05 up) (* -0.08 blast))
                     :hip-fl (+ (* 1.0 up) (* 0.28 hit-l)) :hip-fr (+ (* 1.0 up) (* 0.28 hit-r))
                     :knee-fl (* 1.35 up) :knee-fr (* 1.35 up) :paw-in-l (* 0.80 up) :paw-in-r (* 0.80 up)
                     :hand-contact up :hand-tap-l (max hit-l blast) :hand-tap-r (max hit-r blast)
                     :hip-bl (* 0.2 up) :hip-br (* 0.2 up) :knee-bl (* 0.4 up) :knee-br (* 0.4 up)
                     :belly (+ 1.0 (* 0.10 thump) (* 0.20 blast))
                     :head-pitch (+ (* -0.30 up) (* -0.35 blast)) :mouth (max (* 0.8 drumming) (* 1.0 blast)) :blink (* 0.35 up)
                     :ear-back (* 0.6 up) :tail-pitch (* 1.0 up) :tail-wag (+ 0.3 (* 0.7 drumming)) :tail-t (* p 30.0)
                     :glow (+ 0.15 (* 0.9 blast)) :leaf-lift (* 0.22 blast) :leaf-spin (* p 18.0))))

(defun roll-pose (base p)
  "Curl into a ball and somersault forward. P is progress 0..1."
  (let ((curl (window p 0.0 0.18 0.80 1.0))
        (anticipate (window p 0f0 .07f0 .10f0 .22f0)))
    (tpose-with base :spin (* +tau+ (smoothstep 0.04 0.96 p)) :curl curl
                     :bob (+ (* .34f0 curl) (* -.10f0 anticipate)) :squash (- 1.0 (* 0.22 curl))
                     :hip-fl (* 1.35 curl) :hip-fr (* 1.35 curl) :hip-bl (* 1.5 curl) :hip-br (* 1.5 curl)
                     :knee-fl (* 1.9 curl) :knee-fr (* 1.9 curl) :knee-bl (* 2.0 curl) :knee-br (* 2.0 curl)
                     :head-pitch (* 0.9 curl) :blink (* 1.0 curl) :ear-back (* 1.0 curl) :tail-pitch (* 1.1 curl) :tail-curl (* 0.8 curl)
                     :leaf-tilt (* 0.4 curl) :mouth 0.0)))

(defun hurt-pose (base p)
  "Flinch backwards with eyes screwed shut. P is progress 0..1."
  (let ((e (sin (* +pi+ (saturate p)))))
    (tpose-with base :pitch (* -0.45 e) :lunge (* -0.28 e) :squash (- 1.0 (* 0.14 e)) :roll (* 0.28 e (sin (* 18.0 p)))
                     :blink 1.0 :mouth (* 0.7 e) :ear-back 1.0 :head-pitch (* -0.35 e) :tail-pitch (* 0.9 e) :tail-wag 0.1
                     :hip-fl (* 0.5 e) :hip-fr (* 0.5 e) :knee-fl (* 0.5 e) :knee-fr (* 0.5 e) :flash (* 0.5 (- 1.0 p)))))

;;; --- Choosing the pose for the player ---------------------------------------------------------------------------------

(defun overlay-pose (base target p)
  "Ease from BASE into TARGET at the start of an action and back out at the end."
  (tpose-lerp base target (window p 0.0 0.10 0.82 1.0)))

(defun player-pose (player time)
  "PURE: the whole body language of the tanuki at TIME, from the player record alone."
  (let* ((speed (player-speed-ratio player)) (motion (player-motion player))
         (base (locomotion-pose :time time :stride (player-stride player) :speed speed
                                :cycle-phase (and motion (motion-state-phase motion))
                                :air (player-air01 player) :vy (player-vy player)
                                :since-land (- time (player-landed-at player))
                                :rest (smoothstep 5f0 6.4f0 (player-idle-for player))))
         (base (if (and motion (player-grounded player) (< (player-idle-for player) 5f0))
                   (let* ((turn (motion-state-turn motion)) (lean (motion-state-lean motion))
                          (moving (smoothstep .03f0 .75f0 speed))
                          (run (smoothstep .90f0 1.60f0 speed))
                          (phase (* +tau+ (motion-state-phase motion)))
                          (slope-pitch (motion-state-slope-pitch motion))
                          (slope-roll (motion-state-slope-roll motion))
                          (support (motion-state-support-offset motion))
                          (planted (not (null (motion-state-feet motion)))))
                     (tpose-with base
                       ;; Deliberately bend rather than stretch the short
                       ;; forelimbs on their world anchors, while keeping the
                       ;; spine/landing breath from the base motion.
                       :bob (+ (tpose-bob base) (if planted (- -.035f0 (* .058f0 moving) (* .016f0 run)) 0f0)
                               (* .45f0 support) (* -.022f0 (abs lean)))
                       :pitch (+ (* .10f0 lean) (* .028f0 moving) (* .025f0 moving (sin (* 2f0 phase))) slope-pitch)
                       :roll (+ (tpose-roll base) (* -.13f0 turn) slope-roll)
                       :twist (+ (tpose-twist base) (* .075f0 turn))
                       :ground-pitch slope-pitch :ground-roll slope-roll
                       :head-yaw (+ (tpose-head-yaw base) (* .24f0 turn))
                       :head-pitch (+ (tpose-head-pitch base) (* -.32f0 slope-pitch) (* -.055f0 lean))
                       :head-roll (+ (tpose-head-roll base) (* .065f0 turn) (* -.45f0 slope-roll))
                       :tail-wag (+ (tpose-tail-wag base) (* .11f0 (abs turn)))
                       :tail-yaw-offset (* -.34f0 turn)
                       :tail-pitch (+ (tpose-tail-pitch base) (* -.14f0 lean))
                       :ear-l (+ (tpose-ear-l base) (* -.23f0 turn))
                       :ear-r (+ (tpose-ear-r base) (* .23f0 turn))
                       :ear-back (max (tpose-ear-back base) (* .38f0 (abs lean)))
                       :gourd (+ (tpose-gourd base) (* -.12f0 turn))))
                   base))
         (glide (player-glide01 player))
         (base (if (> glide 0.001) (tpose-lerp base (glide-pose base time) glide) base))
         (cast (player-cast01 player))
         (base (if (> cast 0.001) (tpose-lerp base (cast-pose base time) cast) base))
         (p (player-progress player time)))
    (ecase (player-action player)
      (:none base)
      (:slash (let* ((index (max 1 (player-combo player)))
                     (target (slash-pose base p index)) (blend (overlay-pose base target p)))
                ;; A full revolution is equivalent to zero, not an angle to lerp
                ;; back through 180 degrees during the last few recovery frames.
                (if (= index 3) (tpose-with blend :twist (tpose-twist target)) blend)))
      (:drum (overlay-pose base (drum-pose base p) p))
      (:roll (let ((target (roll-pose base p)))
               (tpose-with (tpose-lerp base target (window p 0.0 0.06 0.9 1.0)) :spin (tpose-spin target))))
      (:hurt (tpose-lerp base (hurt-pose base p) (window p 0.0 0.08 0.7 1.0))))))

(defparameter +gallery-poses+
  '(:idle :look :sit :trot :run :leap :fall :land :cast :claw-right :claw-left :tail-spin :drum :roar :roll :hurt)
  "Poses the animation sheet shows (see bin/shots.lisp and TANUKI-GALLERY-POSE).")

(defun gallery-pose (name)
  "PURE: a named still, for the animation sheet and the tests."
  (let ((idle (locomotion-pose :time 0.4))
        (walk (lambda (speed stride) (locomotion-pose :time 1.0 :stride stride :speed speed))))
    (ecase name
      (:idle idle)
      (:look (tpose-with (locomotion-pose :time 2.3) :head-yaw 0.5 :head-pitch -0.1))
      (:sit (sit-pose idle 4.0))
      (:trot (funcall walk 1.0 0.6))
      (:run (funcall walk 1.7 0.55))
      (:leap (air-pose idle 6.0))
      (:fall (air-pose idle -3.0))
      (:land (locomotion-pose :time 1.0 :since-land 0.06))
      (:cast (cast-pose idle 0.8))
      (:claw-right (slash-pose idle 0.46 1))
      (:claw-left (slash-pose idle 0.46 2))
      (:tail-spin (slash-pose idle 0.42 3))
      (:drum (drum-pose idle 0.40))
      (:roar (drum-pose idle 0.66))
      (:roll (roll-pose idle 0.36))
      (:hurt (hurt-pose idle 0.28)))))

;;; Scene-aware expression is a separate overlay; the physics pose remains a
;;; pure function of the player. Dialogue starts and line changes are timed by
;;; the actual typewriter state.
(defun game-player-pose (g)
  (let* ((time (game-time g)) (p (game-player g)) (base (player-pose p time)))
    (if (and (eq (game-mode g) :talk) (eq (player-action p) :none))
        (let* ((age (max 0.0 (- time (getf (game-scene g) :voice-start time))))
               (greet (window age 0.0 .20 .85 1.35))
               (nod (window age .10 .32 .47 .82))
               (attention (+ .08 (* .06 (sin (* 2.2 time))))))
          (tpose-lerp base (tpose-with base :bob -.04 :pitch (* -.52 greet)
                           :hip-fl (* .95 greet) :knee-fl (* .65 greet) :paw-in-l (* .15 greet)
                           :head-pitch (+ (* .34 nod) (- attention)) :head-yaw 0.0
                           :head-roll (* -.12 greet) :ear-l (* .30 greet) :ear-r (* -.12 greet)
                           :tail-wag .65 :tail-t (* time 3.4) :mouth (* .10 greet))
                      (smoothstep 0.0 .18 age)))
        base)))

(defun pose-node (parent x y z rx ry rz)
  (mat4-mul-chain parent (mat4-translation (v3 x y z))
                  (mat4-rotation-y (float ry 1f0)) (mat4-rotation-x (float rx 1f0)) (mat4-rotation-z (float rz 1f0))))
(define-record solved-leg
  (hip (v3 0 0 0)) (knee (v3 0 0 0)) (ankle (v3 0 0 0)) (pitch 0.0 :type single-float) (yaw 0.0 :type single-float) (roll 0.0 :type single-float))
(defun tanuki-leg-solutions (root pose feet)
  "Compute hip and FK knee/ankle in model-local coordinates; blend toward
   terrain contacts or a belly/brush hand target, then solve both bones.
   Root inverse is evaluated once. The visual skeleton and claw tips share this."
  (let* ((hips (pose-node (mat4-identity) 0 (+ .52 (tpose-bob pose)) (tpose-lunge pose)
                          (+ (* .35 (tpose-pitch pose)) (tpose-spin pose))
                          (tpose-twist pose) (* .5 (tpose-roll pose))))
         (torso (pose-node hips 0 .07 .24 (* .65 (tpose-pitch pose)) 0 (* .5 (tpose-roll pose))))
         (inv (and feet (mat4-inverse root))) (result (make-array 4)))
    (dotimes (i 4 result)
      (let* ((front (< i 2)) (left (evenp i)) (sign (if left 1.0 -1.0))
             (parent (if front torso hips))
             (hip-angle (case i (0 (tpose-hip-fl pose)) (1 (tpose-hip-fr pose))
                            (2 (tpose-hip-bl pose)) (3 (tpose-hip-br pose))))
             (knee-angle (case i (0 (tpose-knee-fl pose)) (1 (tpose-knee-fr pose))
                             (2 (tpose-knee-bl pose)) (3 (tpose-knee-br pose))))
             (in (if left (tpose-paw-in-l pose) (tpose-paw-in-r pose)))
             (upper (if front .20 .25)) (lower (if front .12 .14))
             (hip-node (pose-node parent (* sign (if front .21 .20)) (if front -.19 -.06) (if front .16 -.04)
                                           (if front (- hip-angle) (- (* -.35 (tpose-pitch pose)) hip-angle))
                                           0 (* sign (if front (- in) (* .12 (tpose-curl pose))))))
             (knee-node (pose-node hip-node 0 (- upper) 0 knee-angle 0 0))
             (ankle-node (pose-node knee-node 0 (- lower) 0 0 0 0))
             (hip (mat4-position hip-node)) (knee (mat4-position knee-node)) (ankle (mat4-position ankle-node))
             (foot (and feet (nth i feet))) (weight (if foot (cdr foot) 0.0))
             (hand (if front (tpose-hand-contact pose) 0.0))
             (target (if (> weight .001)
                         (v3-lerp ankle (mat4-transform-point inv (car foot)) weight) ankle))
             (target (if (> hand .001)
                         (let* ((tap (if left (tpose-hand-tap-l pose) (tpose-hand-tap-r pose)))
                                (chest (mat4-transform-point torso (v3 (* sign .115) -.235 (+ .255 (* -.065 tap))))))
                           (v3-lerp target chest hand)) target))
             (pole (if (> hand .001) (mat4-transform-point torso (v3 (* sign .40) -.33 .14))
                       ;; knees bend along the body's sagittal plane, not inward through the belly
                       (v3+ hip (v3 0 -.08 (if front -.35 .30)))))
             (ground-pitch (+ (tpose-spin pose) (- hip-angle) knee-angle (* (if front 1.0 .0) (tpose-pitch pose))))
             (pitch (lerpf ground-pitch (tpose-ground-pitch pose) weight)))
        (when (or (> weight .001) (> hand .001))
          (multiple-value-setq (knee ankle) (solve-two-bone-ik hip target pole upper lower)))
        (setf (aref result i) (make-solved-leg :hip hip :knee knee :ankle ankle :pitch pitch :yaw (* (- 1.0 weight) (tpose-twist pose)) :roll (lerpf (+ (tpose-roll pose) (* sign (if front (- in) (* .12 (tpose-curl pose)))))
                                      (tpose-ground-roll pose) weight)))))))
