;;;; creatures.lisp — enemies, characters, pickups and the ink ring, written in the model DSL.
;;;;
;;;; Every model here is a function of a root matrix and a handful of numbers. The numbers come from
;;;; FOE-LOOK, a pure function that turns an enemy's state (its phase, how long it has been in it,
;;;; when it was last hit ...) into normalised animation values between 0 and 1. The same
;;;; numbers the AI uses to decide what to do are what the animation shows, so a foe's wind-up is
;;;; drawn exactly as long as the player has to dodge it.
;;;;
;;;; Foes face +Z, like the tanuki. The view stamps each entity with :now (the world clock) before
;;;; calling a model, so animations stand still while the mandala freezes the world.

(in-package :tanuki)

;;; --- From enemy state to animation numbers -------------------------------------------------------------------

(define-record foe-look
  "Animation inputs for one foe, all single-floats: WALK (0/1, moving), CROUCH (0..1 through the wind-up),
LUNGE (0..1 through the strike), RECOVER (0..1 through the recovery), STUN (0/1), FLASH (1 just after a hit,
fading), DYING (0..1), EMERGE (0..1 rising from the ink), GAPE (0..1 open-mouthed and ready to be closed)
and GUARD (0..1 shield raised)."
  (walk 0.0 :type single-float) (crouch 0.0 :type single-float) (lunge 0.0 :type single-float)
  (recover 0.0 :type single-float) (stun 0.0 :type single-float) (flash 0.0 :type single-float)
  (dying 0.0 :type single-float) (emerge 1.0 :type single-float) (gape 0.0 :type single-float)
  (guard 1.0 :type single-float) (distance 0.0 :type single-float)
  (clock 0.0 :type single-float) (attack :slash) (phase :idle))

(defun progress-in (age duration) (saturate (/ age (max 0.05 duration))))

(defun foe-look (e)
  "PURE: the animation numbers of entity E (a foe), from its props and the world clock in :now."
  (let* ((now (entity-prop e :now 0.0)) (phase (entity-prop e :phase :idle)) (age (- now (entity-prop e :phase-at 0.0))))
    (make-foe-look
     :distance (float (entity-prop e :step-distance (* now 1.4)) 1f0)
     :clock (float now 1f0) :attack (entity-prop e :attack :slash) :phase phase
     :walk (if (eq phase :chase)
               (if (entity-prop e :step-at)
                   (* (smoothstep 0.0 .18 age) (- 1.0 (smoothstep .05 .21 (- now (entity-prop e :step-at)))))
                   (smoothstep 0.0 .18 age))
               (if (entity-prop e :step-at) (- 1.0 (smoothstep .03 .22 (- now (entity-prop e :step-at)))) 0.0))
     :crouch (case phase (:windup (smoothstep 0.0 1.0 (progress-in age (entity-prop e :t-windup 0.5)))) (:strike (- 1.0 (smoothstep 0.0 0.50 (progress-in age (entity-prop e :t-strike 0.3))))) (t 0.0))
     :lunge (case phase (:strike (smoothstep 0.02 0.55 (progress-in age (entity-prop e :t-strike 0.3)))) (:recover (- 1.0 (smoothstep 0.0 1.0 (progress-in age (min .6 (entity-prop e :t-recover .9)))))) (t 0.0))
     :recover (case phase (:recover (progress-in age (entity-prop e :t-recover 0.9))) (t 0.0))
     :stun (if (eq phase :stunned) 1.0 0.0)
     :flash (saturate (- 1.0 (/ (- now (entity-prop e :hit-at -10.0)) 0.25)))
     :dying (if (eq phase :dying) (progress-in age 0.8) 0.0)
     :emerge (smoothstep 0.0 0.9 (- now (entity-prop e :born 0.0)))
     :gape (if (eq phase :gaping) (smoothstep 0.0 0.6 age) 0.0)
     :guard (case phase
              (:strike (- 1.0 (progress-in age 0.15)))
              ((:recover :stunned :dying) 0.0)
              (:chase (progress-in age 0.25))
              (t 1.0)))))

(defun foe-step-cycle (look stride &optional (phase 0.0))
  (+ phase (/ (foe-look-distance look) stride)))
(defun foe-gait (look stride phase lift &optional (reach (* stride .25)))
  (stride-target (foe-step-cycle look stride phase) .62 reach lift (foe-look-walk look)))
(defun foe-root (root look)
  "ROOT shrunk and sunk for rising out of the ink, and shrunk away while dying."
  (let* ((s (* (lerpf 0.25 1.0 (foe-look-emerge look)) (- 1.0 (* 0.96 (foe-look-dying look)))))
         (sink (* -1.1 (- 1.0 (foe-look-emerge look))))
         ;; A brief whole-body squash and recoil, not just a white flash.
         (recoil (* 0.11 (foe-look-flash look)))
         (breath (* .018 (sin (* 2.7 (foe-look-clock look))) (- 1.0 (foe-look-lunge look))))
         (sx (* s (+ 1.0 (* 0.35 recoil) breath))) (sy (* s (- 1.0 recoil (* .6 breath)))))
    (mat4-mul root (mat4-mul (mat4-translation (v3 0.0 sink (* -0.6 recoil)))
                             (mat4-scaling (v3 sx sy sx))))))

;;; Palette
(defparameter +ink-body+   (rgb 0.20 0.10 0.30))
(defparameter +ink-belly+  (rgb 0.42 0.28 0.52))
(defparameter +ink-black+  (rgb 0.05 0.03 0.08))
(defparameter +bone+       (rgb 0.92 0.86 0.72))
(defparameter +ember+      (rgb 1.00 0.55 0.20))
(defparameter +eye-yellow+ (rgb 1.00 0.90 0.35))
(defparameter +shell-teal+ (rgb 0.12 0.30 0.38))
(defparameter +shell-sand+ (rgb 0.86 0.74 0.45))
(defparameter +scale-violet+ (rgb 0.18 0.10 0.26))

