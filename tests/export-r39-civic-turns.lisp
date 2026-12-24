;;;; sbcl --script tests/export-r39-civic-turns.lisp /path/to/Tanuki-main/ tests/fixtures/r39_civic_turns.h
(require :asdf)
(pushnew (uiop:ensure-directory-pathname (first (uiop:command-line-arguments))) asdf:*central-registry* :test #'equal)
(handler-bind ((style-warning #'muffle-warning)) (asdf:load-system :tanuki))
(in-package :tanuki)
(defun export-civic-row (w out)
  (format out "{~% {~%")
  (dolist (p +civic-profiles+)
    (let* ((id (first p)) (s (civic-state w id)))
      (format out "{~{~D~^,~}},~%"
              (append (loop for k in '(:population :food :tools :wood :stone :hunger :produced :consumed :received :sent :births :settlers :refugees :refugee-stock :immigrants :lost)
                            collect (getf s k 0))
                      (list (civic-home-count w id) (civic-building-count w id :civic-farm)
                            (civic-role-count w id :shop) (civic-building-count w id :frontier-stall))))))
  (format out "}, {")
  (dolist (r +civic-routes+)
    (let ((q (find-if (lambda (cargo) (equal (subseq r 0 3) (subseq cargo 0 3))) (world-flag w :civic-cargo))))
      (format out "~D," (if q (fourth q) 0))))
  (format out "}},~%"))
(let* ((*world-generation-cell-step* 10f0) (*terrain-sampling-step* 10f0)
       (base (new-game :cells 360 :intro nil))
       (path (or (second (uiop:command-line-arguments)) "tests/fixtures/r39_civic_turns.h"))
       ;; Freeze unrelated later phases, not civic-tick, cargo, production or civic-growth-step.
       ;; This isolates the source civic ledger before military/artifact/roads/history/life updates.
       (phases '(history-tick civic-road-work-step life-economy-step border-war-step
                 artifact-economy-step military-economy-step city-growth-step))
       (saved (mapcar #'fdefinition phases)))
  (unwind-protect
       (progn
         (dolist (phase phases) (setf (fdefinition phase) #'identity))
         (with-open-file (out path :direction :output :if-exists :supersede)
           (format out "/* Executed R39 civic-tick; later non-civic phases held constant. */~%static const CivicScenario scenarios[]={~%")
           (loop for seed in '(0 12345678 87543210 99999999 31415926)
                 for start in '(0 480 720 240 0)
                 do (let* ((g (living-world-start (seeded-world-game base seed) :normal))
                           (w (game-world g)))
                      ;; The summer fixture also holds the Forge March in
                      ;; skirmish, blocking the Ironvale->Goldgrain tool route.
                      (when (= seed 99999999)
                        (let ((b (copy-list (border-state w :forge-march))))
                          (setf (getf b :phase) :skirmish
                                w (border-write w :forge-march b))))
                      (when (= seed 31415926)
                        (setf w (world-set-flag w (list :civic-ruined :whitepine) t)
                              w (civic-update w :whitepine (lambda (s) (setf (getf s :food) 0 (getf s :tools) 0) s))))
                      (format out "{~D,~D,{~%" seed start)
                      (dotimes (turn 8)
                        (setf w (civic-tick (world-with w :clock (float (+ start (* (1+ turn) 20)) 1f0))))
                        (export-civic-row w out))
                      (format out "}},~%")))
           (format out "};~%")))
    (loop for phase in phases for fn in saved do (setf (fdefinition phase) fn))))
(uiop:quit 0)
