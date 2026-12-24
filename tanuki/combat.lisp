;;;; combat.lisp — fighting, as pure functions and a mod.
;;;;
;;;; Nothing here mutates anything. Every enemy "brain" is a function
;;;;
;;;;     (def entity player-pos time dt terrain colliders)  ->  a list of effects
;;;;
;;;; and the effects (:move :phase :patch :damage :spawn :hit ...) are folded into a new world by
;;;; APPLY-EFFECTS, the same machinery spells use. An enemy is a state machine stored in its
;;;; props: :phase (:emerge :chase :windup :strike :recover :stunned :gaping :dying) and
;;;; :phase-at (when it entered the phase), so "how far through its swing is it?" is
;;;; (time - phase-at). The animation reads the same two numbers.
;;;;
;;;; Order of a frame (see STEP-EXPLORE in game.lisp):
;;;;   player blow lands -> COMBAT-STEP (every foe, projectile and pickup thinks)
;;;;   -> ENCOUNTER-EFFECTS (ink rings spawn waves) -> the game reacts to the world's EVENTS
;;;;   (:hit hurts the tanuki, :story opens a card ...).
;;;;
;;;; The mandala stands time still, so a spell is never interrupted: ink, not reflexes, limits it.

(in-package :tanuki)

(defvar *tactical-columns* nil)
(defvar *tactical-allies* nil)

;;; --- Reading foes ----------------------------------------------------------------------------------------------------------