;;; --- Ink imp: quick, brittle, lunges where you WERE -------------------------------------------------------------------------
(define-model imp-model (time look)
  (:surface :ink)
  (:let ((w (foe-look-walk look)) (cr (foe-look-crouch look)) (lu (foe-look-lunge look)) (fl (* 1.4 (foe-look-flash look)))
         (st (foe-look-stun look)) (gait (* 0.5 (sin (* +tau+ (foe-step-cycle look .95)))))
         (tilt (- (* 0.9 lu) (* 0.4 cr))) (squash (- 1.0 (* 0.25 cr))) (hop (* 0.08 (abs (sin (* time 8.0))) (foe-look-walk look)))
         (eye (+ 1.8 (* 1.2 cr) (* -1.4 st)))))
  (part body :at (0 (+ 0.5 hop (* -0.1 cr)) (* 0.45 lu)) :rot (tilt 0 0) :when nil)
  (part torso :parent body :mesh :creature-cloth-body :scale (0.46 (* 0.44 squash) 0.46) :color +ink-body+ :emissive fl :corruptible 0.2)
  (part belly :parent body :mesh :egg :at (0 -0.10 0.22) :scale (0.29 0.27 0.24) :color +ink-belly+ :emissive fl :corruptible 0.2)
  (part eye-l :parent body :at (0.17 0.14 0.38) :scale (0.10 0.12 0.06) :color +eye-yellow+ :emissive eye :material :glow :corruptible 0.0 :mirror (eye-r))
  (part pupil-l :parent body :at (0.17 0.14 0.43) :scale (0.04 0.07 0.02) :color +ink-black+ :corruptible 0.0 :when (< st 0.5) :mirror (pupil-r))
  (part mouth :parent body :at (0 -0.06 0.43) :scale (0.16 (+ 0.025 (* 0.10 (max cr lu))) 0.04) :color +ember+
              :emissive (+ 0.8 (* 1.5 (max cr lu))) :material :glow :corruptible 0.0)
  ;; two little horns, swept back a touch
  (part horn-l :parent body :mesh :horn :at (0.19 0.36 0.04) :rot (-0.30 0 -0.40) :scale (0.40 0.30 0.40) :color +bone+ :corruptible 0.3 :mirror (horn-r))
  ;; arms: raised in the wind-up, thrown forward in the lunge; a short limb from shoulder to hand, hooked claws on the hand
  (part arm-l :parent body :at (0.38 -0.02 0.1) :rot ((+ (* -1.3 cr) (* -0.9 lu) (* 0.4 gait w)) 0 -0.4) :when nil)
  (part hand-l :parent arm-l :mesh :creature-fist :at (0 -0.18 0.05) :scale (0.10 0.12 0.10) :color +ink-body+ :emissive fl :corruptible 0.2)
  (limb sleeve-l :profile :muscle :from arm-l :to hand-l :radius 0.075 :radius-end 0.062 :color +ink-body+ :emissive fl :corruptible 0.2)
  (part claw-l :parent arm-l :mesh :claw :at (0 -0.27 0.07) :rot (2.6 0 0) :scale (0.20 0.13 0.20) :color +bone+ :corruptible 0.3)
  (part arm-r :parent body :at (-0.38 -0.02 0.1) :rot ((+ (* -1.3 cr) (* -0.9 lu) (* -0.4 gait w)) 0 0.4) :when nil)
  (part hand-r :parent arm-r :mesh :creature-fist :at (0 -0.18 0.05) :scale (0.10 0.12 0.10) :color +ink-body+ :emissive fl :corruptible 0.2)
  (limb sleeve-r :profile :muscle :from arm-r :to hand-r :radius 0.075 :radius-end 0.062 :color +ink-body+ :emissive fl :corruptible 0.2)
  (part claw-r :parent arm-r :mesh :claw :at (0 -0.27 0.07) :rot (2.6 0 0) :scale (0.20 0.13 0.20) :color +bone+ :corruptible 0.3)
  ;; Short legs connect the animated body to its ground contacts.
  (part hip-l :parent body :at (.17 -.26 0) :when nil :mirror (hip-r))
  (part foot-l :mesh :creature-paw :at (0.18 (+ 0.08 (* 0.1 (max 0.0 gait) w)) (* 0.3 gait w)) :rot (1.5708 0 0) :scale (0.11 0.17 0.08) :color +ink-black+ :corruptible 0.2)
  (part foot-r :mesh :creature-paw :at (-0.18 (+ 0.08 (* 0.1 (max 0.0 (- gait)) w)) (* -0.3 gait w)) :rot (1.5708 0 0) :scale (0.11 0.17 0.08) :color +ink-black+ :corruptible 0.2)
  (limb leg-l :profile :muscle :from hip-l :to foot-l :radius .092 :radius-end .063 :color +ink-body+)
  (limb leg-r :profile :muscle :from hip-r :to foot-r :radius .092 :radius-end .063 :color +ink-body+)
  ;; a dripping tail: a tapering limb in three joints
  (part tail-0 :parent body :at (0 -0.10 -0.40) :when nil)
  (part tail-1 :parent body :at ((secondary-wave time .10 5.2 .65) -0.17 -0.64) :when nil)
  (part tail-2 :parent body :at ((secondary-wave time .19 5.2 1.3) -0.30 -0.86) :when nil)
  (limb tail-a :from tail-0 :to tail-1 :radius 0.13 :radius-end 0.085 :color +ink-body+ :emissive fl :corruptible 0.2 :sway 0.1)
  (limb tail-b :from tail-1 :to tail-2 :radius 0.085 :radius-end 0.03 :color +ink-black+ :corruptible 0.2 :sway 0.3)
  ;; a halo of little stars when stunned
  (part star-a :at ((* 0.45 (cos (* time 6.0))) 1.25 (* 0.45 (sin (* time 6.0)))) :scale (0.06 0.06 0.06)
               :color +eye-yellow+ :emissive 2.5 :material :glow :corruptible 0.0 :when (> st 0.5))
  (part star-b :at ((* 0.45 (cos (+ 2.1 (* time 6.0)))) 1.25 (* 0.45 (sin (+ 2.1 (* time 6.0))))) :scale (0.06 0.06 0.06)
               :color +eye-yellow+ :emissive 2.5 :material :glow :corruptible 0.0 :when (> st 0.5))
  (part star-c :at ((* 0.45 (cos (+ 4.2 (* time 6.0)))) 1.25 (* 0.45 (sin (+ 4.2 (* time 6.0))))) :scale (0.06 0.06 0.06)
               :color +eye-yellow+ :emissive 2.5 :material :glow :corruptible 0.0 :when (> st 0.5)))

