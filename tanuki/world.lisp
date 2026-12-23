;;;; world.lisp — the world as an immutable value.
;;;;
;;;; A WORLD is a persistent map of ENTITIES plus a few lists. Nothing ever mutates it: a spell
;;;; word *returns effects* (plain lists such as (:set-prop 4 :lit t)) and APPLY-EFFECTS folds them
;;;; into a brand new world. Old worlds stay valid, which is what makes spell rewinding (and
;;;; testing) trivial.
;;;;
;;;; Positions are ground-relative: an entity's y is a height ABOVE the terrain, so the world
;;;; needs no knowledge of the terrain function.

(in-package :tanuki)

(define-record entity (:export t)
  "Something in the world. KIND is a keyword; PROPS is a pmap of whatever that kind needs (:lit, :bloom ...)."
  (id 0 :type fixnum) (kind :stone) (pos (v3 0 0 0) :type v3) (props (pmap-empty)))

(define-record hero (:export t)
  "The tanuki's stats. They live in the WORLD (not the player) so that spells, which only ever
return effects on the world, can spend ink and heal. INK is a float: it refills slowly. RICE and POTS
are the consumables in the bag (rice balls heal, pots of ink refill the brush)."
  (hp 8 :type fixnum) (max-hp 8 :type fixnum) (ink 8.0 :type single-float) (max-ink 8 :type fixnum)
  (mon 0 :type fixnum) (praise 0 :type fixnum) (might 0 :type fixnum) (ward-until -1.0 :type single-float)
  (rice 0 :type fixnum) (pots 0 :type fixnum))

(define-record vfx (:export t)
  "A visual effect: something to look at for a moment (a burst of sparks, a ring on the ground, a bolt between two
foes, a floating number). KIND picks the painter that draws it (see vfx.lisp, or a mod's ADD-VFX). Positions are
ground-relative, like an entity's: (X, Z) on the ground and LIFT above it; TO-X, TO-Z and TO-LIFT are the far end of
a bolt. SIZE scales it, LIFE is how many seconds it lasts, BORN when it began (the world stamps it), HUE names a
colour pair (see +VFX-HUES+), TEXT is what a number says. Effects live in the world so that a spell, which only ever
returns effects, can make them."
  (kind :burst) (x 0.0 :type single-float) (z 0.0 :type single-float) (lift 1.0 :type single-float)
  (to-x 0.0 :type single-float) (to-z 0.0 :type single-float) (to-lift 1.0 :type single-float)
  (size 1.0 :type single-float) (life 0.6 :type single-float) (born 0.0 :type single-float)
  (hue :gold) (text "") (seed 0.0 :type single-float))

