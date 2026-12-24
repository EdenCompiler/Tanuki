;;;; Extract actual authored beast timings and contact geometry.
(require :asdf)
(pushnew (uiop:ensure-directory-pathname (first (uiop:command-line-arguments))) asdf:*central-registry* :test #'equal)
(handler-bind ((style-warning #'muffle-warning)) (asdf:load-system :tanuki))
(in-package :tanuki)
(defun species-c (kind)
  (case kind (:hollow-astronomer "ASTRONOMER") (otherwise (substitute #\_ #\- (symbol-name kind)))))
(defun attack-c (kind) (format nil "ATTACK_~A" (symbol-name kind)))
(let* ((*world-generation-cell-step* 10f0) (*terrain-sampling-step* 10f0)
       (g (living-world-start (new-game :cells 360 :intro nil) :normal)) (registry (game-registry g)))
  (with-open-file (out (second (uiop:command-line-arguments)) :direction :output :if-exists :supersede)
    (format out "/* Original R39 beast-timing, attack-radius and attack-range results. */~%static const SourceBeastAttack source_beast_attacks[]={~%")
    (dolist (spec +beast-specs+)
      (loop for attacks in (beast-patterns spec) for stage from 1 do
        (dolist (a attacks)
          (destructuring-bind (w s recover) (beast-timing spec stage a)
            (format out "{~A,~D,~A,~,7Ff,~,7Ff,~,7Ff,~,7Ff,~,7Ff},~%"
                    (species-c (first spec)) (1- stage) (attack-c a) w s recover
                    (beast-attack-radius spec stage a) (beast-attack-range spec stage a))))))
    (format out "};~%"))
  (with-open-file (out (third (uiop:command-line-arguments)) :direction :output :if-exists :supersede)
    (format out "/* Executed original beast-impact contact effects (excluding moving charge). */~%static const ImpactCase impact_cases[]={~%")
    (dolist (spec +beast-specs+)
      (loop for attacks in (beast-patterns spec) for stage from 1 do
        (dolist (a attacks)
          (when (member a '(:slash :slam :curse :edict :annulus))
            (loop for x in '(0f0 1f0 2.8f0 3.25f0 5f0 6.5f0 7f0) do
              (loop for z in '(-2f0 0f0 2f0 4f0 6f0) do
                (let* ((def (registry-foe registry (first spec)))
                       (w (world-add (make-world) (first spec) (v3 0 0 0) :attack a :beast-stage stage
                                     :beast-radius (beast-attack-radius spec stage a) :aim-x 0f0 :aim-z 1f0
                                     :yaw 0f0 :tele-x 0f0 :tele-z 0f0))
                       (e (world-entity w 1))
                       (fx (beast-impact registry def spec w e (v3 x 0 z) 10f0))
                       (hit (find :hit fx :key #'first))
                       (expected (and hit (<= (xz-distance (v3 x 0 z) (v3 (second hit) 0 (third hit))) (+ (fourth hit) .5f0)))))
                  (format out "{~A,~D,~A,~,6Ff,~,6Ff,~D,~D},~%"
                          (species-c (first spec)) (1- stage) (attack-c a) x z (if expected 1 0) (if expected (fifth hit) 0)))))))))
    (format out "};~%")))
(uiop:quit 0)
