;;;; Generate a source-coach oracle using a custom ADD-LESSON installer.
(require :asdf)
(pushnew (uiop:ensure-directory-pathname (first (uiop:command-line-arguments))) asdf:*central-registry* :test #'equal)
(handler-bind ((style-warning #'muffle-warning)) (asdf:load-system :tanuki))
(in-package :tanuki)
(let* ((registry (funcall
                   (add-lesson :id :test/custom :title "Custom course" :blurb "Pure source callback fixture"
                               :steps (list
                                       (make-lesson-step :id :near :text "Approach the marker." :modes '(:explore)
                                                         :point (fixed-point 2f0 3f0)
                                                         :done (lambda (g mark) (declare (ignore mark)) (< (grove-distance g 2f0 3f0) .75f0)))
                                       (make-lesson-step :id :draw :text "Open the page." :modes '(:draw)
                                                         :done (lambda (g mark) (declare (ignore g mark)) t))))
                   (empty-registry)))
       (g (enter-step (make-game :registry registry :coach (make-coach) :time 0f0) 0 0))
       (rows '((.20 :explore 2.0 3.0) (.40 :explore 0.0 0.0)
               (.65 :draw 2.0 3.0) (.75 :explore 0.0 0.0) (.90 :explore 2.0 3.0)
               (1.20 :draw 2.0 3.0) (1.60 :explore 2.0 3.0) (1.70 :draw 2.0 3.0))))
  (with-open-file (out (second (uiop:command-line-arguments)) :direction :output :if-exists :supersede)
    (format out "/* Executed source ADD-LESSON, ENTER-STEP and COACH-TICK. */~%static const LessonOracle r39_lesson_oracle[]={~%")
    (dolist (r rows)
      (destructuring-bind (time mode x z) r
        (setf g (coach-tick (game-with g :time time :mode mode :player (player-with (game-player g) :pos (v3 x 0 z)))))
        (format out "{~,3Ff,~D,~,2Ff,~,2Ff,~D,~D},~%" time (if (eq mode :draw) 1 0) x z (coach-step (game-coach g)) (if (eq (game-mode g) :menu) 1 0))))
    (format out "};~%")))
(uiop:quit)