;;; --- Shellback: a beetle in a closed bracket. Guard up until it slams; then the shell opens ------------------
(define-model shell-model (time look)
  (:surface :ink)
  (:let ((w (foe-look-walk look)) (cr (foe-look-crouch look)) (lu (foe-look-lunge look)) (rc (foe-look-recover look))
         (fl (* 1.4 (foe-look-flash look))) (st (foe-look-stun look)) (g (foe-look-guard look))
         (unguard (- 1.0 g)) (gait (sin (* +tau+ (foe-step-cycle look 1.4))))
         (ga (* 0.45 gait w)) (gb (* -0.45 gait w))
         (lift (* 0.75 (- cr (* 1.3 lu)))) (stomp (* 0.12 (max 0.0 (- (* 1.5 lu) 0.5))))))
  (part body :at (0 (+ 0.50 lift (* 0.04 (abs gait) w)) 0) :rot ((* -0.18 cr) 0 0) :when nil)
  ;; two shell halves hinge outward when the guard is down
  (part half-l :parent body :at (0.12 0.30 0) :rot (0 0 (* -0.75 unguard)) :when nil)
  (part half-r :parent body :at (-0.12 0.30 0) :rot (0 0 (* 0.75 unguard)) :when nil)
  (part shell-l :parent half-l :at (0.38 0.06 0) :scale (0.52 0.50 1.02) :color +shell-teal+ :emissive fl :corruptible 0.25)
  (part shell-r :parent half-r :at (-0.38 0.06 0) :scale (0.52 0.50 1.02) :color +shell-teal+ :emissive fl :corruptible 0.25)
  (part rim-l :parent half-l :mesh :egg :at (0.84 -0.06 0) :rot (1.5708 0 0) :scale (0.09 0.88 0.12) :color +shell-sand+ :corruptible 0.3)
  (part rim-r :parent half-r :mesh :egg :at (-0.84 -0.06 0) :rot (1.5708 0 0) :scale (0.09 0.88 0.12) :color +shell-sand+ :corruptible 0.3)
  ;; the bracket sigil on its back: [ in gold
  (part sig-v :parent half-l :at (0.16 0.56 -0.02) :scale (0.07 0.05 0.56) :color +gold+ :emissive (+ 0.8 (* 1.2 g)) :material :glow :corruptible 0.0)
  (part sig-t :parent half-l :at (0.30 0.54 0.56) :scale (0.17 0.05 0.07) :color +gold+ :emissive (+ 0.8 (* 1.2 g)) :material :glow :corruptible 0.0)
  (part sig-b :parent half-l :at (0.30 0.54 -0.60) :scale (0.17 0.05 0.07) :color +gold+ :emissive (+ 0.8 (* 1.2 g)) :material :glow :corruptible 0.0)
  ;; the soft belly that the shell was hiding
  (part belly :parent body :mesh :egg :at (0 0.12 0) :rot (1.5708 0 0) :scale (0.72 0.95 0.34) :color +ember+ :emissive (+ 0.15 (* 1.5 unguard)) :corruptible 0.1)
  ;; head and curved mandibles
  (part head :parent body :mesh :egg :at (0 0.10 1.08) :rot (1.5708 0 0) :scale (0.34 0.36 0.30) :color +ink-black+ :emissive fl :corruptible 0.2)
  (part eye-l :parent body :at (0.17 0.20 1.34) :scale (0.07 0.07 0.05) :color +eye-yellow+ :emissive (+ 2.0 (* -1.6 st)) :material :glow :corruptible 0.0 :mirror (eye-r))
  (part jaw-l :parent body :mesh :claw :at (0.12 0.02 1.38) :rot (1.3 -0.5 0) :scale (0.20 0.26 0.20) :color +bone+ :corruptible 0.3 :mirror (jaw-r))
  ;; six legs, each a thigh, a shin and a foot; the two sides walk in a tripod gait (GA and GB swap sides)
  (part hip-fl :parent body :at (0.50 -0.08 0.55) :rot (ga 0 0) :when nil :mirror (hip-fr (ga . gb)))
  (part knee-fl :parent hip-fl :at (0.30 0.06 0) :when nil :mirror (knee-fr))
  (part foot-fl :parent knee-fl :at (0.14 -0.48 0) :when nil :mirror (foot-fr))
  (limb thigh-fl :profile :muscle :from hip-fl :to knee-fl :radius 0.10 :radius-end 0.085 :color +ink-black+ :corruptible 0.2 :mirror (thigh-fr))
  (limb shin-fl :profile :muscle :from knee-fl :to foot-fl :radius 0.085 :radius-end 0.05 :color +ink-black+ :corruptible 0.2 :mirror (shin-fr))
  (part hip-ml :parent body :at (0.58 -0.10 0.0) :rot (gb 0 0) :when nil :mirror (hip-mr (gb . ga)))
  (part knee-ml :parent hip-ml :at (0.32 0.06 0) :when nil :mirror (knee-mr))
  (part foot-ml :parent knee-ml :at (0.14 -0.46 0) :when nil :mirror (foot-mr))
  (limb thigh-ml :profile :muscle :from hip-ml :to knee-ml :radius 0.10 :radius-end 0.085 :color +ink-black+ :corruptible 0.2 :mirror (thigh-mr))
  (limb shin-ml :profile :muscle :from knee-ml :to foot-ml :radius 0.085 :radius-end 0.05 :color +ink-black+ :corruptible 0.2 :mirror (shin-mr))
  (part hip-bl :parent body :at (0.50 -0.08 -0.55) :rot (ga 0 0) :when nil :mirror (hip-br (ga . gb)))
  (part knee-bl :parent hip-bl :at (0.30 0.06 0) :when nil :mirror (knee-br))
  (part foot-bl :parent knee-bl :at (0.14 -0.48 0) :when nil :mirror (foot-br))
  (limb thigh-bl :profile :muscle :from hip-bl :to knee-bl :radius 0.10 :radius-end 0.085 :color +ink-black+ :corruptible 0.2 :mirror (thigh-br))
  (limb shin-bl :profile :muscle :from knee-bl :to foot-bl :radius 0.085 :radius-end 0.05 :color +ink-black+ :corruptible 0.2 :mirror (shin-br))
  ;; dust ring at the slam
  (part slam :at (0 0.08 0) :scale ((+ 1.0 (* 3.0 stomp)) 1.0 (+ 1.0 (* 3.0 stomp))) :mesh :ring :color +bone+ :emissive 1.2
             :material :ribbon :corruptible 0.0 :when (> stomp 0.02)))

;;; --- Spitter: a quill that remembers being a pen -----------------------------------------------------------------------
(define-model spitter-model (time look)
  (:surface :ink)
  (:let ((w (foe-look-walk look)) (cr (foe-look-crouch look)) (rc (foe-look-recover look)) (fl (* 1.4 (foe-look-flash look)))
         (st (foe-look-stun look)) (gait (sin (* time 6.0)))
         (lean (+ (* -0.35 cr) (* 0.35 (- 1.0 rc) (if (> rc 0.0) 1.0 0.0)))) (sac (+ 1.0 (* 0.9 cr) (* -0.5 (if (> rc 0.0) (- 1.0 rc) 0.0))))
         (sway (* 0.06 (sin (* time 2.0))))))
  ;; the stalk is two limbs meeting at a bend that deepens as it winds up to spit
  (part stalk-base :at (0 0.1 0) :rot (lean 0 sway) :when nil)
  (part stalk-mid :parent stalk-base :at (0 0.72 0) :rot ((+ 0.10 (* 0.30 cr)) 0 0) :when nil)
  (part stalk-top :parent stalk-mid :at (0 0.74 0) :rot ((* 0.30 cr) 0 0) :when nil)
  (limb stalk-low :profile :muscle :from stalk-base :to stalk-mid :radius 0.17 :radius-end 0.125 :color +ink-body+ :emissive fl :corruptible 0.2 :sway 0.05)
  (limb stalk-high :profile :muscle :from stalk-mid :to stalk-top :radius 0.125 :radius-end 0.105 :color +ink-body+ :emissive fl :corruptible 0.2 :sway 0.1)
  (part sac :parent stalk-top :mesh :egg :at (0 0.05 0.12) :scale ((* 0.24 sac) (* 0.24 sac) (* 0.24 sac)) :color (rgb 0.45 0.20 0.65)
        :emissive (+ 0.4 (* 0.9 cr)) :material :glow :corruptible 0.0)
  (part eye-l :parent stalk-top :at (0.10 0.10 0.32) :scale (0.06 0.07 0.04) :color +eye-yellow+ :emissive (+ 2.0 (* -1.6 st)) :material :glow :corruptible 0.0 :mirror (eye-r))
  ;; the nib: a drop of ink running to a point
  (part nib :parent stalk-top :mesh :drop :at (0 0.36 0) :scale (0.12 0.17 0.12) :color (rgb 0.78 0.80 0.88) :emissive fl :corruptible 0.3)
  ;; two feather vanes, each a pointed blade swept back from the stalk
  (part vane-l :parent stalk-base :mesh :blade :at (0.12 0.95 -0.10) :rot (-0.25 0 -0.85) :scale (0.30 0.62 0.50) :color (rgb 0.35 0.30 0.62) :corruptible 0.2 :sway 0.5 :mirror (vane-r))
  ;; three clutching roots
  (part root-a :at (0.25 0.10 (* 0.15 gait w)) :scale (0.07 0.22 0.07) :rot (0 0 -0.7) :mesh :cone :color +ink-black+ :corruptible 0.2)
  (part root-b :at (-0.25 0.10 (* -0.15 gait w)) :scale (0.07 0.22 0.07) :rot (0 0 0.7) :mesh :cone :color +ink-black+ :corruptible 0.2)
  (part root-c :at (0 0.10 (* -0.28 (+ 1.0 (* 0.3 gait w)))) :scale (0.07 0.22 0.07) :rot (-0.7 0 0) :mesh :cone :color +ink-black+ :corruptible 0.2))

;;; --- Dash: a long stroke of ink. Paws the ground, then runs dead straight --------------------------------------------------------
(define-model dash-model (time look)
  (:surface :ink)
  (:let ((w (foe-look-walk look)) (cr (foe-look-crouch look)) (lu (foe-look-lunge look)) (fl (* 1.4 (foe-look-flash look)))
         (st (foe-look-stun look)) (gait (sin (* +tau+ (foe-step-cycle look 2.0)))) (gallop (max w lu))
         (stretch (+ 1.0 (* 0.28 lu))) (paw (* cr (max 0.0 (sin (* time 17.0)))))
         (bob (* 0.06 (abs gait) w)) (eye (+ 1.8 (* 1.4 cr) (* -1.4 st)))
         (swing-a (+ (* 0.7 gait gallop) (* -1.1 paw))) (swing-b (* -0.7 gait gallop))
         (flex-a (* 0.45 gallop (max 0.0 (sin (+ (* +tau+ (foe-step-cycle look 2.0)) 1.2))))) (flex-b (* 0.45 gallop (max 0.0 (sin (+ (* +tau+ (foe-step-cycle look 2.0)) 4.3)))))))
  (part body :at (0 (+ 0.95 bob (* -0.14 cr)) 0) :rot ((* 0.10 cr) 0 0) :when nil)
  (part torso :parent body :mesh :creature-beast-body :scale (.71 .60 (* 1.20 stretch)) :color +ink-body+ :emissive fl :corruptible 0.2)
  (part belly :parent body :mesh :egg :rot (1.5708 0 0) :at (0 -0.22 0.1) :scale (0.46 (* 1.1 stretch) 0.30) :color +ink-belly+ :emissive fl :corruptible 0.2)
  ;; the gold bar down its back: the dash itself, brightest as it charges
  (part bar :parent body :at (0 0.50 0) :scale (0.10 0.05 (* 1.35 stretch)) :color +gold+ :emissive (+ 0.9 (* 1.8 (max cr lu))) :material :glow :corruptible 0.0)
  ;; head, lowered while it paws, thrust out while it runs
  (part head-j :parent body :at (0 0.16 (* 1.30 stretch)) :rot ((+ (* 0.6 cr) (* -0.25 lu)) 0 0) :when nil)
  (part head :parent head-j :at (0 0 0.12) :scale (0.40 0.38 0.50) :color +ink-body+ :emissive fl :corruptible 0.2)
  (part snout :parent head-j :mesh :egg :rot (1.5708 0 0) :at (0 -0.08 0.55) :scale (0.24 0.34 0.20) :color +ink-belly+ :emissive fl :corruptible 0.2)
  (part eye-l :parent head-j :at (0.22 0.12 0.32) :scale (0.08 0.09 0.06) :color +eye-yellow+ :emissive eye :material :glow :corruptible 0.0 :mirror (eye-r))
  ;; one long curved horn, and two pricked ears
  (part horn :parent head-j :mesh :horn :at (0 0.32 0.40) :rot (0.55 0 0) :scale (0.60 0.62 0.60) :color +bone+ :corruptible 0.3)
  (part ear-l :parent head-j :mesh :ear :at (0.30 0.34 -0.10) :rot (-0.2 0 -0.5) :scale (0.12 0.17 0.07) :color +ink-black+ :corruptible 0.2 :mirror (ear-r))
  ;; four legs of two limbs each: a gallop, with the right fore-leg pawing the ground in the windup
  (part hip-fl :at (0.34 0.86 (* 0.95 stretch)) :rot (swing-a 0 0) :when nil)
  (part knee-fl :parent hip-fl :at (0 -0.40 0.04) :rot (flex-a 0 0) :when nil)
  (part foot-fl :parent knee-fl :at (0 -0.38 -0.02) :when nil)
  (limb thigh-fl :profile :muscle :from hip-fl :to knee-fl :radius 0.15 :radius-end 0.105 :color +ink-black+ :corruptible 0.2)
  (limb shin-fl :profile :muscle :from knee-fl :to foot-fl :radius 0.105 :radius-end 0.085 :color +ink-black+ :corruptible 0.2)
  (part hoof-fl :parent foot-fl :mesh :creature-hoof :at (0 -0.03 0.03) :rot (1.5708 0 0) :scale (0.10 0.14 0.07) :color +ink-black+ :corruptible 0.2)
  (part hip-fr :at (-0.34 0.86 (* 0.95 stretch)) :rot (swing-b 0 0) :when nil)
  (part knee-fr :parent hip-fr :at (0 -0.40 0.04) :rot (flex-b 0 0) :when nil)
  (part foot-fr :parent knee-fr :at (0 -0.38 -0.02) :when nil)
  (limb thigh-fr :profile :muscle :from hip-fr :to knee-fr :radius 0.15 :radius-end 0.105 :color +ink-black+ :corruptible 0.2)
  (limb shin-fr :profile :muscle :from knee-fr :to foot-fr :radius 0.105 :radius-end 0.085 :color +ink-black+ :corruptible 0.2)
  (part hoof-fr :parent foot-fr :mesh :creature-hoof :at (0 -0.03 0.03) :rot (1.5708 0 0) :scale (0.10 0.14 0.07) :color +ink-black+ :corruptible 0.2)
  (part hip-bl :at (0.34 0.86 (* -0.95 stretch)) :rot (swing-b 0 0) :when nil)
  (part knee-bl :parent hip-bl :at (0 -0.40 -0.04) :rot ((- flex-b) 0 0) :when nil)
  (part foot-bl :parent knee-bl :at (0 -0.38 0.02) :when nil)
  (limb thigh-bl :profile :muscle :from hip-bl :to knee-bl :radius 0.17 :radius-end 0.11 :color +ink-black+ :corruptible 0.2)
  (limb shin-bl :profile :muscle :from knee-bl :to foot-bl :radius 0.11 :radius-end 0.085 :color +ink-black+ :corruptible 0.2)
  (part hoof-bl :parent foot-bl :mesh :creature-hoof :at (0 -0.03 0.03) :rot (1.5708 0 0) :scale (0.10 0.14 0.07) :color +ink-black+ :corruptible 0.2)
  (part hip-br :at (-0.34 0.86 (* -0.95 stretch)) :rot ((* 0.7 gait gallop) 0 0) :when nil)
  (part knee-br :parent hip-br :at (0 -0.40 -0.04) :rot ((- flex-a) 0 0) :when nil)
  (part foot-br :parent knee-br :at (0 -0.38 0.02) :when nil)
  (limb thigh-br :profile :muscle :from hip-br :to knee-br :radius 0.17 :radius-end 0.11 :color +ink-black+ :corruptible 0.2)
  (limb shin-br :profile :muscle :from knee-br :to foot-br :radius 0.11 :radius-end 0.085 :color +ink-black+ :corruptible 0.2)
  (part hoof-br :parent foot-br :mesh :creature-hoof :at (0 -0.03 0.03) :rot (1.5708 0 0) :scale (0.10 0.14 0.07) :color +ink-black+ :corruptible 0.2)
  ;; a tapering brush of a tail
  (part tail-0 :parent body :at (0 0.12 (* -1.45 stretch)) :when nil)
  (part tail-1 :parent body :at ((secondary-wave time .14 5.2 .65) 0.34 (* -1.85 stretch)) :when nil)
  (part tail-2 :parent body :at ((secondary-wave time .26 5.2 1.3) 0.50 (* -2.20 stretch)) :when nil)
  (limb tail-a :from tail-0 :to tail-1 :radius 0.12 :radius-end 0.09 :color +ink-black+ :corruptible 0.2 :sway 0.2)
  (limb tail-b :from tail-1 :to tail-2 :radius 0.09 :radius-end 0.03 :color +ink-black+ :corruptible 0.2 :sway 0.4)
  ;; an ink streak trailing behind while it runs
  (part streak-a :at (0 0.55 -2.2) :rot (1.5708 0 0) :scale (0.30 (* 2.6 lu) 0.05) :mesh :cone :color (rgb 0.45 0.2 0.8) :emissive 1.4 :material :glow :corruptible 0.0 :when (> lu 0.1))
  (part streak-b :at (0.4 0.35 -2.0) :rot (1.5708 0 0) :scale (0.18 (* 2.0 lu) 0.04) :mesh :cone :color (rgb 0.45 0.2 0.8) :emissive 1.2 :material :glow :corruptible 0.0 :when (> lu 0.1))
  (part streak-c :at (-0.4 0.75 -2.0) :rot (1.5708 0 0) :scale (0.18 (* 2.0 lu) 0.04) :mesh :cone :color (rgb 0.45 0.2 0.8) :emissive 1.2 :material :glow :corruptible 0.0 :when (> lu 0.1))
  ;; stars when it has run into a tree
  (part star-a :at ((* 0.55 (cos (* time 6.0))) 1.9 (* 0.55 (sin (* time 6.0)))) :scale (0.07 0.07 0.07) :color +eye-yellow+ :emissive 2.5 :material :glow :corruptible 0.0 :when (> st 0.5))
  (part star-b :at ((* 0.55 (cos (+ 2.1 (* time 6.0)))) 1.9 (* 0.55 (sin (+ 2.1 (* time 6.0))))) :scale (0.07 0.07 0.07) :color +eye-yellow+ :emissive 2.5 :material :glow :corruptible 0.0 :when (> st 0.5))
  (part star-c :at ((* 0.55 (cos (+ 4.2 (* time 6.0)))) 1.9 (* 0.55 (sin (+ 4.2 (* time 6.0))))) :scale (0.07 0.07 0.07) :color +eye-yellow+ :emissive 2.5 :material :glow :corruptible 0.0 :when (> st 0.5)))

;;; --- Ampersand: a plump &, hovering, who calls imps out of its margins --------------------------------------------------------------
(define-model ampersand-model (time look)
  (:surface :ink)
  (:let ((cr (foe-look-crouch look)) (lu (foe-look-lunge look)) (fl (* 1.4 (foe-look-flash look))) (st (foe-look-stun look))
         (call (max cr lu)) (hover (+ 0.18 (* 0.10 (sin (* time 2.2))))) (raise (+ -2.5 (* 2.2 call)))
         (glow (+ 0.9 (* 2.0 call))) (eye (+ 1.8 (* 1.2 call) (* -1.4 st)))))
  (part body :at (0 hover 0) :when nil)
  (part belly :parent body :mesh :egg :at (0 0.80 0) :scale (0.74 0.68 0.62) :color +ink-body+ :emissive fl :corruptible 0.2)
  (part head :parent body :at (0 1.70 0.04) :scale (0.46 0.42 0.40) :color +ink-body+ :emissive fl :corruptible 0.2)
  ;; the loops of the &: a big gold hoop on the belly and a small one on the face
  (part loop-low :parent body :at (0 0.80 0.52) :rot (1.5708 0 0) :scale (0.46 1.0 0.46) :mesh :ring :color +gold+ :emissive glow :material :ribbon :corruptible 0.0)
  (part loop-up :parent body :at (0 1.70 0.36) :rot (1.5708 0 0) :scale (0.26 1.0 0.26) :mesh :ring :color +gold+ :emissive glow :material :ribbon :corruptible 0.0)
  ;; the two long strokes: a curling tail leaving at the lower right, a flick at the upper left
  (part stroke-tail :parent body :mesh :horn :at (-0.55 0.20 -0.10) :rot (0 0 1.0) :scale (0.75 1.0 0.75) :color +ink-black+ :corruptible 0.2 :sway 0.2)
  (part stroke-flick :parent body :mesh :horn :at (0.30 2.00 -0.05) :rot (0 0 -0.9) :scale (0.45 0.55 0.45) :color +ink-black+ :corruptible 0.2 :sway 0.3)
  (part eye-l :parent body :at (0.17 1.75 0.37) :scale (0.07 0.08 0.05) :color +eye-yellow+ :emissive eye :material :glow :corruptible 0.0 :mirror (eye-r))
  ;; arms: a limb from shoulder to hand, hanging out and down, thrown up to call
  (part arm-l :parent body :at (0.66 1.15 0.0) :rot (0 0 (- raise)) :when nil :mirror (arm-r))
  (part hand-l :parent arm-l :at (0 0.68 0) :scale (0.13 0.13 0.13) :color +gold+ :emissive glow :material :glow :corruptible 0.0 :mirror (hand-r))
  (limb sleeve-l :profile :muscle :from arm-l :to hand-l :radius 0.13 :radius-end 0.09 :color +ink-body+ :emissive fl :corruptible 0.2 :sway 0.1 :mirror (sleeve-r))
  ;; a ring of motes circles it while it calls
  (part mote-a :at ((* 1.2 (cos (* time 4.0))) (+ 1.4 hover) (* 1.2 (sin (* time 4.0)))) :scale (0.09 0.09 0.09) :color (rgb 0.7 0.4 1.0) :emissive 2.5 :material :glow :corruptible 0.0 :when (> call 0.15))
  (part mote-b :at ((* 1.2 (cos (+ 2.1 (* time 4.0)))) (+ 1.0 hover) (* 1.2 (sin (+ 2.1 (* time 4.0))))) :scale (0.09 0.09 0.09) :color (rgb 0.7 0.4 1.0) :emissive 2.5 :material :glow :corruptible 0.0 :when (> call 0.15))
  (part mote-c :at ((* 1.2 (cos (+ 4.2 (* time 4.0)))) (+ 1.7 hover) (* 1.2 (sin (+ 4.2 (* time 4.0))))) :scale (0.09 0.09 0.09) :color (rgb 0.7 0.4 1.0) :emissive 2.5 :material :glow :corruptible 0.0 :when (> call 0.15))
  ;; it hovers: a faint shadow ring on the ground
  (part shadow :at (0 0.05 0) :scale (0.9 1.0 0.9) :mesh :ring :color (rgb 0.3 0.15 0.5) :emissive 0.5 :material :ribbon :corruptible 0.0))

(defun parenthesis-glyph-mesh (key side)
  "A curved, tapered 3D ink stroke, not a closed hoop. SIDE +1 makes ),
   SIDE -1 makes (. The open ends remain separated by two world units."
  (tube-mesh key
    (lambda (u) (let ((y (- (* 2.0 u) 1.0)))
                  (values (* side (- (* .60 (- 1.0 (* y y))) .30)) y 0.0)))
    (lambda (u) (+ .035 (* .105 (sin (* +pi+ u)))))
    :steps 32 :segments 12 :caps t))

;;; --- Open Parenthesis: one of the Serpent's eight heads ----------------------------------------------------------------------------
;;; LOOK drives the bite (rear back, slam down), GAPE holds the jaws wide for CLOSE.
(define-model head-model (time look)
  (:surface :ink)
  (:let ((cr (foe-look-crouch look)) (lu (foe-look-lunge look)) (rc (foe-look-recover look)) (fl (* 1.4 (foe-look-flash look)))
         (gp (foe-look-gape look)) (st (foe-look-stun look))
         (agape (max gp (* 0.8 cr) (* 0.9 lu))) (bob (* 0.12 (sin (* time 1.6))))
         (fwd (* 1.7 lu)) (drop (* 1.6 lu)) (up (* 0.5 cr))))
  (part neck-top :at (0 (+ 3.2 bob up (- drop) (* -0.5 gp)) (+ (- (* 0.7 cr)) fwd)) :rot ((+ (* -0.45 cr) (* 0.75 lu) (* -0.55 gp)) 0 0) :when nil)
  (part skull :parent neck-top :scale (0.95 0.72 1.25) :color +scale-violet+ :emissive fl :corruptible 0.15)
  ;; a long muzzle: an egg lying forward, plump at the brow and narrowing to the nose
  (part snout :parent neck-top :mesh :egg :rot (1.5708 0 0) :at (0 -0.08 1.10) :scale (0.60 0.95 0.40) :color +scale-violet+ :emissive fl :corruptible 0.15)
  (part nostril-l :parent neck-top :at (0.2 0.05 1.95) :scale (0.07 0.05 0.05) :color +ember+ :emissive 1.5 :material :glow :corruptible 0.0 :mirror (nostril-r))
  (part jaw-joint :parent neck-top :at (0 -0.30 0.35) :rot ((* 0.95 agape) 0 0) :when nil)
  (part jaw :parent jaw-joint :mesh :egg :rot (1.5708 0 0) :at (0 -0.05 0.85) :scale (0.55 0.98 0.20) :color +ink-body+ :emissive fl :corruptible 0.15)
  (part mouth :parent neck-top :at (0 -0.28 1.05) :scale (0.52 (+ 0.02 (* 0.30 agape)) 0.72) :color +ember+
        :emissive (+ 0.5 (* 1.8 agape)) :material :glow :corruptible 0.0 :when (> agape 0.05))
  ;; fangs curving back toward the throat
  (part tooth-l :parent neck-top :mesh :claw :at (0.30 -0.40 1.58) :rot (3.14 0 0) :scale (0.34 0.34 0.34) :color +bone+ :corruptible 0.3 :mirror (tooth-r))
  (part eye-l :parent neck-top :at (0.58 0.28 0.72) :scale (0.16 0.12 0.14) :color (if (> gp 0.5) +bone+ +eye-yellow+)
        :emissive (+ 2.0 (* -1.4 st) (* fl 0.6)) :material :glow :corruptible 0.0 :mirror (eye-r))
  ;; three long horns sweeping back from the brow
  (part horn-l :parent neck-top :mesh :horn :at (0.42 0.62 -0.35) :rot (-0.9 0 -0.4) :scale (0.62 0.80 0.62) :color +bone+ :corruptible 0.3 :mirror (horn-r))
  (part horn-c :parent neck-top :mesh :horn :at (0 0.72 -0.10) :rot (-0.7 0 0) :scale (0.55 0.65 0.55) :color +bone+ :corruptible 0.3)
  ;; the unmatched opening parenthesis marks the brow.
  (part brow-a :parent neck-top :at (0 .50 1.03) :mesh :opening-parenthesis :scale (.25 .25 .25) :color +gold+ :emissive (+ 1.0 (* 1.5 gp)) :material :glow :corruptible 0.0)
  (part ring-wait :at (0 0.15 0) :scale (1.9 1.0 1.9) :mesh :ring :color (rgb 1.0 0.85 0.4) :emissive (+ 0.8 (* 0.5 (sin (* time 5.0))))
        :material :ribbon :corruptible 0.0 :when (> gp 0.5)))

(defun neck-parts (root look time cx cz)
  "The Serpent's neck as a chain of tapering limbs from the body at (CX, CZ) up to the head above ROOT. A plain function
rather than a model, because the number of segments is a loop: it lists the joints, then draws one limb between each
neighbouring pair with LIMB-PLACEMENT, in two alternating scale colours. Returns model parts."
  (let* ((origin (mat4-transform-point root (v3 0.0 0.0 0.0))) (hx (v3-x origin)) (hy (v3-y origin)) (hz (v3-z origin))
         (rise (foe-look-emerge look)) (n 9)
         (joints (loop for i from 0 to n
                       for u = (/ (float i 1.0) n)
                       for arch = (* 2.6 (sin (* +pi+ (min 1.0 (* 1.15 u)))))
                       collect (cons (v3 (lerpf cx hx u) (+ hy (lerpf 1.2 3.0 (* u u)) (* arch rise) (* 0.25 (sin (+ (* time 1.4) (* 2.2 u)))) (* -2.5 (- 1.0 rise)))
                                         (lerpf cz hz u))
                                     (lerpf 1.05 0.62 u)))))
    (loop for ((from . r) (to . r-end)) on joints
          for i from 0
          while to
          collect (multiple-value-bind (matrix key) (limb-placement from to r r-end)
                    (make-model-part :mesh key :material :toon
                                     :inst (make-draw-inst :matrix matrix
                                                           :color (if (evenp i) +scale-violet+ (rgb 0.24 0.14 0.34))
                                                           :params (v4 (* 1.2 (foe-look-flash look)) 0.15 0.0 0.0)))))))

;;; --- The Serpent's body in the middle of the den ----------------------------------------------------------------------
(define-model kakko-model (time grow)
  (:surface :ink)
  (part mound :at (0 (* -0.4 (- 1.0 grow)) 0) :scale ((* 4.4 grow) (* 1.9 grow) (* 4.4 grow)) :color +scale-violet+ :corruptible 0.1)
  (part crest :at (0 (* 1.5 grow) 0) :scale ((* 2.6 grow) (* 1.0 grow) (* 2.6 grow)) :color (rgb 0.24 0.14 0.34) :corruptible 0.1)
  (part rune-a :at (0 0.1 0) :scale ((* 6.5 grow) 1.0 (* 6.5 grow)) :mesh :ring :color (rgb 0.7 0.35 1.0)
        :emissive (+ 1.0 (* 0.6 (sin (* time 2.0)))) :material :ribbon :corruptible 0.0)
  (part rune-b :at (0 0.12 0) :rot (0 (* time 0.5) 0) :scale ((* 5.0 grow) 1.0 (* 5.0 grow)) :mesh :ring :color (rgb 1.0 0.5 0.4)
        :emissive 0.8 :material :ribbon :corruptible 0.0)
  ;; the missing closing parenthesis: a spectral curved mark hovering above.
  (part hoop :at (0 (+ 3.6 (* 0.15 (sin (* time 1.5)))) 0) :rot (0 (* time 0.6) 0) :scale ((* 1.2 grow) (* 1.2 grow) (* 1.2 grow)) :mesh :closing-parenthesis
        :color (rgb 1.0 0.9 0.5) :emissive 1.4 :material :glow :corruptible 0.0))

;;; --- Ink blob (spat by Spitters and heads) and pickups ---------------------------------------------------------------
(define-model blob-model (time spin)
  (:surface :ink)
  (part core :at (0 1.0 0) :scale (0.36 0.36 0.36) :color +ink-black+ :emissive 0.3 :corruptible 0.0)
  (part spot-a :at ((* 0.28 (sin (* spin 9.0))) 1.1 (* 0.28 (cos (* spin 9.0)))) :scale (0.13 0.13 0.13) :color (rgb 0.7 0.4 1.0) :emissive 2.5 :material :glow :corruptible 0.0)
  (part spot-b :at ((* -0.28 (sin (* spin 7.0))) 0.9 (* -0.28 (cos (* spin 7.0)))) :scale (0.10 0.10 0.10) :color (rgb 0.7 0.4 1.0) :emissive 2.5 :material :glow :corruptible 0.0))

(define-model moon-shot-model (time)
  (part core :mesh :egg :at (0 .92 .05) :scale (.15 .15 .42) :color (rgb .72 .92 1.0) :emissive 2.6 :material :glow)
  (part aura :mesh :torus :at (0 .92 -.14) :rot (1.5708 (* time 7.0) 0) :scale (.23 .23 .23) :color (rgb .98 .71 .32) :emissive 1.6 :material :glow)
  (each (i 4)
    (part trail :mesh :egg :at (0 .92 (- -.22 (* i .24))) :scale ((- .12 (* i .022)) (- .12 (* i .022)) .20) :color (rgb .44 .73 1.0) :material :glow :emissive (- 1.9 (* .26 i)))))
(define-model coin-model (time appear)
  (:surface :gold)
  (part coin :at (0 (+ 0.75 (* 0.1 (sin (* time 3.0)))) 0) :rot (1.5708 (* time 3.2) 0) :mesh :cylinder
             :scale ((* 0.30 appear) (* 0.05 appear) (* 0.30 appear)) :color +gold+ :emissive 0.7 :corruptible 0.0)
  (part hole :at (0 (+ 0.75 (* 0.1 (sin (* time 3.0)))) 0) :rot (1.5708 (* time 3.2) 0) :mesh :cylinder
             :scale ((* 0.09 appear) (* 0.07 appear) (* 0.09 appear)) :color (rgb 0.45 0.30 0.12) :corruptible 0.0))

(define-model ink-drop-model (time appear)
  (:surface :ink)
  (:let ((y (+ 0.62 (* 0.1 (sin (* time 3.0)))))))
  (part drop :mesh :drop :at (0 y 0) :scale ((* 0.17 appear) (* 0.17 appear) (* 0.17 appear)) :color (rgb 0.10 0.14 0.40)
             :emissive 1.0 :corruptible 0.0)
  (part shine :at (0.06 (+ y 0.04) 0.12) :scale ((* 0.05 appear) (* 0.05 appear) (* 0.05 appear)) :color (rgb 0.6 0.9 1.0)
              :emissive 2.5 :material :glow :corruptible 0.0))

(define-model heart-model (time appear)
  (:surface :vermilion)
  (:let ((y (+ 0.75 (* 0.1 (sin (* time 3.0))))) (beat (+ 1.0 (* 0.12 (max 0.0 (sin (* time 7.0)))))) (a (* appear beat))))
  (part lobe-l :at (0.10 y 0) :scale ((* 0.14 a) (* 0.14 a) (* 0.12 a)) :color (rgb 0.92 0.22 0.32) :emissive 0.7 :corruptible 0.0)
  (part lobe-r :at (-0.10 y 0) :scale ((* 0.14 a) (* 0.14 a) (* 0.12 a)) :color (rgb 0.92 0.22 0.32) :emissive 0.7 :corruptible 0.0)
  (part point :at (0 (- y (* 0.16 a)) 0) :rot (3.14159 0 0) :scale ((* 0.20 a) (* 0.22 a) (* 0.12 a)) :mesh :cone :color (rgb 0.92 0.22 0.32) :emissive 0.7 :corruptible 0.0))

;;; A lore scrap lying in the grass: a little scroll turning in its own light.
(define-model fragment-model (time)
  (:surface :paper)
  (:let ((y (+ 0.8 (* 0.12 (sin (* time 2.0)))) ) (turn (* time 1.1))))
  (part roll :at (0 y 0) :rot (0 turn 1.5708) :mesh :cylinder :scale (0.10 0.34 0.10) :color +parchment+ :emissive 0.5 :corruptible 0.0)
  (part cap-a :at ((* 0.34 (sin turn)) y (* 0.34 (cos turn))) :scale (0.13 0.13 0.13) :color +vermilion+ :corruptible 0.0)
  (part cap-b :at ((* -0.34 (sin turn)) y (* -0.34 (cos turn))) :scale (0.13 0.13 0.13) :color +vermilion+ :corruptible 0.0)
  (part glow :at (0 y 0) :scale (0.65 0.65 0.65) :color (rgb 1.0 0.9 0.5) :emissive 0.8 :material :glow :corruptible 0.0)
  (part spot :at (0 0.06 0) :scale (0.7 1.0 0.7) :mesh :ring :color (rgb 1.0 0.9 0.5) :emissive 0.9 :material :ribbon :corruptible 0.0))

;;; A withered tree: black and bare, ruined by the ink, until BLOOM (0..1) wakes it into pink blossom.
;;; The trunk is two limbs; each branch is a limb and a twig, so the boughs bend where they fork.
(define-model withered-model (time bloom)
  (:surface :bark)
  (:let ((sway (* 0.02 (sin (* time 1.3)))) (bark (v4-lerp (rgb 0.30 0.27 0.30) (rgb 0.42 0.28 0.22) bloom)) (c (- 1.0 bloom))))
  (part root :at (0 0.10 0) :when nil)
  (part waist :parent root :at (0 1.45 0) :rot (0 0 sway) :when nil)
  (part crown :parent waist :at (0 (+ 1.40 (* 0.3 bloom)) 0) :rot (0 0 sway) :when nil)
  (limb trunk-low :profile :muscle :from root :to waist :radius 0.38 :radius-end 0.27 :color bark :corruptible c)
  (limb trunk-high :profile :muscle :from waist :to crown :radius 0.27 :radius-end 0.15 :color bark :corruptible c)
  (part limb-a :at (0 2.0 0) :rot (0 0 -0.9) :when nil)
  (part knot-a :parent limb-a :at (0 1.7 0) :rot (0 0 1.1) :when nil)
  (part tip-a :parent knot-a :at (0 1.0 0) :when nil)
  (limb branch-a :profile :muscle :from limb-a :to knot-a :radius 0.15 :radius-end 0.09 :color bark :corruptible c :sway 0.1)
  (limb twig-a :profile :muscle :from knot-a :to tip-a :radius 0.09 :radius-end 0.035 :color bark :corruptible c :sway 0.2)
  (part limb-b :at (0 2.5 0) :rot (0 2.4 0.8) :when nil)
  (part knot-b :parent limb-b :at (0 1.5 0) :rot (0 0 -1.0) :when nil)
  (part tip-b :parent knot-b :at (0 0.9 0) :when nil)
  (limb branch-b :profile :muscle :from limb-b :to knot-b :radius 0.12 :radius-end 0.08 :color bark :corruptible c :sway 0.1)
  (limb twig-b :profile :muscle :from knot-b :to tip-b :radius 0.08 :radius-end 0.03 :color bark :corruptible c :sway 0.2)
  (part limb-c :at (0 1.4 0) :rot (0 4.4 0.7) :when nil)
  (part tip-c :parent limb-c :at (0 1.2 0) :when nil)
  (limb branch-c :profile :muscle :from limb-c :to tip-c :radius 0.11 :radius-end 0.03 :color bark :corruptible c :sway 0.1)
  (part crown-a :at (1.1 (+ 2.6 (* 0.4 bloom)) 0.0) :scale ((* 0.95 bloom) (* 0.75 bloom) (* 0.95 bloom)) :color (hex-color #xE98BB1) :emissive (* 0.25 bloom) :corruptible 0.0 :sway 0.3 :when (> bloom 0.02))
  (part crown-b :at (0.6 (+ 3.1 (* 0.4 bloom)) 0.6) :scale ((* 0.85 bloom) (* 0.7 bloom) (* 0.85 bloom)) :color (hex-color #xF2A7C3) :emissive (* 0.25 bloom) :corruptible 0.0 :sway 0.3 :when (> bloom 0.02))
  (part crown-c :at (0 (+ 3.3 (* 0.4 bloom)) -0.2) :scale ((* 1.1 bloom) (* 0.85 bloom) (* 1.1 bloom)) :color (hex-color #xE98BB1) :emissive (* 0.3 bloom) :corruptible 0.0 :sway 0.3 :when (> bloom 0.02))
  (part crown-d :at (-0.7 (+ 2.3 (* 0.3 bloom)) -0.6) :scale ((* 0.7 bloom) (* 0.55 bloom) (* 0.7 bloom)) :color (hex-color #xF8C1D6) :emissive (* 0.3 bloom) :corruptible 0.0 :sway 0.3 :when (> bloom 0.02))
  (part ring :at (0 0.05 0) :mesh :ring :scale ((+ 0.8 (* 2.2 bloom)) 1.0 (+ 0.8 (* 2.2 bloom))) :color (rgb 1.0 0.8 0.9)
        :emissive (* 0.8 bloom) :material :ribbon :corruptible 0.0 :when (> bloom 0.02)))

;;; --- Characters ------------------------------------------------------------------------------------------------------------------
;;; Bunbuku: a tea-kettle tanuki. TALK is 0..1 and makes him nod; OPEN 0..1 lifts his lid (the closing parenthesis!).
(define-model bunbuku-model (time talk ajar)
  (:surface :fur)
  (:let ((breath (* 0.02 (sin (* time 1.8)))) (nod (* 0.12 talk (sin (* time 9.0)))) (blink (max 0.0 (- (sin (* time 0.9)) 0.96)))
         (eye-h (- 0.07 (* 18.0 blink)))))
  (part kettle :at (0 (+ 0.82 breath) 0) :scale (1.0 0.84 1.0) :color (rgb 0.28 0.27 0.32) :corruptible 0.3)
  (part belly :mesh :egg :at (0 0.74 0.45) :scale (0.60 0.56 0.55) :color +cream+ :corruptible 0.3)
  (part band :at (0 0.92 0) :mesh :ring :scale (1.0 1.0 1.0) :color +gold+ :emissive 0.3 :material :ribbon :corruptible 0.0)
  (part lid :mesh :dome :at (0 (+ 1.50 (* 0.5 ajar)) 0) :rot ((* -0.35 ajar) 0 0) :scale (0.64 0.26 0.64) :color (rgb 0.34 0.33 0.38) :corruptible 0.3)
  (part knob :mesh :drop :at (0 (+ 1.74 (* 0.5 ajar)) 0) :scale (0.09 0.09 0.09) :color +gold+ :corruptible 0.3)
  (part ring-out :at (0 (+ 1.9 (* 1.2 ajar)) 0) :rot (0 (* time .4) 0) :mesh :closing-parenthesis :scale (.40 .40 .40) :color (rgb 1.0 0.95 0.6)
        :emissive 1.8 :material :glow :corruptible 0.0 :when (> ajar 0.05))
  (part head-j :at (0 1.18 0.62) :rot ((+ 0.1 nod) 0 0) :when nil)
  (part head :parent head-j :scale (0.46 0.40 0.42) :color +fur+ :corruptible 0.25)
  (part muzzle :parent head-j :mesh :egg :rot (1.5708 0 0) :at (0 -0.08 0.33) :scale (0.21 0.28 0.17) :color +muzzle+ :corruptible 0.25)
  (part nose :parent head-j :mesh :egg :at (0 0.0 0.58) :scale (0.065 0.055 0.055) :color +fur-dark+ :corruptible 0.25)
  (part mask-l :parent head-j :at (0.19 0.08 0.30) :rot (0 0 0.5) :scale (0.13 0.09 0.10) :color +fur-dark+ :corruptible 0.25 :mirror (mask-r))
  (part eye-l :parent head-j :at (0.19 0.09 0.38) :scale (0.045 eye-h 0.03) :color +cream+ :emissive 0.6 :corruptible 0.0 :mirror (eye-r))
  (part brow-l :parent head-j :at (0.19 0.22 0.34) :rot (0 0 -0.3) :scale (0.10 0.022 0.03) :color (rgb 0.85 0.85 0.85) :corruptible 0.25 :mirror (brow-r))
  (part ear-l :parent head-j :mesh :ear :at (0.29 0.33 -0.06) :rot (0 0 -0.25) :scale (0.12 0.13 0.07) :color +fur-dark+ :corruptible 0.25 :mirror (ear-r))
  ;; spout: two limbs curling up; handle: a flat torus standing on the other side
  (part spout-0 :at (0.80 0.86 0.05) :when nil)
  (part spout-1 :at (1.05 1.00 0.05) :when nil)
  (part spout-2 :at (1.20 1.26 0.05) :when nil)
  (limb spout-a :profile :muscle :from spout-0 :to spout-1 :radius 0.17 :radius-end 0.12 :color (rgb 0.28 0.27 0.32) :corruptible 0.3)
  (limb spout-b :profile :muscle :from spout-1 :to spout-2 :radius 0.12 :radius-end 0.09 :color (rgb 0.28 0.27 0.32) :corruptible 0.3)
  (part handle :mesh :torus :at (-0.96 1.0 0) :rot (0 0 1.5708) :scale (0.44 0.14 0.44) :color (rgb 0.22 0.21 0.26) :corruptible 0.3)
  ;; the brush tail: three joints, tapering to a dark tip
  (part tail-0 :at (0 0.55 -0.86) :when nil)
  (part tail-1 :at (0 0.62 -1.20) :when nil)
  (part tail-2 :at (0 0.78 -1.50) :when nil)
  (limb tail-a :from tail-0 :to tail-1 :radius 0.20 :radius-end 0.19 :color +fur+ :corruptible 0.25 :sway 0.2)
  (limb tail-b :from tail-1 :to tail-2 :radius 0.19 :radius-end 0.07 :color +fur-dark+ :corruptible 0.25 :sway 0.3)
  (part foot-fl :mesh :creature-paw :at (0.45 0.14 0.5) :scale (0.18 0.26 0.14) :color +fur-leg+ :corruptible 0.25 :mirror (foot-fr))
  (part foot-bl :mesh :creature-paw :at (0.45 0.14 -0.45) :scale (0.18 0.26 0.14) :color +fur-leg+ :corruptible 0.25 :mirror (foot-br)))

;;; Ume: a plum-tree spirit with a kind, gnarled face and a crown of blossom.
(define-model ume-model (time talk)
  (:surface :cloth)
  (:let ((sway (* 0.04 (sin (* time 1.1)))) (nod (* 0.1 talk (sin (* time 8.0))))))
  (part trunk-j :at (0 0 0) :rot (sway 0 (* 0.5 sway)) :when nil)
  (part trunk-0 :parent trunk-j :at (0 0.05 0) :when nil)
  (part trunk-1 :parent trunk-j :at (0 1.05 0) :when nil)
  (part trunk-2 :parent trunk-j :at (0 2.10 0) :when nil)
  (limb trunk-low :profile :muscle :from trunk-0 :to trunk-1 :radius 0.42 :radius-end 0.39 :color (rgb 0.38 0.26 0.22) :corruptible 0.3)
  (limb trunk-high :profile :muscle :from trunk-1 :to trunk-2 :radius 0.39 :radius-end 0.30 :color (rgb 0.38 0.26 0.22) :corruptible 0.3)
  (part face-j :parent trunk-j :at (0 1.55 0.34) :rot (nod 0 0) :when nil)
  (part eye-l :parent face-j :at (0.14 0.1 0.05) :scale (0.07 0.05 0.04) :color +cream+ :emissive 1.2 :corruptible 0.0 :mirror (eye-r))
  (part nose :parent face-j :mesh :egg :at (0 -0.04 0.08) :scale (0.055 0.10 0.06) :color (rgb 0.30 0.20 0.17) :corruptible 0.3)
  (part smile :parent face-j :at (0 -0.20 0.04) :scale (0.14 0.025 0.03) :color (rgb 0.2 0.12 0.10) :corruptible 0.3)
  ;; two arms, each a limb and a twig of fingers
  (part arm-l :parent trunk-j :at (0.34 1.5 0) :rot (0 0 -1.0) :when nil)
  (part elbow-l :parent arm-l :at (0 0.55 0) :rot (0 0 0.5) :when nil)
  (part hand-l :parent elbow-l :at (0 0.38 0) :when nil)
  (limb forearm-l :profile :muscle :from arm-l :to elbow-l :radius 0.10 :radius-end 0.075 :color (rgb 0.38 0.26 0.22) :corruptible 0.3 :sway 0.1)
  (limb finger-l :profile :muscle :from elbow-l :to hand-l :radius 0.075 :radius-end 0.035 :color (rgb 0.38 0.26 0.22) :corruptible 0.3 :sway 0.2)
  (part arm-r :parent trunk-j :at (-0.34 1.45 0) :rot (0 0 1.0) :when nil)
  (part elbow-r :parent arm-r :at (0 0.5 0) :rot (0 0 -0.5) :when nil)
  (part hand-r :parent elbow-r :at (0 0.36 0) :when nil)
  (limb forearm-r :profile :muscle :from arm-r :to elbow-r :radius 0.10 :radius-end 0.075 :color (rgb 0.38 0.26 0.22) :corruptible 0.3 :sway 0.1)
  (limb finger-r :profile :muscle :from elbow-r :to hand-r :radius 0.075 :radius-end 0.035 :color (rgb 0.38 0.26 0.22) :corruptible 0.3 :sway 0.2)
  (part crown-a :parent trunk-j :at (0 2.55 0) :scale (0.62 0.46 0.62) :color (hex-color #xE98BB1) :emissive 0.25 :corruptible 0.0 :sway 0.2)
  (part crown-b :parent trunk-j :at (0.55 2.2 0.1) :scale (0.40 0.32 0.40) :color (hex-color #xF2A7C3) :emissive 0.25 :corruptible 0.0 :sway 0.3)
  (part crown-c :parent trunk-j :at (-0.55 2.25 -0.1) :scale (0.42 0.34 0.42) :color (hex-color #xF8C1D6) :emissive 0.25 :corruptible 0.0 :sway 0.3)
  ;; drifting petals: little almonds turning in the air
  (part petal-a :mesh :leaf :at ((* 1.4 (cos (* time 0.8))) (+ 1.6 (* 0.6 (sin (* time 1.3)))) (* 1.4 (sin (* time 0.8)))) :rot ((* time 1.7) (* time 2.3) 0) :scale (0.07 0.05 0.10)
        :color (hex-color #xFFD6E4) :emissive 1.0 :material :glow :corruptible 0.0)
  (part petal-b :mesh :leaf :at ((* 1.2 (cos (+ 2.1 (* time 0.7)))) (+ 1.9 (* 0.5 (sin (* time 1.1)))) (* 1.2 (sin (+ 2.1 (* time 0.7))))) :rot ((* time 1.3) (* time 1.9) 0) :scale (0.07 0.05 0.10)
        :color (hex-color #xFFD6E4) :emissive 1.0 :material :glow :corruptible 0.0)
  (part petal-c :mesh :leaf :at ((* 1.6 (cos (+ 4.2 (* time 0.9)))) (+ 1.2 (* 0.7 (sin (* time 1.2)))) (* 1.6 (sin (+ 4.2 (* time 0.9))))) :rot ((* time 2.1) (* time 1.1) 0) :scale (0.07 0.05 0.10)
        :color (hex-color #xFFD6E4) :emissive 1.0 :material :glow :corruptible 0.0))

;;; Cho the ink-moth: the tanuki's companion. FLAP is the wing angle; it is drawn by the view, not placed as an entity.
(defparameter +cho-scale+ 2.4
  "Cho is drawn larger than a real moth so she reads from the game camera.")

(define-model cho-model (time flap glow)
  (:surface :silk)
  (part aura :scale (0.30 0.26 0.30) :color (rgb 1.0 0.93 0.65) :emissive (* 0.5 glow) :material :glow :corruptible 0.0)
  (part body :mesh :creature-insect-body :rot (1.5708 0 0) :scale (0.055 0.15 0.055) :color +cream+ :emissive 0.4 :corruptible 0.0)
  (part head :at (0 0.02 0.14) :scale (0.055 0.055 0.055) :color +cream+ :emissive 0.4 :corruptible 0.0)
  (part antenna-l :mesh :horn :at (0.03 0.07 0.18) :rot (-0.5 0 -0.3) :scale (0.06 0.13 0.06) :color +cream+ :corruptible 0.0 :mirror (antenna-r))
  (part wing-l-j :at (0.04 0.03 0.04) :rot (0 0 (- flap)) :when nil :mirror (wing-r-j))
  ;; the almond is blunt at one end and pointed at the other, so the wings are turned to put the blunt end outboard
  (part wing-l :parent wing-l-j :mesh :leaf :at (0.20 0 -0.04) :rot (0 3.14159 0) :scale (0.22 0.08 0.34) :color (rgb 0.96 0.92 0.80) :emissive (+ 0.4 glow) :material :glow :corruptible 0.0)
  (part wing-r :parent wing-r-j :mesh :leaf :at (-0.20 0 -0.04) :scale (0.22 0.08 0.34) :color (rgb 0.96 0.92 0.80) :emissive (+ 0.4 glow) :material :glow :corruptible 0.0)
  (part eye-spot-l :parent wing-l-j :at (0.24 0.014 -0.04) :scale (0.05 0.012 0.05) :color (rgb 0.35 0.25 0.55) :emissive 0.6 :material :glow :corruptible 0.0 :mirror (eye-spot-r)))

;;; --- The ink ring ------------------------------------------------------------------------------------------------------------------
(defun arena-parts (root radius state time since)
  "A ring of ink posts around an arena. STATE is :idle (a faint ring on the ground), :active (tall glowing
posts and a bright wall of light) or :cleared (a small gold ring). SINCE is seconds since the state changed.
A function, not a model: the post count is a loop."
  (let* ((n 14) (rise (if (eq state :active) (smoothstep 0.0 0.8 since) (- 1.0 (smoothstep 0.0 0.8 since))))
         (origin (mat4-transform-point root (v3 0.0 0.0 0.0)))
         (ring (make-model-part :mesh :ring :material :ribbon
                                :inst (make-draw-inst :matrix (mat4-trs (v3 (v3-x origin) (+ 0.08 (v3-y origin)) (v3-z origin)) (quat-identity) (v3 radius 1.0 radius))
                                                      :color (case state (:cleared (rgb 1.0 0.85 0.45)) (:active (rgb 0.75 0.35 1.0)) (t (rgb 0.55 0.45 0.85)))
                                                      :params (v4 (case state (:active (+ 1.5 (* 0.5 (sin (* time 6.0))))) (:cleared 0.5) (t 0.45)) 0.0 0.0 0.0)))))
    (cons ring
          (when (or (eq state :active) (< since 0.8))
            (loop for i below n
                  for a = (* +tau+ (/ (float i 1.0) n))
                  for h = (* 2.6 rise (+ 0.8 (* 0.2 (sin (+ (* time 2.0) (* 1.7 i))))))
                  for x = (+ (v3-x origin) (* radius (cos a))) for z = (+ (v3-z origin) (* radius (sin a)))
                  collect (make-model-part :mesh :cone :material :toon
                                           :inst (make-draw-inst :matrix (mat4-trs (v3 x (+ (v3-y origin) (* 0.5 h)) z) (quat-identity) (v3 0.34 (max 0.01 h) 0.34))
                                                                 :color (rgb 0.20 0.10 0.30) :params (v4 0.35 0.0 0.0 0.0))))))))

;;; --- Installing the looks -------------------------------------------------------------------------------------------------------

(defparameter +creatures-mod+
  (define-mod creatures (:author "Dev" :version "2.0" :requires (core combat) :doc "How foes, characters, pickups and ink rings look.")
    (add-mesh :opening-parenthesis (leaf::with-baked-mesh-group :opening-parenthesis (parenthesis-glyph-mesh :opening-parenthesis -1.0)))
    (add-mesh :closing-parenthesis (leaf::with-baked-mesh-group :closing-parenthesis (parenthesis-glyph-mesh :closing-parenthesis 1.0)))
    (add-model :imp (lambda (e root time since) (declare (ignore since))
                      (let ((look (foe-look e))) (imp-model (foe-root root look) (entity-prop e :now time) look))))
    (add-model :shell (lambda (e root time since) (declare (ignore since))
                        (let ((look (foe-look e))) (shell-model (foe-root root look) (entity-prop e :now time) look))))
    (add-model :spitter (lambda (e root time since) (declare (ignore since))
                          (let ((look (foe-look e))) (spitter-model (foe-root root look) (entity-prop e :now time) look))))
    (add-model :dash (lambda (e root time since) (declare (ignore since))
                       (let ((look (foe-look e))) (dash-model (foe-root root look) (entity-prop e :now time) look))))
    (add-model :ampersand (lambda (e root time since) (declare (ignore since))
                            (let ((look (foe-look e))) (ampersand-model (foe-root root look) (entity-prop e :now time) look))))
    (add-model :head (lambda (e root time since) (declare (ignore since))
                       (let* ((look (foe-look e)) (facing root))
                         (append (head-model (foe-root facing look) time look)
                                 (neck-parts root look time (entity-prop e :cx 0.0) (entity-prop e :cz 0.0))))))
    (add-model :kakko (lambda (e root time since) (declare (ignore since))
                        (let ((look (foe-look e)))
                          (kakko-model root time (max 0.03 (* (smoothstep 0.0 2.0 (- (entity-prop e :now 0.0) (entity-prop e :born 0.0)))
                                                          (- 1.0 (* 0.98 (foe-look-dying look)))))))))
    (add-model :moon-shot (lambda (e root time since) (declare (ignore since)) (element-shot-model e root time)))
    (add-model :blob (lambda (e root time since) (declare (ignore since)) (blob-model root time (- (entity-prop e :now 0.0) (entity-prop e :born 0.0)))))
    (add-model :drop (lambda (e root time since) (declare (ignore since))
                       (let* ((age (- (entity-prop e :now 0.0) (entity-prop e :born 0.0))) (appear (smoothstep 0.0 0.35 age))
                              (visible (or (< age 32.0) (> (sin (* age 18.0)) 0.0))))
                         (when visible
                           (ecase (entity-prop e :what :mon)
                             (:mon (coin-model root time appear)) (:ink (ink-drop-model root time appear))
                             ((:heart :hp) (heart-model root time appear)))))))
    (add-model :fragment (lambda (e root time since) (declare (ignore e since)) (fragment-model root time)))
    (add-model :withered (lambda (e root time since) (withered-model root time (eased e :bloom since))))
    (add-model :bunbuku (lambda (e root time since)
                          (bunbuku-model root time (entity-prop e :talk 0.0)
                                         (if (entity-prop e :open)
                                             (* (smoothstep 0.0 0.25 since) (- 1.0 (smoothstep 1.8 2.6 since)))
                                             0.0))))
    (add-model :ume (lambda (e root time since) (declare (ignore since)) (ume-model root time (entity-prop e :talk 0.0))))
    (add-model :arena (lambda (e root time since)
                        (declare (ignore since))
                        (arena-parts root (entity-prop e :radius 9.0) (entity-prop e :state :idle) time
                                     (- (entity-prop e :now 0.0) (entity-prop e :changed -100.0)))))))
