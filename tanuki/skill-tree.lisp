;;;; skill-tree.lisp — persistent, independent school investments.
;;;; Points are derived from rank and practice, never minted by opening a menu.
(in-package :tanuki)

(defparameter +skill-branches+
  '((:storm
     ("Spark Clause" "+1 bounded damage; 4% shorter combat cast.")
     ("Thunder Script" "+2 damage, bounded; 8% shorter combat cast.")
     ("Storm Seal" "+3 damage, bounded; 12% shorter combat cast."))
    (:ward
     ("Sheltering Ink" "Stronger paid healing and longer ward contact.")
     ("Guardian Clause" "Ward duration cap rises by 0.4 seconds.")
     ("Unbroken Seal" "Ward duration cap rises by 0.6 seconds, +3 paid healing before cap."))
    (:moon
     ("Fine Nib" "Paid glyphs consume 15% less ink.")
     ("Silver Stroke" "Paid glyphs consume 22% less ink.")
     ("Moon Reservoir" "Paid glyphs consume 30% less ink."))
    (:architect
     ("Warp Anchor" "A newly woven field lasts 10% longer.")
     ("Steady Heddle" "A newly woven field lasts 20% longer.")
     ("Enduring Canvas" "A newly woven field lasts 30% longer."))
    (:kinetic
     ("First Shuttle" "Moving fields gain 7% speed within the source limit.")
     ("Flying Weft" "Moving fields gain 13% speed within the source limit.")
     ("Swift Lattice" "Moving fields gain 20% speed within the source limit."))
    (:thread
     ("Spare Thread" "Field spells consume 10% less ink.")
     ("Ink Recycler" "Field spells consume 15% less ink.")
     ("Alchemist's Skein" "Field spells consume 20% less ink."))))

(defun skill-tree-p (w) (and *chapter-release* w))
(defun skill-branches (school) (rest (school-branches school)))
(defun skill-node (branch tier) (nth tier (assoc branch +skill-branches+)))
(defun skill-node-name (branch tier) (first (skill-node branch tier)))
(defun skill-node-description (branch tier) (second (skill-node branch tier)))
(defun skill-tree-sandbox-p (w) (or (not (magic-balanced-p w)) (world-flag w :creative)))
(defun skill-tier (w branch)
  (if (assoc branch +skill-branches+)
      (min 3 (max 0 (world-flag w (list :skill-tier branch) 0)))
      0))
(defun skill-tree-earned (w school)
  "One point per advancement from glyph rank 3; extra points at 4 and 10
matching paid practices per branch. Creative/isolated games can test all nodes."
  (if (skill-tree-sandbox-p w) 9
      (+ (max 0 (- (progression-school-rank w school) 2))
         (loop for branch in (skill-branches school)
               sum (count-if (lambda (threshold) (>= (mastery-xp w branch) threshold)) '(4 10))))))
(defun skill-tree-spent (w school)
  (loop for branch in (skill-branches school) sum (skill-tier w branch)))
(defun skill-tree-points (w school)
  (max 0 (- (skill-tree-earned w school) (skill-tree-spent w school))))
(defun skill-node-state (w branch tier)
  (cond ((or (not (integerp tier)) (not (<= 1 tier 3)) (not (skill-node branch tier))) :invalid)
        ((>= (skill-tier w branch) tier) :learned)
        ((/= (1+ (skill-tier w branch)) tier) :prerequisite)
        ((and (not (skill-tree-sandbox-p w)) (< (progression-school-rank w (discipline-school branch)) (+ tier 2))) :rank-locked)
        ((and (not (skill-tree-sandbox-p w)) (< (mastery-xp w branch) (nth (1- tier) +discipline-thresholds+))) :practice-locked)
        ((zerop (skill-tree-points w (discipline-school branch))) :points-locked)
        (t :available)))
(defun skill-unlock (w branch tier)
  "Atomic pure purchase. A failed purchase preserves W; no respec or double purchase."
  (if (eq (skill-node-state w branch tier) :available)
      (values (world-set-flag (mastery-select w branch) (list :skill-tier branch) tier) t)
      (values w nil)))
(defun skill-restore-old-tree (w)
  "An old chapter save retains the mastery already earned, rather than
losing it on update. New chapters explicitly record tree-version 1."
  (if (or (not (skill-tree-p w)) (world-flag w :skill-tree-version))
      w
      (let ((next (world-set-flag w :skill-tree-version 1)))
        (when (magic-balanced-p w)
          (dolist (school '(:covenant :margin))
            (dolist (branch (skill-branches school))
              (when (or (plusp (mastery-xp w branch)) (eq branch (school-specialization w school)))
                (setf next (world-set-flag next (list :skill-tier branch)
                              (min (max 0 (- (magic-rank w) 2))
                                   (count-if (lambda (n) (<= n (mastery-xp w branch))) +discipline-thresholds+))))))))
        next)))