(define-record world (:export t)
  (entities (pmap-empty)) (next-id 1 :type fixnum) (time 0.0 :type single-float)
  (clock 0.0 :type single-float) ; like TIME but it only runs while the world is live: foes, shots and pickups age by it, so the mandala freezes them
  (zones '())            ; restored areas, a list of v4 (x 0 z radius)
  (notes '())            ; recent messages for the HUD, newest first
  (echoes '())           ; (pool-id leaf) requests waiting for the game to cast them
  (hero (make-hero))     ; hit points, ink, coins, praise
  (flags (pmap-empty))   ; story and quest facts: :met-bunbuku, (:bought :heart) ...
  (found '())            ; ids of the fragments the tanuki has picked up
  (events '())           ; things the game itself must react to: (:hit x z r dmg), (:story id) ... newest first
  (vfx '())              ; the visual effects alive right now, newest first (see WORLD-FLOURISH)
  (kills 0 :type fixnum))

(defun entity-prop (entity key &optional default) (values (pmap-get (entity-props entity) key default)))
(defun entity-with-prop (entity key value) (entity-with entity :props (pmap-put (entity-props entity) key value)))
(defun entity-ref (entity) (make-ref :id (entity-id entity)))

;;; --- Queries (all pure) ---------------------------------------------------------------------------------

(defun world-entity (world id) (values (pmap-get (world-entities world) id)))
(defvar *world-query-cache* nil)
(defun world-entity-list (world)
  (let ((entities (world-entities world)))
    (if *world-query-cache*
        (copy-list (or (gethash entities *world-query-cache*)
                       (setf (gethash entities *world-query-cache*)
                             (sort (pmap-values entities) #'< :key #'entity-id))))
        (sort (pmap-values entities) #'< :key #'entity-id))))
(defun world-of-kind (world kind)
  "Exact stable ID order, with one partition per immutable frame snapshot."
  (if (null *world-query-cache*)
      (remove-if-not (lambda (e) (eq (entity-kind e) kind)) (world-entity-list world))
      (let* ((map (world-entities world))
             (tables (or (gethash :kind-tables *world-query-cache*)
                         (setf (gethash :kind-tables *world-query-cache*) (make-hash-table :test #'eq))))
             (table (or (gethash map tables)
                        (let ((index (make-hash-table :test #'eq)))
                          (dolist (e (world-entity-list world)) (push e (gethash (entity-kind e) index)))
                          (maphash (lambda (k items) (setf (gethash k index) (nreverse items))) index)
                          (setf (gethash map tables) index)))))
        (copy-list (gethash kind table)))))

(defun xz-distance (a b) (v3-xz-dist a b))

(defun foe-height (kind)
  "About how tall a foe of KIND stands, for the things drawn over its head: health bars, marks, numbers."
  (case kind (:redactor 5.8) (:lantern-moth 2.0) (:briar-maw 1.8) (:paper-mantis 2.1) (:glass-wisp 2.1) (:archive-warden 2.8) (:red-sentinel 2.0) (:hollow-astronomer 3.5) (:head 5.4) (:asterisk 4.0) (:ampersand 3.1) (:scarecrow 3.0) (:spitter 2.4) (:dash 2.1) (:tilde 2.0) (:dagger 2.2) (:shell 1.9) (:comma 1.4)
    (:rival-gama 1.7) (:rival-kon 2.0) (:rival-fukuro 2.5) (:rival-daruma 2.2) (t 1.6)))

(defun entity-height (e) (entity-prop e :height (foe-height (entity-kind e))))

(defun foe-alive-p (e) "A foe that is not already dying." (not (eq (entity-prop e :phase) :dying)))

(defun kind-matcher (registry kind)
  "A predicate on entities. KIND is a keyword, a list of keywords, a function, or :FOE (any living enemy)."
  (cond ((functionp kind) kind)
        ((eq kind :foe) (lambda (e) (and (registry-foe registry (entity-kind e)) (foe-alive-p e))))
        ((listp kind) (lambda (e) (member (entity-kind e) kind)))
        (t (lambda (e) (eq (entity-kind e) kind)))))

(defun kind-label (kind)
  "How a KIND reads in a message."
  (cond ((functionp kind) "thing")
        ((listp kind) (format nil "~{~(~A~)~^ or ~}" kind))
        (t (string-downcase (symbol-name kind)))))

(defun world-in-reach (world kind pos range &key (pending nil) (registry nil))
  "Entities of KIND (see KIND-MATCHER; REGISTRY is needed for :FOE) within RANGE on the ground
plane of POS, nearest first. With PENDING (a prop name) only those whose prop is not yet set."
  (let* ((matches (kind-matcher registry kind))
         (found (remove-if-not (lambda (e) (and (funcall matches e)
                                                (<= (xz-distance (entity-pos e) pos) range)
                                                (or (null pending) (not (entity-prop e pending)))))
                               (world-entity-list world))))
    (sort found #'< :key (lambda (e) (xz-distance (entity-pos e) pos)))))

;;; --- Updates (each returns a new world) -----------------------------------------------------------------

(defun world-put (world entity) (world-with world :entities (pmap-put (world-entities world) (entity-id entity) entity)))

(defun world-add (world kind pos &rest props)
  "(values new-world new-id). PROPS is a plist."
  (let* ((id (world-next-id world))
         (entity (make-entity :id id :kind kind :pos pos
                              :props (fold (lambda (m kv) (pmap-put m (car kv) (cdr kv))) (pmap-empty)
                                           (loop for (k v) on props by #'cddr collect (cons k v))))))
    (let ((next (world-with (world-put world entity) :next-id (1+ id))))
      (values (if (eq kind :world-body)
                  (world-set-flag next :body-index (cons id (world-flag next :body-index))) next)
              id))))

(defun world-update (world id fn)
  "Replace entity ID by (FN entity). Unknown ids leave the world alone."
  (let ((e (world-entity world id))) (if e (world-put world (funcall fn e)) world)))

(defun world-note (world text) (world-with world :notes (subseq (cons text (world-notes world)) 0 (min 5 (1+ (length (world-notes world)))))))
(defun world-add-zone (world x z r)
  "Zones are v4 (x created-at z radius); the renderer grows each from nothing to its radius."
  (if (find-if (lambda (zone) (and (= (v4-x zone) x) (= (v4-z zone) z) (= (v4-w zone) r))) (world-zones world))
      world
      (world-with world :zones (cons (v4 x (world-time world) z r) (world-zones world)))))
(defun world-hero-update (world fn) (world-with world :hero (funcall fn (world-hero world))))
(defun world-flag (world key &optional default) (values (pmap-get (world-flags world) key default)))
(defun creative-world-p (w) (and w (world-flag w :creative)))
(defun creative-infinite-ink-p (w) (and (creative-world-p w) (world-flag w :creative-infinite-ink)))
(defun world-set-flag (world key value) (world-with world :flags (pmap-put (world-flags world) key value)))
(defun world-push-event (world event) (world-with world :events (cons event (world-events world))))
(defparameter +vfx-limit+ 72 "The most visual effects alive at once: the oldest give way.")

(defun world-add-vfx (world vfx)
  "WORLD with VFX added, stamped with the time it began. Effects that have run their course are dropped, and so are the
oldest ones if there are more than +VFX-LIMIT+."
  (let* ((now (world-time world))
         (alive (remove-if (lambda (v) (> now (+ (vfx-born v) (vfx-life v)))) (world-vfx world))))
    (world-with world :vfx (let ((all (cons (vfx-with vfx :born now) alive)))
                             (if (> (length all) +vfx-limit+) (subseq all 0 +vfx-limit+) all)))))

(defun world-flourish (world kind x z &key (lift 1.0) (to-x x) (to-z z) (to-lift lift) (size 1.0) (life 0.6) (hue :gold) (text ""))
  "WORLD with a KIND effect begun at (X, Z), LIFT above the ground. The convenient way to make one from code."
  (world-add-vfx world (make-vfx :kind kind :x (float x 1.0) :z (float z 1.0) :lift (float lift 1.0)
                                 :to-x (float to-x 1.0) :to-z (float to-z 1.0) :to-lift (float to-lift 1.0)
                                 :size (float size 1.0) :life (float life 1.0) :hue hue :text text
                                 :seed (float (mod (+ (* 31 (round x)) (* 17 (round z)) (length text)) 97) 1.0))))

(defun world-take-events (world) "(values events-oldest-first world-without-them)" (values (reverse (world-events world)) (world-with world :events '())))
(defun world-remove (world id)
  (let* ((old (world-entity world id)) (w (world-with world :entities (pmap-remove (world-entities world) id))))
    (if (and old (eq (entity-kind old) :world-body))
        (world-set-flag w :body-index (remove id (world-flag w :body-index))) w)))
(defun world-take-echoes (world) "(values echoes world-without-them)" (values (reverse (world-echoes world)) (world-with world :echoes '())))

;;; --- Effects ---------------------------------------------------------------------------------------------------
;;; An effect is (KIND . ARGS). What each KIND does is looked up in the registry, so mods can add new ones.

(defun apply-effect (registry world effect)
  (let ((handler (registry-effect registry (first effect))))
    (if handler
        (funcall handler world effect)
        (world-note world (format nil "[unknown effect ~S]" (first effect))))))

(defun apply-effects (registry world effects) (fold (lambda (w e) (apply-effect registry w e)) world effects))

;;; --- Building the starting world -----------------------------------------------------------------------------------

(defun build-world (registry)
  "Place every shrine's entities (each tagged with its shrine's id), then the registry's
placements, characters, lore fragments and ink rings."
  (let* ((world (fold (lambda (world shrine)
                        (fold (lambda (world spec)
                                (destructuring-bind (kind dx dz &rest props) spec
                                  (let ((p (shrine-pos shrine)))
                                    (values (apply #'world-add world kind (v3 (+ (v3-x p) dx) 0.0 (+ (v3-z p) dz))
                                                   :shrine (shrine-id shrine) props)))))
                              world (shrine-entities shrine)))
                      (make-world) (registry-all-shrines registry)))
         (world (fold (lambda (w spec) (destructuring-bind (kind x z &rest props) spec
                                         (values (apply #'world-add w kind (v3 x 0.0 z) props))))
                      world (registry-placements registry)))
         (world (fold (lambda (w n) (values (world-add w (npc-kind n) (npc-pos n) :npc (npc-id n)
                                                                 :yaw (atan (- 0.0 (v3-x (npc-pos n))) (- 8.0 (v3-z (npc-pos n))))))) world (registry-npcs registry)))
         (world (fold (lambda (w f) (values (world-add w :fragment (fragment-pos f) :frag (fragment-id f)))) world (registry-fragments registry))))
    (fold (lambda (w e) (values (world-add w :arena (encounter-pos e) :encounter (encounter-id e) :state :idle :wave 0 :radius (encounter-radius e))))
          world (remove-if (lambda (e) (or (eq (encounter-id e) :demo-loose-bracket) (pilgrim-encounter-p (encounter-id e)))) (registry-encounters registry)))))
