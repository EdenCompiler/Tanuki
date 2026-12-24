;;;; Original narrative pages from both source pilgrim routes. C adaptation of
;;;; the explicit old-language examples is separately tested, not hidden.
(require :asdf)
(pushnew (uiop:ensure-directory-pathname (first (uiop:command-line-arguments))) asdf:*central-registry* :test #'equal)
(handler-bind ((style-warning #'muffle-warning)) (asdf:load-system :tanuki))
(in-package :tanuki)
(with-open-file (out (second (uiop:command-line-arguments)) :direction :output :if-exists :supersede)
  (format out "/* Source witness stone narrative pages, excluding rank-up extras. */~%static const DialogueCase narrative_cases[]={~%")
  (dolist (race '(:tanuki :serpent))
    (loop for s in (pilgrimage-stages-for race) for stage from 0 do
      (loop for line in (pilgrim-lines s) for page from 0 do
        (format out "{~D,~D,~D,~S},~%" (if (eq race :tanuki) 0 1) stage page line))))
  (format out "};~%"))
(uiop:quit 0)
