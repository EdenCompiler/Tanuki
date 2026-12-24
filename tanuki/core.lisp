;;;; core.lisp — the base game's verbs, nouns and effects. This is an ordinary mod: read it as
;;;; the worked example for ../mods/lantern-moth/mod.lisp.
;;;;
;;;; A word's function receives the spell context and the evaluated arguments and returns
;;;; (values result effects). It never changes anything itself.

(in-package :tanuki)

;;; --- Helpers shared by words ------------------------------------------------------------------------------------

(defun reach-text (ctx) (round (spell-ctx-range ctx)))

(defun combat-reach (ctx)
  (if (magic-balanced-p (spell-ctx-world ctx)) (min (spell-ctx-range ctx) (magic-reach (spell-ctx-world ctx))) (spell-ctx-range ctx)))
(defun target-reach (ctx e)
  (if (registry-foe (spell-ctx-registry ctx) (entity-kind e)) (combat-reach ctx) (spell-ctx-range ctx)))
(defun resolve-targets (ctx word-name kind value)
  "The entities VALUE refers to, checked to exist, to be of KIND and to be within reach.
KIND is a keyword, a list of keywords, or :FOE (see KIND-MATCHER). Anything wrong becomes a
GLYPH-ERROR (and so an ink blot)."
  (let ((refs (listify value)) (world (spell-ctx-world ctx)) (matches (kind-matcher (spell-ctx-registry ctx) kind)))
    (when (null refs) (glyph-fail :nothing "~A reached for nothing: there is no such thing within reach." word-name))
    (mapcar (lambda (ref)
              (unless (ref-p ref) (glyph-fail :type "~A needs things from the world, not ~A." word-name (value-text ref)))
              (let ((e (world-entity world (ref-id ref))))
                (cond ((null e) (glyph-fail :wrong-kind "~A cannot act on ~A." word-name (value-text ref)))
                      ((not (funcall matches e))
                       (glyph-fail :wrong-kind "~A works on ~As, but ~A is a ~(~A~)."
                                   word-name (kind-label kind) (value-text ref) (entity-kind e)))
                      ((> (xz-distance (entity-pos e) (spell-ctx-caster-pos ctx)) (target-reach ctx e))
                       (glyph-fail :range "That ~A is ~D paces away; your voice carries ~D."
                                   (kind-label kind) (round (xz-distance (entity-pos e) (spell-ctx-caster-pos ctx))) (round (target-reach ctx e))))
                      (t e))))
            refs)))

