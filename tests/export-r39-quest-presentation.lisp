;;;; Source-authored quest order, labels, details and targets, without rendering.
(require :asdf)
(pushnew (uiop:ensure-directory-pathname (first (uiop:command-line-arguments))) asdf:*central-registry* :test #'equal)
(handler-bind ((style-warning #'muffle-warning)) (asdf:load-system :tanuki))
(in-package :tanuki)
(defun cstr (s out)
  (write-char #\" out)
  (loop for c across s do
    (case c (#\" (write-string "\\\"" out)) (#\\ (write-string "\\\\" out))
      (#\Newline (write-string "\\n" out)) (otherwise (write-char c out))))
  (write-char #\" out))
(let* ((*world-generation-cell-step* 10f0) (*terrain-sampling-step* 10f0)
       (g (new-game :cells 360 :intro nil)) (w (game-world g)))
  (with-open-file (out (second (uiop:command-line-arguments)) :direction :output :if-exists :supersede)
    (format out "/* Generated directly from R39 pilgrimage-quest-list, demo quests and witness quests. */~%static const QuestPresentation source_campaign_quests[]={~%")
    (loop for race in '(:tanuki :serpent :accord :witness) for route from 0 do
      (let* ((world (world-set-flag w :hero-race race))
             (entries (case race (:accord (mapcar (lambda (q) (cons q nil)) +demo-quests+))
                       (:witness (mapcar (lambda (q) (cons q nil)) +witness-quests+))
                       (otherwise (pilgrimage-quest-list (game-with g :world world))))))
        (loop for (q . done) in entries for stage from 0
              for target = (quest-target q world) do
          (format out "{~D,~D," route stage)
          (cstr (quest-title q) out) (write-char #\, out) (cstr (quest-text q) out)
          (format out ",~:[false~;true~],~,4Ff,~,4Ff},~%" (and target t) (if target (first target) 0.0) (if target (second target) 0.0)))))
    (format out "};~%")))
(uiop:quit 0)
