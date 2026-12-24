;;;; Full final layout after 360 world-growth turns, independent of native C.
(require :asdf)
(pushnew (uiop:ensure-directory-pathname (first (uiop:command-line-arguments))) asdf:*central-registry* :test #'equal)
(handler-bind ((style-warning #'muffle-warning)) (asdf:load-system :tanuki))
(in-package :tanuki)
(let* ((*world-generation-cell-step* 10f0) (*terrain-sampling-step* 10f0)
       (g (living-world-start (new-game :cells 360 :intro nil) :normal))
       (*city-terrain* (game-terrain g)) (w (game-world g)))
  (dotimes (turn 360) (setf w (civic-tick (world-with w :clock (* (float (1+ turn) 1f0) 20f0)))))
  (with-open-file (out (second (uiop:command-line-arguments)) :direction :output :if-exists :supersede)
    (format out "/* R39 full city layout after 360 source civic ticks. */~%static const ReplayLot layout_lots[]={~%")
    (loop for v in +frontier-villages+ for twn from 0 do
      (dolist (e (city-buildings w (first v)))
        (let ((p (entity-pos e)) (a (entity-prop e :city-anchor)) (role (entity-prop e :house-role)))
          (format out "{~D,~D,~A,~D,~,7Ff,~,7Ff,~,7Ff,~,7Ff,~,7Ff},~%"
                  twn (entity-prop e :house-seed) (if (eq role :cottage) "HOME" (symbol-name role))
                  (1+ (position (entity-prop e :city-district) +city-districts+ :key #'first))
                  (v3-x p) (v3-z p) (entity-prop e :yaw) (first a) (second a)))))
    (format out "};~%static const ReplayRoad layout_roads[]={~%")
    (loop for v in +frontier-villages+ for twn from 0 do
      (dolist (r (civic-road-plan w))
        (destructuring-bind (key stage ax az bx bz half kind) r
          (declare (ignore kind))
          (when (eq (second key) (first v))
            (format out "{~D,~D,~,7Ff,~,7Ff,~,7Ff,~,7Ff,~,7Ff},~%" twn stage ax az bx bz half)))))
    (format out "};~%")))
(uiop:quit 0)