(defun affect-word (name kind prop doc &key (extra-effects (constantly '())))
  "Build the installer for a verb that sets PROP on every entity of KIND it is aimed at."
  (add-word name 1 doc
            (word-lambda (ctx target)
              (let ((entities (resolve-targets ctx (symbol-name name) kind target)))
                (values target
                        (loop for e in entities
                              unless (entity-prop e prop)
                                collect (list :set-prop (entity-id e) prop t)
                                and append (funcall extra-effects e)))))))

(defun group-nouns (kind plural singular pending-prop what &key (kind-name (kind-label kind)))
  "Two nouns: ALL-<plural> (everything of KIND in reach) and NEAREST-<singular> (the nearest one
whose PENDING-PROP is not yet set). WHAT is the adjective used in messages (\"unlit\")."
  (flet ((kw (fmt name) (intern (string-upcase (format nil fmt name)) :keyword)))
    (list (add-noun (kw "ALL-~A" plural) (format nil "Every ~A within reach." kind-name)
                    (lambda (ctx)
                      (let ((found (world-in-reach (spell-ctx-world ctx) kind (spell-ctx-caster-pos ctx) (spell-ctx-range ctx)
                                                   :registry (spell-ctx-registry ctx))))
                        (unless found (glyph-fail :nothing "No ~A lies within reach (~D paces). Perhaps a leaf could carry the spell closer."
                                                  kind-name (reach-text ctx)))
                        (mapcar #'entity-ref found))))
          (add-noun (kw "NEAREST-~A" singular) (format nil "The nearest ~A ~A within reach." what kind-name)
                    (lambda (ctx)
                      (let ((found (world-in-reach (spell-ctx-world ctx) kind (spell-ctx-caster-pos ctx) (spell-ctx-range ctx)
                                                   :pending pending-prop :registry (spell-ctx-registry ctx))))
                        (unless found (glyph-fail :nothing "No ~A ~A lies within reach (~D paces)." what kind-name (reach-text ctx)))
                        (entity-ref (first found))))))))

(defparameter *stone-step* 2.0 "How far SHOVE pushes a stone, in world units.")

(defun plinth-under-p (world e)
  (some (lambda (p) (< (xz-distance (entity-pos p) (entity-pos e)) 0.3)) (world-of-kind world :plinth)))

(defun stone-mover (name dx dz doc)
  "Installer: the verb (NAME stone) pushes every stone it is aimed at one step toward (DX, DZ), unless that stone
already rests on a plinth. SHOVE is the one that pushes east; the Reed Court teaches the other three."
  (add-word name 1 doc
            (word-lambda (ctx target)
              (let ((world (spell-ctx-world ctx)))
                (values target
                        (loop for e in (resolve-targets ctx (symbol-name name) :stone target)
                              unless (plinth-under-p world e)
                                collect (list :move (entity-id e) (v3+ (entity-pos e) (v3 (* dx *stone-step*) 0.0 (* dz *stone-step*))))))))))

(defun echo-pool (world pos range)
  "The Moon Pool ECHO uses when cast from POS: the nearest one within RANGE, but not the one the caster is standing
in (an echo already cast from a pool hops on to the next pool instead of echoing itself)."
  (let ((pools (world-in-reach world :pool pos range)))
    (or (find-if (lambda (p) (> (xz-distance (entity-pos p) pos) 1.0)) pools) (first pools))))

(defun handle-gain (world fx)
  (destructuring-bind (what n) (rest fx)
    (world-hero-update world
                       (lambda (h)
                         (ecase what
                           (:mon (hero-with h :mon (+ (hero-mon h) n)))
                           (:praise (hero-with h :praise (+ (hero-praise h) n)))
                           (:hp (hero-with h :hp (min (hero-max-hp h) (+ (hero-hp h) n))))
                           (:heart (hero-with h :hp (min (hero-max-hp h) (+ (hero-hp h) n))))
                           (:ink (hero-with h :ink (min (float (hero-max-ink h) 1.0) (+ (hero-ink h) n)))))))))

(defun handle-spend-ink (world fx)
  (if (creative-infinite-ink-p world) world
      (world-hero-update world (lambda (h) (hero-with h :ink (max 0.0 (- (hero-ink h) (second fx))))))))

(defun handle-found (world fx)
  "(:found entity-id fragment-id): pick up a lore fragment."
  (destructuring-bind (entity-id frag-id) (rest fx)
    (if (member frag-id (world-found world))
        world
        (world-hero-update (world-with (world-remove world entity-id) :found (append (world-found world) (list frag-id)))
                           (lambda (h) (hero-with h :praise (1+ (hero-praise h))))))))

(defun handle-praise-once (world fx)
  "(:praise-once key n): n praise, but only the first time KEY is ever offered. Flags are never rewound,
so a spell that is rewound and cast again cannot farm praise."
  (destructuring-bind (key n) (rest fx)
    (if (world-flag world (list :praised key))
        world
        (handle-gain (world-set-flag world (list :praised key) t) (list :gain :praise n)))))

(defun handle-flag (world fx) (world-set-flag world (second fx) (third fx)))
(defun handle-story (world fx) (world-push-event world fx))

;;; --- The core mod ----------------------------------------------------------------------------------------------------

(defparameter +core-mod+
  (define-mod core (:author "Dev" :version "1.0" :doc "The verbs, nouns and effects of the base game.")
    ;; effects: how the world changes
    (add-effect :set-prop
                (lambda (world fx)
                  (destructuring-bind (id key value) (rest fx)
                    (let* ((before (world-entity world id))
                           (next (world-update world id (lambda (e) (entity-with-prop (entity-with-prop e key value) :changed (world-time world))))))
                      (if (and before (eq key :lit) value (not (entity-prop before :lit)))
                          (lantern-pigment next (world-entity next id))
                          next)))))
    (add-effect :move     (lambda (world fx) (destructuring-bind (id pos) (rest fx)
                                               (world-update world id (lambda (e)
                                                 (let ((distance (xz-distance pos (entity-pos e))))
                                                   (if (and (entity-prop e :phase) (> distance .0001))
                                                       (entity-with-props (entity-with e :pos pos)
                                                         (list :step-distance (+ distance (entity-prop e :step-distance 0.0))
                                                               :step-at (world-clock world)))
                                                       (entity-with e :pos pos))))))))
    (add-effect :restore  (lambda (world fx) (destructuring-bind (x z r) (rest fx) (world-add-zone world x z r))))
    (add-effect :note     (lambda (world fx) (world-note world (second fx))))
    (add-effect :echo     (lambda (world fx) (world-with world :echoes (cons (rest fx) (world-echoes world)))))
    ;; progress: the hero's purse and ink, story flags, lore fragments, full-screen story cards
    (add-effect :gain     #'handle-gain)
    (add-effect :praise-once #'handle-praise-once)
    (add-effect :spend-ink #'handle-spend-ink)
    (add-effect :flag     #'handle-flag)
    (add-effect :found    #'handle-found)
    (add-effect :story    #'handle-story)

    ;; verbs that act on the world
    (affect-word :light :lantern :lit "(LIGHT lantern) lights a lantern within reach and restores its surroundings.")
    (affect-word :bloom '(:sprout :withered) :bloom "(BLOOM thing) wakes a sprout or a withered tree; living color spreads around it. A tree's thanks is PRAISE."
                 :extra-effects (lambda (e)
                                  (if (eq (entity-kind e) :withered)
                                      (list (list :restore (v3-x (entity-pos e)) (v3-z (entity-pos e)) 7.0)
                                            (list :praise-once (list :tree (entity-id e)) 1)
                                            (list :note "A withered tree blossoms. Praise!"))
                                      (list (list :restore (v3-x (entity-pos e)) (v3-z (entity-pos e)) 5.0)))))
    (affect-word :calm :wisp :calm "(CALM wisp) soothes a restless wisp.")
    (stone-mover :shove 1.0 0.0 "(SHOVE stone) pushes a stone one step east, unless it already rests on a plinth.")
    (add-word :echo 1 "(ECHO leaf) a Moon Pool carries a leaf across the water and casts it from the pool. From one pool it can hop to the next."
              (word-lambda (ctx leaf)
                (unless (leaf-value-p leaf) (glyph-fail :type "ECHO carries a leaf: wrap the spell with LEAF first."))
                (let ((pool (echo-pool (spell-ctx-world ctx) (spell-ctx-caster-pos ctx) (spell-ctx-range ctx))))
                  (unless pool (glyph-fail :nothing "There is no Moon Pool within reach (~D paces) to carry a leaf." (reach-text ctx)))
                  (reply nil (list :echo (entity-id pool) leaf)))))

    ;; lists (the numbers are in lang.lisp)
    (add-word :not 1 "(NOT x) flips truth." (word-lambda (ctx x) (reply (if (truthy-p x) 0 1))))
    (add-word :count 1 "(COUNT things) how many." (word-lambda (ctx x) (reply (length (listify x)))))
    (add-word :first 1 "(FIRST things) the first thing." (word-lambda (ctx x) (reply (first (listify x)))))
    (add-word :rest 1 "(REST things) all but the first." (word-lambda (ctx x) (reply (rest (listify x)))))
    (add-word :nth 2 "(NTH n things) the thing at position n, counting from 0."
              (word-lambda (ctx n x) (unless (integerp n) (glyph-fail :type "NTH wants a number."))
                (reply (nth n (listify x)))))

    ;; nouns
    (add-noun :self "Yourself." (lambda (ctx) (declare (ignore ctx)) (make-ref :id 0)))
    (compose-installers (group-nouns :lantern "LANTERNS" "LANTERN" :lit "unlit"))
    (compose-installers (group-nouns :stone "STONES" "STONE" nil "loose"))
    (compose-installers (group-nouns :sprout "SPROUTS" "SPROUT" :bloom "sleeping"))
    (compose-installers (group-nouns :withered "TREES" "TREE" :bloom "withered" :kind-name "withered tree"))
    (compose-installers (group-nouns :wisp "WISPS" "WISP" :calm "restless"))))
