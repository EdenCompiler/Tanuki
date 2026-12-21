;;;; Living Margins: data-driven attacks and phase schedules. The simulation,
;;;; warnings and rigs share attack timings and actual hit shapes.
(in-package :tanuki)

;; (kind title hp speed body-radius damage model hue phase-patterns lore)
(defparameter +beast-specs+
  '((:lantern-moth "Lantern Moth" 6 3.2 .60 1 lantern-moth-model :gold
     ((:fan :curse)) "A wayward lantern with wings. Its three-seed fan and delayed flare reward sidesteps. Storm glyphs deal bonus damage.")
    (:briar-maw "Briar Maw" 8 1.65 .78 1 briar-maw-model :leaf
     ((:curse :slam)) "A carnivorous ink blossom. Leave the marked patch, then close in during recovery. Burning deals double damage.")
    (:paper-mantis "Paper Mantis" 7 4.4 .72 1 paper-mantis-model :fire
     ((:slash :charge)) "A folded page with sickle forelegs. Dodge past its cutting fan or burst of speed. Hits in recovery deal bonus damage.")
    (:glass-wisp "Glass Wisp" 7 3.0 .68 1 glass-wisp-model :frost
     ((:curse :fan :curse)) "A mask inside drifting glass. It marks your old location, then fires a crystal spread. Drum and Shatter fracture it for bonus damage.")
    (:archive-warden "Archive Warden" 26 2.6 1.05 2 jade-warden-model :leaf
     ((:slash :slam) (:slam :curse :slash) (:charge :slam :slash))
     "A jade keeper. Drum open the shield or use piercing magic. At 60% it marks ground; at 25% the shield breaks and it charges.")
    (:red-sentinel "Red Sentinel" 30 3.5 1.25 2 crimson-sentinel-model :fire
     ((:charge :slash) (:charge :fan :slash) (:charge :slam :charge :fan))
     "A red guardian beast. Dodge its telegraphed rush and punish it when it hits a wall. Later it adds volleys and a burning slam.")
    (:hollow-astronomer "Hollow Astronomer" 35 2.3 1.35 2 astronomer-model :frost
     ((:summon :curse) (:fan :curse :summon) (:curse :fan :slam :summon))
     "A star-robed sorcerer. It calls up to three minions, then adds a fan and finally a close-range shockwave.")
    (:redactor "The Redactor" 42 2.15 1.55 2 redactor-model :ink
     ((:slash :edict :slam) (:annulus :edict :fan) (:charge :annulus :edict :slash))
     "A forgotten ink automaton that cuts names from records. Its mask fractures into a halo. Flee the three seals, step inside the hollow ring or outside it, and punish exposed recovery.")))
(defun beast-spec (kind) (assoc kind +beast-specs+))
(defun beast-patterns (spec) (ninth spec))
(defun beast-boss-p (spec) (> (length (beast-patterns spec)) 1))
(defun beast-health-stage (e spec)
  (if (not (beast-boss-p spec)) 1
      (let ((f (/ (float (entity-prop e :hp 1)) (max 1 (entity-prop e :max-hp (third spec))))))
        (cond ((<= f .25) 3) ((<= f .60) 2) (t 1)))))
(defun beast-stage (e) (entity-prop e :beast-stage 1))
(defun beast-attack-name (kind)
  (case kind (:slash "Scything sweep") (:slam "Ground shock") (:curse "Marked eruption")
    (:edict "Three erased names") (:annulus "Broken covenant") (:charge "Charging rush") (:fan "Spread volley") (:summon "Call the brood") (otherwise "Watch the guardian")))
(defun beast-phase-name (stage)
  (case stage (1 "I / Guard") (2 "II / Awakened") (3 "III / Unbound")))
(defun redactor-phase-title (stage)
  (case stage (1 "I / THE KING'S ORDER") (2 "II / SHATTERED MASK") (3 "III / THE EMPTY PAGE")))
