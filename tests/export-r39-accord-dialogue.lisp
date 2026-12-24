;;;; Original DEMO-TALK is evaluated against every source progression flag,
;;;; including early/late visits to keepers, missing lore and repeat shops.
(require :asdf)
(pushnew (uiop:ensure-directory-pathname (first (uiop:command-line-arguments))) asdf:*central-registry* :test #'equal)
(handler-bind ((style-warning #'muffle-warning)) (asdf:load-system :tanuki))
(in-package :tanuki)
(let* ((*world-generation-cell-step* 10f0) (*terrain-sampling-step* 10f0)
       (g (demo-start (new-game :cells 360 :intro nil)))
       (r (game-registry g)) (original (game-world g))
       (path (second (uiop:command-line-arguments))))
  (with-open-file (out path :direction :output :if-exists :supersede)
    (format out "/* Executed R39 DEMO-TALK, APPLY-EFFECTS and DEMO-TICK. */~%static const AccordCase accord_cases[]={~%")
    (loop for stage from 0 to 7 do
      (loop for shrine from 0 to 1 do
        (loop for tale from 0 to 1 do
          (loop for nid in '(:bunbuku :petalbrook-keeper :sunreed-keeper) for npc from 0 do
            (let* ((w original) (solved (if (= shrine 1) '(:lantern-court) nil)))
              (dolist (entry (list (cons :demo-met (>= stage 1)) (cons :demo-lantern (>= stage 2))
                                   (cons :demo-petal (>= stage 4)) (cons :demo-sun (>= stage 5))
                                   (cons '(:cleared :demo-loose-bracket) (>= stage 6)) (cons :demo-complete (>= stage 7))))
                (setf w (world-set-flag w (car entry) (cdr entry))))
              (setf w (world-with w :found (if (= tale 1) '(:petalbrook-tale) nil))
                    w (world-hero-update w (lambda (h) (hero-with h :mon 40 :praise 10 :hp 1 :ink 0f0 :rice 0 :pots 0)))
                    w (world-set-flag (world-set-flag w '(:reputation :petalbrook) 91) '(:reputation :sunreed) 95)
                    w (school-suspicion-set (school-suspicion-set w :petalbrook 50) :sunreed 50))
              (multiple-value-bind (handled lines effects shop) (demo-talk w solved nid)
                (let* ((next (apply-effects r w effects)) (h (world-hero next)))
                  (format out "{~D,~D,~D,~D,~D,~D,~D,{" stage shrine tale npc (if handled 1 0) (if shop 1 0) (length lines))
                  (dolist (line lines) (format out "{~S,~S}," (first line) (second line)))
                  (unless lines (format out "{0,0}"))
                  (format out "},~D,~D,~D,~D,~D,~D,~D,~D,~D,~D,~D,~D,~D},~%"
                    (hero-mon h) (hero-praise h) (hero-rice h) (hero-pots h)
                    (if (= (hero-hp h) (hero-max-hp h)) 1 0) (if (= (hero-ink h) (hero-max-ink h)) 1 0)
                    (village-reputation next :petalbrook) (village-reputation next :sunreed)
                    (weaving-suspicion next :petalbrook) (weaving-suspicion next :sunreed)
                    (if (world-flag next :demo-petal) 1 0) (if (world-flag next :demo-sun) 1 0)
                    (if (world-flag next :demo-complete) 1 0)))))))))
    (format out "};~%")))
(uiop:quit 0)