(defun foe-phase (e) (entity-prop e :phase :idle))
(defun phase-age (e time) (- time (entity-prop e :phase-at 0.0)))
(defun entity-foe (registry e) (registry-foe registry (entity-kind e)))
(defun combat-entities (registry world)
  "Only registered enemies and projectile/pickup classes participate in combat.
   Share the ordered selection within a frame, even if hero/flags change."
  (if (and (member :leaf-mobile-build *features*) (fboundp 'r16-combat-entities))
      (r16-combat-entities registry world)
      (if *world-query-cache*
          (let* ((cache (or (gethash :combat-entities *world-query-cache*)
                            (setf (gethash :combat-entities *world-query-cache*) (make-hash-table :test #'eq))))
                 (map (world-entities world))
                 (foes (registry-foes registry))
                 (prior (gethash map cache)))
            (if (and prior (eq (car prior) foes)) (cdr prior)
                (let ((entities (world-of-kinds world (append '(:blob :moon-shot :drop :kakko) (pmap-keys foes)))))
                  (setf (gethash map cache) (cons foes entities))
                  entities)))
          (world-of-kinds world (append '(:blob :moon-shot :drop :kakko) (pmap-keys (registry-foes registry)))))))

(defun living-foes (registry world)
  (remove-if-not (lambda (e) (and (entity-foe registry e) (foe-alive-p e))) (combat-entities registry world)))

(defun entity-with-props (entity plist)
  "Apply one immutable component patch, creating only one entity record."
  (let ((before (entity-props entity)))
    (let ((props before))
      (loop for (k v) on plist by #'cddr do (setf props (pmap-put props k v)))
      (if (eq props before) entity (entity-with entity :props props)))))

(defun direction-to (from to)
  "(values ux uz distance yaw) from FROM toward TO on the ground plane."
  (let* ((dx (- (v3-x to) (v3-x from))) (dz (- (v3-z to) (v3-z from)))
         (d (max 0.01 (sqrt (+ (* dx dx) (* dz dz))))))
    (values (/ dx d) (/ dz d) d (atan dx dz))))

;;; --- Effect constructors ---------------------------------------------------------------------------------------------

(defun fx-patch (id &rest props) (list :patch id props))

(defun fx-phase (def id phase time &rest props)
  "Enter PHASE at TIME. A shielded foe keeps its guard up until it strikes; swinging (and
recovering from the swing) leaves it open, which is the moment to counter-attack."
  (list* :phase id phase time
         (append (when (eq phase :strike) (list :contact nil))
                 (when (foe-shield def) (list :shield (and (member phase '(:chase :windup :emerge :idle)) t)))
                 props)))

(defun foe-spawn-effect (registry kind x z time &rest props)
  "The effect that creates a KIND foe at (X, Z); everything the world will need later is copied
into the entity's props, so no brain has to look the definition up again."
  (let ((def (registry-foe registry kind)))
    (list :spawn kind x z
          (append (list :hp (foe-hp def) :phase :emerge :phase-at time :changed time :yaw 0.0 :born time
                        :shield (foe-shield def) :poise (foe-poise def) :gapes (foe-gapes def)
                        :t-windup (foe-windup def) :t-strike (foe-strike def) :t-recover (foe-recover def)
                        :mon (foe-mon def) :ink-chance (foe-ink-chance def) :heart-chance (foe-heart-chance def))
                  props))))

;;; --- Difficulty ---------------------------------------------------------------------------------------------------------
;;; The difficulty is a world flag (:gentle :normal :fierce) chosen on the title screen. Four numbers follow from it.

(defparameter +difficulties+
  '((:gentle :hp 0.75 :damage 0.5 :regen 1.5 :mon 1.0 :doc "Foes are softer and hit lighter. The brush refills faster.")
    (:normal :hp 1.0 :damage 1.0 :regen 1.0 :mon 1.0 :doc "The valley as the Scribe wrote it.")
    (:fierce :hp 1.5 :damage 1.5 :regen 0.7 :mon 1.3 :doc "Tougher foes, harder blows, a thirstier brush. Better coin."))
  "Each difficulty with its multipliers: foe HP, damage taken, ink regeneration, coins dropped.")

(defun difficulty-of (world) (world-flag world :difficulty :normal))
(defun difficulty-factor (world key)
  (getf (cdr (or (assoc (difficulty-of world) +difficulties+) (assoc :normal +difficulties+))) key 1.0))

(defun scale-count (n factor)
  "N scaled by FACTOR, rounded up, never below 1 for a positive N."
  (if (plusp n) (max 1 (ceiling (- (* n factor) 0.001))) 0))

(defun scale-foe-props (world props)
  "PROPS (a plist for a new foe) with HP and coins scaled by the difficulty; the original HP stays as :max-hp."
  (let ((hp (getf props :hp)))
    (if hp
        (let ((scaled (scale-count hp (difficulty-factor world :hp))))
          (list* :hp scaled :max-hp scaled :mon (scale-count (getf props :mon 0) (difficulty-factor world :mon))
                 (loop for (k v) on props by #'cddr unless (member k '(:hp :mon)) append (list k v))))
        props)))

(defvar *foe-arena-boundaries* nil)
(defun foe-arena-boundary (e)
  (cdr (assoc (entity-prop e :arena) *foe-arena-boundaries*)))
(defun foe-outside-arena-p (e def x z)
  (let ((boundary (foe-arena-boundary e)))
    (and boundary (> (+ (expt (- x (first boundary)) 2) (expt (- z (second boundary)) 2))
                     (expt (max .5 (- (third boundary) (foe-radius def))) 2)))))
(defun foe-arena-clamp (e def x z)
  (let ((boundary (foe-arena-boundary e)))
    (if boundary (clamp-to-circle x z (first boundary) (second boundary) (max .5 (- (third boundary) (foe-radius def))))
        (values x z))))

(defun foe-walk (e def ux uz speed dt terrain colliders)
  "A :MOVE effect one step along (UX, UZ), kept out of trees and out of deep water (a foe that
was shoved into the water may still walk toward the shore); NIL if blocked."
  (let* ((pos (entity-pos e)) (x (v3-x pos)) (z (v3-z pos)))
    (multiple-value-bind (nx nz)
        (resolve-circles (float (+ x (* ux speed dt)) 1.0) (float (+ z (* uz speed dt)) 1.0) (float (foe-radius def) 1.0) colliders)
      (multiple-value-setq (nx nz) (foe-arena-clamp e def nx nz))
      (let ((h-new (terrain-height terrain nx nz)))
        (when (or (>= h-new *wade-limit*) (> h-new (terrain-height terrain x z)))
          (list :move (entity-id e) (v3 nx 0.0 nz)))))))

(defun blob-effect (e def ux uz time)
  "Spit an ink blob from E toward (UX, UZ)."
  (let ((p (entity-pos e)))
    (list :spawn :blob (+ (v3-x p) (* 0.9 ux)) (+ (v3-z p) (* 0.9 uz))
          (list :vx (* 9.5 ux) :vz (* 9.5 uz) :born time :dmg (foe-damage def)))))

(defun segment-nearest-xz (p q target)
  "Closest point on a swept ground segment P -> Q to TARGET."
  (let* ((dx (- (v3-x q) (v3-x p))) (dz (- (v3-z q) (v3-z p)))
         (den (+ (* dx dx) (* dz dz)))
         (u (if (> den 1.0e-8)
                (saturate (/ (+ (* (- (v3-x target) (v3-x p)) dx)
                                (* (- (v3-z target) (v3-z p)) dz)) den))
                0.0)))
    (v3 (+ (v3-x p) (* u dx)) 0.0 (+ (v3-z p) (* u dz)))))

(defun moving-contact (def e pp step radius)
  "Only one contact per committed charge or lunge, against the actual path moved.
The radius matches the warning lane; no phantom hits from the old position."
  (unless (entity-prop e :contact)
    (let* ((p (entity-pos e)) (q (if step (third step) p))
           (at (segment-nearest-xz p q pp)))
      (when (<= (xz-distance at pp) (+ radius 0.5))
        (list (list :hit (v3-x at) (v3-z at) radius (foe-damage def))
              (fx-patch (entity-id e) :contact t))))))

(defun ground-impact (def e radius)
  "One impact at an animation beat, accompanied by a ring at the real hit radius."
  (let* ((p (entity-pos e)) (x (v3-x p)) (z (v3-z p)))
    (list (list :hit x z radius (foe-damage def))
          (fx-patch (entity-id e) :contact t)
          (list :vfx :shock x z :lift 0.15 :size radius :hue :earth :life 0.42))))

(defun melee-radius (def)
  (+ (foe-radius def) (if (> (foe-lunge def) 0.0) 0.65 1.9)))

;;; --- Brains -----------------------------------------------------------------------------------------------------------------------

(defun melee-brain (def e pp time dt terrain colliders)
  "Chase, wind up (a readable crouch: dodge now), strike, recover. A lunging foe flies at the spot
where you stood when the windup ended; a non-lunging one slams the ground around itself."
  (let ((id (entity-id e)) (phase (foe-phase e)) (age (phase-age e time)))
    (multiple-value-bind (ux uz dist yaw) (direction-to (entity-pos e) pp)
      (ecase phase
        ((:emerge) (when (> age 0.9) (list (fx-phase def id :chase time))))
        ((:idle :chase)
         (cond ((> dist (foe-aggro def)) nil)
               ((<= dist (foe-reach def)) (list (fx-phase def id :windup time :yaw yaw :aim-x ux :aim-z uz)))
               (t (remove nil (list (fx-patch id :yaw yaw) (foe-walk e def ux uz (foe-speed def) dt terrain colliders))))))
        (:windup
         (cond ((> age (foe-windup def)) (list (fx-phase def id :strike time)))
               ((< age (entity-prop e :t-aim-lock (* .70f0 (foe-windup def)))) (list (fx-patch id :yaw yaw :aim-x ux :aim-z uz)))   ; tracks you, then commits
               (t nil)))
        (:strike
         (let ((ax (entity-prop e :aim-x 0.0)) (az (entity-prop e :aim-z 1.0)))
           (cond ((> age (foe-strike def)) (list (fx-phase def id :recover time)))
                 ((> (foe-lunge def) 0.0)
                  (let ((step (foe-walk e def ax az (foe-lunge def) dt terrain colliders)))
                    (append (when step (list step)) (moving-contact def e pp step (melee-radius def)))))
                 ((and (not (entity-prop e :contact)) (>= age (* 0.46 (foe-strike def))))
                  (ground-impact def e (melee-radius def)))
                 (t nil))))
        (:recover (when (> age (foe-recover def)) (list (fx-phase def id :chase time))))
        (:stunned (if (> time (entity-prop e :stun-until 0.0)) (list (fx-phase def id :chase time)) (list (fx-patch id :yaw yaw))))))))

(defun weaver-brain (def e pp time dt terrain colliders)
  "A melee foe that cannot walk straight: while it closes in it sways across your line, so a claw swing aimed at it
meets thin air. Windup, strike and recovery are the melee ones."
  (if (member (foe-phase e) '(:idle :chase))
      (let ((id (entity-id e)))
        (multiple-value-bind (ux uz dist yaw) (direction-to (entity-pos e) pp)
          (cond ((> dist (foe-aggro def)) nil)
                ((<= dist (foe-reach def)) (list (fx-phase def id :windup time :yaw yaw :aim-x ux :aim-z uz)))
                (t (let* ((sway (* 0.9 (sin (+ (* 3.1 time) id)))) (wx (- ux (* sway uz))) (wz (+ uz (* sway ux)))
                          (n (max 0.01 (sqrt (+ (* wx wx) (* wz wz))))))
                     (remove nil (list (fx-patch id :yaw yaw) (foe-walk e def (/ wx n) (/ wz n) (foe-speed def) dt terrain colliders))))))))
      (melee-brain def e pp time dt terrain colliders)))

(defun ranged-brain (def e pp time dt terrain colliders)
  "Keep a distance, face you, wind up, spit a blob you can dodge or slash out of the air."
  (let ((id (entity-id e)) (phase (foe-phase e)) (age (phase-age e time)) (keep (foe-keep def)))
    (multiple-value-bind (ux uz dist yaw) (direction-to (entity-pos e) pp)
      (ecase phase
        ((:emerge) (when (> age 0.9) (list (fx-phase def id :chase time))))
        ((:idle :chase)
         (cond ((> dist (foe-aggro def)) nil)
               ((and (< dist (- keep 2.5)) (> (- time (entity-prop e :shot-at -10.0)) 0.3)
                     ;; Retreat if there is room, not forever if cornered.
                     (< (mod (+ time (* 0.37 id)) 2.0) 1.15))
                (remove nil (list (fx-patch id :yaw yaw) (foe-walk e def (- ux) (- uz) (* 1.15 (foe-speed def)) dt terrain colliders))))
               ((and (<= dist (+ keep 3.0)) (> (- time (entity-prop e :shot-at -10.0)) 1.8)
                     (tactical-line-open-p (entity-pos e) pp colliders))
                (list (fx-phase def id :windup time :yaw yaw :aim-x ux :aim-z uz)))
               ((< dist (- keep 1.5)) (remove nil (list (fx-patch id :yaw yaw) (foe-walk e def (- ux) (- uz) (* 0.9 (foe-speed def)) dt terrain colliders))))
               ((> dist (+ keep 1.0)) (remove nil (list (fx-patch id :yaw yaw) (foe-walk e def ux uz (foe-speed def) dt terrain colliders))))
               (t (list (fx-patch id :yaw yaw)))))
        (:windup
         (cond ((> age (foe-windup def))
                (list (blob-effect e def (entity-prop e :aim-x ux) (entity-prop e :aim-z uz) time)
                      (fx-phase def id :recover time :shot-at time)))
               ((< age (entity-prop e :t-aim-lock (* .65f0 (foe-windup def))))
                (multiple-value-bind (ax az d bearing) (direction-to (entity-pos e) (tactical-predicted-point pp .22))
                  (declare (ignore d))
                  (list (fx-patch id :yaw bearing :aim-x ax :aim-z az))))
               (t nil)))
        (:strike (list (fx-phase def id :recover time)))
        (:recover (when (> age (foe-recover def)) (list (fx-phase def id :chase time))))
        (:stunned (when (> time (entity-prop e :stun-until 0.0)) (list (fx-phase def id :chase time))))))))

(defun charge-step (e def ux uz speed dt terrain colliders)
  "(values effect crashed-p): one step of a charge. A tree or deep water stops it (CRASHED-P)."
  (let* ((p (entity-pos e)) (nx (float (+ (v3-x p) (* ux speed dt)) 1.0)) (nz (float (+ (v3-z p) (* uz speed dt)) 1.0)))
    (multiple-value-bind (rx rz) (resolve-circles nx nz (float (foe-radius def) 1.0) colliders)
      (let ((crashed (or (foe-outside-arena-p e def rx rz) (> (abs (- rx nx)) 0.02) (> (abs (- rz nz)) 0.02) (< (terrain-height terrain rx rz) *wade-limit*))))
        (values (unless crashed (list :move (entity-id e) (v3 rx 0.0 rz))) crashed)))))

(defun charger-brain (def e pp time dt terrain colliders)
  "Walk until you are within KEEP paces, paw the ground (a long crouch: this is the warning), then run
dead straight where you stood. A tree in the way stuns it, which is the moment for claws."
  (let ((id (entity-id e)) (phase (foe-phase e)) (age (phase-age e time)))
    (multiple-value-bind (ux uz dist yaw) (direction-to (entity-pos e) pp)
      (ecase phase
        ((:emerge) (when (> age 0.9) (list (fx-phase def id :chase time))))
        ((:idle :chase)
         (cond ((> dist (foe-aggro def)) nil)
               ((<= dist (foe-keep def)) (list (fx-phase def id :windup time :yaw yaw :aim-x ux :aim-z uz)))
               (t (remove nil (list (fx-patch id :yaw yaw) (foe-walk e def ux uz (foe-speed def) dt terrain colliders))))))
        (:windup
         (cond ((> age (foe-windup def)) (list (fx-phase def id :strike time)))
               ((< age (entity-prop e :t-aim-lock (* .70f0 (foe-windup def)))) (list (fx-patch id :yaw yaw :aim-x ux :aim-z uz)))
               (t nil)))
        (:strike
         (let ((ax (entity-prop e :aim-x 0.0)) (az (entity-prop e :aim-z 1.0)))
           (if (> age (foe-strike def))
               (list (fx-phase def id :recover time))
               (multiple-value-bind (step crashed) (charge-step e def ax az (foe-lunge def) dt terrain colliders)
                 (if crashed
                     (list (fx-phase def id :stunned time :stun-until (+ time 2.4) :yaw (atan ax az)) (list :shake 0.5))
                     (append (when step (list step)) (moving-contact def e pp step (+ (foe-radius def) 0.8))))))))
        (:recover (when (> age (foe-recover def)) (list (fx-phase def id :chase time))))
        (:stunned (when (> time (entity-prop e :stun-until 0.0)) (list (fx-phase def id :chase time))))))))

(defun minions-of (registry world master-id)
  "The living foes that MASTER-ID summoned."
  (remove-if-not (lambda (e) (eql (entity-prop e :master) master-id)) (living-foes registry world)))

(defun summon-effects (registry world e def time)
  "Two MINIONs rise on either side of the summoner, up to its BROOD; they join its ink ring."
  (let* ((p (entity-pos e)) (room (- (foe-brood def) (length (minions-of registry world (entity-id e))))))
    (loop for k below (min 2 room)
          collect (let ((angle (+ (* 3.1416 k) (* 1.7 (unit-float (hash2 (entity-id e) (+ 5 k)))))))
                    (foe-spawn-effect registry (foe-minion def) (+ (v3-x p) (* 2.2 (cos angle))) (+ (v3-z p) (* 2.2 (sin angle))) time
                                      :master (entity-id e) :arena (entity-prop e :arena))))))

(defun summoner-brain (registry world def e pp time dt terrain colliders)
  "Keep well away from the tanuki, and every few seconds raise both arms (a glowing windup) and call minions.
Beat the summoner and everything it called dissolves (see ORPHAN-EFFECTS)."
  (let ((id (entity-id e)) (phase (foe-phase e)) (age (phase-age e time)) (keep (foe-keep def)))
    (multiple-value-bind (ux uz dist yaw) (direction-to (entity-pos e) pp)
      (ecase phase
        ((:emerge) (when (> age 0.9) (list (fx-phase def id :chase time :called-at time))))
        ((:idle :chase)
         (cond ((> dist (foe-aggro def)) nil)
               ((and (> (- time (entity-prop e :called-at -10.0)) 5.5) (< (length (minions-of registry world id)) (foe-brood def)))
                (list (fx-phase def id :windup time :yaw yaw)))
               ((< dist (- keep 2.0)) (remove nil (list (fx-patch id :yaw yaw) (foe-walk e def (- ux) (- uz) (* 1.1 (foe-speed def)) dt terrain colliders))))
               ((> dist (+ keep 3.0)) (remove nil (list (fx-patch id :yaw yaw) (foe-walk e def ux uz (foe-speed def) dt terrain colliders))))
               (t (list (fx-patch id :yaw yaw)))))
        (:windup (when (> age (foe-windup def)) (list (fx-phase def id :strike time))))
        (:strike (append (summon-effects registry world e def time) (list (fx-phase def id :recover time :called-at time))))
        (:recover (when (> age (foe-recover def)) (list (fx-phase def id :chase time))))
        (:stunned (when (> time (entity-prop e :stun-until 0.0)) (list (fx-phase def id :chase time))))))))

(defun orphan-effects (registry world time)
  "Minions whose summoner has fallen come apart like the ink they are made of."
  (loop for e in (living-foes registry world)
        for master = (entity-prop e :master)
        when (and master (let ((m (world-entity world master))) (or (null m) (not (foe-alive-p m)))))
          collect (list :phase (entity-id e) :dying time)))

(defun head-brain (def e pp time dt terrain colliders)
  "A boss head: rooted to its spot. Near you it BITES (a wide sweep, dodge by rolling); far away it
SPITS. Worn down to nothing it GAPES for nine seconds: that is the moment for CLOSE."
  (declare (ignore dt terrain colliders))
  (let ((id (entity-id e)) (phase (foe-phase e)) (age (phase-age e time)) (idx (entity-prop e :idx 0)))
    (multiple-value-bind (ux uz dist yaw) (direction-to (entity-pos e) pp)
      (ecase phase
        ((:emerge) (when (> age (+ 1.0 (* 0.15 idx))) (list (fx-phase def id :idle time))))
        ((:idle :chase)
         (if (> age (+ 2.6 (* 0.4 (mod idx 4))))
             (list (fx-phase def id :windup time :yaw yaw :aim-x ux :aim-z uz :attack (if (< dist 8.5) :bite :spit)))
             (list (fx-patch id :yaw yaw))))
        (:windup
         (cond ((> age (foe-windup def)) (list (fx-phase def id :strike time)))
               ((< age (entity-prop e :t-aim-lock (* .70f0 (foe-windup def)))) (list (fx-patch id :yaw yaw :aim-x ux :aim-z uz)))
               (t nil)))
        (:strike
         (cond ((> age (foe-strike def)) (list (fx-phase def id :recover time)))
               ((entity-prop e :contact) nil)
               ((>= age (* 0.40 (foe-strike def)))
                (if (eq (entity-prop e :attack) :bite)
                    (ground-impact def e 5.2)
                    (list (blob-effect e def (entity-prop e :aim-x ux) (entity-prop e :aim-z uz) time)
                          (fx-patch id :contact t))))
               (t nil)))
        (:recover (when (> age (foe-recover def)) (list (fx-phase def id :idle time))))
        (:stunned (when (> time (entity-prop e :stun-until 0.0)) (list (fx-phase def id :idle time))))
        (:gaping (if (> time (entity-prop e :gape-until 0.0))
                     (list (fx-patch id :hp (max 1 (floor (foe-hp def) 2))) (fx-phase def id :idle time))
                     (list (fx-patch id :yaw yaw))))))))

;;; R45: attack plans learn only from local observed habits and resolved misses.
;;; A plan is chosen once at windup. The animation reads the SAME durations as
;;; physics. No global level scaling, extra HP or post-commit tracking.
(defun stock-adaptive-foe-p (def)
  (and (not (foe-brain def)) (not (foe-gapes def))
       (member (foe-style def) '(:melee :weaver :charger :ranged))))

(defun adaptive-attack-plan (registry e now)
  "A distinct tell after repeated local evidence; preserve the original
   timing for new enemies, stale observations and successful attacks."
  (let* ((memory (ai-attack-memory e (ai-attack-kind registry e)))
         (misses (and memory (third memory)))
         (recent (and memory (< (- now (fourth memory)) 45f0)))
         (roll (ai-habit e :roll now)))
    (cond ((and recent (>= misses 1.7f0) (> roll 2.2f0)
                (< (ai-attack-value e (ai-attack-kind registry e) now) -.35f0)
                (>= (- now (entity-prop e :adaptive-tell-at -20f0)) 6f0))
           :delayed)
          (t :standard))))

(defun stock-adaptive-definition (def e)
  ;; Do not alter attack range, movement force, damage, equipment, or HP.
  (if (and (eq (entity-prop e :adaptive-plan) :delayed)
           (stock-adaptive-foe-p def)
           (member (foe-phase e) '(:windup :strike :recover)))
      (foe-with def :windup (entity-prop e :t-windup (foe-windup def))
                    :recover (entity-prop e :t-recover (foe-recover def)))
      def))

(defun stock-adaptive-telegraph (registry def e time effects)
  (let ((commit (find-if (lambda (fx) (and (eq (first fx) :phase)
                                           (eq (third fx) :windup))) effects)))
    (if (and commit (stock-adaptive-foe-p def))
        (let* ((plan (adaptive-attack-plan registry e time))
               (delay (if (eq plan :delayed) .28f0 0f0))
               (windup (+ (foe-windup def) delay))
               ;; A held attack has a longer recovery opening; no later aim lock.
               (recover (+ (foe-recover def) (* delay .65f0)))
               (lock (* (if (eq (foe-style def) :ranged) .65f0 .70f0) (foe-windup def)))
               (patch (list :adaptive-plan plan :t-windup windup :t-recover recover :t-aim-lock lock)))
          (mapcar (lambda (fx) (if (eq fx commit)
                                  (append fx patch
                                          (when (eq plan :delayed) (list :adaptive-tell-at time)))
                                  fx))
                  effects))
        effects)))

(defun foe-effects (registry world e pp time dt terrain colliders)
  (let* ((base (entity-foe registry e))
         (def (stock-adaptive-definition base e)))
    (cond ((eq (foe-phase e) :dying) (when (> (phase-age e time) 0.8) (list (list :remove (entity-id e)))))
          ((foe-brain def) (funcall (foe-brain def) world e pp time dt terrain colliders))
          ((eq (foe-style def) :summoner) (summoner-brain registry world def e pp time dt terrain colliders))
          (t (stock-adaptive-telegraph registry base e time
                (funcall (ecase (foe-style def) (:melee #'melee-brain) (:weaver #'weaver-brain)
                            (:ranged #'ranged-brain) (:head #'head-brain) (:charger #'charger-brain))
                         def e pp time dt terrain colliders))))))

(defun blob-effects (e pp time dt colliders)
  "An ink blob flies straight; it hurts the tanuki on contact and vanishes on trees."
  (let* ((p (entity-pos e)) (nx (+ (v3-x p) (* dt (entity-prop e :vx 0.0)))) (nz (+ (v3-z p) (* dt (entity-prop e :vz 0.0)))))
    (cond ((> (- time (entity-prop e :born 0.0)) 3.5) (list (list :remove (entity-id e))))
          ((multiple-value-bind (rx rz) (resolve-circles nx nz 0.2 colliders) (or (/= rx nx) (/= rz nz)))
           (list (list :remove (entity-id e))))
          ((<= (xz-distance pp (segment-nearest-xz p (v3 nx 0.0 nz) pp)) 0.95)
           (let ((at (segment-nearest-xz p (v3 nx 0.0 nz) pp)))
             (list (list :hit (v3-x at) (v3-z at) 0.95 (entity-prop e :dmg 1)) (list :remove (entity-id e)))))
          (t (list (list :move (entity-id e) (v3 nx (v3-y p) nz)))))))

(defun projectile-circle-entry (p q target radius)
  "Normalized first swept intersection, NIL on a miss; handles starting overlap."
  (let* ((dx (- (v3-x q) (v3-x p))) (dz (- (v3-z q) (v3-z p)))
         (ox (- (v3-x p) (v3-x target))) (oz (- (v3-z p) (v3-z target)))
         (a (+ (* dx dx) (* dz dz))) (b (* 2 (+ (* ox dx) (* oz dz))))
         (c (- (+ (* ox ox) (* oz oz)) (* radius radius))) (disc (- (* b b) (* 4 a c))))
    (cond ((<= c 0) 0.0)
          ((and (> a 1e-8) (>= disc 0))
           (let ((u (/ (- (- b) (sqrt disc)) (* 2 a)))) (when (<= 0 u 1) u))))))
(defun moon-shot-effects (registry world e time dt terrain colliders)
  "A paid but missable spell. Swept against terrain, scenery and first foe.
   No entity reference or steering is stored; the heading never changes."
  (let* ((p (entity-pos e)) (q (v3 (+ (v3-x p) (* dt (entity-prop e :vx)))
                                       0.0 (+ (v3-z p) (* dt (entity-prop e :vz)))))
         (hit nil) (hit-u 2.0) (wall-u 2.0)
         (material (entity-prop e :matter-element)) (carrier nil) (carrier-u 2.0))
    (when (> (- time (entity-prop e :born)) (/ (if (entity-prop e :ground-shot) 2.4 (entity-prop e :range 14.175)) 13.5))
      (return-from moon-shot-effects
        (append (when (and material (entity-prop e :ground-shot))
                  (list (list :ground-deposit (v3-x p) (v3-z p) material
                              (< (terrain-height terrain (v3-x p) (v3-z p)) .1))))
                (list (list :remove (entity-id e))))))
    (loop for i in (segment-circle-candidates colliders p q .15)
          for x = (aref colliders i) for z = (aref colliders (+ i 1)) for r = (+ .15 (aref colliders (+ i 2)))
          when (and (<= (- (min (v3-x p) (v3-x q)) r) x (+ (max (v3-x p) (v3-x q)) r))
                    (<= (- (min (v3-z p) (v3-z q)) r) z (+ (max (v3-z p) (v3-z q)) r)))
          do (let ((u (projectile-circle-entry p q (v3 x 0 z) r)))
               (when (and u (< u wall-u)) (setf wall-u u))))
    (when (< (terrain-height terrain (v3-x q) (v3-z q)) *wade-limit*) (setf wall-u (min wall-u 1.0)))
    (dolist (foe (living-foes registry world))
      (unless (eq (foe-phase foe) :gaping)
        (let ((u (projectile-circle-entry p q (entity-pos foe) (+ .22 (foe-radius (entity-foe registry foe))))))
          (when (and u (< u hit-u)) (setf hit foe hit-u u)))))
    (when material
      ;; Bolts obey the same nearest swept collision as normal moonshots.
      ;; A carrier intercepts only if physically reached before scenery/foes.
      (when (air-vortex-active-p world)
        (let* ((v (world-flag world :air-vortex))
               (u (projectile-circle-entry p q (v3 (getf v :x) 0 (getf v :z)) (* .72 (getf v :radius)))))
          (when u (setf carrier :air carrier-u u))))
      (dolist (f (active-weaves world))
        (let ((u (weave-shot-entry p q f)))
          (when (and u (< u carrier-u)) (setf carrier (list :weave (getf f :id)) carrier-u u))))
      (dolist (b (bodies-of world))
        (when (< (v3-y (entity-pos b)) 1.4)
          (let ((u (projectile-circle-entry p q (entity-pos b) (+ .15 (body-radius b)))))
            (when (and u (< u carrier-u)) (setf carrier (entity-id b) carrier-u u))))))
    (multiple-value-bind (structure structure-u) (civic-projectile-target world p q)
      (when (and structure (<= structure-u (+ wall-u .001f0)) (< structure-u hit-u) (< structure-u carrier-u))
        (let ((at (v3-lerp p q structure-u)))
          (return-from moon-shot-effects
            (list (list :damage (entity-id structure) (if (eq material :fire) 5 (entity-prop e :dmg 3)) (v3-x p) (v3-z p))
                  (list :vfx :burst (v3-x at) (v3-z at) :lift .8 :size .8 :hue :dust :life .4)
                  (list :remove (entity-id e)))))))
    (cond ((and carrier (< carrier-u wall-u) (< carrier-u hit-u))
           (let ((at (v3-lerp p q carrier-u)))
             (list (list :element-deposit carrier material)
                   (list :vfx :burst (v3-x at) (v3-z at) :lift .9 :size .75 :hue (dose-hue material) :life .45)
                   (list :remove (entity-id e)))))
          ((and hit (< hit-u wall-u))
           (let ((at (v3-lerp p q hit-u)))
             (append (if material (remove nil (element-contact-effects hit material time (v3-x p) (v3-z p)))
                         (list (list :damage (entity-id hit) (entity-prop e :dmg 3) (v3-x p) (v3-z p) :pierce nil)))
                     (list (list :vfx :burst (v3-x at) (v3-z at) :lift .9 :size .85 :hue (if material (dose-hue material) :moon) :life .45)
                           (list :remove (entity-id e))))))
          ((<= wall-u 1.0)
           (let ((at (v3-lerp p q wall-u)))
             (list (list :vfx :burst (v3-x at) (v3-z at) :lift .9 :size .45 :hue :moon :life .25)
                   (list :remove (entity-id e)))))
          (t (list (list :move (entity-id e) q))))))
(defun drop-effects (e pp time dt)
  "Pickups (:what :mon, :ink or :heart, worth :amount) drift to the tanuki when close, are
collected on touch and fade after 40 seconds."
  (let ((age (- time (entity-prop e :born 0.0))))
    (multiple-value-bind (ux uz dist) (direction-to (entity-pos e) pp)
      (cond ((> age 40.0) (list (list :remove (entity-id e))))
            ((and (< dist 1.6) (> age 0.4))
             (list (if (eq (entity-prop e :what) :material)
                       (list :material (entity-prop e :item) (entity-prop e :amount 1))
                       (list :gain (entity-prop e :what :mon) (entity-prop e :amount 1))) (list :remove (entity-id e))))
            ((and (< dist 5.5) (> age 0.6))
             (let ((p (entity-pos e))) (list (list :move (entity-id e) (v3 (+ (v3-x p) (* ux 9.0 dt)) (v3-y p) (+ (v3-z p) (* uz 9.0 dt)))))))
            (t nil)))))

(defun pressure-foe-p (registry e)
  (and (eq (tactical-role registry e) :melee) (foe-alive-p e)))
(defun attack-eligible-p (registry e pp)
  (and (member (foe-phase e) '(:idle :chase))
       (member (tactical-role registry e) '(:melee :ranged))
       (<= (xz-distance (entity-pos e) pp) (tactical-reach registry e))))

(defun attack-permits (registry world pp &optional (allies (living-foes registry world)))
  "Two melee commitments and one ranged/support commitment. Keep the original
   stable sorting/priority evaluation contract; avoid rebuilding the roster."
  (let* ((*tactical-allies* (copy-list allies)) (*tactical-columns* nil) (time (world-clock world)))
    (loop for role in '(:melee :ranged) for budget in '(2 1)
          for foes = (remove-if-not (lambda (e) (eq (tactical-role registry e) role)) *tactical-allies*)
          for active = (count-if (lambda (e) (member (foe-phase e) '(:windup :strike))) foes)
          for ready = (stable-sort (remove-if-not (lambda (e) (attack-eligible-p registry e pp)) foes)
                                    #'> :key (lambda (e) (tactical-attack-priority registry e pp time)))
          append (mapcar #'entity-id (subseq ready 0 (min (length ready) (max 0 (- budget active))))))))

(defun circle-player (def e pp dt terrain colliders)
  "Side-step around the hero instead of piling into another enemy's wind-up."
  (multiple-value-bind (ux uz dist yaw) (direction-to (entity-pos e) pp)
    (let* ((side (if (evenp (entity-id e)) 1.0 -1.0))
           (radial (clampf (* 0.6 (- dist (+ (foe-radius def) 2.3))) -0.85 0.55))
           (wx (+ (* ux radial) (* uz side)))
           (wz (- (* uz radial) (* ux side)))
           (n (max 0.01 (sqrt (+ (* wx wx) (* wz wz))))))
      (remove nil (list (fx-patch (entity-id e) :yaw yaw)
                        (foe-walk e def (/ wx n) (/ wz n) (* 0.68 (foe-speed def)) dt terrain colliders))))))

(defvar *combat-observation* nil)
(defun combat-step (registry world pp time dt terrain colliders &key observation)
  "PURE: every foe, blob and pickup takes one step. Returns the new world."
  (let ((combatants (combat-entities registry world)))
    (when (null combatants) (return-from combat-step world))
    (let* ((*combat-observation* observation)
           (*tactical-allies* (remove-if-not (lambda (e) (and (entity-foe registry e) (foe-alive-p e))) combatants))
           (*tactical-columns* (when (>= (length *tactical-allies*) 8)
                                (pack-entity-columns *tactical-allies*)))
         (*foe-arena-boundaries* (when (magic-balanced-p world)
                                  (loop for arena in (world-of-kind world :arena)
                                        when (eq (entity-prop arena :state) :active)
                                        collect (cons (entity-prop arena :encounter)
                                                      (list (v3-x (entity-pos arena)) (v3-z (entity-pos arena)) (entity-prop arena :radius 9.0))))))
         (permits (attack-permits registry world pp *tactical-allies*))
         (effects (append (orphan-effects registry world time) (burn-effects registry world time)
                         (loop for e in combatants
                       append (case (entity-kind e)
                                (:blob (ai-annotate-blob-effects e (blob-effects e pp time dt colliders)))
                                (:moon-shot (moon-shot-effects registry world e time dt terrain colliders))
                                (:drop (drop-effects e pp time dt))
                                (:kakko (when (and (eq (foe-phase e) :dying) (> (phase-age e time) 2.5)) (list (list :remove (entity-id e)))))
                                (t (when (entity-foe registry e)
                                     (physics-foe-effects world e (entity-foe registry e)
                                      (ai-foe-step registry world e pp time dt terrain colliders permits)
                                      dt terrain colliders))))))))
      (apply-effects registry world effects))))

;;; --- What the tanuki's blows do -----------------------------------------------------------------------------------

(defun in-cone-p (px pz yaw tx tz half-angle)
  (multiple-value-bind (ux uz d) (direction-to (v3 px 0.0 pz) (v3 tx 0.0 tz))
    (or (< d 0.15) (>= (+ (* ux (sin yaw)) (* uz (cos yaw))) (cos half-angle)))))

(defun blow-effects (registry world pos victim-p damage-fn shake-hit shake-miss swatted-radius &optional (stop 0.0))
  "The shared shape of a blow: every living foe satisfying VICTIM-P (entity distance -> boolean)
takes the effect (DAMAGE-FN entity) and every ink blob within SWATTED-RADIUS is swatted out of the air. A blow that connects holds the
world still for STOP seconds (hit-stop), so it lands with weight."
  (let* ((near (loop for e in (combat-entities registry world)
                     when (or (eq (entity-kind e) :blob) (and (entity-foe registry e) (foe-alive-p e)))
                     collect (cons e (xz-distance (entity-pos e) pos))))
         (victims (loop for (e . d) in near
                        when (and (entity-foe registry e) (foe-alive-p e) (funcall victim-p e d)) collect e))
         (blobs (loop for (e . d) in near when (and (eq (entity-kind e) :blob) (<= d swatted-radius)) collect e)))
    (append (mapcar damage-fn victims)
            (loop for b in blobs for p = (entity-pos b)
                  append (list (list :remove (entity-id b))
                               (list :vfx :burst (v3-x p) (v3-z p) :lift 1.0 :size 0.85 :hue :moon :life 0.35)))
            (when (and (or victims blobs) (> stop 0.0)) (list (list :freeze stop)))
            (list (list :shake (if (or victims blobs) shake-hit shake-miss))))))

(defun slash-effects (registry world player might)
  "The claw combo. Hits 1 and 2 sweep a cone ahead; the third spins and hits all around, harder."
  (let* ((pos (player-pos player)) (spin (= (player-combo player) 3)) (reach (if (serpent-p world) (if spin 4.0 2.85) (if spin 3.7 3.0))))
    (cons (list :vfx :claw-trail (v3-x pos) (v3-z pos)
                :to-x (+ (v3-x pos) (sin (player-yaw player)))
                :to-z (+ (v3-z pos) (cos (player-yaw player)))
                :lift 0.75 :size (if spin 2.2 1.7) :hue :moon :life 0.24
                :text (if spin "spin" (if (= (player-combo player) 2) "left" "right")))
    (blow-effects registry world pos
                  (lambda (e d)
                    (and (<= d (+ reach (foe-radius (entity-foe registry e))))
                         (or spin (in-cone-p (v3-x pos) (v3-z pos) (player-yaw player) (v3-x (entity-pos e)) (v3-z (entity-pos e)) 1.3))))
                  (lambda (e) (list :damage (entity-id e) (+ 2 might (if spin 1 0)) (v3-x pos) (v3-z pos) :knock (if spin 7.0 3.0) :counter t))
                  0.45 0.04 reach (if spin 0.075 0.045)))))

(defun drum-effects (registry world player)
  "The belly drum: stuns and shoves everything nearby, breaks shields, swats blobs away."
  (let ((pos (player-pos player)))
    (blow-effects registry world pos
                  (lambda (e d) (<= d (+ (if (serpent-p world) 4.9 4.6) (foe-radius (entity-foe registry e)))))
                  (lambda (e) (list :damage (entity-id e) 1 (v3-x pos) (v3-z pos) :break t :stun (if (serpent-p world) 3.3 3.0) :knock 6.0))
                  0.7 0.5 6.0 0.085)))

(defun aim-yaw (registry world pos &optional desired)
  "Soft aim assist: choose a nearby foe in the intended direction, never steal a
swing from the player to target something behind them. With no desired yaw,
preserve the mod-facing nearest-foe query."
  (let ((near (first (stable-sort
                      (remove-if-not
                       (lambda (e)
                         (let ((p (entity-pos e)))
                           (and (<= (xz-distance p pos) (if desired 5.0 7.0))
                                (or (null desired)
                                    (in-cone-p (v3-x pos) (v3-z pos) desired (v3-x p) (v3-z p) 0.85)))))
                       (living-foes registry world))
                      #'< :key (lambda (e) (xz-distance (entity-pos e) pos))))))
    (when near (nth-value 3 (direction-to pos (entity-pos near))))))

;;; --- Statuses and the show that goes with a blow ------------------------------------------------------------------------
;;; A status is a prop that says "until when": :burn-until (and :burn-next, when the next tick of fire is due) and :mark-until.
;;; They run on the world's clock, so the mandala, which stands the clock still, does not burn anybody down.

(defun burning-p (e clock) (> (entity-prop e :burn-until -1.0) clock))
(defun marked-p (e clock) (> (entity-prop e :mark-until -1.0) clock))

(defparameter *mark-bonus* 2 "The extra damage every blow does to a foe that has been marked.")
(defparameter *burn-seconds* 4.0 "How long a foe burns for.")

(defun burn-effects (registry world time)
  "A tick of fire (one damage that does not make the foe flinch) for every burning foe whose next tick is due."
  (loop for e in (living-foes registry world)
        when (and (burning-p e time) (>= time (entity-prop e :burn-next 1e9)))
          append (list (list :patch (entity-id e) (list :burn-next (+ time 1.0)))
                       (list :damage (entity-id e) 1 (v3-x (entity-pos e)) (v3-z (entity-pos e)) :pierce t :dot t))))

(defun foe-spot (e) (values (v3-x (entity-pos e)) (v3-z (entity-pos e)) (* 0.55 (entity-height e))))

(defun show-hit (world e dealt bonus dot stun)
  "WORLD with the sparks, the slash and the number of a blow that did DEALT damage to E (BONUS of it because E was marked)."
  (multiple-value-bind (x z lift) (foe-spot e)
    (cond (dot (world-flourish world :text x z :lift (* 0.9 (entity-height e)) :hue :fire :size 0.8 :life 0.7 :text (format nil "~D" dealt)))
          ((> dealt 0)
           (let* ((w (world-flourish world :burst x z :lift lift :size (min 1.7 (+ 0.55 (* 0.15 dealt))) :hue (if (> bonus 0) :gold :spark) :life 0.45))
                  (w (world-flourish w :slash x z :lift lift :size (min 1.6 (+ 0.7 (* 0.1 dealt))) :hue :spark :life 0.28)))
             (world-flourish w :text x z :lift (* 0.9 (entity-height e)) :hue (if (> bonus 0) :gold :spark) :size (if (> bonus 0) 1.4 1.0)
                               :life 0.9 :text (format nil "~D" dealt))))
          ((> stun 0.0) (world-flourish world :text x z :lift (* 0.9 (entity-height e)) :hue :moon :size 0.9 :life 0.9 :text "STUCK"))
          (t world))))

(defun show-block (world e)
  (multiple-value-bind (x z lift) (foe-spot e)
    (world-flourish (world-flourish world :burst x z :lift lift :size 0.7 :hue :gold :life 0.35)
                    :text x z :lift (* 0.9 (entity-height e)) :hue :gold :size 0.9 :life 0.8 :text "BLOCKED")))

(defun ignite-foe (world fx)
  "(:ignite id seconds): set a foe alight. One already burning burns longer, but on the same beat."
  (destructuring-bind (id seconds) (rest fx)
    (let ((clock (world-clock world)))
      (world-update world id (lambda (e) (entity-with-props e (list :burn-until (+ clock seconds)
                                                                    :burn-next (if (burning-p e clock) (entity-prop e :burn-next) (+ clock 1.0)))))))))

(defun mark-foe (world fx)
  "(:mark id seconds): every blow on this foe does extra damage until the mark fades."
  (destructuring-bind (id seconds) (rest fx)
    (world-update world id (lambda (e) (entity-with-prop e :mark-until (+ (world-clock world) seconds))))))

;;; --- Damage and the other effects ------------------------------------------------------------------------------

(defun defeated-key (kind)
  "The world flag that counts how many foes of KIND the tanuki has defeated (the field guide shows it)."
  (intern (format nil "DEFEATED-~A" kind) :keyword))

(defun defeated-count (world kind) (world-flag world (defeated-key kind) 0))

(defun kill-foe (world e)
  "Start dying: the model shrinks away, and drops spill out (coins always, ink and hearts by luck)."
  (let* ((time (world-clock world)) (id (entity-id e)) (p (entity-pos e))
         (world (multiple-value-bind (x z lift) (foe-spot e)
                  (world-push-event (world-flourish (world-flourish world :burst x z :lift lift :size 1.6 :hue :ink :life 0.8)
                                                    :ring x z :lift 0.2 :size 2.6 :hue :ink :life 0.6)
                                    (list :freeze 0.07))))
         (world (world-update world id (lambda (e) (entity-with-props e (list :phase :dying :phase-at time :changed time :hp 0)))))
         (world (world-set-flag (world-with world :kills (1+ (world-kills world)))
                                (defeated-key (entity-kind e)) (1+ (world-flag world (defeated-key (entity-kind e)) 0)))))
    ;; Ecological identity is consumed, never harvested for repeated loot.
    (when (entity-prop e :roaming-natural)
      (return-from kill-foe
        (world-update (eco-event world :hunted "A wild wolf died after a territorial clash.")
                      id (lambda (q) (entity-with-prop q :roaming-death-recorded t)))))
    (flet ((drop (w what slot amount)
             (let ((angle (* 6.28 (unit-float (hash2 id (+ 70 slot))))))
               (values (world-add w :drop (v3 (+ (v3-x p) (* 1.3 (cos angle))) 0.0 (+ (v3-z p) (* 1.3 (sin angle))))
                                  :what what :amount amount :born time)))))
      (let* ((w (if (> (entity-prop e :mon 0) 0) (drop world :mon 0 (entity-prop e :mon 0)) world))
             (w (if (< (unit-float (hash2 id 81)) (entity-prop e :ink-chance 0.0)) (drop w :ink 1 2) w))
             (w (if (< (unit-float (hash2 id 82)) (entity-prop e :heart-chance 0.0)) (drop w :heart 2 2) w)))
        (gear-on-kill w e)))))

(defun gape-foe (world e time)
  "A boss head worn to nothing falls open for nine seconds."
  (multiple-value-bind (x z lift) (foe-spot e)
    (world-push-event (world-flourish (world-flourish (world-update world (entity-id e)
                                                                     (lambda (e) (entity-with-props e (list :phase :gaping :phase-at time :changed time :hp 0 :shield nil
                                                                                                           :gape-until (+ time 9.0) :hit-at time))))
                                                      :shock x z :lift 0.3 :size 5.0 :hue :gold :life 0.7)
                                      :burst x z :lift lift :size 2.2 :hue :gold :life 0.7)
                      (list :freeze 0.09))))

(defun handle-damage (world fx)
  "(:damage id amount from-x from-z &key pierce break stun knock dot). A shield swallows blows unless they PIERCE (spells)
or BREAK it (the belly drum). A marked foe takes extra. A DOT (burning) does not make a foe flinch. Foes at 0 HP die, or GAPE if
they are boss heads."
  (destructuring-bind (id amount from-x from-z &rest opts) (rest fx)
    (let ((e (world-entity world id)) (time (world-clock world)))
      (when (eco-wild-p e) (return-from handle-damage (eco-hit world e amount (v3 from-x 0 from-z))))
      (when (military-soldier-p e) (return-from handle-damage (military-damage world e amount)))
      (when (civic-structure-p e) (return-from handle-damage (civic-damage world e amount :player)))
      (if (or (null e) (member (foe-phase e) '(:dying :gaping)))
          world
          (let* ((pierce (getf opts :pierce)) (break (getf opts :break)) (dot (getf opts :dot))
                 (stun (getf opts :stun 0.0)) (knock (getf opts :knock 0.0))
                 (blocked (and (entity-prop e :shield) (not pierce) (not break)))
                 (counter (and (getf opts :counter) (> amount 0)
                               (not blocked) (not dot) (eq (foe-phase e) :recover)
                               (> (phase-age e time) .07f0)))
                 (bonus (+ (if counter 1 0) (if (and (> amount 0) (not dot) (marked-p e time)) *mark-bonus* 0)
                           (beast-weakness-bonus e opts amount)))
                 (dealt (if blocked 0 (min (+ amount bonus) (getf opts :max-dealt most-positive-fixnum))))
                 (raw-hp (- (entity-prop e :hp 1) dealt))
                 (hp (if (and (eq (entity-kind e) :redactor) (> dealt 0) (< (beast-stage e) 3))
                         (max raw-hp (floor (* (entity-prop e :max-hp 42)
                                               (if (= (beast-stage e) 1) .60 .25))))
                         raw-hp))
                 (dealt (max 0 (- (entity-prop e :hp 1) hp)))
                 (shown (if blocked world (show-hit world e dealt (min bonus dealt) dot (if (getf opts :silent-stun-label) 0.0 stun))))
                 (shown (if (and counter (> dealt 0))
                            (multiple-value-bind (x z lift) (foe-spot e)
                              (world-flourish shown :text x z :lift (+ lift .8f0) :hue :gold :size .86f0 :life .68f0 :text "COUNTER"))
                            shown)))
            (cond (blocked
                   (world-push-event (world-update (show-block world e) id (lambda (e) (entity-with-props e (list :blocked-at time))))
                                     (list :clang (v3-x (entity-pos e)) (v3-z (entity-pos e)))))
                  ((<= hp 0) (if (entity-prop e :gapes) (gape-foe shown e time) (kill-foe shown e)))
                  (t (let* ((w (world-update shown id (lambda (e) (entity-with-props (if (and (> dealt 0) (not dot))
                                       (mind-remember e (if pierce :spell-hit :melee-hit) (v3 from-x 0 from-z) time 1f0 45f0) e)
                                     (list :hp hp :hit-at time)))))
                            (stun-for (cond (break (max stun 2.5)) ((> stun 0.0) stun)
                                            ((and (> amount 0) (not dot) (not (entity-prop e :poise)) (member (foe-phase e) '(:chase :windup :recover))) 0.3)
                                            (t 0.0)))
                            (stun-for (if (and (eq (entity-kind e) :redactor) (member (foe-phase e) '(:windup :strike :emerge))) 0.0 stun-for))
                            (w (if (> stun-for 0.0)
                                   (world-update w id (lambda (e) (entity-with-props e (list :phase :stunned :phase-at time :changed time
                                                                                              :stun-until (+ time stun-for) :shield nil))))
                                   w)))
                       (if (and (> knock 0.0) (not (entity-prop e :gapes)) (not (entity-prop e :poise)))
                           (multiple-value-bind (ux uz) (direction-to (v3 from-x 0.0 from-z) (entity-pos e))
                             (if (or (physics-law-active-p w e) (physics-momentum-of w e))
                                 (physics-foe-push w e ux uz knock)
                                 (world-update w id (lambda (e) (entity-with e :pos (v3 (+ (v3-x (entity-pos e)) (* ux knock 0.35)) 0.0
                                                                                      (+ (v3-z (entity-pos e)) (* uz knock 0.35))))))))
                           w)))))))))

(defun handle-close (world fx)
  "(:close id): finish a gaping foe. Anything still whole resists."
  (let ((e (world-entity world (second fx))))
    (cond ((null e) world)
          ((eq (foe-phase e) :gaping) (kill-foe world e))
          (t (world-note world "SEAL finds nothing open: that ring is still whole. Wear it down until it gapes.")))))

;;; --- Ink rings (the arenas) ---------------------------------------------------------------------------------------

(defun encounter-open-p (enc world solved)
  (and (every (lambda (id) (member id solved)) (encounter-requires enc))
       (every (lambda (flag) (world-flag world flag)) (encounter-requires-flags enc))
       (not (world-flag world (list :cleared (encounter-id enc))))))

(defun arena-foes (registry world id)
  (remove-if-not (lambda (e) (eql (entity-prop e :arena) id)) (living-foes registry world)))

(defun wave-spawn-effects (registry enc wave time)
  "Effects that bring out WAVE (1-based) of ENC around the ring. Boss heads form a ring of their own."
  (let* ((specs (nth (1- wave) (encounter-waves enc))) (c (encounter-pos enc)) (r (encounter-radius enc))
         (total (reduce #'+ specs :key #'cdr)) (i 0) (effects '()))
    (dolist (spec specs)
      (dotimes (k (cdr spec))
        (let* ((head (eq (foe-style (registry-foe registry (car spec))) :head))
               (angle (if head (+ 0.4 (* 6.2832 (/ i (max 1 total)))) (+ (* 2.399 i) (* 0.7 wave))))
               (radius (cond ((eq (car spec) :redactor) 0.0) (head (* .62 r)) (t (* .52 r)))))
          (push (foe-spawn-effect registry (car spec) (+ (v3-x c) (* radius (cos angle))) (+ (v3-z c) (* radius (sin angle))) time
                                  :arena (encounter-id enc) :idx i :cx (v3-x c) :cz (v3-z c))
                effects)
          (incf i))))
    (nreverse effects)))

(defun encounter-effects (registry world pp time solved)
  "PURE: effects that open, advance or clear every ink ring."
  (loop for arena in (world-of-kind world :arena)
        for enc = (registry-encounter registry (entity-prop arena :encounter))
        for aid = (entity-id arena) for state = (entity-prop arena :state :idle) for wave = (entity-prop arena :wave 0)
        when enc
          append (ecase state
                   (:cleared nil)
                   (:idle (when (and (encounter-open-p enc world solved)
                                     (< (xz-distance (entity-pos arena) pp) (* 0.78 (encounter-radius enc))))
                            (append (list (fx-patch aid :state :active :wave 1 :lull-at nil :changed time)
                                          (list :note (message-format "The ink ring seals: ~A!" (encounter-title enc))))
                                    (when (encounter-intro enc) (list (list :story (encounter-intro enc))))
                                    (when (encounter-finale enc)
                                      (list (list :spawn :kakko (v3-x (encounter-pos enc)) (v3-z (encounter-pos enc)) (list :arena (encounter-id enc)))))
                                    (wave-spawn-effects registry enc 1 time))))
                   (:active
                    (when (null (arena-foes registry world (encounter-id enc)))
                      (let ((lull (entity-prop arena :lull-at)))
                        (cond ((null lull) (list (fx-patch aid :lull-at time)))
                              ((< (- time lull) 1.4) nil)
                              ((< wave (length (encounter-waves enc)))
                               (append (list (fx-patch aid :wave (1+ wave) :lull-at nil)
                                             (list :note (message-format "Wave ~D of ~D." (1+ wave) (length (encounter-waves enc)))))
                                       (when (and (magic-balanced-p world) (pilgrimage-p world))
                                         (list (list :gain :ink (if (>= (magic-rank world) 3) 2.0 1.0)) (list :gain :hp (if (>= (magic-rank world) 2) 2 1))))
                                       (wave-spawn-effects registry enc (1+ wave) time)))
                              (t (append (list (fx-patch aid :state :cleared :changed time)
                                               (list :flag (list :cleared (encounter-id enc)) t)
                                               (list :gain :mon (encounter-mon enc)) (list :gain :praise (encounter-praise enc))
                                               (list :gain :hp (encounter-heal enc))
                                               (list :note (message-format "~A cleared! +~D mon, +~D praise." (encounter-title enc) (encounter-mon enc) (encounter-praise enc))))
                                         (loop for k in (world-of-kind world :kakko) collect (list :phase (entity-id k) :dying time))
                                         (when (encounter-clear enc) (list (list :story (encounter-clear enc))))
                                         (when (encounter-finale enc) (list (list :flag :won t))))))))))))

(defun active-arena (world)
  "(x z radius) of the ink ring currently sealed around the tanuki, or NIL. The Moon Dojo's floor is always sealed."
  (let ((a (or (find :active (world-of-kind world :arena) :key (lambda (e) (entity-prop e :state)))
               (first (world-of-kind world :dojo)))))
    (when a (list (v3-x (entity-pos a)) (v3-z (entity-pos a)) (- (entity-prop a :radius 9.0) 0.8)))))

(defun reset-arenas (world)
  "After a defeat: sealed rings open again and their foes and blobs disappear, ready for another try."
  (let* ((sealed (remove-if-not (lambda (a) (eq (entity-prop a :state) :active)) (world-of-kind world :arena)))
         (ids (mapcar (lambda (a) (entity-prop a :encounter)) sealed))
         (doomed (remove-if-not (lambda (e) (or (member (entity-prop e :arena) ids) (member (entity-kind e) '(:blob :moon-shot))))
                                (world-entity-list world)))
         (world (fold (lambda (w e) (world-remove w (entity-id e))) world doomed)))
    (fold (lambda (w a) (world-update w (entity-id a) (lambda (e) (entity-with-props e (list :state :idle :wave 0 :lull-at nil)))))
          world sealed)))

;;; --- The mod ---------------------------------------------------------------------------------------------------------------------

(defun ink-cost (ctx name cost)
  "A blot (kind :ink) if the brush has less than COST ink."
  (let ((ink (hero-ink (world-hero (spell-ctx-world ctx)))) (cost (mastery-ink-cost ctx cost)))
    (when (and (not (creative-infinite-ink-p (spell-ctx-world ctx))) (< ink cost)) (glyph-fail :ink "The brush runs dry: ~A needs ~D ink and you have ~D." name (ceiling cost) (floor ink)))))

(defun foe-word (name doc cost damage &key (pierce t) (stun 0.0) (knock 0.0) (kind :foe) flair)
  "A verb that hurts every foe it is aimed at, spending COST ink per foe. FLAIR, (effect-kind hue), is the show put on over each."
  (add-word name 1 doc
            (word-lambda (ctx target)
              (let* ((foes (resolve-targets ctx (symbol-name name) kind target)) (cp (spell-ctx-caster-pos ctx))
                     (might (gear-spell-might (spell-ctx-world ctx))))
                (ink-cost ctx (symbol-name name) (* cost (length foes)))
                (values target
                        (cons (list :spend-ink (* cost (length foes)))
                              (loop for e in foes
                                    when flair collect (list :vfx (first flair) (v3-x (entity-pos e)) (v3-z (entity-pos e)) :hue (second flair) :size 1.2 :life 0.7)
                                    collect (list :damage (entity-id e) (if (> damage 0) (+ damage might) 0) (v3-x cp) (v3-z cp)
                                                  :pierce pierce :stun stun :knock knock))))))))

(defun aimed-self-p (target)
  (and (ref-p target) (eql (ref-id target) 0)))
(defun lance-word ()
  (add-word :lance 1 "(LANCE self) fires a straight moonbolt along the camera aim. Can miss or hit scenery/shields. 1 ink."
    (word-lambda (ctx target)
      (unless (aimed-self-p target) (glyph-fail :type "Write (LANCE self) and aim the camera."))
      (ink-cost ctx "LANCE" 1)
      (let* ((p (spell-ctx-caster-pos ctx)) (yaw (spell-ctx-caster-yaw ctx))
             (ux (sin yaw)) (uz (cos yaw))
             (damage (+ 3 (gear-spell-might (spell-ctx-world ctx))
                        (if (eq (spell-ctx-discipline ctx) :storm) (mastery-context-rank ctx) 0))))
        (values target (list (list :spend-ink 1)
                             (list :spawn :moon-shot (+ (v3-x p) (* .45 ux)) (+ (v3-z p) (* .45 uz))
                                   (list :vx (* 13.5 ux) :vz (* 13.5 uz) :dmg damage :yaw yaw
                                         :born (world-clock (spell-ctx-world ctx))))))))))
(defun burst-word ()
  (add-word :burst 1 "(BURST self) an untargeted short-range moon ring. Hits foes within 3.2 paces; damage 2. 2 ink."
    (word-lambda (ctx target)
      (unless (aimed-self-p target) (glyph-fail :type "Write (BURST self) and get close."))
      (ink-cost ctx "BURST" 2)
      (let* ((p (spell-ctx-caster-pos ctx))
             (foes (living-foes (spell-ctx-registry ctx) (spell-ctx-world ctx))))
        (values target
          (list* (list :spend-ink 2)
                 (list :vfx :shock (v3-x p) (v3-z p) :size 3.2 :lift .12 :hue :moon :life .65)
                 (loop for e in foes
                       when (and (not (eq (foe-phase e) :gaping)) (<= (xz-distance p (entity-pos e)) 3.2))
                       collect (list :damage (entity-id e) (+ 2 (gear-spell-might (spell-ctx-world ctx))) (v3-x p) (v3-z p) :pierce nil))))))))
(defun self-word (name doc cost &rest effects)
  "A verb you cast on yourself: (NAME self)."
  (add-word name 1 doc
            (word-lambda (ctx target)
              (unless (and (ref-p target) (eql (ref-id target) 0))
                (glyph-fail :type "~A is a spell for yourself: write (~(~A~) self)." name name))
              (ink-cost ctx (symbol-name name) cost)
              (values target (cons (list :spend-ink cost) (mapcar #'copy-list effects))))))

(defun foe-nouns (kind plural singular)
  "ALL-<plural> and NEAREST-<singular> for one kind of enemy (dying ones no longer count)."
  (group-nouns (lambda (e) (and (eq (entity-kind e) kind) (foe-alive-p e))) plural singular nil "hostile"
               :kind-name (string-downcase (symbol-name kind))))

(defparameter +combat-mod+
  (define-mod combat (:author "Dev" :version "2.0" :requires (core) :doc "Foes, ink, claws and the combat verbs.")
    ;; effects
    (add-effect :spawn (lambda (world fx) (destructuring-bind (kind x z props) (rest fx)
                                            (values (apply #'world-add world kind (v3 x 0.0 z) (scale-foe-props world props))))))
    (add-effect :remove (lambda (world fx) (world-remove world (second fx))))
    (add-effect :patch (lambda (world fx) (destructuring-bind (id props) (rest fx) (world-update world id (lambda (e) (entity-with-props e props))))))
    (add-effect :phase (lambda (world fx) (destructuring-bind (id phase time &rest props) (rest fx)
                                            (world-update world id (lambda (e) (entity-with-props e (list* :phase phase :phase-at time :changed time props)))))))
    (add-effect :ai-feedback (lambda (world fx) (destructuring-bind (id attack outcome) (rest fx) (ai-record-feedback world id attack outcome))))
    (add-effect :damage #'handle-damage)
    (add-effect :close #'handle-close)
    (add-effect :ignite #'ignite-foe)
    (add-effect :mark #'mark-foe)
    (add-effect :mirror (lambda (world fx) (world-set-flag world :mirror-until (+ (world-clock world) (second fx)))))
    (add-effect :freeze (lambda (world fx) (world-push-event world fx)))
    (add-effect :ward (lambda (world fx) (world-hero-update world (lambda (h) (hero-with h :ward-until (+ (world-clock world) (second fx)))))))
    (add-effect :hit (lambda (world fx) (world-push-event world (cons :hit (rest fx)))))
    (add-effect :shake (lambda (world fx) (world-push-event world fx)))

    ;; the enemies
    (add-foe :kind :imp :title "Ink Imp" :hp 4 :speed 4.8 :radius 0.55 :reach 2.5 :windup 0.5 :strike 0.32 :recover 0.9
             :damage 1 :lunge 12.0 :mon 3 :ink-chance 0.3
             :lore "Blots that crawled out of unfinished sentences. Quick, brittle, and they always lunge where you were.")
    (add-foe :kind :shell :title "Shellback" :hp 8 :speed 2.3 :radius 0.95 :reach 2.5 :windup 0.95 :strike 0.25 :recover 1.3
             :damage 2 :lunge 0.0 :shield t :poise t :mon 7 :heart-chance 0.2
             :lore "A beetle wearing a closed bracket as armour. Claws bounce off it. Drum its shell, or strike it with moonlight.")
    (add-foe :kind :spitter :title "Spitter" :hp 4 :speed 2.6 :radius 0.6 :style :ranged :keep 8.0 :windup 0.9 :recover 1.2
             :damage 1 :mon 5 :ink-chance 0.45
             :lore "A stalk that remembers being a pen. It spits what it was never allowed to write. Slash the blots out of the air.")
    (add-foe :kind :head :title "Open Parenthesis" :hp 7 :radius 1.6 :style :head :gapes t :poise t :windup 1.0 :strike 0.3 :recover 1.0
             :damage 2 :mon 0 :ink-chance 1.0 :heart-chance 0.5
             :lore "One of the eight heads of Yamata-no-Kakko. Wear it down until it gapes, then SEAL it.")

    (add-foe :kind :dash :title "Dash" :hp 6 :speed 3.2 :radius 0.95 :style :charger :aggro 22.0 :keep 12.0 :windup 1.0 :strike 1.1
             :recover 1.1 :damage 2 :lunge 17.0 :mon 9 :heart-chance 0.15 :poise t
             :lore "A long stroke of ink that never learned to stop. It paws the ground, then runs dead straight. Step aside, and let it meet a tree.")
    (add-foe :kind :ampersand :title "Ampersand" :hp 5 :speed 2.4 :radius 0.75 :style :summoner :aggro 22.0 :keep 10.0 :windup 1.3 :recover 2.2
             :damage 1 :mon 12 :ink-chance 0.6 :minion :imp :brood 3
             :lore "A plump &, forever joining one more thing to the last. It calls imps from its own margins. Silence it and they all dissolve.")

    ;; the verbs of battle: each costs ink, and words past the first shrines must be earned
    (lance-word)
    (burst-word)
    (foe-word :strike "(STRIKE foe) sure-hit moonlight. Ignores shields. 5 ink per foe." 5 3 :knock 2.0 :flair '(:pillar :moon))
    (foe-word :snare "(SNARE foe) sure-hit root for four seconds and drops its guard. 3 ink per foe." 3 0 :stun 4.0 :flair '(:sigil :moon))
    (foe-word :gust "(GUST foe) sure-hit gale shoves a foe far away. 3 ink per foe." 3 1 :knock 8.0 :flair '(:ring :leaf))
    (add-word :close 1 "(CLOSE head) seals a boss head that is gaping open. 1 ink."
              (word-lambda (ctx target)
                (let ((heads (resolve-targets ctx "CLOSE" :head target)))
                  (ink-cost ctx "CLOSE" (length heads))
                  (values target (cons (list :spend-ink (length heads)) (loop for e in heads collect (list :close (entity-id e))))))))
    (add-word :seal 1 "(SEAL head) seals a boss head that is gaping open. 1 ink."
              (word-lambda (ctx target)
                (let ((heads (resolve-targets ctx "SEAL" :head target)))
                  (ink-cost ctx "SEAL" (length heads))
                  (values target (cons (list :spend-ink (length heads)) (loop for e in heads collect (list :close (entity-id e))))))))
    (self-word :mend "(MEND self) heals three hit points. 2 ink." 2 (list :gain :hp 3) (list :vfx-self :heal :leaf))
    (self-word :ward "(WARD self) wraps you in mist: nothing hurts you for six seconds. 2 ink." 2 (list :ward 6.0) (list :vfx-self :dome :gold))

    ;; nouns for the foes
    (add-noun :nearest-foe "The nearest enemy within reach."
              (lambda (ctx)
                (let ((found (world-in-reach (spell-ctx-world ctx) :foe (spell-ctx-caster-pos ctx) (combat-reach ctx) :registry (spell-ctx-registry ctx))))
                  (unless found (glyph-fail :nothing "No enemy lies within reach (~D paces)." (round (combat-reach ctx))))
                  (entity-ref (first found)))))
    (add-noun :all-foes "Every enemy within reach."
              (lambda (ctx)
                (let ((found (world-in-reach (spell-ctx-world ctx) :foe (spell-ctx-caster-pos ctx) (combat-reach ctx) :registry (spell-ctx-registry ctx))))
                  (unless found (glyph-fail :nothing "No enemy lies within reach (~D paces)." (round (combat-reach ctx))))
                  (mapcar #'entity-ref found))))
    (compose-installers (foe-nouns :imp "IMPS" "IMP"))
    (compose-installers (foe-nouns :shell "SHELLS" "SHELL"))
    (compose-installers (foe-nouns :spitter "SPITTERS" "SPITTER"))
    (compose-installers (foe-nouns :head "HEADS" "HEAD"))
    (compose-installers (foe-nouns :dash "DASHES" "DASH"))
    (compose-installers (foe-nouns :ampersand "AMPERSANDS" "AMPERSAND"))
    (add-noun :nearest-gaping "The nearest boss head that is gaping open, ready to be closed."
              (lambda (ctx)
                (let ((found (remove-if-not (lambda (e) (eq (foe-phase e) :gaping))
                                            (world-in-reach (spell-ctx-world ctx) :head (spell-ctx-caster-pos ctx) (spell-ctx-range ctx)))))
                  (unless found (glyph-fail :nothing "No head is gaping within reach. Wear one down first."))
                  (entity-ref (first found)))))))