(defun beast-hue (spec) (eighth spec))
(defun beast-timing (spec stage attack)
  "Windup, active and recover; later stages speed up cautiously, never erase the warning."
  (let* ((boss (beast-boss-p spec))
         (base (case attack (:slash '(.82 .36 .85)) (:slam '(1.06 .34 1.12))
                 (:curse '(1.05 .32 .94)) (:charge '(1.01 .85 1.27))
                 (:edict '(1.55 .46 1.35)) (:annulus '(1.65 .48 1.50))
                 (:fan '(.89 .30 1.02)) (:summon '(1.18 .30 1.35))))
         (factor (if boss (- 1.0 (* .10 (1- stage))) 1.0)))
    (list (max .57 (* factor (first base))) (second base) (max .66 (* factor (third base))))))
(defun beast-attack-radius (spec stage attack)
  (let ((boss (beast-boss-p spec)))
    (case attack (:edict 2.05) (:annulus 6.5) (:slash (if (eq (first spec) :redactor) 5.2 (if boss 4.0 2.8)))
      (:slam (if boss (+ 3.4 (* .65 stage)) 3.2))
      (:curse (if boss (+ 1.8 (* .37 stage)) 1.9))
      (:charge (+ (fifth spec) .5)) (t 0.0))))
(defun beast-attack-range (spec stage attack)
  (case attack ((:slash :slam) (+ (beast-attack-radius spec stage attack) .25))
    (:charge (if (beast-boss-p spec) 12.0 8.0))
    (:annulus 6.8) (:edict 13.0) (:fan 12.0) (:curse 13.0) (:summon 15.0)))
