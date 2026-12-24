;;;; R39 source skill-tree state, capacity, and VM effect oracle.
(require :asdf)
(pushnew (uiop:ensure-directory-pathname (first (uiop:command-line-arguments))) asdf:*central-registry* :test #'equal)
(handler-bind ((style-warning #'muffle-warning)) (asdf:load-system :tanuki))
(in-package :tanuki)
(defun state-c (s) (position s '(:invalid :learned :prerequisite :rank-locked :practice-locked :points-locked :available)))
(let* ((*world-generation-cell-step* 10f0) (*terrain-sampling-step* 10f0)
       (g (living-world-start (new-game :cells 360 :intro nil) :normal)) (w (game-world g)) (r (game-registry g)))
  (with-open-file (out (second (uiop:command-line-arguments)) :direction :output :if-exists :supersede)
    (format out "/* Real R39 source skill-tree and VM evaluations. */~%static const SkillCase skill_cases[]={~%")
    (loop for rank from 1 to 5 do
      (loop for school in '(:covenant :margin) for si from 0 do
        (loop for xp in '(0 3 4 9 10) do
          (loop for learned from 0 to 3 do
            (let ((q (world-set-flag w :glyph-rank rank)))
              (loop for b in (skill-branches school) for i from 0 do
                (setf q (world-set-flag q (list :discipline-xp b) (if (= i 0) xp (if (= i 1) 4 0)))
                      q (world-set-flag q (list :skill-tier b) (if (= i 0) learned (if (= i 1) (min 1 learned) 0)))))
              (loop for b in (skill-branches school) for bi from 1 do
                (loop for tier from 1 to 3 do
                  (multiple-value-bind (next ok) (skill-unlock q b tier)
                    (format out "{~D,~D,~D,~D,~D,~D,~D,~D,~D,~D,~D},~%"
                            rank si xp learned bi tier (skill-tree-points q school)
                            (state-c (skill-node-state q b tier)) (if ok 1 0)
                            (skill-tier next b) (skill-tree-points next school))))))))))
    (format out "};~%static const PromoteCase promote_cases[]={~%")
    (loop for rank from 2 to 5 do
      (loop for reward in '(nil t) do
        (loop for bought from 0 to 3 do
          (let* ((q (world-set-flag (world-set-flag w :elemental-master-reward reward) '(:bought :inkwell) bought))
                 (p (magic-promote q rank)) (h (world-hero p)))
            (format out "{~D,~D,~D,~D,~D},~%" rank (if reward 1 0) bought (hero-max-ink h) (hero-max-hp h))))))
    (format out "};~%static const CastCase cast_cases[]={~%")
    (loop for rank from 1 to 5 do
      (loop for discipline in '(:unbound :storm :ward :moon) for branch from 0 do
        (loop for tier from 0 to (max 0 (- rank 2)) do
          (let* ((q (world-set-flag w :glyph-rank rank))
                 (q (mastery-select q discipline))
                 (q (if (eq discipline :unbound) q (world-set-flag q (list :skill-tier discipline) tier)))
                 (q (world-hero-update q (lambda (h) (hero-with h :hp 1 :max-hp (+ rank 7) :ink 20f0 :max-ink 20))))
                 (ctx (make-spell-ctx :world q :registry r :discipline (mastery-discipline q) :caster-pos (player-pos (game-player g)))))
            (loop for form in '((:rewrite :self :impulse 1) (:rewrite :self :mending 1) (:rewrite :self :protection 1) (:rewrite :self :reflection 1) (:rewrite :self :vigor 2))
                  for k from 0 do
              (let* ((vm (run-spell (make-spell-vm form) (lambda (v) (declare (ignore v)) ctx)))
                     (fx (vm-effects vm)) (ok (eq (vm-status vm) :done))
                     (cost (if ok (loop for f in fx when (eq (first f) :spend-ink) sum (second f)) 0))
                     (heal (if ok (loop for f in fx when (and (eq (first f) :gain) (eq (second f) :hp)) sum (third f)) 0))
                     (ward (if ok (loop for f in fx when (member (first f) '(:ward :mirror)) sum (second f)) 0))
                     (shot (if ok (loop for f in fx when (and (eq (first f) :spawn) (eq (second f) :moon-shot)) sum (getf (fifth f) :dmg)) 0)))
                (format out "{~D,~D,~D,~D,~D,~,7Ff,~,7Ff,~,7Ff,~,7Ff,~,7Ff},~%" rank branch tier k (if ok 1 0) cost heal ward shot (magic-windup q))))))))
    (format out "};~%")))
(uiop:quit 0)
