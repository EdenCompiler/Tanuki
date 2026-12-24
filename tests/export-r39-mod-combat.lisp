;;;; Extract the custom Gale Fold move from the original bundled paper-crane mod.
(require :asdf)
(pushnew (uiop:ensure-directory-pathname (first (uiop:command-line-arguments))) asdf:*central-registry* :test #'equal)
(handler-bind ((style-warning #'muffle-warning)) (asdf:load-system :tanuki))
(in-package :tanuki)
(defun find-move-form (x)
  (when (consp x)
    (if (and (eq (first x) 'make-duel-move) (eq (getf (rest x) :name) :gale-fold)) x
        (or (find-move-form (car x)) (find-move-form (cdr x))))))
(let* ((root (uiop:ensure-directory-pathname (first (uiop:command-line-arguments))))
       (move-form (with-open-file (in (merge-pathnames "mods/paper-crane/mod.lisp" root))
                    (loop for form = (read in nil nil) while form thereis (find-move-form form))))
       (move (eval move-form))
       (def (make-foe :kind :rival-tsuru :hp 17 :speed 4.0 :radius .7 :keep 5.0 :damage 1 :lunge 14.0)))
  (with-open-file (out (second (uiop:command-line-arguments)) :direction :output :if-exists :supersede)
    (format out "/* Actual bundled Gale Fold registration and source duelist callbacks. */~%static const float source_move[]={~{~,8Ff,~}};~%static const SourceCombatFrame source_frames[]={~%"
            (list (duel-move-near move) (duel-move-far move) (duel-move-windup move) (duel-move-strike move) (duel-move-recover move) (duel-move-track move)))
    (loop for (phase age) in '((:windup .2) (:windup .6) (:windup .91) (:strike .3) (:strike .51) (:recover 1.01)) do
      (let* ((e (entity-with-props (make-entity :id 7 :kind :rival-tsuru :pos (v3 0.0 0.0 0.0))
                     (list :phase phase :phase-at 1.0 :move :gale-fold :tele-x 2.0 :tele-z 3.0 :t-recover 1.0)))
             (s (make-duel-sense :def def :moves (list move) :hue :moon :pp (v3 4.0 0.0 5.0) :time (+ 1.0 age) :dt .01))
             (fx (duelist-step s e))
             (change (find :phase fx :key #'first))
             (patch (find :patch fx :key #'first))
             (hit (find :hit fx :key #'first))
             (p (if change (third change) phase))
             (mark-x (if patch (getf (third patch) :tele-x 2.0) 2.0))
             (mark-z (if patch (getf (third patch) :tele-z 3.0) 3.0)))
        (format out "{~D,~,8Ff,~D,~,8Ff,~,8Ff,~D},~%"
                (position phase '(:none :emerge :chase :windup :strike :recover :stunned)) age
                (position p '(:none :emerge :chase :windup :strike :recover :stunned)) mark-x mark-z (if hit 1 0))))
    (format out "};~%")))