(defun beast-guard-up-p (spec stage phase)
  (and (eq (first spec) :archive-warden) (< stage 3)
       (member phase '(:emerge :idle :chase :windup))))
(defun beast-transition (def spec e phase time &rest props)
  (apply #'fx-phase (foe-with def :shield nil) (entity-id e) phase time
         (append (list :shield (and (beast-guard-up-p spec (beast-stage e) phase) t)) props)))

(defun beast-start-attack (def spec e pp time attack &optional (recovery-extra 0.0))
  (multiple-value-bind (ux uz dist yaw) (direction-to (entity-pos e) (if (eq attack :fan) (tactical-predicted-point pp .25) pp))
    (declare (ignore dist))
    (let* ((stage (beast-stage e)) (timing (beast-timing spec stage attack))
           (r (beast-attack-radius spec stage attack))
           (speed (if (beast-boss-p spec) (+ 14.0 (* stage 2.0)) 14.0))
           (loc (if (member attack '(:curse :edict)) (tactical-predicted-point pp (if (eq attack :edict) .38 .25)) (entity-pos e)))
           (tele (case attack
                  (:edict (list :tele-kind :edict :tele-r r))
                  (:annulus (list :tele-kind :annulus :tele-r r))
                  (:curse (list :tele-kind :circle :tele-r r))
                  (:slam (list :tele-kind :ring :tele-r r))
                  (:slash (list :tele-kind :fan :tele-r 1.05 :tele-len r))
                  (:charge (list :tele-kind :line :tele-r (* 2 r) :tele-len (* speed (second timing))))
                  (:fan (list :tele-kind :fan :tele-r .52 :tele-len 12.0))
                  (:summon (list :tele-kind :ring :tele-r 2.8)))))
      (list (apply #'beast-transition def spec e :windup time
                   (append (list :attack attack :attack-index (1+ (entity-prop e :attack-index 0))
                                 :yaw yaw :aim-x ux :aim-z uz :tele-x (v3-x loc) :tele-z (v3-z loc)
                                 :t-windup (first timing) :t-strike (second timing) :t-recover (+ recovery-extra (third timing))
                                 :beast-radius r :beast-speed speed) tele))))))

(defun beast-volley (def e stage)
  "Spread of real travelling collision-checked ink seeds."
  (let* ((yaw (atan (entity-prop e :aim-x 0f0) (entity-prop e :aim-z 1f0)))
         (p (entity-pos e)) (angles (if (= stage 1) '(-.34 0.0 .34) '(-.50 -.25 0.0 .25 .50))))
    (loop for offset in angles for a = (+ yaw offset)
          collect (list :spawn :blob (+ (v3-x p) (* .9 (sin a))) (+ (v3-z p) (* .9 (cos a)))
                        (list :vx (* 10.5 (sin a)) :vz (* 10.5 (cos a)) :born (entity-prop e :phase-at)
                              :dmg (+ (foe-damage def) (if (= stage 3) 1 0)) :beast-hue (beast-hue (beast-spec (entity-kind e))))))))

(defun beast-summon (reg world e time)
  (let* ((p (entity-pos e)) (n (min 2 (max 0 (- 3 (length (minions-of reg world (entity-id e))))))))
    (loop for i below n for a = (+ (entity-prop e :yaw 0.0) (* (+ i 1) 2.40))
          collect (foe-spawn-effect reg :comma (+ (v3-x p) (* 2.4 (sin a))) (+ (v3-z p) (* 2.4 (cos a))) time
                                    :master (entity-id e) :arena (entity-prop e :arena)))))

(defun redactor-seals (e)
  "Three locked marks centred on the captured player position, perpendicular to aim."
  (let ((x (entity-prop e :tele-x)) (z (entity-prop e :tele-z))
        (ax (entity-prop e :aim-x 0.0)) (az (entity-prop e :aim-z 1.0)))
    (loop for offset in '(-3.25 0.0 3.25)
          collect (v3 (+ x (* az offset)) 0.0 (- z (* ax offset))))))

(defun redactor-annulus-inner (radius) (* .43 radius))

(defun beast-impact (reg def spec world e pp time)
  "Resolve one committed contact, from exactly the warned location or sector."
  (let* ((attack (entity-prop e :attack)) (stage (beast-stage e))
         (p (entity-pos e)) (x (entity-prop e :tele-x (v3-x p))) (z (entity-prop e :tele-z (v3-z p)))
         (r (entity-prop e :beast-radius 2.0)) (hue (beast-hue spec))
         (dmg (+ (foe-damage def) (if (= stage 3) 1 0))) (done (fx-patch (entity-id e) :contact t)))
    (let ((result
      (case attack
        (:edict
         (append
          ;; Resolve at most one hit even if two seals overlap.
          (when (some (lambda (p) (<= (xz-distance p pp) r)) (redactor-seals e))
            (list (list :hit (v3-x pp) (v3-z pp) .35 dmg)))
          (loop for mark in (redactor-seals e)
                append (list (list :vfx :pillar (v3-x mark) (v3-z mark) :size (* .8 r) :hue :ink :life .85)
                             (list :vfx :shock (v3-x mark) (v3-z mark) :size r :hue :gold :life .7)))
          (list (list :shake .45))))
        (:annulus
         (append (when (<= (redactor-annulus-inner r) (xz-distance p pp) r)
                   (list (list :hit (v3-x pp) (v3-z pp) .35 dmg)))
                 (list (list :vfx :shock x z :size r :hue :ink :life .8)
                       (list :vfx :runes x z :size r :hue :gold :life .7)
                       (list :shake .65))))
        (:slash
         (append (when (and (<= (xz-distance p pp) (+ r .50))
                            (in-cone-p (v3-x p) (v3-z p) (entity-prop e :yaw 0.0) (v3-x pp) (v3-z pp) 1.05))
                   (list (list :hit (v3-x pp) (v3-z pp) .35 dmg)))
                 (list (list :vfx :slash (v3-x p) (v3-z p) :lift (if (eq (first spec) :redactor) 1.1 .95) :size r :hue hue :life .44))))
        ((:slam :curse)
         (list (list :hit x z r dmg) (list :vfx :shock x z :lift .13 :size r :hue hue :life .58)
               (list :vfx (if (eq attack :curse) :pillar :burst) x z :lift .20 :size (* .8 r) :hue hue :life .70)))
        (:fan (append (beast-volley def e stage) (list (list :vfx :burst (v3-x p) (v3-z p) :lift 1.2 :size 1.0 :hue hue :life .6))))
        (:summon (append (beast-summon reg world e time) (list (list :vfx :runes (v3-x p) (v3-z p) :size 3.2 :hue hue :life .85))))
        (otherwise nil))))
      (cons done (cons (fx-patch (entity-id e) :last-attack-hit
                                  (cond ((member attack '(:fan :summon)) :unknown)
                                        ((member attack '(:slam :curse)) (<= (xz-distance pp (v3 x 0 z)) r))
                                        (t (not (null (find :hit result :key #'first))))))
                       result)))))

(defun beast-brain (reg def spec)
  "Install a pure brain that captures only immutable definitions. No mutable
   global combat state. Per-entity stage and attack cursor are saveable props."
  (lambda (world e pp time dt terrain colliders)
    (let* ((id (entity-id e)) (phase (foe-phase e)) (age (phase-age e time))
           (stage (beast-stage e)) (next (beast-health-stage e spec))
           (attack (entity-prop e :attack :slash))
           (windup (entity-prop e :t-windup .8)) (strike (entity-prop e :t-strike .3))
           (recover (entity-prop e :t-recover 1.0)))
      (multiple-value-bind (ux uz dist yaw) (direction-to (entity-pos e) pp)
        (cond
          ;; Stage changes never interrupt an already committed attack. A
          ;; phase transition itself is a safe half-second recovery window.
          ((and (> next stage) (or (member phase '(:idle :chase)) (and (eq phase :recover) (> age recover))))
           (list (fx-patch id :beast-stage next :attack-index 0 :shield nil)
                 (fx-phase (foe-with def :shield nil) id :recover time :t-recover (if (eq (first spec) :redactor) 1.8 .70) :shield nil :phase-change-at time)
                 (list :vfx :pillar (v3-x (entity-pos e)) (v3-z (entity-pos e)) :size 2.5 :hue (beast-hue spec) :life 1.10)
                 (list :note (if (eq (first spec) :redactor) (format nil "THE REDACTOR: ~A" (redactor-phase-title next)) (format nil "~A: ~A" (second spec) (beast-phase-name next))))))
          ((eq phase :emerge) (when (> age (if (eq (first spec) :redactor) 1.9 .8)) (list (beast-transition def spec e :chase time))))
          ((member phase '(:idle :chase))
           (let* ((attack (tactical-choose-beast-attack reg world e spec stage pp colliders))
                  (role (tactical-role reg e)))
             (cond ((> dist (foe-aggro def)) nil)
                   ;; A close ranged creature moves away to establish a lane;
                   ;; if cornered, it commits the best legal attack instead.
                   ((and (eq role :ranged) (< dist 2.6)
                         (tactical-steer reg e (tactical-flank-goal e pp 6.2) (foe-speed def) dt terrain colliders))
                    (tactical-wait-effects reg e pp dt terrain colliders))
                   (attack (beast-start-attack def spec e pp time attack
                                              (if (and (magic-balanced-p world) (beast-boss-p spec) (not (eq (first spec) :redactor))) .65 0.0)))
                   (t (remove nil (list (fx-patch id :yaw yaw)
                               (foe-walk e def ux uz (* (foe-speed def) (+ 1.0 (* .12 (1- stage)))) dt terrain colliders)))))))
          ((eq phase :windup)
           (when (>= age windup) (list (beast-transition def spec e :strike time))))
          ((eq phase :strike)
           (cond ((> age strike) (append (list (beast-transition def spec e :recover time))
                                        (when (eq attack :charge)
                                          (list (fx-patch id :last-attack-hit (not (null (entity-prop e :contact))))))))
                 ((eq attack :charge)
                  (let ((ax (entity-prop e :aim-x 0.0)) (az (entity-prop e :aim-z 1.0)))
                    (multiple-value-bind (step crash) (charge-step e def ax az (entity-prop e :beast-speed 14.0) dt terrain colliders)
                      (if crash
                          (list (beast-transition def spec e :stunned time :stun-until (+ time 1.85) :shield nil)
                                (fx-patch id :last-attack-hit (not (null (entity-prop e :contact))))
                                (list :vfx :shock (v3-x (entity-pos e)) (v3-z (entity-pos e)) :size 2.1 :hue (beast-hue spec) :life .55))
                          (append (when step (list step))
                                  (moving-contact (foe-with def :damage (+ (foe-damage def) (if (= stage 3) 1 0))) e pp step
                                                  (entity-prop e :beast-radius 1.1)))))))
                 ((and (not (entity-prop e :contact)) (>= age (* .46 strike)))
                  (beast-impact reg def spec world e pp time))))
          ((eq phase :recover) (when (> age recover) (list (beast-transition def spec e :chase time))))
          ((eq phase :stunned) (when (> time (entity-prop e :stun-until 0.0)) (list (beast-transition def spec e :chase time)))))))))

(defun beast-model-installer (fn)
  (lambda (e root time since)
    (declare (ignore since))
    (let ((look (foe-look e)))
      (funcall fn (foe-root root look) (entity-prop e :now time) look (beast-stage e)))))

(defun beast-weakness-bonus (e opts amount)
  "Only positive, matching damage gets a bonus; statuses alone never deal damage."
  (if (<= amount 0) 0
      (case (entity-kind e)
        (:lantern-moth (if (eq (getf opts :element) :storm) 2 0))
        (:briar-maw (if (getf opts :dot) amount 0))
        (:glass-wisp (if (or (getf opts :break) (eq (getf opts :element) :shatter)) 2 0))
        (:paper-mantis (if (eq (foe-phase e) :recover) 1 0))
        (:red-sentinel (if (eq (foe-phase e) :stunned) 2 0))
        (:redactor (if (member (foe-phase e) '(:recover :stunned)) 1 0))
        (otherwise 0))))
(defun beast-projectile-model (stock)
  (lambda (e root time since)
    (let ((parts (funcall stock e root time since)) (hue (entity-prop e :beast-hue)))
      (if (null hue) parts
          (mapcar (lambda (part)
                    (if (eq (model-part-material part) :glow)
                        (model-part-with part :inst
                          (draw-inst-with (model-part-inst part) :color (hue-rgb hue :a)))
                        part)) parts)))))
(defun bestiary-install (reg)
  (setf reg (registry-add-model reg :blob (beast-projectile-model (registry-model reg :blob))))
  (dolist (spec +beast-specs+ reg)
    (destructuring-bind (kind title hp speed radius damage model hue patterns lore) spec
      (declare (ignore hue patterns))
      (let* ((boss (beast-boss-p spec))
             (def (make-foe :kind kind :title title :lore lore :hp hp :speed speed :radius radius
                            :damage damage :style :melee :reach 3.0 :aggro (if boss 26.0 18.0)
                            :shield (eq kind :archive-warden) :poise boss :mon (if boss 16 5)
                            :heart-chance .18 :ink-chance .35))
             (def (foe-with def :brain (beast-brain reg def spec))))
        (setf reg (registry-add-model (registry-add-foe reg def) kind (beast-model-installer (symbol-function model))))))))
(defparameter +bestiary-mod+
  (define-mod living-margins (:author "Dev" :version "1.0" :requires (buried-margins) :doc "Creature rigs and multi-phase guardian brains.")
    #'bestiary-install
    (add-mesh :redactor-robe (leaf::with-baked-mesh-group :redactor-robe (redactor-robe-mesh)))
    (add-mesh :redactor-hood (leaf::with-baked-mesh-group :redactor-hood (redactor-hood-mesh)))
    (add-mesh :redactor-torso (leaf::with-baked-mesh-group :redactor-torso (redactor-torso-mesh)))
    (add-mesh :redactor-brush (leaf::with-baked-mesh-group :redactor-brush (redactor-brush-mesh)))
    (add-mesh :redactor-staff-shaft (leaf::with-baked-mesh-group :redactor-staff-shaft (redactor-staff-shaft)))
    (add-mesh :redactor-staff-tassel (leaf::with-baked-mesh-group :redactor-staff-tassel (redactor-staff-tassel)))
    (add-mesh :redactor-annulus (leaf::with-baked-mesh-group :redactor-annulus (make-ring-mesh :redactor-annulus .43 80)))
    (add-mesh :beast-filigree (leaf::with-baked-mesh-group :beast-filigree (make-torus-mesh :beast-filigree .045 48 10)))
    (compose-installers (foe-nouns :lantern-moth "MOTHS" "MOTH"))
    (compose-installers (foe-nouns :briar-maw "BRIARS" "BRIAR"))
    (compose-installers (foe-nouns :paper-mantis "MANTISES" "MANTIS"))
    (compose-installers (foe-nouns :glass-wisp "GLASS-WISPS" "GLASS-WISP"))))

(defun frontier-raider-types (village)
  (case village
    (:petalbrook '(:lantern-moth :briar-maw :imp))
    (:sunreed '(:paper-mantis :dash :lantern-moth))
    (:whitepine '(:glass-wisp :paper-mantis :shell))
    (:lotus-landing '(:briar-maw :glass-wisp :comma))
    (otherwise '(:lantern-moth :paper-mantis :glass-wisp))))
