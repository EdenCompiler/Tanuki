;;;; visibility.lisp — conservative CPU visibility for independent scene/shadow passes.
(in-package :leaf-gl)

(defvar *mesh-bounds-cache* (make-hash-table :test #'eq :weakness :key))
(defvar *batch-bounds-cache* (make-hash-table :test #'eq :weakness :key))

(defun local-mesh-bounds (mesh)
  (or (gethash mesh *mesh-bounds-cache*)
      (setf (gethash mesh *mesh-bounds-cache*)
            (multiple-value-bind (lo hi) (mesh-bounds mesh)
              (cons (v3* (v3+ lo hi) .5f0) (v3* (v3- hi lo) .5f0))))))

(defun packed-batch-bounds (b)
  "A conservative world-space AABB for all affine instances; includes sway and outline margin."
  (when (zerop (batch-count b)) (return-from packed-batch-bounds (cons (v3 0 0 0) (v3 0 0 0))))
  (or (let ((entry (gethash (batch-data b) *batch-bounds-cache*)))
        (when (and entry (eq (first entry) (batch-mesh b))) (second entry)))
      (let ((bounds
            (let* ((shape (local-mesh-bounds (batch-mesh b)))
                   (c (car shape)) (e (cdr shape)) (data (batch-data b))
                   (lo (make-array 3 :element-type 'single-float :initial-element most-positive-single-float))
                   (hi (make-array 3 :element-type 'single-float :initial-element most-negative-single-float)))
              (declare (type (simple-array single-float (*)) data))
              (loop for off fixnum from 0 below (length data) by 24
                    do (dotimes (row 3)
                         (let* ((a (aref data (+ off row))) (d (aref data (+ off row 4)))
                                (f (aref data (+ off row 8)))
                                (mid (+ (aref data (+ off row 12)) (* a (v3-x c)) (* d (v3-y c)) (* f (v3-z c))))
                                (rad (+ (* (abs a) (v3-x e)) (* (abs d) (v3-y e)) (* (abs f) (v3-z e)) 2f0)))
                           (setf (aref lo row) (min (aref lo row) (- mid rad))
                                 (aref hi row) (max (aref hi row) (+ mid rad))))))
              (let ((center (v3* (v3+ (v3 (aref lo 0) (aref lo 1) (aref lo 2)) (v3 (aref hi 0) (aref hi 1) (aref hi 2))) .5f0))
                    (extent (v3* (v3- (v3 (aref hi 0) (aref hi 1) (aref hi 2)) (v3 (aref lo 0) (aref lo 1) (aref lo 2))) .5f0)))
                (cons center extent)))))
        (setf (gethash (batch-data b) *batch-bounds-cache*) (list (batch-mesh b) bounds))
        bounds)))

(defun frustum-planes (m)
  "Planes extracted from column-major view-projection. No perspective divide."
  (loop for (axis sign) in '((0 1f0) (0 -1f0) (1 1f0) (1 -1f0) (2 1f0) (2 -1f0))
        collect (v4 (+ (aref m 3) (* sign (aref m axis)))
                    (+ (aref m 7) (* sign (aref m (+ axis 4))))
                    (+ (aref m 11) (* sign (aref m (+ axis 8))))
                    (+ (aref m 15) (* sign (aref m (+ axis 12)))))))

(defun bounds-visible-p (bounds planes)
  (let ((c (car bounds)) (e (cdr bounds)))
    (every (lambda (p)
             (>= (+ (* (v4-x p) (v3-x c)) (* (v4-y p) (v3-y c))
                    (* (v4-z p) (v3-z c)) (v4-w p)
                    (* (abs (v4-x p)) (v3-x e)) (* (abs (v4-y p)) (v3-y e))
                    (* (abs (v4-z p)) (v3-z e))) 0f0))
           planes)))

(defun visible-opaque-p (b planes)
  (and (plusp (batch-count b)) (bounds-visible-p (packed-batch-bounds b) planes)))

(defconstant +hierarchy-min-batches+ 768)
(defvar *hierarchical-visibility* t
  "Adaptive tile hierarchy for dense scenes; NIL forces the original flat
   culler and :FORCE forces hierarchy for differential verification.")
(defvar *visibility-tile-cache* (make-hash-table :test #'equal))
(defvar *visibility-parent-tests* 0)
(defvar *visibility-leaf-tests* 0)
(defvar *visibility-skipped-leaves* 0)

(defun visibility-tile-coordinate (batch)
  "Only immutable static tile keys participate; LOD/seed wrappers preserve the tile."
  (when (and (member (batch-material batch) '(:toon :terrain)) (plusp (batch-count batch)))
    (loop with key = (batch-key batch)
          while (consp key)
          when (eq (car key) :tile) return (second key)
          do (setf key (car key)))))

(defun visibility-parent-bounds (coordinate first end)
  "Union actual child bounds, not nominal tile dimensions: trees, houses and
   modded mesh instances may extend arbitrarily beyond their tile. FIRST through
   END is an immutable contiguous run ordered as in the original render list."
  (let ((cached (gethash coordinate *visibility-tile-cache*)))
    (when cached
      (let ((prior (car cached)) (cursor first))
        (loop while (and (not (eq cursor end)) prior (eq (car cursor) (car prior)))
              do (setf cursor (cdr cursor) prior (cdr prior)))
        (when (and (eq cursor end) (null prior))
          (return-from visibility-parent-bounds (cdr cached)))))
    ;; Use double endpoints to avoid shrinking the union through float rounding.
    (let ((aabb (make-array 6 :element-type 'double-float)))
      (loop for cursor = first then (cdr cursor)
            until (eq cursor end)
            for first-p = t then nil
            do (let* ((bounds (packed-batch-bounds (car cursor)))
                      (c (car bounds)) (e (cdr bounds)))
                 (flet ((axis (idx center extent)
                          (let* ((m (float center 1d0)) (r (float extent 1d0))
                                 (lo (- m r)) (hi (+ m r)))
                            (setf (aref aabb idx) (if first-p lo (min lo (aref aabb idx)))
                                  (aref aabb (+ idx 3)) (if first-p hi (max hi (aref aabb (+ idx 3))))))))
                   (axis 0 (v3-x c) (v3-x e))
                   (axis 1 (v3-y c) (v3-y e))
                   (axis 2 (v3-z c) (v3-z e)))))
      ;; A global but strictly bounded CPU cache contains no GL handles.
      (when (>= (hash-table-count *visibility-tile-cache*) 256)
        (clrhash *visibility-tile-cache*))
      (setf (gethash coordinate *visibility-tile-cache*)
            (cons (loop for cursor = first then (cdr cursor)
                        until (eq cursor end) collect (car cursor)) aabb))
      aabb)))

(defun visibility-parent-relation (bounds planes)
  "Return :OUTSIDE, :INSIDE or :INTERSECT. A generous scaled error band
   sends boundary cases back to the original single-float leaf tests, preserving
   both near-plane edges and legacy order, even at large coordinates."
  (declare (type (simple-array double-float (6)) bounds))
  (let ((all-inside t))
    (dolist (plane planes)
      (let* ((x (float (v4-x plane) 1d0))
             (y (float (v4-y plane) 1d0))
             (z (float (v4-z plane) 1d0))
             (w (float (v4-w plane) 1d0))
             (minx (* x (aref bounds (if (minusp x) 3 0))))
             (maxx (* x (aref bounds (if (minusp x) 0 3))))
             (miny (* y (aref bounds (if (minusp y) 4 1))))
             (maxy (* y (aref bounds (if (minusp y) 1 4))))
             (minz (* z (aref bounds (if (minusp z) 5 2))))
             (maxz (* z (aref bounds (if (minusp z) 2 5))))
             (error-band (* 4d-6 (+ 1d0 (abs w)
                                    (max (abs minx) (abs maxx))
                                    (max (abs miny) (abs maxy))
                                    (max (abs minz) (abs maxz)))))
             (min-value (+ w minx miny minz))
             (max-value (+ w maxx maxy maxz)))
        (when (< max-value (- error-band))
          (return-from visibility-parent-relation :outside))
        (unless (> min-value error-band) (setf all-inside nil))))
    (if all-inside :inside :intersect)))

(defun visible-pass-batches (batches matrix &key shadow)
  (let* ((planes (frustum-planes matrix)) (result nil)
         (hierarchy (and *hierarchical-visibility*
                         (or (eq *hierarchical-visibility* :force)
                             (nthcdr (1- +hierarchy-min-batches+) batches))))
         (parent-tests 0) (leaf-tests 0) (skipped 0))
    (declare (type fixnum parent-tests leaf-tests skipped))
    ;; Avoid extra tile-key decoding and parent-cache bookkeeping when the
    ;; flat scan is already cheap. Dense forests/villages amortize hierarchy.
    (unless hierarchy
      (setf *visibility-parent-tests* 0 *visibility-skipped-leaves* 0)
      (let ((visible (remove-if-not
                       (lambda (b)
                         (if (member (batch-material b) '(:toon :terrain))
                             (progn (incf leaf-tests) (visible-opaque-p b planes))
                             (not shadow)))
                       batches)))
        (setf *visibility-leaf-tests* leaf-tests)
        (return-from visible-pass-batches visible)))
    (labels ((leaf (b)
               (if (member (batch-material b) '(:toon :terrain))
                   (progn (incf leaf-tests)
                          (when (visible-opaque-p b planes) (push b result)))
                   (unless shadow (push b result)))))
      (loop for cursor = batches then end
            while cursor
            for b = (car cursor)
            for coordinate = (visibility-tile-coordinate b)
            for end = (cdr cursor)
            do (if (not coordinate)
                   (leaf b)
                   (let ((count 1))
                     (loop while (and end (equal coordinate (visibility-tile-coordinate (car end))))
                           do (incf count) (setf end (cdr end)))
                     ;; A parent is cheaper only if it amortizes several child tests.
                     (let ((relation (if (< count 4) :intersect
                                         (progn (incf parent-tests)
                                                (visibility-parent-relation
                                                 (visibility-parent-bounds coordinate cursor end) planes)))))
                       (ecase relation
                         (:outside (incf skipped count))
                         (:inside
                          (incf skipped count)
                          (loop for p = cursor then (cdr p) until (eq p end)
                                do (push (car p) result)))
                         (:intersect
                          (loop for p = cursor then (cdr p) until (eq p end)
                                do (leaf (car p)))))))))
      (setf *visibility-parent-tests* parent-tests *visibility-leaf-tests* leaf-tests
            *visibility-skipped-leaves* skipped)
      (nreverse result))))

;;;; R40: geometry submission governor. Immutable frame protocol and source
;;;; simulation stay untouched. Budgeting occurs AFTER independent visibility
;;;; and BEFORE static-tile merging and GPU residency.
(defstruct render-pressure
  (cost 0f0 :type single-float) (gpu 0f0 :type single-float)
  (slow 0f0 :type single-float) (fast 0f0 :type single-float)
  (age 0f0 :type single-float) (level 0 :type fixnum))
(defvar *render-pressure* (make-render-pressure))
(defun render-budget-governor-update (state dt cost &optional (gpu 0f0) (thermal -1) (enabled t))
  "Exact C governor thresholds; cost is observed wall milliseconds, optional
GPU time is a separate sample rather than inferred from presentation."
  (unless enabled
    (setf (render-pressure-cost state) 0f0 (render-pressure-gpu state) 0f0
          (render-pressure-slow state) 0f0 (render-pressure-fast state) 0f0
          (render-pressure-age state) 0f0 (render-pressure-level state) 0)
    (return-from render-budget-governor-update 0))
  (let* ((dt (clampf (float dt 1f0) 0f0 .25f0))
         (cost (if (> cost 0) (float cost 1f0) 33f0))
         (blend (min 1f0 (* dt 4f0))))
    (setf (render-pressure-cost state)
          (if (plusp (render-pressure-cost state))
              (lerpf (render-pressure-cost state) cost blend) cost))
    (when (plusp gpu)
      (setf (render-pressure-gpu state)
            (if (plusp (render-pressure-gpu state))
                (lerpf (render-pressure-gpu state) (float gpu 1f0) blend)
                (float gpu 1f0))))
    (let* ((stress (max (render-pressure-cost state) (render-pressure-gpu state)))
           (floor (cond ((>= thermal 3) 2) ((= thermal 2) 1) (t 0))))
      (setf (render-pressure-level state) (max floor (render-pressure-level state)))
      (cond ((or (> stress 48f0) (>= thermal 2))
             (incf (render-pressure-slow state) dt) (setf (render-pressure-fast state) 0f0)
             (when (and (>= (render-pressure-slow state) (cond ((> stress 85f0) .8f0) ((> stress 60f0) 1.4f0) (t 2.5f0)))
                        (< (render-pressure-level state) 3))
               (incf (render-pressure-level state))
               (setf (render-pressure-slow state) 0f0 (render-pressure-age state) 0f0)))
            ((and (< stress 33.5f0) (< thermal 2))
             (incf (render-pressure-fast state) dt) (setf (render-pressure-slow state) 0f0)
             (when (and (> (render-pressure-fast state) 15f0) (> (render-pressure-age state) 15f0)
                        (> (render-pressure-level state) floor))
               (decf (render-pressure-level state))
               (setf (render-pressure-fast state) 0f0 (render-pressure-age state) 0f0)))
            (t (setf (render-pressure-fast state) 0f0 (render-pressure-slow state) 0f0))))
    (incf (render-pressure-age state) dt)
    (render-pressure-level state)))

(defun render-budget-limits (profile mobile &optional (level 0))
  "Values: scenery, actor, effect, and shadow triangles. C parity for mobile
low/performance budgets; desktop budgets allow a richer whole scene."
  (let ((p (max 0 (min 3 level))))
    (if mobile
        (values (aref (case profile (:low-end #(28000 22000 17000 13000))
                                   (:performance #(45000 33000 24000 17500))
                                   (:balanced #(80000 60000 45000 33000))
                                   (t #(120000 95000 70000 45000))) p)
                (aref #(38333 32000 26000 21000) p)
                (aref #(14000 12000 10000 8000) p)
                (if (zerop p) 50000 30000))
        (case profile
          (:low-end (values 75000 100000 24000 80000))
          (:performance (values 120000 140000 38000 120000))
          (:balanced (values 260000 180000 50000 200000))
          (otherwise (values 500000 300000 80000 350000))))))

(defun budget-batch-root (key)
  "The prefix of a model-parts key, through any LOD/seed wrappers."
  (loop while (consp key)
        when (eq (car key) :entity) return key
        when (eq (car key) :tile) return key
        do (setf key (car key))
        finally (return key)))
(defun budget-key-contains-p (key marker)
  (or (eq key marker) (and (consp key) (some (lambda (part) (budget-key-contains-p part marker)) key))))

(defun budget-vegetation-key-p (key)
  "Only tagged vegetation is discretionary. Legacy packs predate the tag and
   retain SCENERY-* keys; recognize the known vegetation primitive prefixes,
   never infer that an unknown or custom authored asset is disposable."
  (or (budget-key-contains-p key :vegetation)
      (if (consp key)
          (some #'budget-vegetation-key-p key)
          (and (symbolp key)
               (let ((name (symbol-name key)))
                 (some (lambda (prefix) (eql (search prefix name) 0))
                       '("SCENERY-CROWN-" "SCENERY-TRUNK-" "SCENERY-PINE-" "SCENERY-TUFT-"
                         "SCENERY-BLADE-" "SCENERY-BOULDER-" "SCENERY-MUSHROOM-")))))))

(defun budget-fixed-root-p (root)
  "Preserve the puzzle/settlement silhouette, not merely an arbitrary radius
   of anonymous opaque geometry. Entity groups use the same source kind keys
   regardless of LOD, seed or packed-stream wrappers."
  (if (and (consp root) (eq (car root) :entity))
      (member (second root) '(:lantern :accord-lantern :fragment :withered :sprout :stone :plinth
                              :frontier-house :frontier-stall :village-hall :village-garden
                              :village-gate :village-well :village-lantern :village-bench
                              :arena :world-body :pool :shrine :witness :dojo :heritage-site
                              :border-camp :railway-station :bell :ruin :cave))
      (member root '(:opening-architecture :bell-court-witnesses :pillars :pillar-trims :floors
                     :graded-road :built-road :road-projects :city-construction
                     :rail-bed :rail-ties :rail-steel :rail-bridge-piers :ruin-dynamic))))

(defun budget-batch-category (b root tile)
  (cond ((member (batch-material b) '(:terrain :water)) :terrain)
        ((and tile (budget-vegetation-key-p root)) :scenery)
        ((or tile (budget-fixed-root-p root)) :fixed)
        ((eq (batch-material b) :toon) :actor)
        (t :effect)))

(defun budget-ground-distance2 (b focus)
  (let* ((bounds (packed-batch-bounds b)) (c (car bounds)) (e (cdr bounds))
         (dx (max 0f0 (- (abs (- (v3-x c) (v3-x focus))) (v3-x e))))
         (dz (max 0f0 (- (abs (- (v3-z c) (v3-z focus))) (v3-z e)))))
    (+ (* dx dx) (* dz dz))))
(defun budget-batch-triangles (b)
  (* (batch-count b) (mesh-triangle-count (batch-mesh b))))
(defstruct budget-group key category (distance most-positive-single-float) (triangles 0)
  important (order 0) batches)
(defun budget-pass-batches (batches focus profile mobile &key shadow (level (if mobile (render-pressure-level *render-pressure*) 0)))
  "Return selected immutable batches and counters. Complete groups, never
individual anatomical pieces, are admitted nearest first. Terrain coverage,
water, the player, nearby actors, authored roads/props within 48m and the current vegetation chunk are retained
even if they exhaust the discretionary budget. Shadow uses a strict separate
limit and may draw a caster outside the camera frustum."
  (multiple-value-bind (scenery-limit actor-limit effect-limit shadow-limit)
      (render-budget-limits profile mobile level)
    (let ((groups (make-hash-table :test #'equal)) (ordered nil) (selected (make-hash-table :test #'eq))
          (scenery 0) (fixed 0) (actors 0) (effects 0) (terrain 0) (shadows 0) (dropped 0) (culled-triangles 0)
          (important 0) (ordinal 0))
      (dolist (b batches)
        (let* ((root (budget-batch-root (batch-key b)))
               (tile (and (consp root) (eq (car root) :tile) (second root)))
               (category (budget-batch-category b root tile))
               (key (cond (tile (list category tile)) ((eq category :terrain) (list category (batch-key b))) (t (list category root))))
               (distance (budget-ground-distance2 b focus))
               (hero (member root '(:tanuki :cho)))
               (essential (or (and (not shadow) (eq category :terrain)) hero
                              (and (eq category :fixed) (<= distance (* 48f0 48f0)))
                              (and (eq category :scenery) tile (equal tile (list (floor (v3-x focus) 24) (floor (v3-z focus) 24))))
                              (and (eq category :actor) (< distance (* 15f0 15f0)))
                              (and (eq category :effect) (< distance (* 30f0 30f0)))))
               (g (or (gethash key groups)
                      (let ((g (make-budget-group :key key :category category :order ordinal)))
                        (incf ordinal) (push g ordered) (setf (gethash key groups) g)))))
          (incf (budget-group-triangles g) (budget-batch-triangles b))
          (setf (budget-group-distance g) (min distance (budget-group-distance g))
                (budget-group-important g) (or essential (budget-group-important g)))
          (push b (budget-group-batches g))))
      ;; Stable ordering within equally distant groups; source draw order is
      ;; restored afterwards (including translucent effects).
      (setf ordered (stable-sort (nreverse ordered)
          (lambda (a b)
            (let ((ia (budget-group-important a)) (ib (budget-group-important b)))
              (cond ((not (eq (not (null ia)) (not (null ib)))) ia)
                    ((and shadow (not (eq (budget-group-category a) (budget-group-category b))))
                     (< (position (budget-group-category a) '(:actor :fixed :scenery :terrain :effect))
                        (position (budget-group-category b) '(:actor :fixed :scenery :terrain :effect))))
                    (t (< (budget-group-distance a) (budget-group-distance b))))))))
      (dolist (g ordered)
        (let* ((n (budget-group-triangles g)) (cat (budget-group-category g))
               (used (ecase cat (:terrain terrain) (:scenery scenery) (:fixed fixed) (:actor actors) (:effect effects)))
               (limit (ecase cat (:terrain most-positive-fixnum) (:scenery scenery-limit) (:fixed scenery-limit) (:actor actor-limit) (:effect effect-limit)))
               (keep (if shadow (<= (+ shadows n) shadow-limit)
                         (or (budget-group-important g) (<= (+ used n) limit)))))
          (if keep
              (progn
                (when (budget-group-important g) (incf important n))
                (if shadow (incf shadows n)
                    (ecase cat (:terrain (incf terrain n)) (:scenery (incf scenery n)) (:fixed (incf fixed n)) (:actor (incf actors n)) (:effect (incf effects n))))
                (dolist (b (budget-group-batches g)) (setf (gethash b selected) t)))
              (progn (incf dropped (length (budget-group-batches g))) (incf culled-triangles n)))))
      (values (remove-if-not (lambda (b) (gethash b selected)) batches)
              (if shadow
                  (list :budget-shadow-limit shadow-limit :budget-shadow-triangles shadows
                        :budget-shadow-culled dropped :budget-shadow-triangles-culled culled-triangles)
                  (list :budget-pressure level :budget-scenery-limit scenery-limit :budget-scenery-triangles scenery
                        :budget-fixed-triangles fixed :budget-actor-limit actor-limit :budget-actor-triangles actors
                        :budget-effect-limit effect-limit :budget-effect-triangles effects
                        :budget-terrain-triangles terrain :budget-protected-triangles important
                        :budget-scene-culled dropped :budget-scene-triangles-culled culled-triangles))))))
