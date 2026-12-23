;;;; tactics.lisp — bounded deterministic opponent utility + local steering.
;;;; Decisions depend only on visible motion, nearby allies, collision geometry
;;;; and immutable world/entity facts. No knowledge of future player input.
(in-package :tanuki)

(define-record combat-observation
  "The visible player velocity, facing and current action at this simulation tick."
  (velocity (v3 0 0 0)) (yaw 0.0 :type single-float) (action :none) (warded nil))


(defun tactical-role (registry e)
  (let ((def (entity-foe registry e)) (spec (beast-spec (entity-kind e))))
    (cond ((null def) nil)
          ((or (and spec (beast-boss-p spec)) (member (foe-style def) '(:head))) :boss)
          ;; Rival/custom AI, whose original authored behavior remains intact.
          ((and (foe-brain def) (not spec)) nil)
          ((or (member (entity-kind e) '(:lantern-moth :glass-wisp :briar-maw))
               (member (foe-style def) '(:ranged :summoner))) :ranged)
          ((member (foe-style def) '(:melee :weaver :charger)) :melee)
          (t nil))))

(defun tactical-reach (registry e)
  (let ((def (entity-foe registry e)) (spec (beast-spec (entity-kind e))))
    (if spec
        (reduce #'max (nth (1- (beast-stage e)) (beast-patterns spec))
                :key (lambda (a) (beast-attack-range spec (beast-stage e) a)))
        (case (foe-style def) ((:charger :ranged :summoner) (+ (foe-keep def) (if (eq (foe-style def) :ranged) 3.0 0.0)))
          (t (foe-reach def))))))

(defun tactical-allies-near (e radius)
  ;; Combat uses a packed immutable view for crowds; small encounters can
  ;; traverse the list directly without spending time constructing columns.
  (if *tactical-columns*
      (delete (entity-id e) (ecs-near *tactical-columns* (entity-pos e) radius t) :key #'entity-id)
      (remove-if-not (lambda (a) (and (/= (entity-id a) (entity-id e))
                                     (< (xz-distance (entity-pos e) (entity-pos a)) radius)))
                     *tactical-allies*)))

(defun tactical-predicted-point (pp seconds &optional (limit 2.2))
  (let* ((vel (if *combat-observation* (combat-observation-velocity *combat-observation*) (v3 0 0 0)))
         (d (v3 (* seconds (v3-x vel)) 0 (* seconds (v3-z vel))))
         (len (v3-len d)))
    (v3+ pp (if (> len limit) (v3* d (/ limit len)) d))))

(defun tactical-line-open-p (from to colliders &optional (clearance .18))
  "Use the packed circle collider format and reject walls along a swept lane."
  (let ((lx (min (v3-x from) (v3-x to))) (hx (max (v3-x from) (v3-x to)))
        (lz (min (v3-z from) (v3-z to))) (hz (max (v3-z from) (v3-z to))))
    (not (loop for i in (segment-circle-candidates colliders from to clearance)
               for x = (aref colliders i) for z = (aref colliders (+ i 1))
               for margin = (+ (aref colliders (+ i 2)) clearance)
               thereis (and (<= (- lx margin) x (+ hx margin))
                            (<= (- lz margin) z (+ hz margin))
                            (let ((u (projectile-circle-entry from to (v3 x 0 z) margin)))
                              (and u (> u .04) (< u .97))))))))
(defun tactical-clear-point-p (terrain colliders p radius)
  (and (>= (terrain-height terrain (v3-x p) (v3-z p)) *wade-limit*)
       (multiple-value-bind (x z) (resolve-circles (v3-x p) (v3-z p) radius colliders)
         (< (+ (abs (- x (v3-x p))) (abs (- z (v3-z p)))) .07))))

(defun tactical-steer (registry e goal speed dt terrain colliders &optional (allies (tactical-allies-near e 5.5)))
  "Evaluate seven angular candidates using a bounded look-ahead. Prefer goal
   progress, obstacle-free paths and space from allies. Only an actual
   collision-resolved MOVE is returned. A blocked foe chooses a side route."
  (let* ((def (entity-foe registry e)) (p (entity-pos e)) (radius (foe-radius def))
         (look (clampf (* speed .38) .85 2.0)) (side (if (evenp (entity-id e)) 1.0 -1.0))
         (colliders (pack-circles
                     (loop with margin0 = (+ radius look .65)
                           for i in (circle-candidates colliders (- (v3-x p) margin0) (- (v3-z p) margin0)
                                                                      (+ (v3-x p) margin0) (+ (v3-z p) margin0))
                           for x = (aref colliders i) for z = (aref colliders (+ i 1))
                           for r = (aref colliders (+ i 2)) for margin = (+ r radius look .65)
                           when (and (< (abs (- x (v3-x p))) margin) (< (abs (- z (v3-z p))) margin))
                             collect (list x z r)))))
    (multiple-value-bind (ux uz dist yaw) (direction-to p goal)
      (declare (ignore dist))
      (when (and (zerop (length colliders)) (null allies))
        (return-from tactical-steer (foe-walk e def ux uz speed dt terrain colliders)))
      (let ((best nil) (best-score -10000.0))
        (dolist (offset (list 0.0 (* .4 side) (* -.4 side) (* .85 side) (* -.85 side) (* 1.35 side) (* -1.35 side)))
          (let* ((angle (+ yaw offset)) (dx (sin angle)) (dz (cos angle))
                 (probe (v3 (+ (v3-x p) (* dx look)) 0 (+ (v3-z p) (* dz look))))
                 (step (foe-walk e def dx dz speed dt terrain colliders)))
            (when (and step (> (xz-distance (third step) p) (* .18 speed dt)))
              (let* ((progress (- (xz-distance p goal) (xz-distance probe goal)))
                     (clear (if (and (tactical-clear-point-p terrain colliders probe radius)
                                     (tactical-line-open-p p probe colliders radius)) 1.0 -1.8))
                     (crowding (loop for a in allies
                                     for separation = (xz-distance probe (entity-pos a))
                                     sum (max 0.0 (- (+ radius (foe-radius (entity-foe registry a)) .40) separation))))
                     (score (- (+ (* 1.9 progress) clear) (* 1.9 crowding) (* .14 (abs offset)))))
                (when (> score best-score) (setf best-score score best step))))))
        best))))

(defun tactical-flank-goal (e pp preferred)
  (multiple-value-bind (ux uz dist yaw) (direction-to (entity-pos e) pp)
    (declare (ignore ux uz dist))
    (let* ((side (if (evenp (entity-id e)) 1.0 -1.0))
           (a (+ yaw +pi+ (* side .66))))
      (v3 (+ (v3-x pp) (* preferred (sin a))) 0 (+ (v3-z pp) (* preferred (cos a)))))))

(defun tactical-wait-effects (registry e pp dt terrain colliders)
  (let* ((def (entity-foe registry e))
         (ranged (eq (tactical-role registry e) :ranged))
         (preferred (if ranged 6.5 (+ 2.3 (foe-radius def))))
         (goal (tactical-flank-goal e pp preferred)))
    (multiple-value-bind (ux uz dist yaw) (direction-to (entity-pos e) pp)
      (declare (ignore ux uz dist))
      (remove nil (list (fx-patch (entity-id e) :yaw yaw :tactic (if ranged :reposition :flank))
                        (tactical-steer registry e goal (* .80 (foe-speed def)) dt terrain colliders))))))

(defun tactical-attack-priority (registry e pp time)
  "A ready foe that has waited longer gets a turn; attackers already next to the
   hero win ties. A flanking enemy gains priority over an enemy clustered with allies."
  (let* ((dist (xz-distance (entity-pos e) pp))
         (age (min 5.0 (max 0.0 (- time (entity-prop e :phase-at time)))))
         (crowd (length (tactical-allies-near e 2.0))))
    (- (+ (* .52 age) (if (eq (tactical-role registry e) :ranged) .3 0.0))
       (* .18 dist) (* .20 crowd))))

(defun tactical-attack-score (registry world e spec stage attack pp colliders)
  "Situation utility, not a fixed round-robin. A missed or recently-used
   move loses priority; attacks with the right distance/angle gain utility."
  (let* ((p (entity-pos e)) (dist (xz-distance p pp)) (range (beast-attack-range spec stage attack))
         (obs *combat-observation*) (vel (if obs (combat-observation-velocity obs) (v3 0 0 0)))
         (moving (> (v3-xz-dist vel (v3 0 0 0)) 2.7))
         (rolling (and obs (eq (combat-observation-action obs) :roll)))
         (open (or (not (member attack '(:fan :charge))) (tactical-line-open-p p pp colliders .20)))
         (repeat (eq attack (entity-prop e :attack)))
         (index (entity-prop e :attack-index 0))
         (last-miss (and repeat (eq (entity-prop e :last-attack-hit :unknown) nil)))
         (near (length (tactical-allies-near e 3.0))))
    (if (or (> dist range) (not open)
            (and (eq attack :summon) (>= (length (minions-of registry world (entity-id e))) 3)))
        -1000.0
        (+ (case attack
             (:slash (if (< dist 3.8) 4.4 2.8))
             (:slam (if (< dist 2.9) 4.8 2.6))
             (:charge (if (> dist 5.0) 4.9 1.1))
             (:fan (if (> dist 4.5) 4.5 2.2))
             (:curse (if moving 4.5 3.3))
             (:edict (if moving 5.3 3.6))
             (:annulus (if (< 2.8 dist 6.45) 6.2 1.0))
             (:summon (if (< near 2) 5.2 1.4))
             (otherwise 1.0))
           (if rolling (if (member attack '(:edict :curse :annulus)) .9 -.35) 0.0)
           (if (and obs (combat-observation-warded obs)) (if (eq attack :summon) .8 -.7) 0.0)
           (if (and repeat (> index 0)) -2.3 0.0)
           (if last-miss -.7 0.0)
           (ai-attack-value e attack (world-clock world))
           (ai-habit-bias e attack (world-clock world))
           ;; Keep deterministic symmetry breaking without RNG churn.
           (* .12 (sin (+ (entity-id e) (* 2.4 index) (position attack (nth (1- stage) (beast-patterns spec))))))))))

(defun tactical-choose-beast-attack (registry world e spec stage pp colliders)
  (let ((best nil) (score -900.0))
    (dolist (attack (nth (1- stage) (beast-patterns spec)) best)
      (let ((s (tactical-attack-score registry world e spec stage attack pp colliders)))
        (when (> s score) (setf score s best attack))))))

(defun tactical-observe-threat (registry world e pp time dt terrain colliders brain-effects)
  "Postprocess uncommitted chase moves. Committed attacks and the original
   custom brains are never modified. Ranged enemies retreat when threatened;
   melee enemies circle visible wards, and all search for obstacle bypasses."
  (declare (ignore world))
  (let* ((role (tactical-role registry e)) (def (entity-foe registry e))
         (p (entity-pos e)) (dist (xz-distance p pp)) (obs *combat-observation*)
         (warded (and obs (combat-observation-warded obs)))
         (danger (and obs (eq (combat-observation-action obs) :slash) (< dist 2.6)
                      (> (- time (entity-prop e :tactic-at -10.0)) 2.5)))
         (move (find :move brain-effects :key #'first))
         (commit (find :phase brain-effects :key #'first)))
    (if (or (null role) (eq role :boss) (not (member (foe-phase e) '(:idle :chase)))
            (> dist (foe-aggro def)) commit)
        brain-effects
        (let* ((goal (cond
                           ((and (eq role :ranged) (< dist 3.6)) (tactical-flank-goal e pp 6.5))
                           ((and warded (eq role :melee)) (tactical-flank-goal e pp 4.2))
                           ((and danger (eq role :melee)) (tactical-flank-goal e pp 3.4))
                           (move (multiple-value-bind (ux uz d yaw) (direction-to p (third move))
                                   (declare (ignore yaw))
                                   (if (< d .035) pp (v3 (+ (v3-x p) (* ux 4.0)) 0 (+ (v3-z p) (* uz 4.0))))))
                           ((and (eq role :ranged) (not (tactical-line-open-p p pp colliders)))
                            (tactical-flank-goal e pp 5.5))
                           (t nil)))
               (steered (and goal (tactical-steer registry e goal (foe-speed def) dt terrain colliders))))
          (if steered
              (append (remove :move brain-effects :key #'first)
                      (list (fx-patch (entity-id e) :tactic (cond (danger :evade) (warded :wait-ward) ((eq role :ranged) :kite) (t :advance)))
                            steered)
                      (when danger (list (fx-patch (entity-id e) :tactic-at time))))
              brain-effects)))))
