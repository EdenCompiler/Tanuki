;;;; view.lisp — game state -> FRAME. A pure function: it reads the game, builds an immutable
;;;; description of the picture, and returns it. It never draws and never changes anything.

(in-package :tanuki)

;;; --- Entities and the tanuki ----------------------------------------------------------------------------------------

(defun entity-root (g e)
  "Object-to-world matrix: on the ground (or on the water for :at-water things). Entities with a :yaw
prop (foes, characters) face that way; everything else gets a stable random yaw."
  (let* ((p (entity-pos e))
         ;; Old atlas saves contain absolute spawn height, while the walking
         ;; routine stores relative height. Their feet always belong on ground.
         (offset (if (atlas-npc-id-p (entity-prop e :npc)) 0f0 (v3-y p)))
         (y (+ offset (if (entity-prop e :at-water)
                            *water-level*
                            (terrain-height (game-terrain g) (v3-x p) (v3-z p))))))
    (mat4-mul (mat4-translation (v3 (v3-x p) y (v3-z p)))
              (mat4-rotation-y (or (entity-prop e :yaw) (* 6.28 (unit-float (hash2 (entity-id e) 11))))))))

(defun view-entity (g e)
  "E as the models should see it: stamped with the world clock (:now), which stands still while the
mandala is open, and with :talk when the tanuki is talking to it."
  (let ((talking (and (eq (game-mode g) :talk) (entity-prop e :npc) (eq (getf (game-scene g) :npc) (entity-prop e :npc)))))
    (entity-with-props (heritage-view-entity (game-world g) e) (list :artifact-powered (and (eq (entity-kind e) :artifact-workbench)
                          (artifact-powered-p (game-world g) (entity-prop e :village)))
                              :now (world-clock (game-world g)) :talk (if talking 1.0 0.0)
                              :speaking (if (and talking (not (dialogue-complete-p g))) 1.0 0.0)))))

