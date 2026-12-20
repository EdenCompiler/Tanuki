;;;; Helpers are local to this mod, so another mod may define the same helper name.
(defun garden-light-effects (ctx target)
  (let ((lanterns (resolve-targets ctx "GARDEN-GLOW" :lantern target)))
    (mapcar (lambda (e) (tanuki-api/world:effect-set e :lit t)) lanterns)))

(defun garden-light-installer ()
  (tanuki-api/spells:define-spell garden-glow (ctx target)
    "(GARDEN-GLOW lantern) lights a nearby lantern. Costs one ink."
    (apply #'tanuki-api/spells:paid-reply ctx "GARDEN-GLOW" 1 target
           (garden-light-effects ctx target))))
