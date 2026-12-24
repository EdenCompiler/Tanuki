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
(defun entity-with-prop (entity key value)
  (let* ((before (entity-props entity)) (after (pmap-put before key value)))
    (if (eq before after) entity (entity-with entity :props after))))
(defun entity-ref (entity) (make-ref :id (entity-id entity)))

;;; --- Queries (all pure) ---------------------------------------------------------------------------------

(defun world-entity (world id) (values (pmap-get (world-entities world) id)))
(defvar *world-query-cache* nil)
(defun world-sorted-entities (world)
  "Private read-only list: internal queries do not copy the immutable index."
  (if (and (member :leaf-mobile-build *features*) (fboundp 'r16-world-sorted-entities))
      (r16-world-sorted-entities world)
      (let ((entities (world-entities world)))
        (if *world-query-cache*
            (or (gethash entities *world-query-cache*)
                (setf (gethash entities *world-query-cache*)
                      (sort (pmap-values entities) #'< :key #'entity-id)))
            (sort (pmap-values entities) #'< :key #'entity-id)))))
(defun world-entity-list (world)
  (if *world-query-cache* (copy-list (world-sorted-entities world))
      (sort (pmap-values (world-entities world)) #'< :key #'entity-id)))
(defun world-of-kind (world kind)
  "Exact stable ID order, with one partition per immutable frame snapshot."
  (if (null *world-query-cache*)
      (remove-if-not (lambda (e) (eq (entity-kind e) kind)) (world-sorted-entities world))
      (let* ((map (world-entities world))
             (tables (or (gethash :kind-tables *world-query-cache*)
                         (setf (gethash :kind-tables *world-query-cache*) (make-hash-table :test #'eq))))
             (table (or (gethash map tables)
                        (let ((index (make-hash-table :test #'eq)))
                          (dolist (e (world-sorted-entities world)) (push e (gethash (entity-kind e) index)))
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

;;; --- Dense, immutable ECS read model -------------------------------------------------------------
;;; The authoritative entity PMAP is retained for mods, snapshots, saves and
;;; rewind. The transient ECS view projects positions into structure-of-arrays,
;;; keyed by immutable map identity. No entity objects are mutated. Queries
;;; never scan boxed vectors or allocate a list of every entity in the world.
(defstruct (entity-columns (:constructor %make-entity-columns (entities ids xs ys zs)))
  (entities #() :type simple-vector :read-only t)
  (ids (make-array 0 :element-type 'fixnum) :type (simple-array fixnum (*)) :read-only t)
  (xs (make-array 0 :element-type 'single-float) :type (simple-array single-float (*)) :read-only t)
  (ys (make-array 0 :element-type 'single-float) :type (simple-array single-float (*)) :read-only t)
  (zs (make-array 0 :element-type 'single-float) :type (simple-array single-float (*)) :read-only t))

(defun world-of-kinds (world kinds)
  "Return matching entities in stable ID order, not a shared list."
  (cond ((null kinds) nil)
        ((null (cdr kinds)) (world-of-kind world (car kinds)))
        ((and (member :leaf-mobile-build *features*) (fboundp 'r16-entities-of-kinds))
         (r16-entities-of-kinds world (remove-duplicates kinds :test #'eq)))
        (*world-query-cache*
         (sort (loop for kind in (remove-duplicates kinds :test #'eq)
                     nconc (world-of-kind world kind)) #'< :key #'entity-id))
        (t (remove-if-not (lambda (e) (member (entity-kind e) kinds)) (world-entity-list world)))))

(defun pack-entity-columns (entities)
  "Pack one ID-ordered immutable selection. Hot component arrays are reusable
   for distance and visibility kernels, with entity records available as needed."
  (let* ((n (length entities))
         (es (make-array n))
         (ids (make-array n :element-type 'fixnum))
         (xs (make-array n :element-type 'single-float))
         (ys (make-array n :element-type 'single-float))
         (zs (make-array n :element-type 'single-float)))
    (declare (type simple-vector es)
             (type (simple-array fixnum (*)) ids)
             (type (simple-array single-float (*)) xs ys zs))
    (loop for e in entities for i fixnum from 0 for p = (entity-pos e)
          do (setf (aref es i) e (aref ids i) (entity-id e)
                   (aref xs i) (v3-x p) (aref ys i) (v3-y p) (aref zs i) (v3-z p)))
    (%make-entity-columns es ids xs ys zs)))

(defun world-columns (world &optional kinds)
  "Frame-local ECS view. KINDS NIL means all; otherwise a list of kinds.
   A new immutable snapshot cannot accidentally read an older snapshot's data."
  (flet ((build () (pack-entity-columns (if kinds (world-of-kinds world kinds) (world-sorted-entities world)))))
    (if (null *world-query-cache*) (build)
        (let* ((tables (or (gethash :ecs-columns *world-query-cache*)
                           (setf (gethash :ecs-columns *world-query-cache*) (make-hash-table :test #'eq))))
               (map (world-entities world))
               (by-kind (or (gethash map tables)
                            (setf (gethash map tables) (make-hash-table :test #'equal)))))
          (or (gethash kinds by-kind)
              (setf (gethash (copy-list kinds) by-kind) (build)))))))

(declaim (inline ecs-xz-distance))
(defun ecs-xz-distance (x z px pz)
  (declare (type single-float x z px pz) (optimize (speed 3) (safety 1)))
  (let ((dx (- x px)) (dz (- z pz)))
    (sqrt (+ (* dx dx) (* dz dz)))))

(defvar *r33-grid-min-count* 4096)
(defun r33-entity-grid (columns)
  (let ((grid (make-hash-table :test #'equal))
        (xs (entity-columns-xs columns)) (zs (entity-columns-zs columns)))
    (dotimes (i (length xs))
      (push i (gethash (leaf::spatial-cell-key (floor (aref xs i) 32f0)
                                             (floor (aref zs i) 32f0)) grid)))
    grid))
(defun r33-near-ordinals (columns px pz range)
  "Conservative broadphase, preserving original ID/callback order.
Scratch comes from the per-lane cache; nested queries check out their own."
  (let* ((grids (or (gethash :r33-entity-grids *world-query-cache*)
                    (setf (gethash :r33-entity-grids *world-query-cache*) (make-hash-table :test #'eq))))
         (grid (or (gethash columns grids) (setf (gethash columns grids) (r33-entity-grid columns))))
         (margin (+ 2f0 range))
         (ids (or (gethash :r33-ordinal-scratch *world-query-cache*)
                  (make-array 128 :element-type 'fixnum :adjustable t :fill-pointer 0))))
    (remhash :r33-ordinal-scratch *world-query-cache*)
    (setf (fill-pointer ids) 0)
    (loop for x from (floor (- px margin) 32f0) to (floor (+ px margin) 32f0) do
      (loop for z from (floor (- pz margin) 32f0) to (floor (+ pz margin) 32f0) do
        (dolist (i (gethash (leaf::spatial-cell-key x z) grid)) (vector-push-extend i ids))))
    (sort ids #'<)))

(defun ecs-map-near-f32 (columns pos range function strict)
  "Typed fast path for the common single-float game-space range."
  (let ((xs (entity-columns-xs columns)) (zs (entity-columns-zs columns))
        (es (entity-columns-entities columns))
        (px (v3-x pos)) (pz (v3-z pos)))
    (declare (type simple-vector es)
             (type (simple-array single-float (*)) xs zs)
             (type single-float px pz range)
             (optimize (speed 3) (safety 1)))
    (when (and *world-query-cache* (>= (length es) *r33-grid-min-count*) (<= 0f0 range 24f0)
               (< (abs px) 1e7) (< (abs pz) 1e7))
      (let ((ids (r33-near-ordinals columns px pz range)))
        (unwind-protect
             (loop for i across ids do
               (let ((d (ecs-xz-distance (aref xs i) (aref zs i) px pz)))
                 (when (if strict (< d range) (<= d range)) (funcall function (aref es i) d))))
          (when (<= (array-total-size ids) 65536)
            (setf (gethash :r33-ordinal-scratch *world-query-cache*) ids))))
      (return-from ecs-map-near-f32 nil))
    ;; A compiled stable filter avoids scanning all rejected candidates in Lisp.
    ;; Native and fallback use the same sqrt and strict/non-strict comparison.
    (when (and leaf::*native-near-query* (>= (length es) 128))
      (let* ((n (length es)) (cache *world-query-cache*)
             (old (and cache (gethash :r38-near-scratch cache)))
             (ord (if (and old (>= (length (car old)) n)) (car old) (make-array n :element-type '(unsigned-byte 32))))
             (dist (if (and old (>= (length (cdr old)) n)) (cdr old) (make-array n :element-type 'single-float))))
        (declare (type (simple-array (unsigned-byte 32) (*)) ord)
                 (type (simple-array single-float (*)) dist))
        (when cache (remhash :r38-near-scratch cache))
        (unwind-protect
             (let ((count (funcall leaf::*native-near-query* n ord dist xs zs px pz range strict)))
               (assert (<= 0 count n))
               (dotimes (i count) (funcall function (aref es (aref ord i)) (aref dist i))))
          (when (and cache (<= n 65536)) (setf (gethash :r38-near-scratch cache) (cons ord dist)))))
      (return-from ecs-map-near-f32 nil))
    (let* ((n (length es))
           (kernel (and (>= n 128) leaf::*native-distance-map*))
           ;; The immutable columns stay owned by their snapshot. Scratch is
           ;; checked out from the lane-local query cache, never published.
           (scratch (and kernel
                         (let ((old (and *world-query-cache* (gethash :r33-distance-scratch *world-query-cache*))))
                           (when *world-query-cache* (remhash :r33-distance-scratch *world-query-cache*))
                           (if (and old (>= (length old) n)) old
                               (make-array n :element-type 'single-float))))))
      (if scratch
          (unwind-protect
               (progn
                 (funcall kernel n scratch xs zs px pz)
                 (dotimes (i n)
                   (let ((dist (aref scratch i)))
                     (declare (type single-float dist))
                     (when (if strict (< dist range) (<= dist range))
                       (funcall function (aref es i) dist)))))
            (when (and *world-query-cache* (<= (length scratch) 65536))
              (setf (gethash :r33-distance-scratch *world-query-cache*) scratch)))
          (dotimes (i n)
            (let ((dist (ecs-xz-distance (aref xs i) (aref zs i) px pz)))
              (declare (type single-float dist))
              (when (if strict (< dist range) (<= dist range))
                (funcall function (aref es i) dist))))))))
(defun ecs-map-near (columns pos range function &optional strict)
  "Call FUNCTION for each near entity in ID order, passing exact distance.
   Does not allocate temporary lists or per-candidate vectors."
  (if (typep range 'single-float)
      (ecs-map-near-f32 columns pos range function strict)
      ;; Do not coerce a rational or double-precision mod-authored radius.
      (let ((es (entity-columns-entities columns)))
        (dotimes (i (length es))
          (let* ((e (aref es i)) (dist (xz-distance (entity-pos e) pos)))
            (when (if strict (< dist range) (<= dist range))
              (funcall function e dist)))))))
(defun ecs-near (columns pos range &optional strict)
  (let ((result nil))
    (ecs-map-near columns pos range (lambda (entity dist) (declare (ignore dist)) (push entity result)) strict)
    (nreverse result)))

(defun world-entities-near (world kinds pos range &optional strict)
  "Spatially relevant entities, retaining stable ID order. KINDS NIL means all."
  (ecs-near (world-columns world kinds) pos range strict))

(defun r55-near-property-candidates (world pos)
  "One exact eight-pace neighborhood per immutable map and XZ position.
   Reuse the distances for all contextual property queries in this step/frame,
   including mod-authored properties. Civic eligibility is checked later."
  (let* ((cache *world-query-cache*)
         (table (or (gethash :r55-property-near cache)
                    (setf (gethash :r55-property-near cache) (make-hash-table :test #'equal))))
         (key (list (world-entities world) (v3-x pos) (v3-z pos))))
    (multiple-value-bind (items found) (gethash key table)
      (if found items
          (let ((items nil))
            (ecs-map-near (world-columns world) pos 8f0
                          (lambda (e distance) (push (cons distance e) items)))
            (when (>= (hash-table-count table) 16) (clrhash table))
            (setf (gethash key table) (nreverse items)))))))

(defun world-nearest-property (world prop pos range)
  "Single nearest entity; no sorted list or per-candidate allocations.
   Radius rejection precedes property and civic checks. Equal distances
   select the smallest ID, matching the original sorted entity list."
  (when (and *world-query-cache* (<= 0 range 8f0))
    (let ((best nil) (limit range))
      (dolist (candidate (r55-near-property-candidates world pos) best)
        (let ((distance (car candidate)) (e (cdr candidate)))
          (when (and (<= distance limit)
                     (or (null best) (< distance limit) (< (entity-id e) (entity-id best)))
                     (entity-prop e prop) (not (entity-prop e :civic-planned))
                     (civic-resident-present-p world e))
            (setf best e limit distance))))
      (return-from world-nearest-property best)))
  (let ((best nil) (limit range) (px (v3-x pos)) (pz (v3-z pos))
        (columns nil))
    (declare (type single-float px pz))
    ;; For one query, visit the PMAP directly. When multiple nearest-property
    ;; queries share an unchanged frame snapshot, amortize the dense index.
    (when *world-query-cache*
      (let* ((map (world-entities world))
             (counts (or (gethash :ecs-nearest-counts *world-query-cache*)
                         (setf (gethash :ecs-nearest-counts *world-query-cache*) (make-hash-table :test #'eq)))))
        (when (> (incf (gethash map counts 0)) 2)
          (setf columns (world-columns world)))))
    (flet ((consider (e dist)
             (when (and (<= dist limit)
                        (or (null best) (< dist limit) (< (entity-id e) (entity-id best)))
                        (entity-prop e prop) (not (entity-prop e :civic-planned))
                        (civic-resident-present-p world e))
               (setf best e limit dist))))
      (if columns
          (ecs-map-near columns pos range #'consider)
          (pmap-fold (lambda (acc id e)
                       (declare (ignore acc id))
                       (let ((p (entity-pos e)))
                         (consider e (ecs-xz-distance (v3-x p) (v3-z p) px pz)))
                       nil)
                     nil (world-entities world))))
    best))

(declaim (inline world-motion-cadence))
(defun world-motion-cadence (distance dt full-radius mid-radius mid-period far-period)
  "At close range keep fixed-tick simulation. Beyond it use elapsed-time
   integration at a coarse rate; callers keep combat and critical interactions
   at full cadence regardless of distance."
  (cond ((<= distance full-radius) dt)
        ((< distance mid-radius) mid-period)
        (t far-period)))

(defun world-in-reach (world kind pos range &key (pending nil) (registry nil))
  "Entities of KIND (see KIND-MATCHER; REGISTRY is needed for :FOE) within RANGE on the ground
plane of POS, nearest first. With PENDING (a prop name) only those whose prop is not yet set."
  ;; Custom predicates keep the original calling contract, including order.
  (let* ((matches (kind-matcher registry kind))
         (candidates (cond ((or (functionp kind) (null kind)) (world-entity-list world))
                           ((eq kind :foe)
                            (if registry (world-entities-near world (pmap-keys (registry-foes registry)) pos range)
                                (world-entity-list world)))
                           (t (world-entities-near world (if (listp kind) kind (list kind)) pos range))))
         (found (remove-if-not (lambda (e) (and (funcall matches e)
                                                (<= (xz-distance (entity-pos e) pos) range)
                                                (or (null pending) (not (entity-prop e pending)))))
                               candidates)))
    (sort found #'< :key (lambda (e) (xz-distance (entity-pos e) pos)))))

;;; --- Updates (each returns a new world) -----------------------------------------------------------------

(defun world-put (world entity)
  (let* ((before (world-entities world))
         (after (pmap-put before (entity-id entity) entity)))
    (if (eq before after) world (world-with world :entities after))))

(defun world-add (world kind pos &rest props)
  "(values new-world new-id). PROPS is a plist."
  (let* ((id (world-next-id world))
         (entity (make-entity :id id :kind kind :pos pos
                              :props (let ((map (pmap-empty)))
                                       (loop for (k v) on props by #'cddr do (setf map (pmap-put map k v)))
                                       map))))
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
(defun world-set-flag (world key value)
  (let* ((before (world-flags world)) (after (pmap-put before key value)))
    (if (eq before after) world (world-with world :flags after))))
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

;;;; Permanent campaign pigment recovery. Region coordinates are local to the
;;;; active authored atlas sector; the atlas travel system stores zones separately.
(defun campaign-color-state (world region)
  "NIL for untouched, an integer for recovered sites, or :COMPLETE for a healed region."
  (world-flag world (list :campaign-color region)))
(defun campaign-restore-color (world region x z radius &key complete)
  "Commit a quest's pigment recovery once. Uses existing spatial colour shaders
and saved world zones, not a screen filter or a global saturation slider."
  (check-type region keyword)
  (assert (and (realp radius) (> radius 0)))
  (let* ((key (list :campaign-color region))
         (old (campaign-color-state world region))
         (site (list :campaign-pigment region (float x 1f0) (float z 1f0) (float radius 1f0))))
    (if (and (world-flag world site) (or (not complete) (eq old :complete)))
        (world-add-zone world x z radius)
        (let* ((w (world-set-flag (world-add-zone world x z radius) site t))
               (progress (if (or complete (eq old :complete)) :complete (1+ (if (integerp old) old 0))))
               (w (world-set-flag w key progress)))
          (world-flourish
           (world-flourish w :shock x z :size (min 30f0 (* .35f0 radius)) :hue :gold :life 2.5)
           :pillar x z :size 3f0 :hue :leaf :life 2.2)))))
(defun lantern-pigment-group (e)
  "A stable authored cluster. Grouping by tag, not proximity, keeps nearby
separate puzzles independent and survives a saved/reloaded district."
  (loop for key in '(:shrine :campaign-object :adventure-object :adventure-secret :regional-recovery :pilgrim-site :pilgrim)
        for tag = (entity-prop e key) when tag return (cons key tag)))
(defun lantern-pigment-region (world)
  (if (fboundp 'campaign-atlas-region-id) (campaign-atlas-region-id world) :quoted-valley))
(defun lantern-pigment-site (world x z radius &key quiet)
  "Use the same persistent spatial restoration as the story, not a second
render-only color system. Repair old saves without replaying effects."
  (if (not (campaign-chromatic-mode-p world)) world
      (let* ((region (lantern-pigment-region world))
             (old-zones (world-zones world))
             (w (campaign-restore-color world region x z radius)))
        (if (and quiet (not (eq old-zones (world-zones w))))
            (world-with w :vfx (world-vfx world)
                          :zones (cons (v4 (float x 1f0) (- (world-time w) 3f0)
                                           (float z 1f0) (float radius 1f0))
                                       (cdr (world-zones w))))
            w))))
(defun lantern-pigment (world lantern &key quiet)
  "Every successfully lit lantern restores its immediate surroundings. All
lamps of one authored cluster restore a larger connected district patch.
This never grants the shrine's solved flag, rank, reward or prerequisite."
  (unless (and (campaign-chromatic-mode-p world) lantern
               (eq (entity-kind lantern) :lantern) (entity-prop lantern :lit))
    (return-from lantern-pigment world))
  (let* ((p (entity-pos lantern)) (group (lantern-pigment-group lantern))
         (w (lantern-pigment-site world (v3-x p) (v3-z p) 12f0 :quiet quiet)))
    (when group
      (let ((members (remove-if-not (lambda (e) (equal group (lantern-pigment-group e)))
                                     (world-of-kind w :lantern))))
        (when (and (>= (length members) 2) (every (lambda (e) (entity-prop e :lit)) members))
          (let* ((n (float (length members) 1f0))
                 (x (/ (reduce #'+ members :key (lambda (e) (v3-x (entity-pos e)))) n))
                 (z (/ (reduce #'+ members :key (lambda (e) (v3-z (entity-pos e)))) n))
                 (center (v3 x 0f0 z))
                 (radius (+ 17f0 (reduce #'max members :key (lambda (e) (xz-distance center (entity-pos e)))))))
            (setf w (lantern-pigment-site w x z radius :quiet quiet))))))
    w))
(defun repair-lantern-pigment (world)
  "Migration for already-lit R42–R45 saves and lazily loaded atlas snapshots.
Stable coordinates and deduplicated sites make repeated loads idempotent."
  (if (campaign-chromatic-mode-p world)
      (reduce (lambda (w e) (lantern-pigment w e :quiet t))
              (world-of-kind world :lantern) :initial-value world)
      world))

(defun campaign-chromatic-mode-p (world)
  (or (world-flag world :campaign) (world-flag world :campaign-active)
      (world-flag world :campaign-atlas-region)
      (and (fboundp 'campaign-p) (campaign-p world))))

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
