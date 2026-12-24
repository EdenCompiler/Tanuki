;;;; Actual source civic area damage across three preallocated fictional guards.
(require :asdf)
(pushnew (uiop:ensure-directory-pathname (first (uiop:command-line-arguments))) asdf:*central-registry* :test #'equal)
(handler-bind ((style-warning #'muffle-warning)) (asdf:load-system :tanuki))
(in-package :tanuki)
(let* ((*world-generation-cell-step* 10f0) (*terrain-sampling-step* 10f0)
       (w (game-world (living-world-start (new-game :cells 360 :intro nil) :normal)))
       (id :petalbrook) (soldiers (remove-if-not (lambda (e) (eq id (entity-prop e :village))) (world-of-kind w :civic-soldier))))
  (setf w (military-write w id (list :troops 3 :weapons 6 :armor 0 :casualties 0 :recruits 0 :desertions 0)))
  (loop for e in soldiers for role = (entity-prop e :soldier-index) when (< role 3) do
    (setf w (world-put w (entity-with e :pos (v3 (+ 1000 (* .25f0 role)) 0f0 1000f0)))))
  (setf w (civic-area-damage w (v3 1000f0 0f0 1000f0) 2f0 8f0))
  (with-open-file (out (second (uiop:command-line-arguments)) :direction :output :if-exists :supersede)
    (format out "/* Executed source area damage on a preallocated guard squad. */~%static const int source_guard_damage[]={")
    (loop for e in soldiers for role = (entity-prop e :soldier-index) when (< role 3) do
      (format out "~D," (- 8 (entity-prop (world-entity w (entity-id e)) :mil-hp 8))))
    (let ((s (military-state w id)))
      (format out "~D,~D,~D};~%" (getf s :troops) (getf s :casualties) (getf s :weapons)))))
(uiop:quit 0)
