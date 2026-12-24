;;;; reputation.lisp — village trust, permissions and consequences.
;;;; Like Glyphcraft, reputation is ordinary world data and effects. No global
;;;; mutable state, no renderer dependency. Village scores do not bleed into
;;;; each other. The two cultures share a summary in the journal.
(in-package :tanuki)

(defun village-reputation (w id)
  (world-flag w (list :reputation id) (if (eq (village-culture id) :human) -10 0)))
(defun reputation-rank (score)
  (cond ((< score 0) :wary) ((< score 10) :stranger) ((< score 25) :known)
        ((< score 50) :trusted) (t :honored)))
(defun reputation-name (score)
  (case (reputation-rank score) (:wary "Wary") (:stranger "Stranger") (:known "Known")
        (:trusted "Trusted") (:honored "Honored")))
(defun culture-name (id) (if (eq (village-culture id) :human) "Human" "Animal"))
(defun reputation-discount (score)
  (case (reputation-rank score) (:known 10) (:trusted 20) (:honored 35) (t 0)))
(defun culture-reputation (w culture)
  (let ((ids (remove-if-not (lambda (v) (eq (village-culture (first v)) culture)) +frontier-villages+)))
    (round (/ (reduce #'+ ids :key (lambda (v) (village-reputation w (first v)))) (max 1 (length ids))))))
;;;; The Covenant's law and the outlawed Margin school.
(defun weaving-suspicion (w id)
  "A village remembers actual witnessed fieldcraft. Suspicion quietly fades
   by six points per in-world day; positive local deeds repair it faster."
  (let ((score (world-flag w (list :weaving-suspicion id) 0))
        (at (world-flag w (list :weaving-suspicion-at id) (world-clock w))))
    (max 0 (- score (* 6 (floor (max 0.0 (- (world-clock w) at)) 120.0))))))
(defun school-suspicion-set (w id score)
  (world-set-flag (world-set-flag w (list :weaving-suspicion id) (max 0 (min 100 score)))
                  (list :weaving-suspicion-at id) (world-clock w)))
(defun school-trade-blocked-p (w id)
  (and id (>= (weaving-suspicion w id) 25)))
(defun school-witnessed-count (w id) (world-flag w (list :weaving-incidents id) 0))

(defun school-law-punishment (w id arcane)
  "The rule forbids field composition, not merely pure ink. Enforcement and
   trust vary by settlement; the secretive Lotus Landing is less punitive."
  (let* ((human (eq (village-culture id) :human))
         (penalty (cond ((eq id :lotus-landing) (if arcane 9 5))
                        (human (if arcane 18 12))
                        (t (if arcane 14 9))))
         (heat (cond ((eq id :lotus-landing) (if arcane 18 10))
                     (arcane 28) (t 18)))
         (w (change-reputation w id (- penalty)))
         (w (school-suspicion-set w id (+ (weaving-suspicion w id) heat))))
    (world-note
     (world-set-flag (world-set-flag w (list :weaving-incidents id) (1+ (school-witnessed-count w id))) :last-weaving-alarm
                     (list :village id :loss penalty :heat (weaving-suspicion w id) :until (+ (world-clock w) 5.0)))
     (message-format "~A: forbidden Margin weaving witnessed. Trust ~@D; suspicion ~D."
             (second (village-by-id id)) (- penalty) (weaving-suspicion w id)))))

(defun school-witness-field (w f &optional caster-pos)
  "Return updated WORLD and FIELD. The same field can be reported once in each
settlement, including a launched field that enters a village. A real resident
must be close enough to observe its manifestation; private practice is legal
in the sense that nobody has evidence of it. Never punish a ghost preview's
real world, arena, or Creative Sandbox."
  (when (or (creative-world-p w) (world-flag w :arena-trial))
    (return-from school-witness-field (values w f)))
  (let* ((field-pos (weave-position f))
         (villages (remove-duplicates (remove nil (list (if (civic-growth-p w) (village-by-id (civic-territory-owner w field-pos)) (settlement-at field-pos))
                                                        (and caster-pos (if (civic-growth-p w) (village-by-id (civic-territory-owner w caster-pos)) (settlement-at caster-pos))))) :key #'first))
         (next w) (copy f))
    (dolist (v villages)
      (let ((id (first v)))
        (unless (or (member id (getf copy :reported-villages))
                    (case (world-flag next (list :campaign-weaving-law id))
                      (:all t) (:natural (not (weave-arcane-p copy)))))
          (let ((witnesses (remove-if-not
                            (lambda (e)
                              (let ((nid (entity-prop e :npc)))
                                (and (eq id (npc-village-id nid)) (civic-resident-present-p next e)
                                     (or (< (xz-distance field-pos (entity-pos e)) 9.0)
                                         (and caster-pos (< (xz-distance caster-pos (entity-pos e)) 7.0))))))
                            (world-of-kind next :frontier-folk))))
            (when witnesses
              (setf copy (copy-list copy)
                    (getf copy :reported-villages) (cons id (getf copy :reported-villages))
                    next (school-law-punishment next id (weave-arcane-p copy)))
              (dolist (e witnesses)
                (let* ((nid (entity-prop e :npc)) (bond (if (eq id :lotus-landing) -2 (if (weave-arcane-p copy) -8 -5))))
                  (setf next (social-change (social-remember next :forbidden-magic nid t) nid bond)))))))))
    (values next copy)))

(defun school-witness-created (w fx)
  (destructuring-bind (tag id x z) fx
    (declare (ignore tag))
    (let ((f (weave-by-id w id)))
      (if (null f) w
          (multiple-value-bind (next updated) (school-witness-field w f (v3 x 0 z))
            (if (eq f updated) next (weave-replace next updated)))))))

(defun school-warning-line (w id)
  (when (plusp (weaving-suspicion w id))
    (if (school-trade-blocked-p w id)
        "The Covenant's wardens have heard of your forbidden field magic. Trade is suspended until your deeds restore our trust."
        (if (eq id :lotus-landing)
            "We shelter those who read between the lines, but even here Margin weaving attracts the wardens."
            "The Covenant permits editing existing clauses, not weaving new fields. We will remember what you do here."))))
(defun change-reputation (w id delta)
  "Pure, bounded, visible reputation change. A clamped change reports the actual delta."
  (let ((v (village-by-id id)))
    (if (null v) w
        (let* ((old (village-reputation w id)) (score (max -100 (min 100 (+ old delta)))) (d (- score old)))
          (if (zerop d) (if (and (plusp delta) (plusp (weaving-suspicion w id)))
                              (school-suspicion-set w id (- (weaving-suspicion w id) (* 2 delta))) w)
              (world-note (let ((next (world-set-flag w (list :reputation id) score)))
                            (if (and (plusp d) (plusp (weaving-suspicion next id)))
                                (school-suspicion-set next id (- (weaving-suspicion next id) (* 2 d))) next))
                          (message-format "~A reputation ~@D: ~A (~D)." (second v) d (reputation-name score) score)))))))
(defun reputation-effect (w fx) (change-reputation w (second fx) (third fx)))

(defun settlement-at (pp &optional (radius +village-radius+))
  (find-if (lambda (v) (< (village-distance v pp) radius)) +frontier-villages+))

(defun village-trade-allowed-p (w id) (or (null id) (and (>= (village-reputation w id) 0) (not (school-trade-blocked-p w id)))))
(defun village-price (w id base currency)
  (if (and id (eq currency :mon))
      (max 1 (floor (* base (- 100 (reputation-discount (village-reputation w id)) (if (> (world-flag w :faith-trade-until -1f0) (world-clock w)) 10 0))) 100))
      base))

(defun village-gift-effect (w fx)
  (destructuring-bind (id tier) (rest fx)
    (let ((key (list :village-gift id tier)))
      (if (or (world-flag w key) (< (village-reputation w id) tier))
          w
          (world-note (world-set-flag
                       (world-hero-update w (lambda (h)
                                              (hero-with h :rice (min 9 (+ (hero-rice h) (if (= tier 25) 1 2)))
                                                           :pots (min 9 (+ (hero-pots h) (if (= tier 25) 1 2))))))
                       key t)
                      "A village trust gift: rice and ink.")))))

(defun public-magic-reputation (w pp)
  "Public glyphcasting frightens wary humans; once Poko earns trust, harmless
and useful magic is accepted. Animal villages do not penalize casting.
One social consequence per cast, not every VM beat."
  (let ((v (settlement-at pp +village-radius+)))
    (if (and v (eq (village-culture (first v)) :human) (< (village-reputation w (first v)) 25))
        (social-witness-magic (change-reputation w (first v) -4) pp (first v))
        w)))

(defun civilian-claw-reputation (registry w player)
  "A deliberate claw within reach of a resident alarms that village. Fighting
a real enemy in the same arc is not punished. Residents flee rather than become
combat targets. Only a landed slash invokes this, never a button press."
  (let* ((pp (player-pos player)) (v (settlement-at pp +village-radius+)) (id (and v (first v)))
         (clock (world-clock w)) (yaw (player-yaw player)) (spin (= (player-combo player) 3)))
    (if (or (null id) (< clock (+ (world-flag w (list :last-alarm id) -10.0) 1.2))
            (some (lambda (e) (and (< (xz-distance (entity-pos e) pp) 3.5)
                                   (or spin (in-cone-p (v3-x pp) (v3-z pp) yaw (v3-x (entity-pos e)) (v3-z (entity-pos e)) 1.3))))
                  (living-foes registry w)))
        w
        (let ((victim (find-if (lambda (e) (and (eq id (npc-village-id (entity-prop e :npc)))
                                                (< (xz-distance (entity-pos e) pp) 2.6)
                                                (or spin (in-cone-p (v3-x pp) (v3-z pp) yaw (v3-x (entity-pos e)) (v3-z (entity-pos e)) 1.1))))
                               (world-of-kind w :frontier-folk))))
          (if victim
              (world-note (social-change (change-reputation
                           (world-set-flag (world-set-flag w (list :last-alarm id) clock)
                                           (list :alarm-until id) (+ clock 8.0)) id -15) (entity-prop victim :npc) -15)
                          "The villagers scatter from your claws.")
              w)))))