(defvar *static-entity-parts* (make-hash-table :test #'eq :weakness :key))
(defun entity-parts (g e)
  (when (entity-prop e :civic-planned) (return-from entity-parts nil))
  "Reuse immutable architectural models for unchanged entities; animated and modded models run normally."
  (when (and (eq (entity-kind e) :border-camp) (living-world-p (game-world g)))
    (return-from entity-parts (border-soldier-parts g e (entity-root g e))))
  (when (military-soldier-p e) (return-from entity-parts (military-entity-parts g e (entity-root g e))))
  (when (civic-destroyed-p e) (return-from entity-parts (civic-ruin-parts e (entity-root g e))))
  (unless (civic-resident-present-p (game-world g) e) (return-from entity-parts nil))
  (when (and (eco-wild-p e) (or (world-flag (game-world g) :eco-initialized)
                                  (eco-habitat (game-world g) (entity-prop e :eco-home))))
    (return-from entity-parts (eco-animal-model-parts g e (entity-root g e))))
  (when (eq (entity-kind e) :eco-forage)
    (return-from entity-parts (eco-forage-model (entity-root g e) (/ (eco-stock e) (eco-capacity e)))))
  (when (eq (entity-kind e) :eco-spring)
    (return-from entity-parts (eco-spring-model (entity-root g e) (/ (eco-stock e) (eco-capacity e)))))
  (let* ((kind (entity-kind e))
         (model (registry-model (game-registry g) kind))
         (stock (and model (eq model (registry-model (base-mod-registry) kind))))
         (static (and stock (member kind
                                    '(:frontier-house :frontier-stall :village-hall :village-garden :village-gate))))
         (cached (and static (gethash e *static-entity-parts*))))
    (when model
      (if (and cached (eq (first cached) model) (eq (second cached) (game-terrain g)))
          (copy-list (third cached))
          (let* ((*distant-resident-gait*
                   (and stock (eq kind :frontier-folk)
                        (eq (game-mode g) :explore)
                        (> (xz-distance (entity-pos e) (player-pos (game-player g))) 18f0)))
                 (parts (funcall model
                                (if (and stock (member kind '(:lantern :stone :plinth :sprout :wisp :pool
                                    :fragment :withered :accord-lantern :ocean-landing :frontier-house
                                    :frontier-stall :village-gate :village-garden :village-hall :village-well
                                    :history-monument :history-invention :patron-temple :railway-platform)))
                                    e (view-entity g e))
                                (entity-root g e) (game-time g)
                                (- (game-time g) (entity-prop e :changed -100.0)))))
            (when static (setf (gethash e *static-entity-parts*) (list model (game-terrain g) (copy-list parts))))
            parts)))))

(defun storybook-parts (parts)
  (mapcar (lambda (part)
            (if (and (eq (model-part-material part) :toon) (null (model-part-surface part)))
                (model-part-with part :surface :storybook-default)
                part))
          parts))

(defparameter +organic-lods+
  '((:precision-brick (0.0 :precision-brick) (20.0 :precision-brick-low))
    (:organic-human-head (0.0 :organic-human-head) (12.0 :organic-human-head-low))
    (:organic-hand-l (0.0 :organic-hand-l) (10.0 :organic-hand-l-low))
    (:organic-hand-r (0.0 :organic-hand-r) (10.0 :organic-hand-r-low))
    (:organic-hare-body (0.0 :organic-hare-body) (12.0 :organic-hare-body-low))
    (:organic-bird-body (0.0 :organic-bird-body) (12.0 :organic-bird-body-low))
    (:npc-head-tanuki (0.0 :npc-head-tanuki) (11.0 :npc-head-tanuki-low))
    (:npc-head-fox (0.0 :npc-head-fox) (11.0 :npc-head-fox-low))
    (:npc-head-hare (0.0 :npc-head-hare) (11.0 :npc-head-hare-low))
    (:npc-head-otter (0.0 :npc-head-otter) (11.0 :npc-head-otter-low))
    (:npc-head-frog (0.0 :npc-head-frog) (11.0 :npc-head-frog-low))
    (:npc-head-wolf (0.0 :npc-head-wolf) (11.0 :npc-head-wolf-low))
    (:npc-head-deer (0.0 :npc-head-deer) (11.0 :npc-head-deer-low))))
(defun organic-lod-parts (parts distance)
  ;; Keep the full-resolution model API and Workshop unchanged. Just select
  ;; baked variants for distant gameplay batches; every pose/transform stays.
  (mapcar (lambda (part)
            (let ((levels (rest (assoc (model-part-mesh part) +organic-lods+))))
              (if levels (model-part-with part :mesh (mesh-lod-key distance levels)) part))) parts))

(defun opening-visible-entity-p (g e)
  "Inscribed witness records already have physical monuments. In the focused
   Bell demo, show the combat rings when available, rather than advertising
   dormant battles all across the background. Simulation is unchanged."
  (let ((kind (entity-kind e)))
    (cond ((and (eq kind :border-camp) (not (living-world-p (game-world g)))) nil)
          ((and (eq kind :fragment)
                (member (entity-prop e :frag) '(:witness-first-record :witness-second-record :witness-last-record))) nil)
          ((and (eq kind :arena) (world-flag (game-world g) :witness-demo)
                (eq (entity-prop e :state) :idle))
           (let ((id (entity-prop e :encounter)))
             (and (member id '(:witness-ambush :witness-redactor))
                  (encounter-open-p (registry-encounter (game-registry g) id) (game-world g) (game-solved g)))))
          (t t))))

;;; Ground-contact safety net shared by all animated creature rigs.
;;; The physical root stays at the real floor; articulated meshes can still
;;; protrude below it during crouches, on slopes, or with large feet.
(defvar *support-mesh-bounds* (make-hash-table :test #'eq :weakness :key))
(defun support-mesh-bounds (mesh)
  (or (gethash mesh *support-mesh-bounds*)
      (setf (gethash mesh *support-mesh-bounds*)
            (multiple-value-list (mesh-bounds mesh)))))

(defvar *support-position-cache* (make-hash-table :test #'eq))
(defun support-position-vertices (mesh)
  "The contact solver needs positions only, not normals, UVs or color.
   Cache a compact immutable stream in the original vertex order."
  (let* ((source (mesh-data-vertices mesh)) (n (floor (length source) +vertex-floats+)))
    (declare (type (simple-array single-float (*)) source) (type fixnum n))
    (if (< n 64) (values source +vertex-floats+)
        (values
         (or (gethash mesh *support-position-cache*)
             (let ((packed (make-array (* 3 n) :element-type 'single-float)))
               (declare (type (simple-array single-float (*)) packed))
               (loop for off fixnum from 0 below (length source) by +vertex-floats+
                     for dst fixnum from 0 by 3
                     do (setf (aref packed dst) (aref source off)
                              (aref packed (+ dst 1)) (aref source (+ off 1))
                              (aref packed (+ dst 2)) (aref source (+ off 2))))
               (when (> (hash-table-count *support-position-cache*) 192) (clrhash *support-position-cache*))
               (setf (gethash mesh *support-position-cache*) packed)))
         3))))

(defun r55-support-vertex-depth (vertices stride matrix near sampler)
  "Exact CPU fallback on packed positions, with invariant matrix coefficients
   held in typed locals, no vertex objects or generic terrain dispatch."
  (declare (type (simple-array single-float (*)) vertices matrix)
           (type fixnum stride) (type single-float near) (type function sampler)
           (optimize (speed 3) (safety 1) (debug 1)))
  (let ((a0 (aref matrix 0)) (a1 (aref matrix 1)) (a2 (aref matrix 2))
        (b0 (aref matrix 4)) (b1 (aref matrix 5)) (b2 (aref matrix 6))
        (c0 (aref matrix 8)) (c1 (aref matrix 9)) (c2 (aref matrix 10))
        (tx (aref matrix 12)) (ty (aref matrix 13)) (tz (aref matrix 14))
        (limit (+ near .04f0)) (depth 0f0))
    (declare (type single-float a0 a1 a2 b0 b1 b2 c0 c1 c2 tx ty tz limit depth))
    (loop for i fixnum from 0 below (length vertices) by stride
          for x single-float = (aref vertices i)
          for y single-float = (aref vertices (+ i 1))
          for z single-float = (aref vertices (+ i 2))
          for wy single-float = (+ ty (* x a1) (* y b1) (* z c1))
          when (< wy limit)
            do (let* ((wx (+ tx (* x a0) (* y b0) (* z c0)))
                      (wz (+ tz (* x a2) (* y b2) (* z c2)))
                      (height (float (funcall sampler wx wz) 1f0)))
                 (setf depth (max depth (- height wy)))))
    depth))

(defvar *mobile-support-registry* nil)
(defun support-part-depth (terrain meshes part ground)
  "Maximum visible penetration of this lower-body part. Cheap bounds reject
   high parts; actual vertices (not box corners) resolve the contact."
  (let* ((mesh (pmap-get meshes (model-part-mesh part)))
         (key (and mesh (mesh-data-key mesh)))
         (mesh (or (and *mobile-support-registry* (eq (model-part-material part) :toon)
                        (keywordp key) (not (pmap-has (registry-meshes *mobile-support-registry*) key))
                        (gethash key (lite-stock-meshes))) mesh))
         (mat (draw-inst-matrix (model-part-inst part))))
    (if (or (null mesh)
            (and (> (aref mat 13) (+ ground .65f0))
                 (not (search "SERPENT-TAIL-" (symbol-name (if (symbolp (model-part-mesh part)) (model-part-mesh part) :none))))))
        0f0
      (destructuring-bind (lo hi) (support-mesh-bounds mesh)
        (let* ((ly (+ (aref mat 13)
                      (* (aref mat 1) (if (minusp (aref mat 1)) (v3-x hi) (v3-x lo)))
                      (* (aref mat 5) (if (minusp (aref mat 5)) (v3-y hi) (v3-y lo)))
                      (* (aref mat 9) (if (minusp (aref mat 9)) (v3-z hi) (v3-z lo)))))
               ;; Most villages have a flat terrain pad. Skip any part
               ;; whose entire mesh is already safely above the nearby floor.
               (cx (aref mat 12)) (cz (aref mat 14))
               (rx (+ (* (abs (aref mat 0)) (max (abs (v3-x lo)) (abs (v3-x hi))))
                      (* (abs (aref mat 4)) (max (abs (v3-y lo)) (abs (v3-y hi))))
                      (* (abs (aref mat 8)) (max (abs (v3-z lo)) (abs (v3-z hi))))))
               (rz (+ (* (abs (aref mat 2)) (max (abs (v3-x lo)) (abs (v3-x hi))))
                      (* (abs (aref mat 6)) (max (abs (v3-y lo)) (abs (v3-y hi))))
                      (* (abs (aref mat 10)) (max (abs (v3-z lo)) (abs (v3-z hi))))))
               (contact (when (and *mobile-support-registry* (fboundp 'r14-contact-height))
                          (multiple-value-list (r14-contact-height terrain cx cz rx rz))))
               (sampler (if contact (first contact) (terrain-height-fn terrain)))
               (plane (second contact))
               (half-range (when plane (+ (* rx (abs (second plane))) (* rz (abs (third plane))))))
               ;; For a proven nonflat triangle, the exact maximum over
               ;; the symmetric footprint is its centre plus slope extent.
               ;; This replaces five calls through a heap closure. A tiny
               ;; upper-bound margin only affects rejection, never depth.
               (fast (and half-range (> half-range .0027f0)))
               (h0 (unless fast (funcall sampler cx cz)))
               (h1 (unless fast (funcall sampler (- cx rx) (- cz rz))))
               (h2 (unless fast (funcall sampler (+ cx rx) (- cz rz))))
               (h3 (unless fast (funcall sampler (- cx rx) (+ cz rz))))
               (h4 (unless fast (funcall sampler (+ cx rx) (+ cz rz))))
               (near (if fast (+ (first plane) half-range .00002f0) (max h0 h1 h2 h3 h4)))
               (flat (and (not fast) *mobile-support-registry* (< (- near (min h0 h1 h2 h3 h4)) .005f0)))
               (deep 0f0))
          (when (< ly (+ near .04f0))
            (multiple-value-bind (verts stride)
                (support-position-vertices mesh)
              (declare (type (simple-array single-float (*)) verts) (type fixnum stride))
              (if (and *mobile-support-registry* (fboundp 'r14-support-vertex-depth))
                  (setf deep (if (fboundp 'r15-fast-support-depth)
                                 (r15-fast-support-depth terrain verts mat near flat cx cz rx rz sampler (second contact) (not (null contact)) stride)
                                 (r14-support-vertex-depth verts mat near flat sampler stride)))
                  (setf deep (r55-support-vertex-depth verts stride mat (float near 1f0) sampler)))))
          deep)))))

(defun grounded-creature-parts (g parts pos)
  "Lift the connected pose only by its actual penetration. Do not alter
   colliders, airborne state or limb lengths, and do not snap raised feet down."
  (let* ((*mobile-support-registry* (and (member :leaf-mobile-build *features*)
                                           (eq (settings-graphics (game-settings g)) :low-end)
                                           (game-registry g)))
         (terrain (game-terrain g))
         (ground (terrain-height terrain (v3-x pos) (v3-z pos)))
         (raise (loop for part in parts maximize
                      (support-part-depth terrain (game-meshes g) part ground) into depth
                      finally (return (or depth 0f0)))))
    (if (<= raise .003f0) parts
        (let ((lift (+ raise .003f0)))
          (mapcar (lambda (part)
                    (let* ((inst (model-part-inst part))
                           (mat (draw-inst-matrix inst))
                           ;; Left-multiply a pure Y translation. This also
                           ;; handles a non-affine mod matrix without assuming
                           ;; a particular homogeneous last row.
                           (out (copy-seq mat)))
                      (declare (type (simple-array single-float (*)) mat out))
                      (incf (aref out 1) (* lift (aref mat 3)))
                      (incf (aref out 5) (* lift (aref mat 7)))
                      (incf (aref out 9) (* lift (aref mat 11)))
                      (incf (aref out 13) (* lift (aref mat 15)))
                      (model-part-with part :inst (draw-inst-with inst :matrix out))))
                  parts)))))

(defun life-window-lighting (g building parts)
  "A house has cool glass during the day, and lights up only when occupied at
   night. Static architecture remains cached; only window instances change."
  (let ((w (game-world g)))
    (if (not (and (life-enabled-p w) (room-built-p building))) parts
        (let* ((day (life-daylight (world-clock w)))
               (occupied (some (lambda (e) (and (life-alive-p e) (eql (entity-prop e :life-room) (entity-id building))))
                               (world-of-kind w :frontier-folk)))
               (lit (* (- 1f0 day) (if occupied 1f0 .10f0)))
               (glass (v4-lerp (v4 .30 .47 .54 1f0) (v4 .99 .72 .30 1f0) lit)))
          (mapcar (lambda (part)
                    (let ((mesh (model-part-mesh part)))
                      (if (and (symbolp mesh) (search "ARCHITECT-INSERT-" (symbol-name mesh))
                               (not (search "DOOR" (symbol-name mesh))))
                          (let* ((inst (model-part-inst part)) (params (draw-inst-params inst)))
                            (model-part-with part :inst (draw-inst-with inst :color glass
                                :params (v4 (* lit .65f0) (v4-y params) (v4-z params) (v4-w params)))))
                          part))) parts)))))

(defun grounded-entity-parts (g e)
  (let ((parts (life-window-lighting g e (append (entity-parts g e) (room-visible-parts g e)))) (pos (entity-pos e)))
    (if (and parts (or (entity-prop e :npc) (military-soldier-p e)
                        (and (registry-foe (game-registry g) (entity-kind e)) (foe-alive-p e))))
        (grounded-creature-parts g parts pos)
        parts)))

(defun entity-batches (g)
  (let ((groups (make-hash-table :test #'eq)) (kinds nil)
        (pos (player-pos (game-player g)))
        (planes #+leaf-mobile-build (when (and (member :leaf-mobile-build *features*) (not (intro-active-p g))
                           (eq (game-mode g) :explore))
                  ;; Deliberately wider than the display: never cull a creature
                  ;; which could be visible in a normal or ultrawide viewport.
                  (multiple-value-bind (projection view) (camera-projection-view (or (and (boundp '*r14-camera*) *r14-camera*) (game-camera g)) 3.2f0)
                    (leaf-gl::frustum-planes (mat4-mul projection view)))) #-leaf-mobile-build nil))
    (dolist (e (or (and (boundp '*r15-view-entities*) *r15-view-entities*) (world-entity-list (game-world g))))
      (let ((distance (xz-distance (entity-pos e) pos)))
        (when (and (< distance (gameplay-draw-distance g e)) (opening-visible-entity-p g e)
                   (or (< distance 14f0) (null planes) (not (member (entity-kind e)
                           '(:frontier-folk :frontier-hare :frontier-bird :eco-forage :eco-spring
                             :lantern :accord-lantern :fragment :withered :sprout :stone :wisp)))
                       #+leaf-mobile-build (let* ((p (entity-pos e))
                              (y (+ (v3-y p) (terrain-height (game-terrain g) (v3-x p) (v3-z p)))))
                         (leaf-gl::bounds-visible-p
                           (cons (v3 (v3-x p) (+ y 3f0) (v3-z p)) (v3 9f0 9f0 9f0)) planes))))
          (let ((kind (entity-kind e)))
            (unless (gethash kind groups) (pushnew kind kinds))
            (push (if (and (member :leaf-mobile-build *features*) (fboundp 'r14-visual-entity-parts))
                      (r14-visual-entity-parts g e distance)
                      (storybook-parts (organic-lod-parts (grounded-entity-parts g e) distance)))
                  (gethash kind groups))))))
    (mapcan (lambda (kind)
              (if (and (member :leaf-mobile-build *features*) (fboundp 'r14-packed-kind))
                  (r14-packed-kind g kind (gethash kind groups))
                  (model-part-groups->batches (list :entity kind) (game-meshes g)
                    (gethash kind groups) :outline 2.2f0 :surfaces (game-surfaces g))))
            (nreverse kinds))))

(defun companion-batches (g)
  "Cho the ink-moth circles the tanuki, brighter while she is speaking."
  (let* ((p (game-player g)) (t0 (game-time g)) (a (* t0 1.25)) (pos (player-pos p))
         (speaking (or (and (< t0 (game-toast-until g)) (eql 0 (search "Cho:" (game-toast g))))
                       (and (eq (game-mode g) :talk) (eq :cho (getf (game-scene g) :npc)))))
         (marker (cho-marker g))
         (c (if (member (game-mode g) '(:draw :cast))
                (v3 (+ (v3-x pos) 1.8) (+ (v3-y pos) 3.2) (v3-z pos))
                (v3 (+ (v3-x pos) (* 1.3 (cos a))) (+ (v3-y pos) 2.3 (* 0.25 (sin (* 2.1 a)))) (+ (v3-z pos) (* 1.3 (sin a))))))
         (c (if marker (let* ((dx (- (v3-x marker) (v3-x pos))) (dz (- (v3-z marker) (v3-z pos)))
                               (distance (max .1f0 (sqrt (+ (* dx dx) (* dz dz)))))
                               (fraction (min 1f0 (/ 5f0 distance))))
                          (v3 (+ (v3-x pos) (* dx fraction)) (+ (v3-y pos) 2.2f0 (* .25f0 (sin a)))
                              (+ (v3-z pos) (* dz fraction)))) c))
         (root (mat4-mul (mat4-translation c) (mat4-mul (mat4-rotation-y (- (/ +pi+ 2) a)) (mat4-scaling (v3 +cho-scale+ +cho-scale+ +cho-scale+))))))
    (append (expedition-batches g) (model-parts->batches :cho (game-meshes g) (cho-model root t0 (* 0.9 (sin (* t0 24.0))) (if speaking 1.4 0.2)) :outline 1.0f0 :surfaces (game-surfaces g)))))

(defun swing-batches (g)
  "A crescent of light that trails the claws as they swing (its head leads, its tail dissolves), and a ring of light that opens when the belly drum lands."
  (let* ((p (game-player g)) (time (game-time g)) (action (player-action p)) (prog (player-progress p time)) (pos (player-pos p))
         (meshes (game-meshes g)))
    (case action
      (:slash
       (let* ((spin (= (player-combo p) 3)) (dir (if (= (player-combo p) 2) -1.0 1.0))
              (sweep (saturate (/ (- prog 0.2) 0.5))))
         (when (< 0.0 sweep 1.0)
           ;; the head of the arc is where the claw is; the crescent's own head sits at -X (or +X turned over), so turn it to match
           (let* ((angle (+ (player-yaw p) (if spin (* 6.28 sweep) (* dir (- 1.1 (* 2.2 sweep)))))) (r (if spin 2.5 1.9))
                  (left (< dir 0.0)) (turn (quat-mul (quat-axis-angle (v3 0.0 1.0 0.0) (if left (- angle 1.5708) (+ angle 1.5708)))
                                                     (if left (quat-axis-angle (v3 0.0 0.0 1.0) +pi+) (quat-identity))))
                  (fade (- 1.0 (* 0.5 (smoothstep 0.7 1.0 sweep)))))
             (flet ((arc (scale colour glow melt)
                      (make-draw-inst :matrix (mat4-trs (v3 (v3-x pos) (+ (v3-y pos) 0.8) (v3-z pos)) turn (v3 (* scale r) (* scale r) (* scale r)))
                                      :color colour :params (v4 (* glow fade) melt (float (player-combo p) 1.0) 0.0))))
               (list (batch-of :swing-arc (pmap-get meshes :fx-crescent) :shell (list (arc 1.0 (v4 1.0 0.95 0.7 1.0) 3.4 0.0)))
                     (batch-of :swing-ghost (pmap-get meshes :fx-crescent-wide) :shell (list (arc 1.12 (v4 1.0 0.7 0.35 1.0) 1.6 0.25)))))))))
      (:drum
       (let ((e (saturate (/ (- prog 0.62) 0.3))))
         (when (and (> prog 0.62) (< e 1.0))
           (let ((r (lerpf 0.6 4.8 (smoothstep 0.0 1.0 e))))
             (list (batch-of :swing-ring (pmap-get meshes :fx-ring-wide) :shell
                             (list (make-draw-inst :matrix (mat4-trs (v3 (v3-x pos) (+ 0.15 (v3-y pos)) (v3-z pos)) (quat-identity) (v3 r 1.0 r))
                                                   :color (v4 1.0 0.9 0.6 1.0) :params (v4 (* 3.0 (- 1.0 e)) (* 0.8 e e) 2.0 0.0))))))))))))

(defun claw-contact-batches (g)
  (let* ((p (game-player g)) (time (game-time g)) (progress (player-progress p time)))
    (when (and (eq (player-action p) :slash) (< .20 progress .76) (< (player-combo p) 3))
      (let* ((root (mat4-mul (mat4-translation (player-pos p)) (mat4-rotation-y (player-yaw p))))
             (pose (game-player-pose g))
             (leg (aref (tanuki-leg-solutions root pose (motion-foot-targets g pose))
                        (if (= (player-combo p) 2) 0 1)))
             (hand (if (serpent-p (game-world g)) (serpent-strike-contact root time pose p)
                       (mat4-transform-point root (solved-leg-ankle leg))))
             (fade (window progress .20 .32 .58 .76))
             (angle (+ (player-yaw p) (if (= (player-combo p) 2) -.55 .55))))
        (list (batch-of :claw-contact (pmap-get (game-meshes g) :fx-crescent) :shell
                        (list (make-draw-inst :matrix (mat4-trs hand (quat-axis-angle (v3 0 1 0) angle) (v3 .44 .44 .44))
                                               :color (rgb 1.0 .88 .48)
                                               :params (v4 (* 2.5 fade) (- 1.0 fade) 0.0 .12)))))))))
 
(defun player-model-parts (g)
  (let* ((p (game-player g))
         (root (mat4-mul (mat4-translation (player-pos p)) (mat4-rotation-y (player-yaw p))))
         (pose (game-player-pose g))
         (outfit (append (list :casting (member (game-mode g) '(:draw :cast))
                               :portable-loom (and (eq (main-discipline (game-world g)) :margin)
                                                   (not (margin-apparatus-p g))))
                         (gear-outfit (game-world g))))
         (serpent (serpent-p (game-world g)))
         (parts (if (and serpent (fboundp 'r16-serpent-player-parts)
                         (eq (game-mode g) :explore) (eq (player-action p) :none)
                         (player-grounded p) (< (player-cast01 p) .08f0))
                    (r16-serpent-player-parts g p root pose outfit)
                    (hero-model root (game-time g) pose outfit (hero-race (game-world g)) p
                                (unless serpent (motion-foot-targets g pose))))))
    (grounded-creature-parts g parts (player-pos p))))

(defun player-batches (g)
  (model-parts->batches :tanuki (game-meshes g) (player-model-parts g)
                       :outline 2.6f0 :surfaces (game-surfaces g)))

;;; --- Lineups: the animation sheet and the bestiary ----------------------------------------------------------------------
(defun lineup-frame (items &key (columns 4) (pitch 0.50) (yaw 0.0) (turn 0.55) distance (look-y 0.4) (gap 3.1) (label-lift -0.15) (meshes (game-mesh-catalogue)) (surfaces (game-surface-table)))
  "PURE: ITEMS, a list of (label . function), laid out on a pale floor in a grid with captions. Each
function takes a root matrix and returns model parts. Used for the animation sheet and the bestiary."
  (let* ((rows (ceiling (length items) columns))
         (xs (lambda (i) (* gap (- (mod i columns) (/ (1- columns) 2.0)))))
         (zs (lambda (i) (* gap 0.95 (- (floor i columns) (/ (1- rows) 2.0)))))
         (dist (or distance (+ 6.0 (* 2.5 columns))))
         (eye (v3 (* dist (cos pitch) (sin yaw)) (* dist (sin pitch)) (* dist (cos pitch) (cos yaw))))
         (camera (make-camera :eye eye :target (v3 0.0 look-y 0.0) :fov 0.62))
         (parts (loop for (nil . make) in items for i from 0
                      append (funcall make (mat4-mul (mat4-translation (v3 (funcall xs i) 0.0 (funcall zs i))) (mat4-rotation-y turn))))))
    (multiple-value-bind (proj view) (camera-projection-view camera (/ 1280.0 720.0))
      (make-frame :time 1.0 :camera camera
                  :atmosphere (make-atmosphere :restoration 1.0 :fog-density 0.004)
                  :batches (append (list (batch-of :floor (pmap-get meshes :disc) :toon
                                                   (list (make-draw-inst :matrix (mat4-trs (v3 0 -0.01 0) (quat-identity) (v3 40 1 40)) :color (rgb 0.62 0.58 0.55) :params (v4 0 0 0 0)))))
                                   (model-parts->batches :lineup meshes (storybook-parts parts) :outline 2.2f0 :surfaces surfaces))
                  :postfx (make-postfx :vignette 0.15)
                  :ui (loop for (label . nil) in items for i from 0
                            collect (let* ((p (mat4-transform-point (mat4-mul proj view) (v3 (funcall xs i) label-lift (funcall zs i))))
                                           (sx (* 640.0 (+ 1.0 (v3-x p)))) (sy (* 360.0 (- 1.0 (v3-y p)))))
                                      (ui-text (- sx (/ (ui-text-width label 2) 2)) sy 2 label (v4 1.0 0.95 0.8 1.0))))))))

(defun gallery-frame (&key (names +gallery-poses+) (columns 4) (pitch 0.50) (yaw 0.0) (turn 0.55) distance (look-y 0.4) (gap 3.1))
  "The tanuki in every named pose of the animation system (see ANIMATION.LISP)."
  (lineup-frame (loop for name in names
                      collect (let ((name name))
                                (cons (string-downcase (symbol-name name))
                                      (lambda (root) (tanuki-model root 1.0 (gallery-pose name) '())))))
                :columns columns :pitch pitch :yaw yaw :turn turn :distance distance :look-y look-y :gap gap))

(defun wardrobe-looks ()
  "PURE: (label . outfit) for everything the tanuki can wear: each item of each place on its own, then a few put together."
  (append (loop for slot in (wardrobe-slots)
                append (loop for item in (wardrobe-items slot) unless (eq (item-id item) (wardrobe-default slot))
                             collect (cons (item-name item) (list slot (item-id item)))))
          (list (cons "All together" '(:head :kasa :neck :scarf :hip :lantern))
                (cons "A festival" '(:head :band :neck :bell :hip :gourd)))))

(defun wardrobe-frame (&key (looks (wardrobe-looks)) (columns 3) (pitch 0.22) (yaw 0.0) (turn 0.35) (distance 8.5) (look-y 0.5) (gap 2.0))
  "The tanuki in each of LOOKS (see WARDROBE-LOOKS), one to each, in a row."
  (lineup-frame (loop for (label . outfit) in looks
                      collect (let ((outfit outfit)) (cons label (lambda (root) (tanuki-model root 1.0 (gallery-pose :idle) outfit)))))
                :columns columns :pitch pitch :yaw yaw :turn turn :distance distance :look-y look-y :gap gap))

(defun look-at-phase (phase age &rest props)
  "A foe entity frozen mid-PHASE, AGE seconds into it, for lineups and tests (clock = :now)."
  (let ((e (make-entity :id 1 :kind :imp :pos (v3 0.0 0.0 0.0))))
    (entity-with-props e (append (list :phase phase :phase-at 0.0 :now age :born -5.0 :changed 0.0 :t-windup 0.5 :t-strike 0.3 :t-recover 0.9) props))))

(defun cho-lineup-root (root)
  "ROOT lifted and scaled the way the game draws Cho."
  (mat4-mul root (mat4-mul (mat4-translation (v3 0.0 1.2 0.0)) (mat4-scaling (v3 +cho-scale+ +cho-scale+ +cho-scale+)))))

;;; Leaf's standard shapes, each drawn at a size that shows it off: (label mesh-key scale-x scale-y scale-z lift).
(defparameter +shape-lineup+
  '(("egg" :egg 0.55 0.55 0.55 0.55) ("drop" :drop 0.45 0.45 0.45 0.45) ("dome" :dome 0.7 0.7 0.7 0.0)
    ("frustum" :frustum 0.6 0.9 0.6 0.0) ("pyramid" :pyramid 0.7 0.9 0.7 0.0) ("torus" :torus 0.6 0.6 0.6 0.2)
    ("horn" :horn 0.5 1.3 0.5 0.0) ("claw" :claw 0.6 0.8 0.6 0.0) ("ear" :ear 0.6 0.6 0.35 0.55)
    ("leaf" :leaf 0.8 0.8 0.8 0.3) ("blade" :blade 0.9 1.3 0.9 0.0) ("bean" :bean 0.45 0.45 0.45 0.6)
    ("rock" :rock 0.7 0.55 0.7 0.5) ("tuft" :tuft 1.1 1.3 1.1 0.0)
    ("capsule" :capsule-6.5 0.25 0.25 0.25 0.0) ("bone" :bone-6.5 0.25 0.25 0.25 0.0) ("spike" :spike-6.5 0.25 0.25 0.25 0.0))
  "The shape lineup: one entry per kind of mesh the catalogue offers (the 36 limb meshes are shown by three of their lengths).")

(defun shape-item (entry colour)
  "One lineup ITEM that draws a single catalogue mesh in COLOUR."
  (destructuring-bind (label key sx sy sz lift) entry
    (cons label (lambda (root)
                  (list (make-model-part :mesh key :material :toon
                                         :inst (make-draw-inst :matrix (mat4-mul root (mat4-mul (mat4-translation (v3 0.0 (* 1.5 lift) 0.0))
                                                                                                (mat4-scaling (v3 (* 1.5 sx) (* 1.5 sy) (* 1.5 sz)))))
                                                               :color colour :params (v4 0.0 0.0 0.0 0.0))))))))

(defun creature-lineup (group)
  "ITEMS for LINEUP-FRAME: :foes (every enemy state), :practice (the training scarecrow), :folk (characters and the companion), :world (pickups, trees, rings),
:boss (the Serpent's heads in each phase, with necks, and its body), :rivals (the four duellists in four poses each), :shapes (Leaf's standard meshes, one of each)."
  (flet ((foe (label model phase age &rest props)
           (cons label (let ((look (foe-look (apply #'look-at-phase phase age props))))
                         (lambda (root) (funcall model (foe-root root look) 1.0 look))))))
    (ecase group
      (:foes (list (foe "imp: chase" #'imp-model :chase 2.0) (foe "imp: wind-up" #'imp-model :windup 0.45)
                   (foe "imp: lunge" #'imp-model :strike 0.2) (foe "imp: stunned" #'imp-model :stunned 1.0)
                   (foe "shell: guard" #'shell-model :chase 2.0 :shield t) (foe "shell: wind-up" #'shell-model :windup 0.9 :shield t)
                   (foe "shell: slam" #'shell-model :strike 0.15) (foe "shell: open" #'shell-model :recover 0.8)
                   (foe "spitter: idle" #'spitter-model :chase 2.0) (foe "spitter: wind-up" #'spitter-model :windup 0.8)
                   (foe "spitter: spat" #'spitter-model :recover 0.2) (foe "imp: dying" #'imp-model :dying 0.5)
                   (foe "dash: trot" #'dash-model :chase 2.0) (foe "dash: paws" #'dash-model :windup 0.9)
                   (foe "dash: charge" #'dash-model :strike 0.6) (foe "dash: dazed" #'dash-model :stunned 1.0)
                   (foe "ampersand: idle" #'ampersand-model :chase 2.0) (foe "ampersand: calls" #'ampersand-model :windup 1.2)
                   (foe "ampersand: cast" #'ampersand-model :strike 0.1) (foe "ampersand: stunned" #'ampersand-model :stunned 1.0)
                   (foe "comma: hop" #'comma-model :chase 2.0) (foe "comma: crouch" #'comma-model :windup 0.3)
                   (foe "comma: lunge" #'comma-model :strike 0.15) (foe "comma: stunned" #'comma-model :stunned 1.0)
                   (foe "tilde: sway" #'tilde-model :chase 2.0) (foe "tilde: coil" #'tilde-model :windup 0.4)
                   (foe "tilde: lunge" #'tilde-model :strike 0.2) (foe "tilde: stunned" #'tilde-model :stunned 1.0)
                   (foe "dagger: hover" #'dagger-model :chase 2.0) (foe "dagger: aim" #'dagger-model :windup 0.7)
                   (foe "dagger: fly" #'dagger-model :strike 0.5) (foe "dagger: stunned" #'dagger-model :stunned 1.0)
                   (foe "asterisk: idle" #'asterisk-model :chase 2.0) (foe "asterisk: calls" #'asterisk-model :windup 1.0)
                   (foe "asterisk: cast" #'asterisk-model :strike 0.1) (foe "asterisk: stunned" #'asterisk-model :stunned 1.0)))
      (:rivals (loop for spec in +duelists+
                     append (destructuring-bind (&key name hue model lift kind &allow-other-keys) spec
                              (declare (ignore kind))
                              (loop for (what phase age) in '(("chase" :chase 2.0) ("wind-up" :windup 0.5) ("strike" :strike 0.2) ("stunned" :stunned 1.0))
                                    collect (let ((e (look-at-phase phase age)) (model (symbol-function model)) (hue hue) (lift lift))
                                              (cons (format nil "~(~A~): ~A" name what)
                                                    (lambda (root) (rival-parts e root 1.0 model hue :lift lift))))))))
      (:folk (list (cons "bunbuku" (lambda (root) (bunbuku-model root 1.0 0.0 0.0)))
                   (cons "bunbuku: talking" (lambda (root) (bunbuku-model root 1.3 1.0 0.0)))
                   (cons "bunbuku: the closing parenthesis" (lambda (root) (bunbuku-model root 1.0 0.0 1.0)))
                   (cons "ume" (lambda (root) (ume-model root 1.0 0.0)))
                   (cons "gama" (lambda (root) (gama-model root 1.0 0.0)))
                   (cons "gama: talking" (lambda (root) (gama-model root 1.3 1.0)))
                   (cons "kon" (lambda (root) (kon-model root 1.0 0.0)))
                   (cons "kon: talking" (lambda (root) (kon-model root 1.3 1.0)))
                   (cons "daruma" (lambda (root) (daruma-model root 1.0 0.0)))
                   (cons "daruma: talking" (lambda (root) (daruma-model root 1.3 1.0)))
                   (cons "fukuro" (lambda (root) (fukuro-model root 1.0 0.0)))
                   (cons "fukuro: talking" (lambda (root) (fukuro-model root 1.3 1.0)))
                   (cons "cho" (lambda (root) (cho-model (cho-lineup-root root) 1.0 0.5 0.4)))
                   (cons "cho: wings up" (lambda (root) (cho-model (cho-lineup-root root) 1.0 -0.6 0.4)))))
      (:boss (flet ((head (label phase age &rest props)
                      (cons label (let ((look (foe-look (apply #'look-at-phase phase age props))))
                                    (lambda (root)
                                      (let ((base (mat4-transform-point root (v3 0.0 0.0 0.0))))
                                        (append (head-model (foe-root root look) 1.0 look)
                                                (neck-parts root look 1.0 (v3-x base) (- (v3-z base) 2.5)))))))))
               (list (head "head: idle" :chase 2.0) (head "head: coil" :windup 0.5) (head "head: strike" :strike 0.2)
                     (head "head: gaping" :gaping 1.0) (head "head: stunned" :stunned 1.0)
                     (cons "kakko" (lambda (root) (kakko-model root 1.0 1.0)))
                     (cons "kakko: rising" (lambda (root) (kakko-model root 1.0 0.4))))))
      (:shapes (loop for entry in +shape-lineup+ for i from 0
                     collect (shape-item entry (nth (mod i 5) (list (rgb 0.85 0.55 0.45) (rgb 0.45 0.7 0.55) (rgb 0.55 0.6 0.9) (rgb 0.9 0.8 0.45) (rgb 0.75 0.55 0.8))))))
      (:practice (flet ((dummy (label phase age shield &rest props)
                          (cons label (let ((look (foe-look (apply #'look-at-phase phase age props))))
                                        (lambda (root) (scarecrow-model (foe-root root look) 1.0 look (if shield 1.0 0.0)))))))
                   (list (dummy "scarecrow" :idle 2.0 nil) (dummy "scarecrow: guard up" :idle 2.0 t)
                         (dummy "scarecrow: struck" :idle 2.0 nil :hit-at 1.9) (dummy "scarecrow: dazed" :stunned 1.0 nil :stun-until 3.0))))
      (:world (list (cons "coin" (lambda (root) (coin-model root 1.0 1.0))) (cons "ink" (lambda (root) (ink-drop-model root 1.0 1.0)))
                    (cons "heart" (lambda (root) (heart-model root 1.0 1.0))) (cons "scrap" (lambda (root) (fragment-model root 1.0)))
                    (cons "withered" (lambda (root) (withered-model root 1.0 0.0))) (cons "in bloom" (lambda (root) (withered-model root 1.0 1.0)))
                    (cons "ink blob" (lambda (root) (blob-model root 1.0 1.0)))
                    (cons "ink ring" (lambda (root) (arena-parts root 2.5 :active 1.0 5.0))))))))

;;; --- The mandala in the air ------------------------------------------------------------------------------------------------

(defparameter *mandala-radius* 1.42)

(defun mandala-center (g)
  (let ((pos (player-pos (game-player g))))
    (v3 (v3-x pos) (+ (v3-y pos) 4.1 (* 0.06 (sin (* 2.0 (game-time g))))) (v3-z pos))))

(defun mandala-form (g)
  "The form to draw as rings: the draft while drawing, the running spell while casting."
  (ecase (game-mode g)
    (:draw (preview-form (game-editor g)))
    (:cast (cast-form (main-cast g)))))

(defun kind-color (kind)
  (ecase kind
    (:verb (rgb 1.0 0.78 0.35)) (:noun (rgb 0.4 0.95 0.85)) (:form (rgb 1.0 0.55 0.78)) (:number (rgb 1.0 1.0 1.0))
    (:name (rgb 0.75 0.65 1.0)) (:mine (rgb 0.6 1.0 0.55)) (:other (rgb 0.6 0.6 0.7))))

(defun token-color (registry token &optional mine) (kind-color (token-kind registry token mine)))

(defun mandala-batches (g)
  "Rings and orbs facing the camera above the tanuki; the form being evaluated shines brightest;
a blot adds ink."
  (let* ((form (mandala-form g)) (registry (game-registry g)) (meshes (game-meshes g))
         (layout (if form (mandala-layout form) (list (list :ring 0.0 0.0 1.0 0 nil '()))))
         (editor (game-editor g))
         (spot (and (eq (game-mode g) :draw) form (cursor-path (editor-tokens editor) (cursor-of editor))))
         (focus (and (eq (game-mode g) :cast) (vm-focus (cast-vm (main-cast g)))))
         (blotted (and (eq (game-mode g) :cast) (main-blotted-p g)))
         (yaw (rig-yaw (game-rig g))) (c (mandala-center g)) (big *mandala-radius*)
         (facing (quat-mul (quat-axis-angle (v3 0 1 0) yaw) (quat-axis-angle (v3 1 0 0) (/ +pi+ 2))))
         (rings '()) (orbs '()) (ink '()) (hue (magic-form-hue form)) (mine (mapcar #'first (library (game-world g)))))
    (flet ((at (u v) (v3 (+ (v3-x c) (* u big (cos yaw))) (+ (v3-y c) (* v big)) (- (v3-z c) (* u big (sin yaw))))))
      (dolist (item layout)
        (destructuring-bind (kind x y r a b path) item
          (ecase kind
            (:ring (let* ((hot (and focus (eq b focus))) (depth a) (here (and spot (not (eq spot :none)) (equal path spot))))
                     (push (make-draw-inst :matrix (mat4-trs (at x y) facing (v3 (* r big) 1.0 (* r big)))
                                           :color (cond (blotted (if hot (rgb 0.35 0.1 0.45) (rgb 0.5 0.4 0.6)))
                                                        (hot (hue-rgb hue :a)) (here (rgb 0.85 1.0 1.0))
                                                        (t (v4-lerp (hue-rgb hue :b) (hsv->rgb (+ 0.10 (* 0.07 depth)) 0.65 1.0) .35)))
                                           :params (v4 (cond (hot 1.8) (here 1.5) (t 0.55)) 0.0 (float depth 1.0) 0.0))
                           rings)
                     (when (and blotted hot)
                       (dotimes (i 7)
                         (let ((s (* big r (+ 0.12 (* 0.22 (unit-float (hash2 i 21)))))))
                           (push (make-draw-inst :matrix (mat4-trs (at (+ x (* r (- (unit-float (hash2 i 22)) 0.5))) (+ y (* r (- (unit-float (hash2 i 23)) 0.5))))
                                                                    (quat-identity) (v3 s (* 0.8 s) (* 0.35 s)))
                                                 :color (rgb 0.03 0.02 0.07) :params (v4 0.0 0.0 0.0 0.0))
                                 ink))))))
            (:orb (let* ((hot (and focus (eq b focus))) (here (and spot (not (eq spot :none)) (equal path spot))))
                    (push (make-draw-inst :matrix (mat4-trs (at x y) (quat-identity) (v3 (* 0.48 (if here 1.25 1.0) r big) (* 0.65 (if here 1.25 1.0) r big) (* 0.48 (if here 1.25 1.0) r big)))
                                          :color (if here (rgb 0.9 1.0 1.0) (if hot (hue-rgb hue :a) (token-color registry a mine))) :params (v4 (cond (hot 1.6) (here 1.4) (t 0.65)) 0.0 0.0 0.0))
                          orbs)))))))
    (append (list (batch-of :mandala-rings (pmap-get meshes :fx-brush-circle) :shell rings)
                  (batch-of :mandala-orbs (pmap-get meshes :fx-octa) :shell orbs))
            (let* ((pp (player-pos (game-player g))) (base (v3+ pp (v3 0 .12 0)))
                   (time (game-time g)) (turn (spin-about-y (* .45 time)))
                   (r (if (eq (game-mode g) :cast) 1.75 1.28))
                   (seal (make-draw-inst :matrix (mat4-trs base turn (scaling r 1.0 r))
                                        :color (hue-rgb hue :a) :params (v4 .8 0f0 1f0 0f0))))
              (list (batch-of :mandala-ground (pmap-get meshes :fx-brush-circle) :shell (list seal))
                    (batch-of :mandala-pigment (pmap-get meshes :disc) :ink-seal
                              (list (fourth (shader-mandala-item g hue))))))
            (when ink (list (batch-of :mandala-ink (pmap-get meshes :sphere) :toon ink))))))

(defun loom-batches (g)
  "Close-up of Poko's pocket rigid-heddle loom. The actual frame is only
about forty centimeters wide. Warp yarn wraps rollers; a shuttle passes
through the shed and the finished spell is woven into a growing textile."
  (let* ((meshes (game-meshes g)) (registry (game-registry g))
         (cast (and (eq (game-mode g) :cast) (main-cast g)))
         (tokens (if cast (cast-tokens cast) (editor-tokens (game-editor g))))
         (focus (and cast (vm-focus (cast-vm cast)) (find-token-range tokens (vm-focus (cast-vm cast)))))
         (count (min 30 (length tokens)))
         (cursor (min (max 0 (1- count)) (if focus (car focus) (cursor-of (game-editor g)))))
         (camera (game-camera g))
         (forward (v3-norm (v3- (camera-target camera) (camera-eye camera))))
         (right (v3-norm (v3-cross forward (v3 0 1 0))))
         (up (v3-cross right forward))
         (normal (v3* forward -1.0))
         ;; A miniature held tool is presented close to the camera, at
         ;; actual handheld scale. Leave room for each supported HUD.
         (distance 1.0)
         (scale (* distance (tan (* .5 (camera-fov camera))) .35))
         (center (v3+ (v3+ (camera-eye camera) (v3* forward distance))
                      (v3+ (v3* up (* distance (tan (* .5 (camera-fov camera))) .23))
                           (v3* right (if (loom-source-p tokens)
                                          (* distance (tan (* .5 (camera-fov camera)))
                                             (if (eq (active-hud-layout g) :programmer) -.24 -.64))
                                          0.0)))))
         (wood (rgb .43 .22 .12)) (lightwood (rgb .69 .40 .22))
         (brass (rgb .83 .56 .22)) (bone (rgb .87 .74 .52))
         (indigo (rgb .27 .20 .45)) (violet (rgb .62 .43 .81))
         (red (rgb .60 .24 .34)) (cloth-color (rgb .36 .24 .40))
         (frame nil) (threads nil) (knots nil) (blocks nil) (shuttles nil)
         (hot-threads nil)
         (woven-height (* .032 count))
         (woven-top (min .41 (+ -.58 woven-height)))
         (shed (if (zerop (mod (floor (* (game-time g) 3)) 2)) 1.0 -1.0))
         (shuttle-x (* .92 (sin (* (game-time g) (if cast 8.0 3.8)))))
         (shuttle-y (+ .09 woven-top))
         (turn (if cast .05 .0)))
    (labels ((at (x y &optional (depth 0.0))
               (v3+ (v3+ center (v3* right (* x scale)))
                    (v3+ (v3* up (* y scale)) (v3* normal (* (+ depth (* turn x)) scale)))))
             (basis (x y z sx sy sz)
               (let ((p (at x y z)) (r (v3* right (* sx scale)))
                     (u (v3* up (* sy scale))) (n (v3* normal (* sz scale))))
                 (mat4-from-list (v3-x r) (v3-y r) (v3-z r) 0
                                 (v3-x u) (v3-y u) (v3-z u) 0
                                 (v3-x n) (v3-y n) (v3-z n) 0
                                 (v3-x p) (v3-y p) (v3-z p) 1)))
             (rod (a b color radius &optional (glow .0))
               (make-draw-inst :matrix (segment-matrix a b (* radius scale))
                               :color color :params (v4 glow 0 0 0)))
             (timber-block (x y z sx sy sz color &optional (glow .0))
               (push (make-draw-inst :matrix (basis x y z sx sy sz) :color color :params (v4 glow 0 0 0)) blocks))
             (orb (x y z sx sy sz color glow)
               (push (make-draw-inst :matrix (basis x y z sx sy sz) :color color :params (v4 glow 0 0 0)) shuttles))
             (warp-x (i) (+ -.94 (* 1.88 (/ i 15.0))))
             (knot-x (i) (+ -.84 (* .336 (if (oddp (floor i 6)) (- 5 (mod i 6)) (mod i 6)))))
             (knot-y (i) (+ -.50 (* .18 (floor i 6)))))
      ;; The portable frame is made of four mortised wooden stiles; each
      ;; roller is visibly mounted in its brass bushing. Compact dimensions
      ;; and a little lanyard make this a travel tool, not a floor loom.
      (dolist (side '(-1.0 1.0))
        (let ((x (* side 1.15)))
          (timber-block x 0 -.05 .087 .76 .095 wood .10)
          (timber-block x 0 .05 .053 .72 .045 lightwood .10)
          (dolist (y '(-.64 .64))
            (orb x y .12 .10 .10 .045 brass .28))
          ;; incised decorative grain and wrapped binding
          (push (rod (at (+ x .024) -.52 .11) (at (+ x .024) .48 .11) wood .012 .02) frame)
          (dolist (y '(-.39 .37))
            (push (rod (at (- x .08) y .09) (at (+ x .08) y .09) brass .014 .12) frame))))
      (dolist (y '(-.64 .64))
        (push (rod (at -1.22 y -.025) (at 1.22 y -.025) wood .105 .12) frame)
        (push (rod (at -1.0 y .025) (at 1.0 y .025) lightwood .089 .12) frame)
        (dolist (sign '(-1.0 1.0))
          (push (rod (at (* sign 1.20) y 0) (at (* sign 1.35) y 0) brass .055 .20) frame)))
      ;; Upper beam yarn turns and lower cloth roll.
      (dotimes (i 16)
        (let ((x (warp-x i)))
          (push (rod (at x .655 .11) (at x .57 .13) bone .025 .13) threads)
          (push (rod (at x -.61 .11) (at x -.52 .12) violet .023 .10) threads)
          ;; Alternating heddles lift one set of warp threads to open a shed.
          (let ((z (* (if (evenp i) 1.0 -1.0) shed .080)))
            (push (rod (at x .57 .105) (at x shuttle-y z) bone .011 .23) threads)
            (push (rod (at x shuttle-y z) (at x -.54 .105) bone .011 .18) threads))))
      ;; Slotted rigid heddle, raised slightly above the active shuttle.
      (let ((y (min .48 (+ shuttle-y .16))))
        (timber-block 0 y -.09 .995 .055 .055 indigo .12)
        (dotimes (i 16)
          (let ((x (warp-x i)))
            (push (rod (at x (- y .062) .025) (at x (+ y .062) .025) brass .010 .16) frame))))
      ;; Woven textile: adjacent weft picks interlace OVER then UNDER
      ;; opposite warp threads. Every token contributes a row of silk.
      (when (plusp count)
        (timber-block 0 (+ -.54 (* .5 woven-height)) -.050 .96 (max .016 (* .5 woven-height)) .024 cloth-color .10)
        (dotimes (row count)
          (let* ((y (+ -.55 (* .032 row)))
                 (color (case (mod row 7) ((0 1) indigo) ((2 3) violet) ((4 5) red) (otherwise brass))))
            (dotimes (i 15)
              (let ((d (if (evenp (+ row i)) .081 .055)))
                (push (rod (at (warp-x i) y d) (at (warp-x (1+ i)) y (if (evenp (+ row i)) .055 .081))
                           color .018 .17) threads))))))
      ;; Glyph knots sit on the completed textile and reveal the executing
      ;; source expression. The woven page and the spell VM remain the same.
      (loop for token in tokens for i below count
            for x = (knot-x i) for y = (knot-y i)
            for hot = (or (= i cursor) (and focus (<= (car focus) i) (< i (cdr focus))))
            for color = (if hot brass (token-color registry token))
            do (push (make-draw-inst :matrix (basis x y .13 .037 .041 .030)
                                     :color color :params (v4 (if hot .75 .28) 0 0 0)) knots))
      ;; Boat shuttle: carved wooden hull, tapered tips, visible wound
      ;; purple bobbin and taut trailing weft. It traverses the open shed.
      (orb shuttle-x shuttle-y .16 .235 .073 .067 lightwood .20)
      (orb shuttle-x shuttle-y .207 .123 .044 .035 wood .05)
      (push (rod (at (- shuttle-x .092) shuttle-y .233) (at (+ shuttle-x .092) shuttle-y .233)
                 violet .043 .40) hot-threads)
      (dolist (dx '(-.18 .18)) (orb (+ shuttle-x dx) shuttle-y .19 .044 .043 .041 brass .30))
      (push (rod (at (if (plusp shuttle-x) -.94 .94) shuttle-y .09)
                 (at shuttle-x shuttle-y .235) violet .014 .72) hot-threads)
      ;; Lanyard loop woven through the top-right corner.
      (push (rod (at 1.15 .72 .05) (at 1.30 .87 .05) red .025 .1) frame)
      (push (rod (at 1.30 .87 .05) (at 1.45 .72 .05) red .025 .1) frame)
      (push (rod (at 1.45 .72 .05) (at 1.24 .65 .05) red .025 .1) frame))
    (append
     (list (batch-of :margin-loom-frame (pmap-get meshes :cylinder) :toon frame)
           (batch-of :margin-loom-threads (pmap-get meshes :cylinder) :toon threads)
           (batch-of :margin-loom-knots (pmap-get meshes :fx-octa) :toon knots)
           (batch-of :margin-loom-hardware (pmap-get meshes :box) :toon blocks)
           (batch-of :margin-loom-shuttle (pmap-get meshes :sphere) :toon shuttles)
           (batch-of :margin-loom-weft-active (pmap-get meshes :cylinder) :glow hot-threads)))))
 
(defun loom-spatial-grid-batches (g)
  "The caster's invisible warp becomes faintly readable as a 3D lattice.
It is the same world region and height used by live field collision.
The live lattice dissolves into the completed field, leaving its physical
footprint visible through the shared spell-volume art."
  (let* ((world (game-world g)) (mode (game-mode g))
         (casting (and (member mode '(:draw :cast)) (margin-apparatus-p g)))
         (tokens (when casting (if (eq mode :draw) (editor-tokens (game-editor g))
                                  (cast-tokens (main-cast g)))))
         (spec (and tokens (loom-source-p tokens) (nth-value 2 (compile-loom-source tokens :partial t))))
         (player (player-pos (game-player g))) (yaw (spell-aim-yaw g))
         (terrain (game-terrain g)) (rods nil) (nodes nil))
    (labels ((add (a b hue radius intensity)
               (push (make-draw-inst :matrix (segment-matrix a b radius) :color hue
                                     :params (v4 intensity 0 0 0)) rods))
             (point (x y z)
               (v3 x (+ (terrain-height terrain x z) y .12) z))
             (grid (f preview)
               (let* ((cx (getf f :x)) (cz (getf f :z)) (r (getf f :size))
                      (h (getf f :height)) (a (getf f :yaw)) (n 4)
                      (tint (if (eq (getf f :source) :ink) (rgb .75 .32 .96) (rgb .27 .80 .73)))
                      (age (- (world-clock world) (getf f :born (world-clock world))))
                      (alpha (if preview (+ .36 (* .09 (sin (* 4.0 (game-time g))))) (* .35 (smoothstep 0.0 .14 age)
                                                  (- 1.0 (smoothstep .22 .65 age))
                                                  (smoothstep 0.0 .25 (- (getf f :until) (world-clock world))))))
                      (beam (eq (getf f :shape) :beam))
                      (rx (if beam (max .65 (* r .24)) r)))
                 (labels ((sample (ix iy iz)
                            (let* ((x (* rx (- (* 2 (/ ix n)) 1))) (z (* r (- (* 2 (/ iz n)) 1)))
                                   (y (* h (/ iy n))))
                              (v3 (+ cx (* x (cos a)) (* z (sin a))) y
                                  (+ cz (- (* x (sin a))) (* z (cos a))))))
                          (draw-link (u v)
                            ;; Draw only cells whose midpoint is in the actual force footprint.
                            (let ((mid (v3* (v3+ u v) .5)))
                              (when (and (weave-contains-p f mid)
                                         (or (not preview) (<= (v3-y mid) (* h (min 1.0 (/ (length tokens) 12.0))))))
                                (add (point (v3-x u) (v3-y u) (v3-z u))
                                     (point (v3-x v) (v3-y v) (v3-z v)) tint .014 alpha)))))
                   (dotimes (ix (1+ n))
                     (dotimes (iy (1+ n))
                       (dotimes (iz (1+ n))
                         (let ((u (sample ix iy iz)))
                           (when (< ix n) (draw-link u (sample (1+ ix) iy iz)))
                           (when (< iy n) (draw-link u (sample ix (1+ iy) iz)))
                           (when (< iz n) (draw-link u (sample ix iy (1+ iz))))))))
                   ;; Four taut carrier threads spread from Poko to warp corners.
                   (when preview
                     (let* ((camera (game-camera g))
                            (forward (v3-norm (v3- (camera-target camera) (camera-eye camera))))
                            (right (v3-norm (v3-cross forward (v3 0 1 0))))
                            (up (v3-cross right forward))
                            (hh (tan (* .5 (camera-fov camera))))
                            (origin (v3+ (v3+ (camera-eye camera) forward)
                                         (v3+ (v3* right (* hh (if (eq (active-hud-layout g) :programmer) .12 -.27)))
                                              (v3* up (* hh .16))))))
                       (dotimes (i 3)
                         (let ((target (point (+ cx (* (- i 1) .25 r)) (* h .55) cz)))
                           (add (v3+ origin (v3* up (* (- i 1) .015))) target tint .007 .25))))
                     (dolist (corner '((1 0 1) (3 0 1) (1 4 3) (3 4 3)))
                       (destructuring-bind (ix iy iz) corner
                         (let* ((q (sample ix iy iz)) (target (point (v3-x q) (v3-y q) (v3-z q))))
                           (add (v3+ player (v3 0 .85 0)) target tint .012 .22)
                           (push (make-draw-inst :matrix (at-scale target .07 .07 .07)
                                                 :color tint :params (v4 .55 0 0 0)) nodes)))))))))
      (when spec
        (let* ((d (getf spec :distance)) (f (copy-list spec)))
          (setf (getf f :x) (+ (v3-x player) (* d (sin yaw)))
                (getf f :z) (+ (v3-z player) (* d (cos yaw)))
                (getf f :yaw) yaw
                (getf f :source) (if (eq (getf spec :source) :pure-ink) :ink :nature))
          (grid f t)))
      (dolist (f (active-weaves world))
        (when (and (getf f :height)
                   (< (- (world-clock world) (getf f :born (world-clock world))) .65)
                   (or (eq (main-discipline world) :margin) casting)) (grid f nil))))
    (when rods
      (list (batch-of :margin-spatial-threads (pmap-get (game-meshes g) :cylinder) :glow rods)
            (batch-of :margin-spatial-nodes (pmap-get (game-meshes g) :fx-octa) :glow nodes)))))

;;; --- The coach's beacon ---------------------------------------------------------------------------------------------------------------

(defun coach-batches (g)
  "Over the place the lesson wants the tanuki to go: two gold rings breathing on the grass and a slim column of light."
  (let ((m (and (coaching-p g) (member (game-mode g) '(:explore :draw :cast :talk)) (coach-marker g))))
    (when m
      (let* ((x (first m)) (z (second m)) (y (terrain-height (game-terrain g) x z)) (time (game-time g)) (meshes (game-meshes g))
             (gold (rgb 1.0 0.85 0.45))
             (rings (loop for k below 2
                          collect (let ((s (+ 0.9 (* 0.55 k) (* 0.12 (sin (+ (* 3.0 time) (* 1.7 k)))))))
                                    (make-draw-inst :matrix (mat4-trs (v3 x (+ y 0.15) z) (quat-identity) (v3 s 1.0 s))
                                                    :color gold :params (v4 2.4 0.0 0.0 0.0)))))
             (column (list (make-draw-inst :matrix (mat4-trs (v3 x (+ y 2.6) z) (quat-identity) (v3 0.06 2.6 0.06))
                                           :color gold :params (v4 1.4 0.0 0.0 0.0)))))
        (list (batch-of :coach-rings (pmap-get meshes :ring) :ribbon rings)
              (batch-of :coach-column (pmap-get meshes :cylinder) :glow column))))))

(defun coach-lights (g)
  (let ((m (and (coaching-p g) (coach-marker g))))
    (when m
      (list (make-point-light :position (v3 (first m) (+ 2.0 (terrain-height (game-terrain g) (first m) (second m))) (second m))
                              :color (v4 1.0 0.85 0.45 1.0) :radius 8.0)))))

(defun coach-emitters (g)
  (let ((m (and (coaching-p g) (coach-marker g))))
    (when m
      (let ((origin (v3 (first m) (+ 1.4 (terrain-height (game-terrain g) (first m) (second m))) (second m))))
        (list (make-emitter :kind :firefly :origin origin :count 32 :radius 1.1 :size 0.12
                            :color-a (v4 1.0 0.9 0.5 1.0) :color-b (v4 1.0 0.75 0.4 1.0) :seed 31.0))))))

;;; --- Lights, particles, zones -----------------------------------------------------------------------------------------------------

(defun game-lights (g)
  (let ((lights '()) (mobile (member :leaf-mobile-build *features*))
        (player-pos (player-pos (game-player g))) (terrain (game-terrain g)))
    (let ((e (room-current g)))
      (when e
        (let* ((spec (room-entity-spec e)) (floor (room-active-floor (game-world g) e))
               (f (room-floor-height spec floor)))
          (push (make-point-light :position (room-world e (game-terrain g) 0 (+ f 1.65f0) 0)
                                  :color (v4 .95 .78 .56 1f0) :radius 6.0f0) lights))))
    (dolist (e (or (and (boundp '*r15-view-entities*) *r15-view-entities*) (world-entity-list (game-world g))))
      (when (and (member (entity-kind e) '(:lantern :accord-lantern :fragment :withered :head :imp :shell :spitter :blob :dash :ampersand :comma :tilde :dagger :asterisk :wisp :dojo :rival-gama :rival-kon :rival-fukuro :rival-daruma))
                 (or (not mobile) (< (xz-distance (entity-pos e) player-pos) 100f0))
                 ;; Never sample terrain for a logically inactive light.
                 (case (entity-kind e)
                   (:lantern (entity-prop e :lit))
                   (:fragment (opening-visible-entity-p g e))
                   (:withered (entity-prop e :bloom))
                   (:head (eq (entity-prop e :phase) :gaping))
                   (otherwise t)))
      (let ((p (entity-pos e)) (ground (terrain-height terrain (v3-x (entity-pos e)) (v3-z (entity-pos e)))))
        (case (entity-kind e)
          (:lantern (push (make-point-light :position (v3 (v3-x p) (+ ground 1.7) (v3-z p)) :color (v4 1.0 0.7 0.35 1.0) :radius 12.0) lights))
          (:accord-lantern (push (make-point-light :position (v3 (v3-x p) (+ ground 3.2) (v3-z p)) :color (v4 1.0 .76 .38 1.0) :radius 18.0) lights))
          (:fragment (push (make-point-light :position (v3 (v3-x p) (+ ground 1.0) (v3-z p)) :color (v4 1.0 0.9 0.5 1.0) :radius 5.0) lights))
          (:withered (push (make-point-light :position (v3 (v3-x p) (+ ground 2.8) (v3-z p)) :color (v4 1.0 0.7 0.85 1.0) :radius 7.0) lights))
          (:head (push (make-point-light :position (v3 (v3-x p) (+ ground 3.2) (v3-z p)) :color (v4 1.0 0.85 0.4 1.0) :radius 11.0) lights))
          ((:imp :shell :spitter :blob :dash :ampersand :comma :tilde :dagger :asterisk)
           (push (make-point-light :position (v3 (v3-x p) (+ ground 1.0) (v3-z p)) :color (v4 0.65 0.35 1.0 1.0) :radius 4.5) lights))
          (:wisp (push (make-point-light :position (v3 (v3-x p) (+ ground 1.4) (v3-z p))
                                         :color (if (entity-prop e :calm) (v4 1.0 0.85 0.5 1.0) (v4 0.6 0.4 1.0 1.0)) :radius 6.0)
                       lights))
          (:dojo (let ((r (* 0.7 (entity-prop e :radius 15.0))))
                   (dotimes (i 4)
                     (let ((a (* +tau+ 0.25 (+ i 0.5))))
                       (push (make-point-light :position (v3 (+ (v3-x p) (* r (cos a))) (+ ground 2.6) (+ (v3-z p) (* r (sin a))))
                                               :color (v4 1.0 0.78 0.45 1.0) :radius 15.0)
                             lights)))))
          ((:rival-gama :rival-kon :rival-fukuro :rival-daruma)
           (let ((rival (registry-rival (game-registry g) (entity-kind e))))
             (push (make-point-light :position (v3 (v3-x p) (+ ground 1.6) (v3-z p)) :color (hue-rgb (if rival (rival-hue rival) :moon) :a) :radius 8.0)
                   lights)))))))
    (when (member (game-mode g) '(:draw :cast))
      (let ((c (hue-rgb (magic-form-hue (mandala-form g)) :a)))
        (push (make-point-light :position (mandala-center g) :color (v4 (* .6 (v4-x c)) (* .6 (v4-y c)) (* .6 (v4-z c)) 1.0)
                               :radius 5.5) lights)))
    (let* ((time (game-time g)) (pp (player-pos (game-player g))) (lens (game-lens g))
           (effects (remove-if-not (lambda (v) (and (member (vfx-kind v) '(:water-splash :ice-bloom :ice-fracture :steam-cloud :thunder-crown :bolt :embers :heal :pillar :dome :sigil))
                                                    (<= 0.0 (- time (vfx-born v)) (vfx-life v))
                                                    (< (xz-distance pp (v3 (vfx-x v) 0.0 (vfx-z v))) 22.0)))
                                  (world-vfx (game-world g)))))
      (loop for v in effects repeat 4 for c = (hue-rgb (vfx-hue v) :a)
            for f = (* .85 (art-fade (art-progress v (- time (vfx-born v)))))
            do (push (make-point-light :position (vfx-origin v lens) :color (v4 (* f (v4-x c)) (* f (v4-y c)) (* f (v4-z c)) 1.0)
                                       :radius (min 7.5 (+ 2.7 (vfx-size v)))) lights)))
    ;; Warm pools of lamplight connect the garden entrances. These are static
    ;; scenery lights; the game's spellable lantern entities are untouched.
    (unless (side-trip-p g)
      (let ((terrain (game-terrain g)) (pp (player-pos (game-player g))))
        (loop for (x z) in (cons '(6.5 1.6) +opening-lanterns+)
              when (< (xz-distance pp (v3 x 0 z)) 28.0)
                do (let ((p (terrain-point terrain x z 1.7)))
                     (when (> (v3-y p) .9)
                       (push (make-point-light :position p :color (v4 .82 .51 .28 1.0) :radius 8.5) lights))))))
    (when (and (life-enabled-p (game-world g)) (< (life-daylight (world-clock (game-world g))) .35f0))
      (let ((pp (player-pos (game-player g))) (terrain (game-terrain g)))
        (loop for e in (world-of-kind (game-world g) :frontier-lantern)
              when (and (not (entity-prop e :civic-planned)) (not (civic-destroyed-p e)) (< (xz-distance pp (entity-pos e)) 22f0))
              do (let ((p (entity-pos e)))
                   (push (make-point-light :position (terrain-point terrain (v3-x p) (v3-z p) 2.0f0)
                                           :color (v4 1f0 .68f0 .30f0 1f0) :radius 8f0) lights)))))
    (nreverse lights)))

(defun zone-gap (zone x z)
  "How far (X, Z) is from the edge of ZONE (negative inside it)."
  (- (sqrt (+ (expt (- x (v4-x zone)) 2) (expt (- z (v4-z zone)) 2))) (v4-w zone)))

(defun game-zones (g)
  "Eight actual shader slots. Select effective (growing) radii nearest the
camera/player, omitting small zones fully covered by a selected broader
one. Thus a completed lantern cluster or shrine consumes one slot, not
one per lamp; its old smaller patches stay visible while it expands."
  (let* ((time (game-time g)) (pos (player-pos (game-player g)))
         (zones (loop for z in (world-zones (game-world g))
                      for radius = (* (v4-w z) (smoothstep 0f0 2.5f0 (- time (v4-y z))))
                      when (> radius .0001f0) collect (v4 (v4-x z) 0f0 (v4-z z) radius)))
         (zones (stable-sort zones #'< :key (lambda (z) (zone-gap z (v3-x pos) (v3-z pos)))))
         (selected nil))
    (dolist (zone zones (nreverse selected))
      (unless (some (lambda (large)
                      (<= (+ (v4-w zone) (sqrt (+ (expt (- (v4-x zone) (v4-x large)) 2)
                                                   (expt (- (v4-z zone) (v4-z large)) 2))))
                          (v4-w large))) selected)
        (push zone selected)
        (when (= (length selected) 8) (return (nreverse selected)))))))

(defun clock->time (g clock-stamp)
  "The frame time (game time) at which a world-clock stamp happened, so emitters can start on cue."
  (- (game-time g) (- (world-clock (game-world g)) clock-stamp)))

(defun combat-emitters (g)
  "Sparks where foes are hit or block, ink puffs where they die, golden dust over a gaping head,
smoke inside a sealed ring, and a burst when a ring is cleared."
  (let* ((registry (game-registry g)) (terrain (game-terrain g)) (clock (world-clock (game-world g))) (out '()))
    (dolist (e (world-entity-list (game-world g)))
      (when (or (entity-foe registry e) (eq (entity-kind e) :arena))
      (let* ((p (entity-pos e)) (y (terrain-height terrain (v3-x p) (v3-z p))) (seed (float (entity-id e) 1.0)))
        (flet ((at (lift) (v3 (v3-x p) (+ y lift) (v3-z p))))
          (cond
            ((entity-foe registry e)
             (let ((phase (entity-prop e :phase)) (lift (if (eq (entity-kind e) :head) 3.4 0.9)))
               (when (< (- clock (entity-prop e :hit-at -10.0)) 0.4)
                 (push (make-emitter :kind :spark :origin (at lift) :start (clock->time g (entity-prop e :hit-at)) :duration 0.4 :count 16
                                     :radius 1.0 :size 0.09 :speed 2.6 :color-a (v4 1.0 0.9 0.6 1.0) :color-b (v4 1.0 0.5 0.3 0.0) :seed seed)
                       out))
               (when (< (- clock (entity-prop e :blocked-at -10.0)) 0.3)
                 (push (make-emitter :kind :spark :origin (at lift) :start (clock->time g (entity-prop e :blocked-at)) :duration 0.3 :count 12
                                     :radius 0.8 :size 0.07 :speed 3.0 :color-a (v4 1.0 0.85 0.4 1.0) :color-b (v4 1.0 1.0 0.9 0.0) :seed (+ 1.0 seed))
                       out))
               (when (and (eq phase :dying) (< (phase-age e clock) 0.8))
                 (push (make-emitter :kind :curse :origin (at lift) :start (clock->time g (entity-prop e :phase-at 0.0)) :duration 0.9 :count 30
                                     :radius 1.4 :size 0.35 :speed 1.4 :color-a (v4 0.35 0.12 0.5 1.0) :color-b (v4 0.02 0.0 0.05 0.0) :seed (+ 2.0 seed))
                       out))
               (when (eq phase :gaping)
                 (push (make-emitter :kind :firefly :origin (at 3.4) :count 24 :radius 2.2 :size 0.14
                                     :color-a (v4 1.0 0.9 0.4 1.0) :color-b (v4 1.0 0.6 0.3 1.0) :seed (+ 3.0 seed))
                       out))))
            ((eq (entity-kind e) :arena)
             (case (entity-prop e :state)
               (:active (push (make-emitter :kind :curse :origin (at 0.6) :count 40 :radius (* 0.8 (entity-prop e :radius 9.0)) :size 0.5 :speed 0.7
                                            :color-a (v4 0.3 0.1 0.45 1.0) :color-b (v4 0.02 0.0 0.05 0.0) :seed (+ 4.0 seed))
                              out))
               (:cleared (when (< (- clock (entity-prop e :changed -100.0)) 4.0)
                           (push (make-emitter :kind :bloom :origin (at 0.4) :start (clock->time g (entity-prop e :changed 0.0)) :duration 4.0 :count 50
                                               :radius (* 0.5 (entity-prop e :radius 9.0)) :size 0.14 :color-a (v4 1.0 0.9 0.5 1.0)
                                               :color-b (v4 1.0 0.7 0.85 0.0) :seed (+ 5.0 seed))
                                 out))))))))))
    out))

(defun game-emitters (g)
  (let* ((time (game-time g)) (terrain (game-terrain g)) (solved (game-solved g)) (player-pos (player-pos (game-player g))))
    (append
     ;; the tanuki's own company: a few fireflies and drifting leaves
     (list (make-emitter :kind :firefly :origin (v3 (v3-x player-pos) (+ 1.5 (v3-y player-pos)) (v3-z player-pos)) :count 14 :radius 15.0 :size 0.043
                         :color-a (v4 1.0 0.9 0.45 1.0) :color-b (v4 0.6 1.0 0.5 1.0) :seed 3.0)
           (make-emitter :kind :leaf :origin (v3 (v3-x player-pos) (+ 7.0 (v3-y player-pos)) (v3-z player-pos)) :count 18 :radius 24.0 :size 0.095
                         :speed 1.0 :gravity -0.6 :color-a (v4 0.55 0.8 0.4 1.0) :color-b (v4 0.9 0.6 0.35 1.0) :seed 5.0))
     ;; and whatever drifts in the air of the region it is standing in: marsh lights, dust, snow, fallen quotation marks
     (region-emitters (terrain-region terrain (v3-x player-pos) (v3-z player-pos)) player-pos)
     ;; every shrine: living fireflies once restored, curse smoke until then
     (loop for s in (registry-all-shrines (game-registry g))
           for p = (shrine-pos s)
           when (or (not (member :leaf-mobile-build *features*)) (< (xz-distance p player-pos) 100f0))
           collect (let ((y (terrain-height terrain (v3-x p) (v3-z p)))) (if (member (shrine-id s) solved)
                       (make-emitter :kind :firefly :origin (v3 (v3-x p) (+ y 2.5) (v3-z p)) :count 60 :radius 14.0 :size 0.12
                                     :color-a (v4 1.0 0.85 0.4 1.0) :color-b (v4 0.5 1.0 0.7 1.0) :seed (+ 10.0 (v3-x p)))
                       (make-emitter :kind :curse :origin (v3 (v3-x p) (+ y 1.0) (v3-z p)) :count 40 :radius 8.0 :size 0.5 :speed 0.6
                                     :color-a (v4 0.25 0.08 0.35 1.0) :color-b (v4 0.02 0.0 0.05 0.0) :seed (+ 20.0 (v3-z p))))))
     ;; a petal burst when a sprout opens
     (loop for e in (append (world-of-kind (game-world g) :sprout) (world-of-kind (game-world g) :withered))
           when (and (entity-prop e :bloom) (< (- time (entity-prop e :changed -100.0)) 3.0))
             collect (let ((p (entity-pos e)))
                       (make-emitter :kind :bloom :origin (v3 (v3-x p) (+ 0.8 (terrain-height terrain (v3-x p) (v3-z p))) (v3-z p))
                                     :start (entity-prop e :changed 0.0) :duration 3.0 :count 28 :radius 1.5 :size 0.12
                                     :color-a (v4 1.0 0.7 0.85 1.0) :color-b (v4 1.0 0.9 0.6 0.0) :seed (float (entity-id e) 1.0))))
     (combat-emitters g)
     ;; sparks while drawing and casting; the echoes sparkle at their pool
     (when (member (game-mode g) '(:draw :cast))
       (list (make-emitter :kind :spark :origin (mandala-center g) :count 50 :radius 2.6 :size 0.07 :speed 0.8
                           :color-a (v4 1.0 0.9 0.6 1.0) :color-b (v4 0.6 1.0 0.8 0.0) :seed 7.0)))
     (loop for c in (game-casts g)
           when (and (eq (cast-kind c) :echo) (eq (vm-status (cast-vm c)) :running))
             collect (make-emitter :kind :spark :origin (v3 (v3-x (cast-pos c)) (+ 0.5 *water-level*) (v3-z (cast-pos c))) :count 60 :radius 4.5 :size 0.1
                                   :color-a (v4 0.7 0.9 1.0 1.0) :color-b (v4 1.0 1.0 1.0 0.0) :seed 9.0)))))

;;; --- Visual effects --------------------------------------------------------------------------------------------------------------------

(defun game-lens (g)
  "What the painters of visual effects may see of this game: the height of the ground, and where a point falls on the screen."
  (let ((terrain (game-terrain g)))
    (make-lens :ground (lambda (x z) (terrain-height terrain x z)) :project (lambda (p) (world->screen g p)))))

(defun game-vfx-items (g)
  "Magic is drawn near the player. A quality-dependent particle cap handles
   crowds of simultaneous casts while keeping the shape meshes and warnings."
  (let* ((items (append (travel-items g) (calligraphy-live-items g) (vfx-items (game-registry g) (game-world g) (game-lens g) (game-time g) (player-pos (game-player g)) :range 85.0)))
         (cap (case (settings-graphics (game-settings g)) (:low-end 280) (:performance 650) (:balanced 1100) (t 1800)))
         (total (loop for item in items when (eq (first item) :spray) sum (emitter-count (second item)))))
    (if (<= total cap) items
        (let ((ratio (/ (float cap 1.0) (max 1 total))))
          (mapcar (lambda (item)
                    (if (eq (first item) :spray)
                        (list :spray (emitter-with (second item) :count (max 1 (floor (* ratio (emitter-count (second item)))))))
                        item))
                  items)))))

(defun flash-postfx (g postfx)
  "POSTFX brightened and tinted by the screen flashes that are alive, and whitened by lightning when a storm is overhead."
  (multiple-value-bind (flash hue) (vfx-flash (game-world g) (game-time g))
    (let* ((fields (apply #'postfx-with postfx (vfx-post-fields (game-world g) (game-time g) (game-lens g))))
           (lit (if (> flash 0.0)
                    (postfx-with fields :exposure (+ (postfx-exposure fields) (* 0.45 flash)) :flash (* 0.3 flash)
                                        :tint (v4-lerp (postfx-tint fields) (hue-rgb hue :a) (* 0.4 flash)))
                    fields))
           (bolt (multiple-value-bind (kind strength) (weather-here g) (weather-flash kind strength (world-clock (game-world g))))))
      (if (> bolt 0.0)
          (postfx-with lit :flash (min 1.0 (+ (postfx-flash lit) bolt)) :exposure (+ (postfx-exposure lit) (* 0.5 bolt)))
          lit))))

(defun photo-postfx-of (g postfx)
  "POSTFX as photo mode dresses it: the filter over the picture, and the white of the shutter just after a photograph is taken."
  (let ((photo (game-photo g)))
    (if (and (eq (game-mode g) :photo) photo)
        (let ((filtered (photo-postfx postfx photo)) (white (photo-shutter-flash photo (game-time g))))
          (if (> white 0.0) (postfx-with filtered :flash (+ (postfx-flash filtered) white)) filtered))
        postfx)))

;;; --- The frame ----------------------------------------------------------------------------------------------------------------------------

(defun scaled-color (color factor)
  "COLOR with its red, green and blue multiplied by FACTOR."
  (v4 (* factor (v4-x color)) (* factor (v4-y color)) (* factor (v4-z color)) (v4-w color)))

(defun box-edges (lo hi thickness)
  "The twelve edges of the box from LO to HI as (centre . half-extents) of thin boxes, THICKNESS across."
  (let* ((centre (v3 (* 0.5 (+ (v3-x lo) (v3-x hi))) (* 0.5 (+ (v3-y lo) (v3-y hi))) (* 0.5 (+ (v3-z lo) (v3-z hi)))))
         (half (v3 (* 0.5 (- (v3-x hi) (v3-x lo))) (* 0.5 (- (v3-y hi) (v3-y lo))) (* 0.5 (- (v3-z hi) (v3-z lo))))) (e thickness))
    (append (loop for y in (list (v3-y lo) (v3-y hi)) append (loop for z in (list (v3-z lo) (v3-z hi)) collect (cons (v3 (v3-x centre) y z) (v3 (v3-x half) e e))))
            (loop for x in (list (v3-x lo) (v3-x hi)) append (loop for z in (list (v3-z lo) (v3-z hi)) collect (cons (v3 x (v3-y centre) z) (v3 e (v3-y half) e))))
            (loop for x in (list (v3-x lo) (v3-x hi)) append (loop for y in (list (v3-y lo) (v3-y hi)) collect (cons (v3 x y (v3-z centre)) (v3 e e (v3-z half))))))))

(defun workshop-box-batches (meshes lo hi)
  "PURE: the box from LO to HI drawn as twelve thin glowing edges, so that its size can be judged against the subject."
  (let ((thickness (* 0.004 (max 1.0 (v3-len (v3- hi lo))))) (gold (v4 1.0 0.85 0.4 1.0)))
    (list (batch-of :workshop-box (pmap-get meshes :box) :glow
                    (mapcar (lambda (edge) (make-draw-inst :matrix (mat4-trs (car edge) (quat-identity) (cdr edge)) :color gold :params (v4 0.8 0.0 0.0 0.0)))
                            (box-edges lo hi thickness))))))

(defun workshop-stage-batches (w report)
  "PURE: the floor, the pedestal and the subject on it, with the box round it if the stage is measuring that."
  (let* ((meshes (workshop-meshes w)) (lo (getf report :lo)) (hi (getf report :hi)) (floor-color (workshop-floor-color (workshop-light w)))
         (radius (if lo (max 1.4 (+ 0.35 (* 0.5 (max (- (v3-x hi) (v3-x lo)) (- (v3-z hi) (v3-z lo)))))) 1.4)))
    (append (list (batch-of :workshop-floor (pmap-get meshes :disc) :toon
                            (list (make-draw-inst :matrix (mat4-trs (v3 0.0 -0.04 0.0) (quat-identity) (v3 60.0 1.0 60.0)) :color floor-color :params (v4 0 0 0 0))))
                  (batch-of :workshop-stage (pmap-get meshes :disc) :toon
                            (list (make-draw-inst :matrix (mat4-trs (v3 0.0 -0.02 0.0) (quat-identity) (v3 radius 1.0 radius)) :color (scaled-color floor-color 1.18) :params (v4 0 0 0 0)))))
            (model-parts->batches :workshop meshes (getf report :parts) :outline 2.2f0 :surfaces (workshop-surfaces w))
            (when (and lo (eq (workshop-overlay w) :bounds)) (workshop-box-batches meshes lo hi)))))

(defun workshop-frame (g)
  "PURE: the Workshop as one picture description: the subject on its stage under the chosen light, and the panels over it."
  (let* ((w (game-workshop g)) (report (workshop-report w (outfit-of (game-world g)))))
    (make-frame :time (workshop-clock w) :camera (workshop-camera w report) :atmosphere (workshop-atmosphere (workshop-light w))
                :batches (workshop-stage-batches w report) :lights (workshop-lights report (workshop-light w))
                :postfx (make-postfx :vignette 0.35 :bloom 0.5) :ui (game-ui g))))

(defun reduce-screen-effects (frame)
  "Reduce post-processing intensity only. Keep cue geometry, animation, sound,
   damage and eligibility unchanged. Applies to cutscenes and gameplay alike."
  (let ((fx (frame-postfx frame)))
    (frame-with frame :postfx
      (postfx-with fx :flash 0.0 :bloom (min .10 (postfx-bloom fx))
                   :exposure (min 1.0 (postfx-exposure fx))
                   :radial 0.0 :aberration 0.0 :shock (v4 .5 .5 0.0 0.0)
                   :vignette (min .42 (postfx-vignette fx))
                   :tint (v4-lerp (postfx-tint fx) (v4 1 1 1 1) .70)))))

(defun character-room-parts (parts)
  "Selection is outside the colorless chapter. Display the actual materials."
  (mapcar (lambda (part)
            (let* ((inst (model-part-inst part)) (p (draw-inst-params inst)))
              (model-part-with part :inst (draw-inst-with inst :params (v4 (v4-x p) 0 (v4-z p) (v4-w p))))))
          parts))
(defun character-room-frame (g)
  "The procedural Poko preview room. Serpent is played only in Extras."
  (let* ((m (game-meshes g)) (surfaces (game-surfaces g)) (time (game-time g))
         (pose (locomotion-pose :time time))
         (tan-root (mat4-mul (mat4-translation (v3 1.45 .18 0)) (mat4-rotation-y .22)))
         (outfit '(:head :leaf :hip :gourd))
         (boxes (list (list (v3 0 -.11 0) (v3 8 .10 6) (rgb .43 .36 .30))
                      (list (v3 0 2.1 -2.75) (v3 8 2.1 .12) (rgb .47 .37 .30))
                      (list (v3 0 .16 -2.55) (v3 8 .13 .13) (rgb .70 .53 .33))
                      (list (v3 0 3.70 -2.55) (v3 8 .15 .19) (rgb .70 .53 .33))
                      (list (v3 -.95 1.65 -2.51) (v3 .09 1.6 .11) (rgb .74 .57 .36))
                      (list (v3 1.55 1.65 -2.51) (v3 .09 1.6 .11) (rgb .74 .57 .36))
                      (list (v3 4.05 1.65 -2.51) (v3 .09 1.6 .11) (rgb .74 .57 .36))))
         (room (batch-of :character-room-walls (pmap-get m :box) :toon
                 (loop for (pos size color) in boxes collect
                   (make-draw-inst :matrix (mat4-trs pos (quat-identity) size) :color color :params (v4 0 0 0 0)))))
         (stage (batch-of :character-room-platforms (pmap-get m :disc) :toon
                  (loop for x in '(1.45) collect
                    (make-draw-inst :matrix (mat4-trs (v3 x .15 0) (quat-identity) (v3 1.05 1f0 1.30))
                         :color (rgb .89 .68 .34) :params (v4 0 0 0 0)))))
         (lanterns (batch-of :character-room-lanterns (pmap-get m :sphere) :toon
                      (loop for x in '(-.95 1.55 4.05) collect
                        (make-draw-inst :matrix (mat4-trs (v3 x 2.63 -2.30) (quat-identity) (v3 .15 .22 .13))
                                        :color (rgb 1 .82 .43) :params (v4 .8 0 0 0))))))
    (make-frame :time time :camera (make-camera :eye (v3 -.65 2.30 7.0) :target (v3 -.65 1.10 0) :fov .75)
      :atmosphere (workshop-atmosphere :studio)
      :batches (append (list room stage lanterns)
                  (model-parts->batches :room-tanuki m (character-room-parts (tanuki-model tan-root time pose outfit)) :outline 2.5 :surfaces surfaces))
      :postfx (make-postfx :vignette .20 :bloom .22)
      :ui (game-ui g))))

;;; R40 actor/sculpt economy — C Leaf mesh_pack.c spatial clustering.
;;; Only visual immutable meshes change. Part transforms, material, pose and
;;; collision-authoritative full-resolution geometry remain untouched.
(defvar *r40-actor-lod-cache* (make-hash-table :test #'eq :weakness :key))

(defun r40-cluster-mesh (mesh fraction)
  "Port Leaf's relative-cell clustering to indexed Lisp geometry. Respect
paint bands, hard normals, triangle winding and UV seams; retain bounds so
support feet don't move when detail changes. Cached by source mesh identity."
  (let* ((v (mesh-data-vertices mesh)) (ix (mesh-data-indices mesh))
         (nv (mesh-vertex-count mesh)) (lo (make-array 3 :element-type 'single-float :initial-element most-positive-single-float))
         (hi (make-array 3 :element-type 'single-float :initial-element (- most-positive-single-float))))
    (when (< (length ix) 600) (return-from r40-cluster-mesh mesh))
    (dotimes (i nv)
      (dotimes (k 3) (let ((x (aref v (+ (* i +vertex-floats+) k))))
                       (setf (aref lo k) (min (aref lo k) x) (aref hi k) (max (aref hi k) x)))))
    (let* ((cell (* fraction (loop for k below 3 maximize (- (aref hi k) (aref lo k)))))
           (inv (if (> cell 1f-8) (/ 1f0 cell) 0f0))
           (map (make-array nv :element-type '(unsigned-byte 32)))
           (counts (make-array nv :element-type '(unsigned-byte 32) :initial-element 0))
           (out (make-array (length v) :element-type 'single-float :initial-element 0f0))
           (table (make-hash-table :test #'equal)) (next 0)
           (indices (make-array (length ix) :element-type '(unsigned-byte 32))) (n 0))
      (when (zerop inv) (return-from r40-cluster-mesh mesh))
      ;; C uses each triangle corner's original packed fields. Indexed input
      ;; retains the full source attribute stream, including atlas coordinates.
      (dotimes (i nv)
        (let* ((o (* i +vertex-floats+))
               (key (append (loop for k below 3 collect (floor (* inv (aref v (+ o k)))))
                            (loop for k from 3 below 6 collect (floor (clampf (+ (* (aref v (+ o k)) 1.5f0) 1.5f0) 0f0 3.99f0)))
                            ;; Preserve UV wrap on painted/textured mesh edges.
                            (loop for k from 6 below 8 collect (cond ((< (aref v (+ o k)) .001f0) 0) ((> (aref v (+ o k)) .999f0) 2) (t 1)))
                            (loop for k from 8 below 12 collect (floor (* 15.99f0 (clampf (aref v (+ o k)) 0f0 1f0))))))
               (id (gethash key table)))
          (unless id (setf id next (gethash key table) next) (incf next))
          (setf (aref map i) id)
          (incf (aref counts id))
          (dotimes (k +vertex-floats+) (incf (aref out (+ (* id +vertex-floats+) k)) (aref v (+ o k))))))
      (dotimes (id next)
        (let ((o (* id +vertex-floats+)) (inv-n (/ 1f0 (aref counts id))))
          (dotimes (k +vertex-floats+) (setf (aref out (+ o k)) (* inv-n (aref out (+ o k)))))
          (let ((normal (v3-norm (v3 (aref out (+ o 3)) (aref out (+ o 4)) (aref out (+ o 5))))))
            (setf (aref out (+ o 3)) (v3-x normal) (aref out (+ o 4)) (v3-y normal) (aref out (+ o 5)) (v3-z normal)))))
      (labels ((pos (i) (let ((o (* i +vertex-floats+))) (v3 (aref out o) (aref out (+ o 1)) (aref out (+ o 2))))))
        (loop for i from 0 below (length ix) by 3 for a = (aref map (aref ix i))
              for b = (aref map (aref ix (+ i 1))) for c = (aref map (aref ix (+ i 2)))
              unless (or (= a b) (= b c) (= a c)
                         (< (v3-len2 (v3-cross (v3- (pos b) (pos a)) (v3- (pos c) (pos a)))) 1f-15))
                do (setf (aref indices n) a (aref indices (+ n 1)) b (aref indices (+ n 2)) c) (incf n 3)))
      ;; Keep the original if clustering is not a useful improvement.
      (if (or (< n 12) (>= n (* .9f0 (length ix)))) mesh
          (let ((new-lo (make-array 3 :element-type 'single-float :initial-element most-positive-single-float))
                (new-hi (make-array 3 :element-type 'single-float :initial-element (- most-positive-single-float))))
            (dotimes (i next) (dotimes (k 3) (let ((x (aref out (+ (* i +vertex-floats+) k))))
              (setf (aref new-lo k) (min (aref new-lo k) x) (aref new-hi k) (max (aref new-hi k) x)))))
            (dotimes (i next) (dotimes (k 3)
              (let ((span (- (aref new-hi k) (aref new-lo k))))
                (when (> span 1f-8)
                  (let ((j (+ (* i +vertex-floats+) k)))
                    (setf (aref out j) (lerpf (aref lo k) (aref hi k) (/ (- (aref out j) (aref new-lo k)) span))))))))
            (make-mesh-data :key (list :r40-actor-mesh (mesh-data-key mesh) fraction)
                            :vertices (subseq out 0 (* next +vertex-floats+)) :indices (subseq indices 0 n)))))))

(defun r40-actor-mesh (mesh tier)
  (let* ((cache (or (gethash mesh *r40-actor-lod-cache*)
                    (setf (gethash mesh *r40-actor-lod-cache*) (make-array 3 :initial-element nil))))
         (key (mesh-data-key mesh))
         (face (search "HEAD" (string-upcase (princ-to-string key))))
         ;; Same conservative C near-face policy, then medium/crowd tiers.
         (fraction (aref (if face #(.035f0 .055f0 .085f0) #(.065f0 .10f0 .15f0)) tier)))
    (or (aref cache tier) (setf (aref cache tier) (r40-cluster-mesh mesh fraction)))))

(defun r40-actor-root (key)
  (loop while (consp key) when (member (car key) '(:entity :tile)) return key
        do (setf key (car key)) finally (return key)))

(defun r40-actor-batch-p (batch)
  (and (eq (batch-material batch) :toon)
       (let ((root (r40-actor-root (batch-key batch))))
         (not (and (consp root) (eq (car root) :tile))))))

(defun r40-actor-reduce-batch (batch g tier)
  (let* ((mesh (batch-mesh batch)) (key (mesh-data-key mesh))
         (root (r40-actor-root (batch-key batch)))
         (kind (and (consp root) (eq (car root) :entity) (second root)))
         (reg (game-registry g))
         ;; Wing phases are already baked into each stock mesh. For low-end
         ;; birds, simplify their posed geometry rather than submit the full
         ;; skin (15k triangles per pair of nearby birds). Keep other skins,
         ;; mod assets and quality mode untouched.
         (baked-wing (and (member kind '(:frontier-bird :wild-hawk))
                          (keywordp key)
                          (= 0 (or (search "ORGANIC-WING-" (symbol-name key)) -1))
                          (not (search "REST" (symbol-name key))))))
    (if (or (not (r40-actor-batch-p batch)) (< (mesh-triangle-count mesh) 200)
            ;; Mod meshes/model callbacks are never rewritten, and GPU
            ;; skins retain their vertex correspondence and palette.
            (and (render-skin-for-mesh mesh) (not baked-wing)) (pmap-has (registry-meshes reg) key)
            (and kind (not (eq (registry-model reg kind) (registry-model (base-mod-registry) kind))))) batch
        (let* ((lite (and (keywordp key) (gethash key (lite-stock-meshes))))
               (base (if (and lite (< (mesh-triangle-count lite) (mesh-triangle-count mesh))) lite mesh))
               (reduced (if (and (render-skin-for-mesh base) (not baked-wing)) base (r40-actor-mesh base tier))))
          (if (eq reduced mesh) batch (batch-with batch :key (list (batch-key batch) :r40-actor-lod tier) :mesh reduced))))))

(defun r40-actor-lod-frame (frame g)
  "Reduce visual triangles before the renderer's actor budget selection.
   Never drop an actor, limb or effect. Escalate whole mesh detail tiers in
   a populated scene; every instance retains identical packed transforms."
  (let* ((profile (settings-graphics (game-settings g)))
         (mobile (member :leaf-mobile-build *features*))
         (limit (if mobile 38333 (case profile (:low-end 100000) (:performance 140000) (:balanced 180000) (t 300000))))
         (batches (frame-batches frame)))
    (if (or (eq profile :quality) (eq (game-mode g) :photo)) frame
        (labels ((cost (bs) (loop for b in bs when (r40-actor-batch-p b) sum (* (batch-count b) (mesh-triangle-count (batch-mesh b))))))
          (let ((tier (if (or mobile (eq profile :low-end)) 1 0)))
            (when (> (cost batches) limit)
              (loop for level from tier to 2 for candidate = (mapcar (lambda (b) (r40-actor-reduce-batch b g level)) batches)
                    when (or (<= (cost candidate) limit) (= level 2))
                      do (return-from r40-actor-lod-frame (frame-with frame :batches candidate))))
            frame)))))

(defun game-frame (g)
  "PURE: the whole game as one picture description."
  (setf g (road-game-sync g))
  (let* ((*ui-language* (settings-language (game-settings g)))
         (*mod-text-catalog* (registry-mod-translations (game-registry g)))
         (leaf:*ui-text-transform* (when (eq *ui-language* :pt-br) #'localized))
         (frame (cond ((intro-active-p g) (cinematic-frame g))
                     ((and (eq (game-mode g) :menu) (eq (menu-screen g) :character-room)) (character-room-frame g))
                     ((and (eq (game-mode g) :menu) (eq (menu-screen g) :character-name))
                      (make-frame :time (game-time g) :ui (game-ui g)))
                     ((workshop-open-p g) (workshop-frame g))
                     (t (r40-actor-lod-frame (lighter-world-frame (world-frame g) g) g)))))
    (if (settings-reduced-flashes (game-settings g)) (reduce-screen-effects frame) frame)))

(defun chromatic-atmosphere (g a)
  "Sky and fog recover as the player enters actual restored ground. Terrain
   and water still use their individual per-pixel zone weights."
  (if (not (or (pilgrimage-p (game-world g)) (campaign-chromatic-mode-p (game-world g)))) a
      (let* ((p (player-pos (game-player g)))
             (k (loop for z in (game-zones g)
                      maximize (- 1.0 (smoothstep (- (v4-w z) 10.0) (+ (v4-w z) 6.0)
                                                   (xz-distance p (v3 (v4-x z) 0.0 (v4-z z))))))))
        (flet ((wash (c) (let ((l (+ (* .30 (v4-x c)) (* .59 (v4-y c)) (* .11 (v4-z c)))))
                           (v4-lerp (v4 (* l .86f0) (* l .80f0) (* l 1.12f0) 1.0) c (float (or k 0.0) 1.0)))))
          (atmosphere-with a :sun-color (wash (atmosphere-sun-color a)) :ambient (wash (atmosphere-ambient a))
                             :fog-color (wash (atmosphere-fog-color a)) :horizon (wash (atmosphere-horizon a))
                             :zenith (wash (atmosphere-zenith a)))))))
;;;; The old world blight affects the landscape, including roads and buildings.
;;;; Preserve immutable packed buffers and GPU residency: one cached recolor per
;;;; original static instance array, not a new upload on every frame.
(defvar *ink-scenery-cache* (make-hash-table :test #'eq :weakness :key))
(defvar *r55-ink-batch-cache* (make-hash-table :test #'eq :weakness :key))
(defun campaign-ink-scenery-batches (g batches)
  (if (not (campaign-chromatic-mode-p (game-world g))) batches
      (mapcar
       (lambda (b)
         (if (not (eq (batch-material b) :toon)) b
             (let* ((source (batch-data b))
                    (ink (or (gethash source *ink-scenery-cache*)
                             (let ((data (copy-seq source)))
                               (loop for i from 21 below (length data) by +instance-floats+
                                     do (setf (aref data i) 1f0))
                               (when (> (hash-table-count *ink-scenery-cache*) 768)
                                 (clrhash *ink-scenery-cache*))
                               (setf (gethash source *ink-scenery-cache*) data)))))
               (or (gethash b *r55-ink-batch-cache*)
                   (progn
                     (when (>= (hash-table-count *r55-ink-batch-cache*) 768)
                       (clrhash *r55-ink-batch-cache*))
                     (setf (gethash b *r55-ink-batch-cache*) (batch-with b :data ink)))))))
       batches)))
(defun world-frame (g)
  "PURE: the valley, and everything in it, as one picture description."
  (let* ((*world-query-cache* (make-hash-table :test #'eq)) (terrain (game-terrain g)) (mode (game-mode g)) (items (game-vfx-items g))
         (remote (or (dungeon-active-p (game-world g)) (campaign-atlas-remote-p (game-world g)))))
    (make-frame :time (game-time g)
                :camera (game-camera g)
                :atmosphere (let ((pos (player-pos (game-player g))))
                              (multiple-value-bind (kind strength) (weather-here g)
                                (chromatic-atmosphere g (season-atmosphere (weather-atmosphere (life-atmosphere (game-world g) (atmosphere-at (terrain-regions terrain) (v3-x pos) (v3-z pos) (world-clock (game-world g)))) kind strength) (world-clock (game-world g))))))
                :batches (append (unless (dungeon-active-p (game-world g)) (r40-game-terrain-batches g))
                                 (campaign-ink-scenery-batches g (let ((visible (r32-visible-generated-scenery terrain (game-scenery g) (player-pos (game-player g)) (settings-graphics (game-settings g))))) (if remote visible (civic-scenery-batches g visible))))
                                 (unless remote (when (civic-growth-p (game-world g)) (append (civic-built-road-batches g) (civic-road-project-batches g) (city-construction-batches g))))
                                 (entity-batches g)
                                 (campaign-ink-scenery-batches g (dungeon-portals-batches g))
                                 (campaign-ink-scenery-batches g (opening-recovery-batches g))
                                 (campaign-ink-scenery-batches g (regional-recovery-batches g))
                                 (campaign-ink-scenery-batches g (regional-chapter-batches g))
                                 (campaign-ink-scenery-batches g (adventure-road-batches g))
                                 (unless remote (railway-train-batches g))
                                 (unless remote (ruin-dynamic-batches g))
                                 (gear-resource-batches g)
                                 (unless remote (caravan-batches g))
                                 (unless remote (witness-batches g))
                                 (unless remote (pilgrimage-batches g))
                                 (player-batches g)
                                 (companion-batches g)
                                 (swing-batches g)
                                 (claw-contact-batches g)
                                 (items->batches items (game-meshes g))
                                 (coach-batches g)
                                 (loom-spatial-grid-batches g)
                                 (when (member mode '(:draw :cast)) (if (margin-apparatus-p g) (loom-batches g) (mandala-batches g))))
                :lights (append (game-lights g) (coach-lights g))
                :zones (game-zones g)
                :emitters (append (game-emitters g) (coach-emitters g) (items-of items :spray)
                                  (multiple-value-bind (kind strength) (weather-here g) (weather-emitters kind strength (player-pos (game-player g)))))
                :postfx (photo-postfx-of g (flash-postfx g
                         (let* ((hurt (saturate (- 1.0 (/ (- (game-time g) (game-hurt-at g)) 0.5))))
                               (low (if (and (eq mode :explore) (<= (hero-hp (game-hero g)) 2))
                                        (* 0.25 (+ 1.0 (sin (* 5.0 (game-time g))))) 0.0))
                               (red (+ hurt low)))
                          (make-postfx :moon-time (cond ((and (eq mode :cast) (main-blotted-p g)) 0.7)
                                                        ((and (eq mode :cast) (not (eq (game-pace g) :normal))) 1.0)
                                                        (t 0.0))
                                       :exposure (if (game-won g) 1.04 .84)
                                       :contrast 1.17 :shadow-tint (v4 .91 .92 1.05 .28)
                                       :highlight-tint (v4 1.04 1.01 .94 .20)
                                       :bloom 0.10 :grain 0.004
                                       :vignette (+ (if (eq mode :menu) 0.60 0.16) (* 0.5 red))
                                       :aberration (* 0.012 hurt)
                                       :saturation (if (eq mode :defeat) 0.3 1.18)
                                       :tint (v4 1.0 (- 1.0 (* 0.5 red)) (- 1.0 (* 0.5 red)) 1.0)))))
                :ui (if (photo-clean-ui-p g) '() (append (game-ui g) (when (member mode '(:explore :draw :cast :defeat)) (items-of items :label))))
                :capture (and (eq mode :photo) (game-photo g) (photo-path (game-photo g))))))
