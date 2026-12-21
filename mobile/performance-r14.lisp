;;;; R14 — prepare terrain contact data once per articulated mesh.
;;;; Collision height is still the original triangle + crowned road + ruin floor.
(in-package :tanuki)
(defstruct contact-road
  (ax 0f0 :type single-float) (az 0f0 :type single-float)
  (dx 0f0 :type single-float) (dz 0f0 :type single-float)
  (area 0f0 :type single-float) (half 0f0 :type single-float)
  (rise 0f0 :type single-float) (staged nil))
(defvar *support-position-cache* (make-hash-table :test #'eq))
(defvar *r14-road-data* (make-hash-table :test #'eq :weakness :key))
(defun r14-prepare-road (segment)
  (or (gethash segment *r14-road-data*)
      (destructuring-bind (ax az bx bz half kind mat &optional key stage) segment
        (declare (ignore mat key))
        (let* ((dx (- (float bx 1f0) (float ax 1f0)))
               (dz (- (float bz 1f0) (float az 1f0)))
               (rise (case stage (1 .046f0) (2 .105f0) (3 .165f0)
                         (otherwise (case kind (:plaza .19f0) (:main .18f0)
                                         ((:side :cross) .15f0) (otherwise .12f0))))))
          (setf (gethash segment *r14-road-data*)
                (make-contact-road :ax (float ax 1f0) :az (float az 1f0)
                  :dx dx :dz dz :area (+ (* dx dx) (* dz dz))
                  :half (float half 1f0) :rise rise :staged stage))))))
(defun r14-road-rise (r x z)
  "Equivalent to ROAD-SEGMENT-RISE before the global protected-area mask."
  (declare (type contact-road r) (type single-float x z))
  (let* ((dx (contact-road-dx r)) (dz (contact-road-dz r))
         (px (- x (contact-road-ax r))) (pz (- z (contact-road-az r)))
         (dot (+ (* px dx) (* pz dz)))
         (axial (/ dot (max .00001f0 (contact-road-area r))))
         (f (max 0f0 (min 1f0 (/ dot (max .0001f0 (contact-road-area r))))))
         (a (- x (+ (contact-road-ax r) (* f dx))))
         (b (- z (+ (contact-road-az r) (* f dz))))
         (d2 (+ (* a a) (* b b))) (half (contact-road-half r)))
    (declare (type single-float dx dz px pz dot axial f a b d2 half))
    (if (or (and (contact-road-staged r) (or (< axial -.0001f0) (> axial 1.0001f0)))
            (>= d2 (* half half))) 0f0
        (let ((f (/ (sqrt d2) half)))
          (* (contact-road-rise r) (- 1f0 (* .30f0 f f))
             (- 1f0 (smoothstep .78f0 1f0 f)))))))
(defun roadbed-height-offset (x z &optional (grid (roadbed-grid)))
  ;; No temporary point lists, no repeated ruin protection scan per candidate.
  (let ((height 0f0) (x (float x 1f0)) (z (float z 1f0)))
    (declare (type single-float x z height))
    (dolist (s (gethash (cons (floor x 24f0) (floor z 24f0)) grid))
      (setf height (max height (r14-road-rise (r14-prepare-road s) x z))))
    (if (and (plusp height) (roadbed-protected-p x z)) 0f0 height)))

(defun r14-contact-roads (grid lx lz hx hz)
  "Every raised road that might touch the transformed mesh AABB."
  (let* ((ix (floor lx 24f0)) (jx (floor hx 24f0))
         (iz (floor lz 24f0)) (jz (floor hz 24f0))
         ;; Tiny limb footprints normally touch only one road cell.
         (seen (unless (and (= ix jx) (= iz jz)) (make-hash-table :test #'eq)))
         (roads nil))
    (loop for i from ix to jx do
      (loop for j from iz to jz do
        (dolist (segment (gethash (cons i j) grid))
          (unless (and seen (gethash segment seen))
            (when seen (setf (gethash segment seen) t))
            (destructuring-bind (ax az bx bz half &rest rest) segment
              (declare (ignore rest))
              (when (and (<= (- (min ax bx) half) hx) (>= (+ (max ax bx) half) lx)
                         (<= (- (min az bz) half) hz) (>= (+ (max az bz) half) lz))
                (push (r14-prepare-road segment) roads)))))))
    roads))
(defun r14-ruin-overlap-p (lx lz hx hz)
  (some (lambda (d)
          (let ((x (getf d :x)) (z (getf d :z)))
            (and (<= (- x +ruin-floor-half-width+) hx) (>= (+ x +ruin-floor-half-width+) lx)
                 (<= (- z +ruin-floor-half-length+) hz) (>= (+ z +ruin-floor-half-length+) lz))))
        +ruins+))

(defun r14-contact-height (terrain cx cz rx rz)
  "Return a local exact support sampler. Use the untouched custom sampler for non-stock maps."
  (let ((pack *mobile-stream*) (base (terrain-visual-height-fn terrain)))
    (if (not (and pack base (stream-terrain-p terrain pack)))
        (terrain-height-fn terrain)
        (let* ((cell (when (fboundp 'r15-terrain-cell) (r15-terrain-cell terrain cx cz rx rz)))
               (base (if (fboundp 'r15-contact-base) (r15-contact-base terrain cx cz rx rz cell) base))
               (lx (- cx rx .001f0)) (lz (- cz rz .001f0))
               (hx (+ cx rx .001f0)) (hz (+ cz rz .001f0))
               (roads (r14-contact-roads (or (terrain-road-grid terrain) (roadbed-grid)) lx lz hx hz))
               (ruin (r14-ruin-overlap-p lx lz hx hz)))
          (cond
            ((and (null roads) (not ruin))
             (values base (when (and cell (tenth cell) (fboundp 'r23-cell-plane))
                            (r23-cell-plane terrain cx cz cell))))
            (t (lambda (x z)
                 (declare (type single-float x z))
                 (let ((rise 0f0))
                   (declare (type single-float rise))
                   (dolist (r roads)
                     (setf rise (max rise (r14-road-rise r x z))))
                   (when (and (plusp rise) (roadbed-protected-p x z)) (setf rise 0f0))
                   (max (+ (funcall base x z) rise)
                        (if ruin (or (ruin-floor-level-at x z) most-negative-single-float)
                            most-negative-single-float))))))))))

(defun r14-support-vertex-depth (verts mat near flat sampler &optional (stride +vertex-floats+))
  "Exact mesh scan with unboxed math and invariant matrix columns hoisted."
  (declare (type (simple-array single-float (*)) verts mat)
           (type single-float near) (type function sampler) (type fixnum stride))
  (let ((deep 0f0) (mx0 (aref mat 0)) (mx1 (aref mat 1)) (mx2 (aref mat 2))
        (my0 (aref mat 4)) (my1 (aref mat 5)) (my2 (aref mat 6))
        (mz0 (aref mat 8)) (mz1 (aref mat 9)) (mz2 (aref mat 10))
        (cx (aref mat 12)) (cy (aref mat 13)) (cz (aref mat 14))
        (limit (+ near .04f0)))
    (declare (type single-float deep mx0 mx1 mx2 my0 my1 my2 mz0 mz1 mz2 cx cy cz limit))
    (loop for i fixnum from 0 below (length verts) by stride
          for x = (aref verts i) for y = (aref verts (+ i 1)) for z = (aref verts (+ i 2))
          for wy single-float = (+ cy (* x mx1) (* y my1) (* z mz1))
          when (< wy limit)
            do (setf deep
                     (max deep
                          (- (if flat near
                                 (funcall sampler (+ cx (* x mx0) (* y my0) (* z mz0))
                                                  (+ cz (* x mx2) (* y my2) (* z mz2)))) wy))))
    deep))

;;;; Profiling budget. Only a handful of timer reads per scene. Kept locally
;;;; and shown in a compact diagnostic overlay.
(defvar *r14-view-costs* (make-hash-table :test #'eq))
(defmacro r14-timed (category form)
  (let ((start (gensym "START")))
    `(let ((,start (get-internal-real-time)))
       (prog1 ,form
         (incf (gethash ,category *r14-view-costs* 0)
               (- (get-internal-real-time) ,start))))))
(defun r14-view-ms (category)
  (/ (* 1000f0 (gethash category *r14-view-costs* 0)) internal-time-units-per-second))

;;;; Render-only cache for passive, immutable entity snapshots. The simulation
;;;; still runs normally; a change to an entity, world terrain or visual flags
;;;; invalidates the cache immediately. Moving combatants never use this cache.
(defvar *r14-entity-parts-cache* (make-hash-table :test #'eql))
(defvar *r14-entity-batch-cache* (make-hash-table :test #'eq))
(defvar *r14-camera* nil)
(defvar *r24-static-prop-cache* (make-hash-table :test #'eql))
(defvar *r24-opaque-prop-batches* (make-hash-table :test #'eq))

(defun r24-prop-settled-p (g e)
  (let ((age (- (game-time g) (entity-prop e :changed -100f0))))
    (case (entity-kind e)
      ((:stone :plinth) t)
      (:lantern (or (not (entity-prop e :lit)) (>= age 1f0)))
      (:sprout (or (not (entity-prop e :bloom)) (>= age 1f0)))
      (otherwise nil))))

(defun r24-prop-glow (kind now)
  (case kind
    (:stone (+ .8f0 (* .3f0 (sin (* now 2f0)))))
    (:plinth (+ .6f0 (* .3f0 (sin (* now 2.5f0)))))
    (:lantern (+ 2.4f0 (* .5f0 (sin (* now 9f0)))))
    (otherwise nil)))

(defun r24-retained-prop (g e distance flags)
  (let* ((id (entity-id e)) (kind (entity-kind e)) (now (game-time g))
         (bucket (floor distance 3f0))
         (cache (gethash id *r24-static-prop-cache*))
         (parts (if (and cache (eq e (first cache)) (eq (game-terrain g) (second cache))
                         (eq (game-registry g) (third cache)) (equal flags (fourth cache))
                         (= bucket (fifth cache)))
                    (sixth cache)
                    (let ((new (storybook-parts (organic-lod-parts (grounded-entity-parts g e) distance))))
                      (when (> (hash-table-count *r24-static-prop-cache*) 512) (clrhash *r24-static-prop-cache*))
                      (setf (gethash id *r24-static-prop-cache*)
                            (list e (game-terrain g) (game-registry g) flags bucket new))
                      new)))
         (glow (r24-prop-glow kind now)))
    ;; Animate emissive values without recreating the immutable opaque model.
    ;; The shader still handles wind sway for the retained stem/leaf meshes.
    (if (null glow) parts
        (mapcar (lambda (part)
                  (if (member (model-part-material part) '(:glow :ribbon))
                      (let* ((inst (model-part-inst part)) (params (draw-inst-params inst)))
                        (model-part-with part :inst (draw-inst-with inst
                          :params (v4 glow (v4-y params) (v4-z params) (v4-w params)))))
                      part))
                parts))))

(defun r24-packed-prop-kind (g kind groups)
  ;; Separate static opaque instances from exact animated lights. Each material
  ;; keeps its original entity order and batch key; only the light data changes.
  (let* ((solid (mapcar (lambda (group) (remove-if-not (lambda (p) (eq (model-part-material p) :toon)) group)) groups))
         (other (loop for group in groups
                      append (remove-if (lambda (p) (eq (model-part-material p) :toon)) group)))
         (prior (gethash kind *r24-opaque-prop-batches*))
         (opaque
           (if (and prior (eq (game-meshes g) (first prior)) (eq (game-surfaces g) (second prior))
                    (equal solid (third prior)))
               (fourth prior)
               (let ((batches (model-parts->batches (list :entity kind) (game-meshes g)
                                  (loop for group in solid append (copy-list group))
                                  :outline 2.2f0 :surfaces (game-surfaces g))))
                 (setf (gethash kind *r24-opaque-prop-batches*)
                       (list (game-meshes g) (game-surfaces g) solid batches))
                 batches))))
    (append (copy-list opaque)
            (model-parts->batches (list :entity kind) (game-meshes g) other
                                  :outline 2.2f0 :surfaces (game-surfaces g)))))

(defun r14-visual-entity-parts (g e distance)
  (let* ((kind (entity-kind e))
         (passive (and (eq (game-mode g) :explore)
                   (not (registry-foe (game-registry g) kind))
                   (not (military-soldier-p e))
                   (eq (registry-model (game-registry g) kind) (registry-model (base-mod-registry) kind))
                   (member kind '(:lantern :accord-lantern :fragment :withered :sprout :stone
                     :frontier-house :frontier-stall :village-hall :village-garden :village-gate
                     :village-well :frontier-folk :frontier-hare :frontier-bird :eco-forage :eco-spring :wisp
                     :arena :world-body :pool :shrine :witness :dojo))))
         (id (entity-id e))
         (now (game-time g))
         (bucket (floor distance 3f0))
         (world (game-world g))
         (flags (list (world-flag world :life-enabled) (game-solved g)
                      (world-flag world :civic-destroyed-circles) (world-flag world :open-building-doors)))
         (entry (and passive (gethash id *r14-entity-parts-cache*))))
    (if (and entry (eq e (first entry)) (eq (game-terrain g) (second entry))
             (eq (game-registry g) (third entry)) (equal flags (fourth entry))
             (= bucket (fifth entry)) (<= (sixth entry) now)
             (< (- now (sixth entry)) (if (< distance 12f0) .16f0 .30f0)))
        (seventh entry)
        (let ((parts (if (and passive (r24-prop-settled-p g e)
                                   (not (civic-destroyed-p e)) (not (entity-prop e :civic-planned))
                                   (not (entity-prop e :npc)))
                              (r24-retained-prop g e distance flags)
                              (storybook-parts (organic-lod-parts (grounded-entity-parts g e) distance)))))
          (when passive
            (when (> (hash-table-count *r14-entity-parts-cache*) 512)
              (clrhash *r14-entity-parts-cache*))
            (setf (gethash id *r14-entity-parts-cache*)
                  (list e (game-terrain g) (game-registry g) flags bucket now parts)))
          parts))))
(defun r14-packed-kind (g kind groups)
  "Stable packed instances are reused when the immutable part-list signatures match."
  (let ((prior (gethash kind *r14-entity-batch-cache*)))
    (if (and prior (eq (game-meshes g) (first prior)) (eq (game-surfaces g) (second prior))
             (equal groups (third prior)))
        (copy-list (fourth prior))
        (let ((batches (if (and (member kind '(:stone :sprout :lantern))
                                (eq (registry-model (game-registry g) kind) (registry-model (base-mod-registry) kind)))
                           (r24-packed-prop-kind g kind groups)
                           (model-parts->batches (list :entity kind) (game-meshes g)
                             (loop for group in groups append (copy-list group))
                             :outline 2.2f0 :surfaces (game-surfaces g)))))
          (when (> (hash-table-count *r14-entity-batch-cache*) 128) (clrhash *r14-entity-batch-cache*))
          (setf (gethash kind *r14-entity-batch-cache*)
                (list (game-meshes g) (game-surfaces g) groups batches))
          (copy-list batches)))))

(defvar *r14-resting-hero* nil)
(defun r14-idle-hero-batches (g)
  ;; Idle animation at 15 Hz only. Any movement, cast, combat or appearance
  ;; change immediately bypasses the cache. Physical position never lags.
  (let* ((p (game-player g)) (now (game-time g)) (world (game-world g))
         (idle (and (eq (game-mode g) :explore)
                    (eq (player-action p) :none) (player-grounded p) (< (player-speed-ratio p) .025f0)))
         (key (list (player-pos p) (player-yaw p) (hero-race world) (main-discipline world)
                    (gear-outfit world) (game-terrain g) (game-meshes g)))
         (prior *r14-resting-hero*))
    (if (and idle prior (equalp key (first prior)) (<= (second prior) now)
             (< (- now (second prior)) (/ 1f0 15f0)))
        (copy-list (third prior))
        (let ((batches (player-batches g)))
          (setf *r14-resting-hero* (and idle (list key now batches)))
          batches))))

(in-package :leaf)
(defun mesh-bounds (mesh)
  "Exact vertex AABB in one typed pass (no NTH, APPLY or per-axis lists)."
  (let ((verts (mesh-data-vertices mesh))
        (lx most-positive-single-float) (ly most-positive-single-float) (lz most-positive-single-float)
        (hx most-negative-single-float) (hy most-negative-single-float) (hz most-negative-single-float))
    (declare (type (simple-array single-float (*)) verts)
             (type single-float lx ly lz hx hy hz))
    (loop for i fixnum from 0 below (length verts) by +vertex-floats+
          for x = (aref verts i) for y = (aref verts (+ i 1)) for z = (aref verts (+ i 2))
          do (setf lx (min lx x) ly (min ly y) lz (min lz z)
                   hx (max hx x) hy (max hy y) hz (max hz z)))
    (values (v3 lx ly lz) (v3 hx hy hz))))
