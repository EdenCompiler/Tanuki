;;;; Earned Glyphcraft. The rank is adventure state (a persistent world
;;;; flag), not a player-facing difficulty toggle or a render-only counter.
;;;; Isolated practice modes keep their curated teaching loadouts.
(in-package :tanuki)

;; rank, name, brush capacity, effect budget, missile damage cap, direct
;; damage cap, support-heal cap, wind-up, recovery, combat regen, reach.
(defparameter +magic-ranks+
  '((1 "Novice"       4 1 1 1 0 .48 .82 .12 9.0)
    (2 "Apprentice"   5 2 2 2 2 .42 .70 .14 10.0)
    (3 "Scribe"       6 2 2 3 2 .36 .60 .16 11.5)
    (4 "Moonwright"   7 3 3 4 2 .30 .50 .18 13.0)
    (5 "Covenant"     8 4 4 5 3 .26 .42 .20 14.0)))

(defun magic-balanced-p (w) (and w (world-flag w :earned-glyphcraft)))
(defun magic-rank (w) (min 5 (max 1 (world-flag w :glyph-rank 1))))
(defun magic-rank-data (w) (assoc (magic-rank w) +magic-ranks+))
(defun magic-active-rank-data (w) (assoc (progression-current-rank w) +magic-ranks+))
(defun magic-rank-name (w) (second (magic-rank-data w)))
(defun magic-capacity (w)
  (+ (third (magic-rank-data w)) (progression-attribute w :reserve)
     (if (and (>= (magic-rank w) 4) (world-flag w :elemental-master-reward)) 1 0)
     (if (= (magic-rank w) 5) (* 2 (world-flag w '(:bought :inkwell) 0)) 0)))
(defun magic-budget (w) (if (creative-world-p w) 64 (fourth (magic-active-rank-data w))))
(defun magic-shot-cap (w) (+ (fifth (magic-active-rank-data w)) (if (progression-active-p w) (min 2 (gear-bonus w :spell)) 0)))
(defun magic-damage-cap (w) (+ (sixth (magic-active-rank-data w)) (if (progression-active-p w) (min 2 (gear-bonus w :spell)) 0)))
(defun magic-heal-cap (w) (seventh (magic-active-rank-data w)))
(defun magic-windup (w) (max .20f0 (- (* (eighth (magic-active-rank-data w)) (if (and (skill-tree-p w) (eq (mastery-discipline w) :storm)) (- 1.0 (* .04 (mastery-rank w :storm))) 1.0)) (+ (gear-bonus w :windup) (* .025f0 (progression-attribute w :focus))))))
(defun magic-recovery (w) (max .28f0 (- (ninth (magic-active-rank-data w)) (+ (gear-bonus w :recovery) (* .035f0 (progression-attribute w :focus)) (journey-calling-bonus w :recovery)))))
(defun magic-combat-regen (w) (tenth (magic-rank-data w)))
(defun magic-reach (w) (+ (nth 10 (magic-active-rank-data w)) (gear-bonus w :reach) (* .65f0 (progression-attribute w :reach)) (journey-calling-bonus w :reach)))

(defparameter +magic-locked-verbs+
  '((:borrow-field . 1) (:send-field . 1) (:manifest-field . 3) (:launch-field . 2) (:feed-field . 2) (:ink-field . 3) (:turn-field . 2) (:move-field . 2) (:release-field . 1) (:field-state . 1) (:nearest-field . 1) (:lay . 2) (:throw . 2) (:fire . 2) (:water . 2) (:cold . 4) (:charge . 4) (:burst . 2) (:mend . 2) (:bloom . 2)
    (:strike . 3) (:snare . 3) (:ward . 3) (:drench . 3)
    (:kindle . 3) (:mark . 3)
    (:air . 4) (:rime . 4) (:shatter . 4) (:gust . 4) (:leech . 4)
    (:quake . 4) (:surge . 4) (:tidewalk . 4) (:windstep . 4)
    (:conjure-boulder . 5) (:conjure-vortex . 5) (:mirror . 5) (:chain . 5) (:flare . 5) (:monsoon . 5) (:tempest . 5)))
(defparameter +programming-lessons+
  '((1 :seq :if :when :let :and :or :+ :- :* := :> :< :not :min :max)
    (2 :map :each :repeat :count :first :rest :nth :>= :<= :!=)
    (3 :fn :call :cond :defword :leaf :moon :list :cons :append :reverse :range :length
       :last :take :drop :empty? :member? :sum :/ :mod :abs :even? :odd? :zero?)
    (4 :filter :find :any :all :fold :sort-by :while :is :has :sqrt :floor :round)))
(defun programming-lesson-rank (name)
  (loop for row in +programming-lessons+ when (member name (rest row)) return (first row)))
(defun magic-required-rank (word)
  (max (or (cdr (assoc word +magic-locked-verbs+)) 1) (script-field-rank word)
       (or (programming-lesson-rank word) 1)))
(defun magic-rank-allows-p (w name)
  (or (not (magic-balanced-p w))
      (and (or (not (eq name :seal-clause)) (progression-cross-master-p w))
           (>= (progression-school-rank w (progression-word-school name)) (magic-required-rank name)))))

(defun magic-allowance (registry solved world)
  "One predicate for UI, checker, live VM, preview, closures and echoes.
   A stored page or a typed keyword cannot skip a lesson."
  (let ((known (unlocked-names registry solved)))
    (lambda (name)
      (and (or (funcall known name) (and (magic-balanced-p world) (programming-lesson-rank name))) (magic-rank-allows-p world name)
           (or (not (eq name :tempest)) (tempest-available-p world))))))

(defun magic-start (w &optional (rank 1))
  (let* ((w (world-set-flag (world-set-flag (world-set-flag w :earned-glyphcraft t) :glyph-rank rank) :glyph-uses 0))
         (w (if (and *chapter-release* (not (world-flag w :skill-tree-version))) (world-set-flag w :skill-tree-version 1) w))
         (cap (magic-capacity w)))
    (magic-teach-slots (world-hero-update w (lambda (h) (hero-with h :max-ink cap :ink (float cap 1f0)))) rank)))

(defparameter +magic-slot-lessons+
  '((1 1 (:rewrite :nearest-lantern :radiance 1)) (1 3 (:send-field :natural :jet :disc 1 1 1 8))
    (2 2 (:rewrite :nearest-sprout :growth 1)) (2 4 (:borrow-field :repel :disc 0 2 2 2)) (2 5 (:rewrite :self :mending 1))))

(defun magic-teach-slots (w rank)
  (dolist (lesson +magic-slot-lessons+ w)
    (destructuring-bind (needed slot form) lesson
      (when (and (<= (if (and (not (pilgrimage-p w)) (member (third form) '(:growth :mending))) 3 needed) rank) (not (book-slot w slot)))
        (setf w (book-put w slot (if (fboundp 'canonical-player-tokens) (canonical-player-tokens (form-tokens form)) (form-tokens form))))))))

(defun magic-promote (w rank)
  "Only actual completed milestones call this. Never award ranks for spam."
  (if (<= rank (magic-rank w)) w
      (let* ((old (magic-rank w))
             (w (world-set-flag w :glyph-rank rank))
             (cap (magic-capacity w))
             (w (world-hero-update w (lambda (h) (let ((hp (+ (hero-max-hp h) (- rank old))))
                                                  (hero-with h :max-hp hp :hp hp :max-ink cap :ink (float cap 1f0))))))
             (w (magic-teach-slots w rank)))
        (world-note w (message-format "Glyphcraft rank ~D: ~A! Brush capacity ~D." rank (magic-rank-name w) cap)))))

(defun pilgrimage-magic-rank (n)
  (cond ((>= n 22) 5) ((>= n 13) 4) ((>= n 7) 3) ((>= n 3) 2) (t 1)))

(defun campaign-magic-shrines (w)
  "Virtual lessons in the curated campaign. Each is awarded at the matching
   rank, not quietly installed before the opening scene."
  (case (magic-rank w)
    (1 nil)
    (2 '(:lantern-court :stone-garden))
    (3 '(:lantern-court :stone-garden :moon-pool))
    (4 '(:lantern-court :stone-garden :moon-pool :reed-court :blight-heart))
    (5 '(:lantern-court :stone-garden :moon-pool :reed-court :blight-heart :mirage-garden :quote-grove))))

(defun magic-threat-p (g)
  "Nearby actual hostile creatures or an active sealed arena, not remote ones."
  (let* ((w (game-world g)) (r (game-registry g)) (p (player-pos (game-player g))))
    (and (magic-balanced-p w)
         (or (active-arena w)
             (some (lambda (e) (and (not (eq (foe-phase e) :gaping)) (< (xz-distance p (entity-pos e)) 16.0)))
                   (living-foes r w))))))

(defun magic-paid-count (effects)
  (count-if (lambda (fx) (and (eq (first fx) :spend-ink) (plusp (second fx)))) effects))

(defun magic-mend-price (w) (if (< (magic-rank w) 4) 3 4))
(defun magic-special-price (w name)
  (case name (:mend (magic-mend-price w)) (:ward 4) (:mirror 5) (otherwise nil)))

(defun magic-word-doc (w name doc)
  (if (not (magic-balanced-p w)) doc
      (case name
        (:lance (message-format "(LANCE self) Aim a straight bolt. ~D max damage, 1 ink. Shield and scenery can block it." (magic-shot-cap w)))
        (:burst (message-format "(BURST self) A short ring. Up to ~D damage per foe, 2 ink, shields block." (if (= (magic-rank w) 2) 1 2)))
        (:strike (message-format "(STRIKE foe) Guaranteed piercing hit. 5 ink per foe, up to ~D damage." (magic-damage-cap w)))
        (:mend (message-format "(MEND self) Restores up to ~D hearts. ~D ink." (magic-heal-cap w) (magic-mend-price w)))
        (:ward "(WARD self) Absorbs one hit for a short window. 4 ink.")
        (:mirror "(MIRROR self) Reflects one hit during a brief window. 5 ink.")
        (otherwise doc))))

(defun magic-cc-limit (w) (nth (1- (magic-rank w)) '(.45 .70 1.0 1.35 1.7)))

(defun magic-cap-damage-effect (w fx word)
  (destructuring-bind (id amount x z &rest props) (rest fx)
    (let* ((cap (if (eq word :burst) (if (= (magic-rank w) 2) 1 2)
                    (magic-damage-cap w)))
           (foe (world-entity w id))
           (limit (if (and foe (entity-prop foe :poise)) .45 (magic-cc-limit w)))
           (props (copy-list props)))
      (when (getf props :stun) (setf (getf props :stun) (min limit (getf props :stun))))
      (when (getf props :knock) (setf (getf props :knock) (min (getf props :knock) (+ 1.5 (* .7 (magic-rank w))))))
      (list* :damage id (min cap amount) x z props))))

(defun magic-balanced-effects (ctx word prior effects)
  "Cap effects AFTER all gear/mastery modifiers and enforce an atomic paid-word
   budget before emitting any effects. This prevents recursion, MAP, saved
   pages and multi-target source forms from bypassing starting rank limits."
  (let ((w (spell-ctx-world ctx)))
    (if (or (not (magic-balanced-p w)) (zerop (magic-paid-count effects))) effects
        (let* ((rank (progression-current-rank w))
               (cost-override (magic-special-price w word))
               (effects
                 (loop for fx in effects collect
                   (case (first fx)
                     (:spend-ink (if cost-override (list :spend-ink (mastery-ink-cost ctx cost-override)) fx))
                     (:damage (magic-cap-damage-effect w fx word))
                     (:spawn (if (eq (second fx) :moon-shot)
                                 (destructuring-bind (kind x z props) (rest fx)
                                   (let ((props (copy-list props)))
                                     (setf (getf props :dmg) (min (getf props :dmg 3) (magic-shot-cap w))
                                           (getf props :range) (magic-reach w))
                                     (list :spawn kind x z props)))
                                 fx))
                     (:gain (if (eq (second fx) :hp) (list :gain :hp (min (third fx) (magic-heal-cap w))) fx))
                     (:ward (list :ward (min (second fx) (+ (if (= rank 5) 2.6 1.65) (if (and (skill-tree-p w) (eq (spell-ctx-discipline ctx) :ward)) (* .2 (mastery-context-rank ctx)) 0.0)))))
                     (:mirror (list :mirror (min (second fx) (+ 2.5 (if (and (skill-tree-p w) (eq (spell-ctx-discipline ctx) :ward)) (* .2 (mastery-context-rank ctx)) 0.0)))))
                     (:ignite (list :ignite (second fx) (min (third fx) (if (< rank 4) 2.8 4.0))))
                     (:mark (list :mark (second fx) (min (third fx) (if (< rank 4) 3.5 5.0))))
                     (:patch (let* ((props (copy-list (third fx))) (frozen (getf props :frozen-until)))
                               (when (and frozen (> frozen (world-clock w)))
                                 (setf (getf props :frozen-until) (min frozen (+ (world-clock w) (magic-cc-limit w)))))
                               (list :patch (second fx) props)))
                     (otherwise fx))))
               (cost (loop for fx in effects when (eq (first fx) :spend-ink) sum (second fx))))
          (let ((uses (+ (max (world-flag w :glyph-uses 0) (magic-paid-count prior)) (magic-paid-count effects))))
          (when (> uses (magic-budget w))
            (glyph-fail :budget "Your rank supports ~D paid glyph~:P per cast. Split the sentence." (magic-budget w)))
          (when (and (not (creative-infinite-ink-p w)) (< (+ (hero-ink (world-hero w)) .00001) cost))
            (glyph-fail :ink "~A needs ~,1F ink; only ~,1F remains." word cost (hero-ink (world-hero w))))
          (append effects (list (list :flag :glyph-uses uses) (list :flag :glyph-spent-at (world-clock w)))))))))

(defun magic-cooldown-world (w)
  (if (magic-balanced-p w)
      (world-set-flag w :glyph-ready-at (+ (world-clock w) (magic-recovery w))) w))
(defun magic-ready-p (w) (or (creative-world-p w) (>= (world-clock w) (world-flag w :glyph-ready-at -1.0))))


(defvar *ink-regen*)
(defun magic-regen-rate (w combat)
  (if (magic-balanced-p w)
      (if combat
          (if (< (- (world-clock w) (world-flag w :glyph-spent-at -100.0)) 1.5)
              0.0 (+ (magic-combat-regen w) (min .08 (gear-bonus w :regen)) (* .008f0 (progression-attribute w :flow))))
          (+ .40 (min .18 (gear-bonus w :regen)) (* .025f0 (progression-attribute w :flow)) (journey-calling-bonus w :regen)))
      (+ *ink-regen* (gear-bonus w :regen))))


(defun magic-journal-rows (w)
  (when (magic-balanced-p w)
    (let ((r (magic-rank w)))
      (append (list (list "Covenant Scribes" "Licensed school: READ, DRAFT, COMMIT and REWRITE existing lawful properties. Humans distrust even lawful magic until they trust its caster." t)
                    (list "Margin Weavers" "Outlawed school: BORROW-FIELD, MANIFEST-FIELD and SEND-FIELD construct independent fields. Natural and pure ink are both forbidden; pure ink brings greater suspicion if witnessed." t)
                    (list (message-format "Glyphcraft R~D / 5" r)
                         (message-format "~A: ~D ink; ~D paid glyph~:P per cast. Choose energy source, shape, mode, size, power and lifetime. READ/REWRITE still manipulate existing matter. Hits interrupt casting."
                                 (magic-rank-name w) (magic-capacity w) (magic-budget w)) t))
              (loop for row in +magic-ranks+
                    collect (list (message-format "Rank ~D: ~A" (first row) (second row))
                                  (case (first row)
                                    (1 "NOVICE: SEND-FIELD and BORROW-FIELD use small natural forces. Read lantern RADIANCE. Four ink.")
                                    (2 "APPRENTICE: LAUNCH, TURN, MOVE, FEED fields; elemental reactions. GROWTH and MENDING remain available. Five ink.")
                                    (3 "SCRIBE: RING and BEAM geometry; MANIFEST-FIELD and INK-FIELD, stronger but costly. Six ink.")
                                    (4 "MOONWRIGHT: combine elements and controlled force, edit local atmosphere and momentum. Seven ink.")
                                    (5 "COVENANT: strongest pure-ink constructs and full geometry. Eight ink; environmental manipulation remains cheaper."))
                                  (<= (first row) r)))))))
