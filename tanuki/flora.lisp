;;;; flora.lisp — what grows where. A PLANT KIND is a pure function (placements salt) -> pieces, where a piece is
;;;; one batch's worth of instances: (mesh-key material outline instances). A region lists the kinds that grow in it
;;;; and how many to try to scatter; BUILD-SCENERY seeds the placements, asks each kind for its pieces and merges
;;;; pieces that share a mesh, so the whole world is a handful of draw calls however many regions there are.

(in-package :tanuki)

(defun instance-tilted (x y z sx sy sz color &key (yaw 0.0) (pitch 0.0) (roll 0.0) (emissive 0.0) (corruptible 1.0) (sway 0.0))
  "Like INSTANCE-AT, but the mesh may also lean: PITCH about X, then ROLL about Z, then YAW about Y."
  (make-draw-inst :matrix (mat4-trs (v3 x y z)
                                    (quat-mul (quat-axis-angle (v3 0 1 0) yaw)
                                              (quat-mul (quat-axis-angle (v3 1 0 0) pitch) (quat-axis-angle (v3 0 0 1) roll)))
                                    (v3 sx sy sz))
                  :color color :params (v4 emissive corruptible sway 0.0)))

(defun piece (mesh outline instances &optional (material :toon) surface) (list mesh material outline instances surface))
(defparameter +trunk-colour+ (rgb 0.50 0.32 0.23) "Bark is lit by its texture, so the tint over it is light.")
(defun roll-of (i k) "A stable pseudo-random number in [0, 1) for item I and purpose K." (unit-float (hash2 i k)))
(defun around (x z yaw a b) "(values x' z'): the point (A, B) in the frame of a thing at (X, Z) turned by YAW."
  (values (+ x (* a (cos yaw)) (* b (sin yaw))) (+ z (* (- a) (sin yaw)) (* b (cos yaw)))))

;;; --- The kinds -------------------------------------------------------------------------------------------------

(defun conifer-pieces (placements salt tier-colour tiers)
  "A trunk and TIERS stacked cones. Pines in the Hollow, snow-laden ones in the peaks."
  (let ((trunks '()) (tops '()))
    (loop for (x z h) in placements for i from salt
          do (let ((s (+ 0.8 (* 0.9 (roll-of i 3)))) (yaw (* 6.28 (roll-of i 9))))
               (push (instance-at x (- h 0.2) z (* 0.3 s) (* 2.6 s) (* 0.3 s) (tint +trunk-colour+ 0.1 i) :yaw yaw) trunks)
               (loop for tier below tiers
                     do (let ((k (- 1.0 (* 0.27 tier))))
                          (push (instance-at x (+ h (* s (+ 1.4 (* 1.25 tier)))) z (* 2.0 s k) (* 2.3 s) (* 2.0 s k)
                                             (tint tier-colour 0.22 (+ i tier)) :sway (+ 0.15 (* 0.1 tier)))
                                tops))))
          finally (return (list (piece :trunk 1.6 trunks :toon :bark) (piece :pine-tier 1.6 tops :toon :leaf))))))

(defun pine-pieces (placements salt) (conifer-pieces placements salt (rgb 0.23 0.50 0.34) 3))
(defun snow-pine-pieces (placements salt) (conifer-pieces placements salt (rgb 0.82 0.9 0.94) 4))

(defun round-tree-pieces (placements salt)
  (let ((trunks '()) (crowns '()))
    (loop for (x z h) in placements for i from salt
          do (let ((s (+ 0.8 (* 0.9 (roll-of i 3)))) (yaw (* 6.28 (roll-of i 9))))
               (push (instance-at x (- h 0.2) z (* 0.3 s) (* 2.6 s) (* 0.3 s) (tint +trunk-colour+ 0.1 i) :yaw yaw) trunks)
               (push (instance-at x (+ h (* 3.6 s)) z (* 2.1 s) (* 1.7 s) (* 2.1 s) (tint (rgb 0.46 0.68 0.31) 0.25 i) :sway 0.35) crowns)))
    (list (piece :trunk 1.6 trunks :toon :bark) (piece :crown 1.6 crowns :toon :leaf))))

(defun quote-tree-pieces (placements salt)
  "The Quotation Wood's tree: a pale trunk topped with two hanging drops, like the marks round a spoken line."
  (let ((trunks '()) (drops '()))
    (loop for (x z h) in placements for i from salt
          do (let ((s (+ 0.8 (* 0.8 (roll-of i 3)))) (yaw (* 6.28 (roll-of i 9))))
               (push (instance-at x (- h 0.2) z (* 0.26 s) (* 3.1 s) (* 0.26 s) (tint (rgb 0.9 0.84 0.72) 0.1 i) :yaw yaw) trunks)
               (dolist (side '(-1.0 1.0))
                 (multiple-value-bind (dx dz) (around x z yaw (* side 0.95 s) 0.0)
                   (push (instance-tilted dx (+ h (* 4.0 s)) dz (* 0.8 s) (* 0.95 s) (* 0.8 s) (tint (rgb 0.76 0.68 0.29) 0.25 (+ i (* 3 side)))
                                          :yaw yaw :pitch 3.1416 :roll (* side -0.35) :emissive 0.12 :sway 0.4)
                         drops)))))
    (list (piece :trunk 1.6 trunks :toon :bark) (piece :drop 1.6 drops :toon :leaf))))

(defun willow-pieces (placements salt)
  "A stooped marsh tree: thick trunk, a dark skirt of hanging leaves under a paler dome."
  (let ((trunks '()) (domes '()))
    (loop for (x z h) in placements for i from salt
          do (let ((s (+ 0.8 (* 0.7 (roll-of i 3)))))
               (push (instance-at x (- h 0.3) z (* 0.38 s) (* 2.6 s) (* 0.38 s) (tint (rgb 0.5 0.4 0.32) 0.1 i)) trunks)
               (push (instance-at x (+ h (* 1.5 s)) z (* 3.3 s) (* 1.6 s) (* 3.3 s) (tint (rgb 0.16 0.38 0.32) 0.15 i) :sway 0.5) domes)
               (push (instance-at x (+ h (* 2.3 s)) z (* 2.6 s) (* 1.5 s) (* 2.6 s) (tint (rgb 0.38 0.60 0.42) 0.2 i) :sway 0.35) domes)))
    (list (piece :trunk 1.6 trunks :toon :bark) (piece :dome 1.6 domes :toon :leaf))))

(defun reed-pieces (placements salt)
  "A clump of tall reeds, each with a brown cattail head."
  (let ((blades '()) (heads '()))
    (loop for (x z h) in placements for i from salt
          do (dotimes (k 4)
               (let* ((a (+ (* 1.57 k) (* 6.0 (roll-of i 4)))) (tall (+ 1.5 (* 1.2 (roll-of (+ i k) 5))))
                      (rx (+ x (* 0.32 (cos a)))) (rz (+ z (* 0.32 (sin a)))))
                 (push (instance-tilted rx (+ h 0.05) rz 0.2 tall 1.0 (tint (rgb 0.52 0.62 0.3) 0.25 (+ i k)) :yaw (* 6.28 (roll-of (+ i k) 6))
                                        :roll (* 0.22 (- (roll-of (+ i k) 7) 0.5)) :sway 1.0)
                       blades)
                 (when (zerop (mod k 2))
                   (push (instance-at rx (+ h (* 0.82 tall)) rz 0.07 0.42 0.07 (rgb 0.42 0.27 0.18) :sway 0.9) heads)))))
    (list (piece :blade 0.0 blades :toon :leaf) (piece :cylinder 1.2 heads :toon :timber))))

(defun cactus-pieces (placements salt)
  "A candelabra of green: a trunk with two arms, each joined to it by a sideways elbow."
  (let ((cylinders '()) (caps '()))
    (loop for (x z h) in placements for i from salt
          do (let* ((s (+ 0.8 (* 0.8 (roll-of i 3)))) (yaw (* 6.28 (roll-of i 9))) (col (tint (rgb 0.3 0.55 0.32) 0.12 i)))
               (push (instance-at x (- h 0.1) z (* 0.4 s) (* 2.6 s) (* 0.4 s) col) cylinders)
               (push (instance-at x (+ h (* 2.5 s)) z (* 0.4 s) (* 0.5 s) (* 0.4 s) col) caps)
               (loop for side in '(-1.0 1.0) for lift in (list (* 1.0 s) (* 1.5 s))
                     do (multiple-value-bind (ax az) (around x z yaw (* side 0.66 s) 0.0)
                          (push (instance-tilted x (+ h lift) z (* 0.25 s) (* 0.66 s) (* 0.25 s) col :yaw yaw :roll (* side -1.5708)) cylinders)
                          (push (instance-at ax (+ h lift -0.1) az (* 0.26 s) (* (+ 0.9 (* 0.3 side)) s) (* 0.26 s) col) cylinders)
                          (push (instance-at ax (+ h lift (* (+ 0.8 (* 0.3 side)) s)) az (* 0.26 s) (* 0.34 s) (* 0.26 s) col) caps)))))
    (list (piece :cylinder 1.4 cylinders :toon :leaf) (piece :dome 1.4 caps :toon :leaf))))

(defun spire-pieces (placements salt)
  "Frost crystals: a tall shard with two leaning ones, glowing faintly."
  (let ((shards '()))
    (loop for (x z h) in placements for i from salt
          do (let ((s (+ 0.7 (* 1.2 (roll-of i 3)))) (yaw (* 6.28 (roll-of i 9))))
               (push (instance-at x (- h 0.2) z (* 0.8 s) (* 3.4 s) (* 0.8 s) (tint (rgb 0.62 0.86 0.96) 0.12 i) :yaw yaw :emissive 0.45) shards)
               (dolist (side '(-1.0 1.0))
                 (multiple-value-bind (dx dz) (around x z yaw (* side 0.7 s) 0.2)
                   (push (instance-tilted dx (- h 0.2) dz (* 0.5 s) (* 1.9 s) (* 0.5 s) (tint (rgb 0.7 0.9 1.0) 0.1 (+ i 5)) :yaw yaw :roll (* side -0.4) :emissive 0.5)
                         shards)))))
    (list (piece :pyramid 1.4 shards :toon :ice))))

(defun mushroom-pieces (placements salt)
  "Toadstools in threes; the caps glow."
  (let ((stalks '()) (caps '()))
    (loop for (x z h) in placements for i from salt
          do (dotimes (k 3)
               (let* ((a (+ (* 2.1 k) (* 6.0 (roll-of i 4)))) (s (+ 0.55 (* 0.9 (roll-of (+ i k) 5))))
                      (mx (+ x (* 0.5 (cos a)))) (mz (+ z (* 0.5 (sin a)))) (cap (if (< (roll-of i 6) 0.5) (rgb 0.86 0.34 0.46) (rgb 0.95 0.74 0.34))))
                 (push (instance-at mx h mz (* 0.13 s) (* 0.8 s) (* 0.13 s) (rgb 0.92 0.88 0.8) :corruptible 0.8) stalks)
                 (push (instance-at mx (+ h (* 0.72 s)) mz (* 0.55 s) (* 0.42 s) (* 0.55 s) (tint cap 0.12 (+ i k)) :emissive 0.4) caps))))
    (list (piece :cylinder 0.0 stalks :toon :wax) (piece :dome 1.2 caps :toon :wax))))

(defun boulder-pieces (placed surface)
  "PLACED is a list of (variant instance); the stones come in three sculpted shapes, so there is one piece for each."
  (loop for key in '(:boulder-a :boulder-b :boulder-c) for variant from 0
        collect (piece key 1.8 (loop for (v instance) in placed when (= v variant) collect instance) :toon surface)))
(defun boulder-variant (i) (mod (floor (* 3 (roll-of i 11))) 3))
(defun rock-pieces (placements salt)
  (boulder-pieces (loop for (x z h) in placements for i from (+ salt 100)
                        collect (let ((s (+ 0.7 (* 1.5 (roll-of i 3)))))
                                  (list (boulder-variant i) (instance-at x (+ h (* 0.5 s)) z (* 1.15 s) (* 0.95 s) (* 1.0 s) (tint (rgb 0.74 0.72 0.8) 0.12 i) :yaw (* 6.28 (roll-of i 9))))))
                  :stone))
(defun sandstone-pieces (placements salt)
  "Taller, warmer rocks: weathered stacks."
  (boulder-pieces (loop for (x z h) in placements for i from salt
                        collect (let ((s (+ 0.8 (* 1.4 (roll-of i 3)))))
                                  (list (boulder-variant i) (instance-at x (+ h (* 0.8 s)) z (* 0.9 s) (* 1.5 s) (* 0.85 s) (tint (rgb 0.95 0.7 0.5) 0.12 i) :yaw (* 6.28 (roll-of i 9))))))
                  :stone))
(defun ice-rock-pieces (placements salt)
  (boulder-pieces (loop for (x z h) in placements for i from (+ salt 100)
                        collect (let ((s (+ 0.7 (* 1.4 (roll-of i 3)))))
                                  (list (boulder-variant i) (instance-at x (+ h (* 0.5 s)) z (* 1.1 s) (* 0.95 s) (* 0.95 s) (tint (rgb 0.8 0.9 1.0) 0.1 i) :yaw (* 6.28 (roll-of i 9)) :emissive 0.15))))
                  :ice))

(defun tuft-pieces (placements salt colour &optional (tall 1.0))
  ;; Deterministically add a small sprinkling of painted blooms to existing
  ;; grass placements. They are purely decorative; scattering and collision
  ;; retain their original data.
  (let ((blades '()) (petals '()) (centres '()))
    (loop for (x z h) in placements for i from salt
          do (let ((s (+ 0.7 (* 0.9 (roll-of i 3)))))
               (push (instance-at x (+ h 0.1) z (* 0.42 s) (* 0.75 s tall) (* 0.42 s)
                                  (tint colour 0.3 i) :yaw (* 6.28 (roll-of i 9)) :sway 1.0) blades)
               (when (< (roll-of i 27) 0.095)
                 (let ((y (+ h (* s tall 0.48))) (r (* s 0.115))
                       (col (if (< (roll-of i 28) 0.55) (rgb 0.95 0.57 0.47) (rgb 0.93 0.86 0.65))))
                   (dotimes (k 4)
                     (let ((a (+ (* 1.5708 k) (* 6.28 (roll-of i 12)))))
                       (push (instance-at (+ x (* r (cos a))) y (+ z (* r (sin a))) r (* r 0.75) r col
                                          :corruptible 0.85 :sway 0.35) petals)))
                   (push (instance-at x (+ y 0.035) z (* r 0.68) (* r 0.45) (* r 0.68)
                                      (rgb 0.91 0.59 0.19) :corruptible 0.8 :sway 0.35) centres)))))
    (list (piece :tuft 0.0 blades :toon :leaf)
          (piece :dome 0.4 petals :toon :leaf)
          (piece :dome 0.4 centres :toon :wax))))
(defun grass-pieces (placements salt) (tuft-pieces placements (+ salt 500) (rgb 0.45 0.7 0.3)))
(defun dry-grass-pieces (placements salt) (tuft-pieces placements (+ salt 500) (rgb 0.8 0.7 0.36) 0.9))
(defun fen-grass-pieces (placements salt) (tuft-pieces placements (+ salt 500) (rgb 0.3 0.54 0.4) 1.5))
(defun frost-grass-pieces (placements salt) (tuft-pieces placements (+ salt 500) (rgb 0.8 0.9 0.94) 0.8))

(defparameter +plant-kinds+
  (list ;; kind          maker               margin  min-h  max-h  collider radius
   (list :pine         #'pine-pieces         0.9   -0.8   13.0   0.7)
   (list :snow-pine    #'snow-pine-pieces    0.9   -0.8   14.0   0.7)
   (list :round        #'round-tree-pieces   0.9   -0.8   13.0   0.7)
   (list :quote        #'quote-tree-pieces   0.9   -0.8   13.0   0.6)
   (list :willow       #'willow-pieces       0.9   -1.2    2.5   0.8)
   (list :reed         #'reed-pieces         0.3   -1.3    0.4   0.0)
   (list :cactus       #'cactus-pieces       0.9    0.0   10.0   0.7)
   (list :spire        #'spire-pieces        0.9    0.5   16.0   0.8)
   (list :mushroom     #'mushroom-pieces     0.3   -1.2   13.0   0.0)
   (list :rock         #'rock-pieces         0.4   -0.8   13.0   1.1)
   (list :sandstone    #'sandstone-pieces    0.5    0.0   12.0   1.2)
   (list :ice-rock     #'ice-rock-pieces     0.5    0.5   16.0   1.1)
   (list :grass        #'grass-pieces        0.1   -0.8    9.0   0.0)
   (list :dry-grass    #'dry-grass-pieces    0.1   -0.8    9.0   0.0)
   (list :fen-grass    #'fen-grass-pieces    0.1   -1.3    2.0   0.0)
   (list :frost-grass  #'frost-grass-pieces  0.1   -0.8   12.0   0.0))
  "What can grow: (kind maker margin min-height max-height collider-radius). Regions name kinds from this table.")

(defparameter +wild-plants+ '((:pine 1050) (:round 610) (:rock 420) (:grass 4200))
  "What grows between the regions, over the whole map.")

(defun plant-kind (kind) (or (assoc kind +plant-kinds+) (error "no plant kind ~S (try one of ~{~S~^ ~})" kind (mapcar #'first +plant-kinds+))))

;;; --- The shrines' own scenery --------------------------------------------------------------------------------------

(defun pillar-instances (terrain shrine)
  "A ring of stone posts around a shrine, a pale floor disc and a few raked rings."
  (let* ((p (shrine-pos shrine)) (x0 (v3-x p)) (z0 (v3-z p)) (r 12.0))
    (loop for a in (opening-shrine-angles shrine)
          collect (let ((x (+ x0 (* r (cos a)))) (z (+ z0 (* r (sin a)))))
                    (instance-at x (terrain-height terrain x z) z 0.55 (+ 2.2 (* 0.5 (sin (* 3.0 a)))) 0.55 (rgb 0.62 0.6 0.7))))))

(defun shrine-post-trims (terrain shrine)
  "Base and cap ornaments for every existing pillar. The original collider
   and pillar locations remain unchanged."
  (let* ((p (shrine-pos shrine)) (x0 (v3-x p)) (z0 (v3-z p)) (r 12.0))
    (loop for a in (opening-shrine-angles shrine)
          append (let* ((x (+ x0 (* r (cos a)))) (z (+ z0 (* r (sin a))))
                        (y (terrain-height terrain x z)) (height (+ 2.2 (* 0.5 (sin (* 3.0 a))))))
                   (list (instance-at x y z 0.68 0.23 0.68 (rgb 0.37 0.30 0.42))
                         (instance-at x (+ y height -0.19) z 0.62 0.15 0.62 (rgb 0.69 0.50 0.29))
                         (instance-at x (+ y height -0.04) z 0.72 0.17 0.72 (rgb 0.42 0.34 0.48)))))))

(defun shrine-floor-instances (terrain shrine)
  (let ((p (shrine-pos shrine)))
    (list (instance-at (v3-x p) (+ 0.04 (terrain-height terrain (v3-x p) (v3-z p))) (v3-z p) 7.0 1.0 7.0 (rgb 0.5 0.46 0.42)
                       :corruptible 0.6))))

;;; --- Putting it all together -----------------------------------------------------------------------------------

(defun scatter-kind (terrain kind count seed &key (center '(0.0 0.0)) (extent 105.0) (inside :anywhere) occupancy)
  "(values pieces colliders) for COUNT tries at scattering KIND."
  (destructuring-bind (name maker margin min-h max-h radius) (plant-kind kind)
    (declare (ignore name))
    (let ((placements (scenery-placement terrain seed count :center center :extent extent :inside inside
                                                           :margin margin :min-h min-h :max-h max-h :kind kind :radius radius :occupancy occupancy)))
      (values (funcall maker placements (mod seed 4000))
              (when (plusp radius) (loop for (x z) in placements collect (list x z radius)))))))

(defun group-pieces (pieces meshes surfaces)
  "Merge pieces that share a mesh, material, outline and surface into batches (their instances concatenated). SURFACES is the table that
surface names are looked up in."
  (let ((groups '()))
    (dolist (p pieces)
      (destructuring-bind (mesh material outline instances surface) p
        (when instances
          (let ((entry (assoc (list mesh material outline surface) groups :test #'equal)))
            (if entry
                (setf (cdr entry) (nconc (cdr entry) (copy-list instances)))
                (setf groups (append groups (list (cons (list mesh material outline surface) (copy-list instances))))))))))
    (loop for ((mesh material outline surface) . instances) in groups
          collect (batch-of (intern (format nil "SCENERY-~A-~A-~A-~A" mesh material outline surface) :keyword)
                            (pmap-get meshes mesh) material instances :outline (float outline 1.0) :surface (and surface (pmap-get surfaces surface))))))

(defun roadbed-batches (terrain surfaces)
  "Crowned road mesh and dark sloping shoulder with actual volume.
   At intersections all strips sample the same grade for smooth walking."
  (loop for (x z xx zz half kind material road-key) in (roadbed-segments) for i from 0
        for dx = (- xx x) for dz = (- zz z) for len = (sqrt (+ (* dx dx) (* dz dz)))
        for nx = (/ dz len) for nz = (/ (- dx) len)
        for ox = (* .5f0 (+ x xx)) for oz = (* .5f0 (+ z zz))
        for key = (or road-key (list :graded-road i))
        for mesh = (parametric-mesh key
                     (lambda (u v)
                       (let* ((side (* (- (* 2f0 u) 1f0) half))
                              (wx (+ x (* dx v) (* nx side))) (wz (+ z (* dz v) (* nz side)))
                              (rise (roadbed-height-offset wx wz)))
                         (values (- wx ox) (+ (terrain-visual-height terrain wx wz) rise
                                               ;; Edges meet the soil, the top avoids depth fighting.
                                               (if (and (> rise .001f0) (< (abs (- (* 2f0 u) 1f0)) .95f0)) (+ .014f0 (* .00004f0 i)) -.035f0))
                                 (- wz oz))))
                     12 (max 2 (ceiling len .85f0)))
        for painted = (mesh-paint mesh
                         (lambda (x y z nx ny nz u v)
                           (declare (ignore x y z nx ny nz v))
                           (let* ((edge (smoothstep .72f0 .99f0 (abs (- (* 2f0 u) 1f0))))
                                  (shade (- 1f0 (* .53f0 edge))))
                             (values shade shade shade 1f0))) :mode :multiply)
        collect (batch-of key painted :toon
                  (list (make-draw-inst :matrix (mat4-translation (v3 ox 0f0 oz))
                            :color (case material (:cobble (rgb .69 .65 .59)) (:boardwalk (rgb .70 .54 .35))
                                     (:stone-road (rgb .74 .65 .53)) (otherwise (rgb .66 .49 .32)))
                            :params (v4 0f0 0f0 0f0 0f0)))
                  :surface (pmap-get surfaces material))))

(defun road-edge-pieces (terrain)
  "Small bevelled curb blocks sit in the shoulder, with breaks at junctions.
   Dirt tracks instead get occasional gravel clusters. All are instanced."
  (let ((curbs nil) (gravel nil))
    (loop for (x z xx zz half kind material road-key) in (roadbed-segments) for id from 0
          for dx = (- xx x) for dz = (- zz z)
          for len = (sqrt (+ (* dx dx) (* dz dz)))
          for nx = (/ dz len) for nz = (/ (- dx) len)
          for yaw = (atan dx dz)
          unless road-key do (loop for u from 1.10f0 below (- len 1.1f0)
                   by (if (member material '(:stone-road :cobble)) 1.05f0 2.1f0)
                   for i from 0 do
               (dolist (sgn '(-1f0 1f0))
                 (let* ((r (+ (* id 101) (* i 7) (if (minusp sgn) 1 3)))
                        (off (* sgn half .90f0))
                        (wx (+ x (* dx (/ u len)) (* nx off)))
                        (wz (+ z (* dz (/ u len)) (* nz off)))
                        (rise (roadbed-height-offset wx wz)))
                   ;; At a crossing, there is a full-width crowned road
                   ;; under this proposed curb: leave it clear.
                   (when (< rise .074f0)
                     (let ((h (terrain-visual-height terrain wx wz)))
                       (cond ((and (member material '(:stone-road :cobble)) (eq kind :main))
                              (push (instance-tilted wx (+ h .04f0) wz .13f0 .09f0 .44f0
                                      (tint (rgb .55 .51 .45) .11f0 r) :yaw yaw) curbs))
                             ((and (eq material :earth-road) (< (roll-of r 9) .45f0))
                              (push (instance-tilted wx (+ h .02f0) wz .17f0 .10f0 .20f0
                                      (tint (rgb .60 .50 .38) .13f0 r) :yaw (* +tau+ (roll-of r 10))) gravel)))))))))
    (list (piece :painted-beam 0f0 curbs :toon :painted-cutstone)
          (piece :boulder-a 0f0 gravel :toon :stone))))

(defun settled-ground-pieces (terrain registry seed)
  "Scatter small, genuinely three-dimensional ground cover in yards and on
   roadside verges. Reserve even unbuilt lots to avoid grass inside future rooms."
  (let ((grass nil) (stones nil)
        (lots (loop for (kind x z . props) in (registry-placements registry)
                    when (member kind '(:frontier-house :village-hall :village-well :frontier-stall :civic-farm :patron-temple))
                    collect (list x z (case kind (:frontier-house
                              (* (getf props :size 1f0)
                                 (architect-house-radius (getf props :theme) (getf props :house-seed) (getf props :house-role))))
                              (:village-hall 11f0) (:patron-temple 7f0) (:civic-farm 6f0) (otherwise 2.5f0))))))
    (loop for v in +frontier-villages+ for vi from 0 do
      (loop for i below 1400 for salt = (+ seed (* vi 2101) i)
            for lx = (* 58f0 (- (* 2f0 (roll-of salt 3)) 1f0))
            for lz = (* 58f0 (- (* 2f0 (roll-of salt 7)) 1f0))
            for p = (village-world-point v lx lz)
            for x = (v3-x p) for z = (v3-z p)
            when (and (< (+ (* lx lx) (* lz lz)) 3250f0)
                      (not (railway-clearance-p x z 1.7f0))
                      (notany (lambda (lot) (< (+ (expt (- x (first lot)) 2) (expt (- z (second lot)) 2))
                                               (expt (+ (third lot) .6f0) 2))) lots))
              do (let ((h (terrain-visual-height terrain x z)))
                   (when (> h (+ *water-level* .35f0))
                     (if (< (roll-of salt 17) .28f0)
                         (push (instance-tilted x (- h .027f0) z
                                 (+ .12f0 (* .20f0 (roll-of salt 11))) .13f0 .17f0
                                 (rgb .56 .52 .42) :yaw (* +tau+ (roll-of salt 12))) stones)
                         (let ((col (case (fifth v) (:snow (rgb .64 .76 .70)) (:steppe (rgb .71 .59 .32))
                                          (:fen (rgb .34 .54 .31)) (otherwise (rgb .39 .57 .26)))))
                           (push (instance-tilted x (- h .02f0) z .22f0
                                   (+ .18f0 (* .24f0 (roll-of salt 22))) .20f0
                                   (tint col .18f0 salt) :yaw (* +tau+ (roll-of salt 24)) :sway .25f0) grass)))))))
    (list (piece :tuft 0f0 grass :toon :leaf) (piece :boulder-a 0f0 stones :toon :stone))))

(defun opening-planting (terrain)
  "Cluster trees, mossy stones, grasses and flowers in deliberate beds. All
   collision-bearing specimens keep a buffer away from the signed footpaths."
  (let ((pieces nil) (colliders nil))
    (labels ((plant (kind points salt)
               (destructuring-bind (name maker margin lo hi radius) (plant-kind kind)
                 (declare (ignore name margin))
                 (let ((placed (loop for (x z) in points
                                     for h = (terrain-height terrain x z)
                                     when (and (<= lo h hi)
                                               (> (opening-walk-distance x z) (if (plusp radius) 3.5 2.0)))
                                       collect (list x z h))))
                   ;; The tended clearing retains a little more colour than the
                   ;; blighted outer woods. Same instance geometry and collision.
                   (dolist (p (funcall maker placed salt))
                     (destructuring-bind (mesh material outline instances surface) p
                       (push (piece mesh outline
                                    (mapcar (lambda (inst)
                                              (let ((v (draw-inst-params inst)))
                                                (draw-inst-with inst :params (v4 (v4-x v) (* .55 (v4-y v)) (v4-z v) (v4-w v)))))
                                            instances)
                                    material surface) pieces)))
                   (when (plusp radius)
                     (dolist (p placed) (push (list (first p) (second p) radius) colliders)))))))
      (loop for (kind . points) in +opening-groves+ for i from 0 do (plant kind points (+ 713 (* i 55))))
      (loop for (x z r) in +opening-garden-beds+ for i from 0
            for points = (loop for k below 11
                               for a = (* 6.283 (roll-of (+ (* 29 i) k) 219))
                               for radius = (* r (sqrt (roll-of (+ (* 29 i) k) 28)))
                               collect (list (+ x (* radius (cos a))) (+ z (* radius (sin a)))))
            do (plant :grass points (+ 1100 (* i 29)))
               (when (evenp i) (plant :mushroom (subseq points 0 1) (+ 1500 i))))
      (values pieces colliders))))

(defun opening-architecture (terrain meshes surfaces)
  (flet ((root (point &optional (yaw 0f0))
           (mat4-mul (mat4-translation (terrain-point terrain (first point) (second point))) (mat4-rotation-y yaw))))
    (let ((parts (append
                  (opening-plaza (root +opening-plaza-centre+))
                  (opening-teahouse (root +opening-teahouse-centre+))
                  (opening-storehouse (root +opening-storehouse-centre+))
                  (opening-garden (root +opening-garden-centre+))
                  (opening-waypost (root '(-5.7f0 11.6f0)) -1f0)
                  (opening-waypost (root '(6.2f0 6.2f0)) 1f0)
                  (opening-route-gate (root '(-20.0f0 15.4f0) (/ +pi+ 2f0)))
                  (opening-route-gate (root '(25.6f0 18.2f0) (/ +pi+ 2f0)))
                  (loop for (x z) in +opening-lanterns+
                        when (> (terrain-height terrain x z) -.8)
                        append (lantern-model (root (list x z)) 0f0 .55f0)))))
      (model-parts->batches :opening-architecture meshes parts :outline 1.25 :surfaces surfaces))))
(defun opening-architecture-colliders (terrain)
  (destructuring-bind (tx tz) +opening-teahouse-centre+
    (destructuring-bind (sx sz) +opening-storehouse-centre+
      (append (loop for dx in '(-2.35f0 2.35f0) append
                    (loop for dz in '(-1.9f0 1.9f0) collect (list (+ tx dx) (+ tz dz) .46f0)))
              (list (list tx (- tz 1.1f0) .94f0) (list (- tx 1.4f0) (- tz 1.34f0) .62f0)
                    (list (+ tx 1.4f0) (- tz 1.34f0) .62f0))
              ;; Closed storage hut, physically solid around its perimeter.
              (loop for x from -1.9f0 to 2.0f0 by .8f0 append
                    (list (list (+ sx x) (- sz 1.55f0) .59f0) (list (+ sx x) (+ sz 1.55f0) .59f0)))
              (loop for z from -.8f0 to .81f0 by .8f0 append
                    (list (list (- sx 1.95f0) (+ sz z) .59f0) (list (+ sx 1.95f0) (+ sz z) .59f0)))
              (loop for (x z) in '((-20f0 15.4f0) (25.6f0 18.2f0))
                    append (list (list x (- z 1.7f0) .42f0) (list x (+ z 1.7f0) .42f0)))
              (list (list -5.7f0 11.6f0 .30f0) (list 6.2f0 6.2f0 .30f0))
              (loop for (x z) in +opening-lanterns+
                    when (> (terrain-height terrain x z) -.8) collect (list x z .38f0))))))
(define-model bell-court-monument (height)
  (:let ((stone (rgb .42 .40 .45)) (trim (rgb .62 .55 .49))))
  (part foot :mesh :sculptor-stone-base :surface :stone :scale (.64 .45 .64) :color stone)
  (part post :mesh :cylinder :surface :stone :at (0 .30 0) :scale (.34 height .34) :color stone)
  (part upper :mesh :torus :surface :stone :at (0 (+ .26 height) 0) :scale (.44 .09 .44) :color trim)
  (part cap :mesh :sculptor-stone-base :surface :stone :at (0 (+ .30 height) 0) :scale (.47 .25 .47) :color trim)
  (part seal :mesh :torus :surface :gold :at (0 (* .68 height) .35) :rot (1.5708 0 0) :scale (.19 .19 .19) :color (rgb .84 .57 .31) :emissive .1))

(defun bell-court-monuments (terrain meshes surfaces)
  "A deliberate ring of carved witnesses around the boss court. Gaps at the
   road and bell create an entrance and a clear combat silhouette."
  (model-parts->batches :bell-court-witnesses meshes
     (loop for a in +opening-bell-posts+
           for i from 0 for x = (+ 23.0 (* 10.9 (sin a))) for z = (+ 43.0 (* 10.9 (cos a)))
           when (>= (terrain-height terrain x z) (+ *water-level* .3))
           append (bell-court-monument
                   (mat4-mul (mat4-translation (terrain-point terrain x z)) (mat4-rotation-y (+ a +pi+)))
                   (if (member i '(2 5)) 1.1 2.0)))
     :outline 1.6 :surfaces surfaces))

(defun build-scenery (registry terrain &key (seed 2024))
  "PURE: every region's plants, the wilds between them, and each shrine's ring of posts, as batches and colliders."
  (let* ((regions (registry-regions registry)) (shrines (registry-all-shrines registry)) (meshes (registry-catalogue registry)) (surfaces (registry-surface-table registry))
         (areas (append (mapcar (lambda (r) (list (region-id r) (region-plants r) (list (region-x r) (region-z r)) (region-radius r))) regions)
                        (list (list nil +wild-plants+ '(0.0 0.0) (world-radius terrain)))))
         (pieces '()) (colliders '()) (occupancy (make-hash-table :test #'equal)))
    (loop for (id plants center extent) in areas for ai from 0
          do (loop for (kind count) in plants for ki from 0
                   do (multiple-value-bind (ps cs) (scatter-kind terrain kind count (+ seed (* 977 ai) (* 61 ki))
                                                                 :center center :extent extent :inside id :occupancy occupancy)
                        (setf pieces (append pieces ps) colliders (append colliders cs)))))
    (multiple-value-bind (authored authored-colliders) (opening-planting terrain)
      (setf pieces (append pieces authored (settled-ground-pieces terrain registry seed) (road-edge-pieces terrain)) colliders (append colliders authored-colliders)))
    (make-scenery
     :natural-colliders colliders
     :batches (append (mapcar (lambda (b) (batch-with b :key (list :vegetation (batch-key b)))) (group-pieces pieces meshes surfaces))
                      (opening-architecture terrain meshes surfaces)
                      (bell-court-monuments terrain meshes surfaces)
                      (ruin-scenery-batches registry terrain)
                      (roadbed-batches terrain surfaces)
                      (railway-track-batches terrain meshes surfaces)
                      (list (batch-of :pillars (pmap-get meshes :cylinder) :toon (mapcan (lambda (s) (pillar-instances terrain s)) shrines) :outline 2.0f0 :surface (pmap-get surfaces :stone))
                            (batch-of :pillar-trims (pmap-get meshes :cylinder) :toon (mapcan (lambda (s) (shrine-post-trims terrain s)) shrines)
                                      :outline 1.1 :surface (pmap-get surfaces :stone))
                            (batch-of :floors (pmap-get meshes :disc) :toon (mapcan (lambda (s) (shrine-floor-instances terrain s)) shrines) :surface (pmap-get surfaces :tile))))
     :colliders (append colliders (opening-architecture-colliders terrain)
                        (loop for a in +opening-bell-posts+
                              for x = (+ 23.0 (* 10.9 (sin a))) for z = (+ 43.0 (* 10.9 (cos a)))
                              when (>= (terrain-height terrain x z) (+ *water-level* .3)) collect (list x z .48))
                        (ruin-static-circles)
                        (when (> (terrain-size terrain) 2500f0)
                          (loop for (id name x z y) in +world-caves+ append
                                (loop for offset from -14f0 to 14f0 by 1.25f0 append
                                      (list (list (+ x 4.65f0) (+ z offset) .75f0)
                                            (list (- x 4.65f0) (+ z offset) .75f0)))))
                        (loop for (kind x z . props) in (registry-placements registry)
                              when (eq kind :heritage-site) collect (list x z (getf (heritage-site (getf props :heritage)) :radius 1.8)))
                        (loop for (kind x z . props) in (registry-placements registry)
                              when (member kind '(:frontier-house :frontier-stall :village-well :village-hall))
                                append (if (member kind '(:frontier-house :village-hall))
                                           (room-wall-circles (entity-with-props (make-entity :kind kind :pos (v3 x 0 z)) props))
                                           (list (list x z (case kind (:village-well 1.7f0) (otherwise 1.45f0))))))
                        (loop for (kind x z . props) in (registry-placements registry)
                              when (eq kind :village-gate)
                                append (loop for d in '(-4.0 4.0) for yaw = (getf props :yaw 0.0)
                                             collect (list (+ x (* d (cos yaw))) (- z (* d (sin yaw))) 0.82)))
                        ;; New garden tree has its own small trunk collider; beds
                        ;; stay walkable and garden paths are not blocked.
                        (loop for (kind x z . props) in (registry-placements registry)
                              when (eq kind :village-garden)
                                collect (multiple-value-bind (xx zz) (around x z (getf props :yaw 0.0) 0.0 -1.1)
                                          (list xx zz 0.37)))
                        (loop for s in shrines
                              append (loop for a in (opening-shrine-angles s)
                                           collect (list (+ (v3-x (shrine-pos s)) (* 12.0 (cos a)))
                                                         (+ (v3-z (shrine-pos s)) (* 12.0 (sin a))) 0.65)))))))

(defparameter +scenery-tile-size+ 24.0)

;;; Generated from the same recipes as the detailed meshes, not substitute boxes.
(defparameter *scenery-lod-meshes*
  (leaf::with-baked-mesh-group :scenery-lod
    (let ((table (make-hash-table :test #'eq)))
    (flet ((put (key medium far) (setf (gethash key table) (list medium far))))
      (put :crown (crown-mesh 19 :crown-mid) (crown-mesh 10 :crown-far))
      (dolist (spec '((:boulder-a .62 .46 .55 3) (:boulder-b .78 .34 .6 8) (:boulder-c .5 .6 .5 13)))
        (destructuring-bind (key hx hy hz seed) spec
          (put key (boulder-mesh (list key :mid) hx hy hz seed 18)
                   (boulder-mesh (list key :far) hx hy hz seed 9))))
      (flet ((trunk (key segments samples)
               (mesh-uv-cylinder
                (forge key (lathe (profile-curve '((0.0 0.0) (1.45 0.0 :sharp) (1.15 0.10) (0.93 0.35) (0.86 0.7) (0.8 1.0) (0.0 1.0 :sharp)) :samples samples) :segments segments))
                :turns 2.0))
             (pine (key segments samples)
               (mesh-paint
                (forge key (lathe (profile-curve '((0.0 0.12) (0.7 0.04) (1.0 0.0 :sharp) (0.78 0.20) (0.47 0.49) (0.16 0.83) (0.0 1.0)) :samples samples) :segments segments))
                (paint-gradient :y 0.0 1.0 (rgb .58 .66 .62) (rgb 1.0 1.0 1.0)) :mode :multiply)))
        (put :trunk (trunk :trunk-mid 12 3) (trunk :trunk-far 8 2))
        (put :pine-tier (pine :pine-tier-mid 14 3) (pine :pine-tier-far 9 2)))
      (put :dome (make-dome-mesh :dome-mid 12) (make-dome-mesh :dome-far 8))
      (put :drop (make-drop-mesh :drop-mid 12) (make-drop-mesh :drop-far 8))
      (put :cylinder (make-cylinder-mesh :cylinder-mid 10) (make-cylinder-mesh :cylinder-far 6))
      (put :blade (make-blade-mesh :blade-mid 8 3) (make-blade-mesh :blade-far 5 2))
      (put :tuft (mesh-rekey (make-tuft-mesh) :tuft-mid)
           (merge-meshes :tuft-far
             (loop for yaw in '(0.0 2.1 4.2)
                   collect (mesh-transform (make-blade-mesh :grass-bill 6 2)
                                           (mat4-rotation-y yaw))))))
    table)))

(defun tile-lod (batch level &optional overrides)
  (let* ((key (mesh-data-key (batch-mesh batch))) (levels (and (not (and overrides (pmap-has overrides key))) (gethash key *scenery-lod-meshes*)))
         (mesh (and levels (plusp level) (nth (1- level) levels))))
    (cond (mesh (batch-with batch :mesh mesh :key (list (batch-key batch) :lod level)
                            :outline (if (= level 2) 0.0 (batch-outline batch))))
          (t batch))))

(defun chunk-scenery (scenery &optional overrides)
  "Bake 24-pace tile batches. All detail variants share the original placements."
  (let ((chunks (make-hash-table :test #'equal)))
    (dolist (b (scenery-batches scenery))
      (let ((groups (make-hash-table :test #'equal)) (data (batch-data b)))
        (loop for offset from 0 below (length data) by 24
              for key = (list (floor (aref data (+ offset 12)) +scenery-tile-size+)
                              (floor (aref data (+ offset 14)) +scenery-tile-size+))
              do (push offset (gethash key groups)))
        (maphash (lambda (key offsets)
                   (let ((packed (make-array (* 24 (length offsets)) :element-type 'single-float)))
                     (loop for offset in (nreverse offsets) for i from 0 by 24
                           do (replace packed data :start1 i :start2 offset :end2 (+ offset 24)))
                     (push (batch-with b :key (list :tile key (batch-key b)) :data packed :count (/ (length packed) 24))
                           (gethash key chunks)))) groups)))
    (scenery-with scenery :chunks
      (loop for k being the hash-keys of chunks using (hash-value v)
            collect (cons k (list v (mapcar (lambda (b) (tile-lod b 1 overrides)) v)
                                     (mapcar (lambda (b) (tile-lod b 2 overrides)) v)))))))

(defvar *scenery-partition-cache* (make-hash-table :test #'eq :weakness :key))
(defun scenery-partition (chunks)
  (or (gethash chunks *scenery-partition-cache*)
      (setf (gethash chunks *scenery-partition-cache*)
            (make-spatial-grid
             (loop for chunk in chunks for (cx cz) = (car chunk)
                   for x = (* cx +scenery-tile-size+) for z = (* cz +scenery-tile-size+)
                   collect (make-spatial-entry :min-x x :min-z z
                             :max-x (+ x +scenery-tile-size+) :max-z (+ z +scenery-tile-size+)
                             :payload chunk))
             :cell-size (float +scenery-tile-size+ 1f0)))))

(defvar *r40-scenery-stats* nil)
(defun r40-scenery-profile (profile)
  "Radius and coarse triangle budgets follow the C near-first stream. Near
   collision-relevant tiles are not dropped even if they exceed the budget."
  (case profile
    (:low-end (values 48f0 4f0 24f0 28000))
    (:performance (values 72f0 8f0 38f0 45000))
    (:quality (values 146f0 28f0 60f0 180000))
    (otherwise (values 112f0 20f0 48f0 85000))))

(defun r40-scenery-distance (key pos)
  (destructuring-bind (cx cz) key
    (let* ((size +scenery-tile-size+) (x (* cx size)) (z (* cz size))
           (dx (max 0f0 (- x (v3-x pos)) (- (v3-x pos) (+ x size))))
           (dz (max 0f0 (- z (v3-z pos)) (- (v3-z pos) (+ z size)))))
      (sqrt (+ (* dx dx) (* dz dz))))))

(defun r40-scenery-grass-p (key)
  (member key '(:tuft :tuft-mid :tuft-far :blade :blade-mid :blade-far)))

(defun r40-scenery-vegetation-p (key)
  (and (consp key) (or (member :vegetation key) (some #'r40-scenery-vegetation-p key))))

(defun r40-lite-mesh-triangles (key original profile)
  ;; The established low-end stock variants are applied by lighter-world-frame.
  ;; Count the real submitted mesh rather than its high detail packet source.
  (if (and (eq profile :low-end) (keywordp key) (fboundp 'lite-stock-meshes))
      (let ((mesh (gethash key (lite-stock-meshes))))
        (if mesh (mesh-triangle-count mesh) original))
      original))

(defvar *r41-scenery-selection-cache* (make-hash-table :test #'eq :weakness :key))
(defvar *r41-scenery-cache-hits* 0)
(defvar *r41-scenery-cache-misses* 0)

(defun r41-scenery-tier (distance profile near mid)
  (cond ((eq profile :low-end) 2)
        ((and (<= distance near) (eq profile :quality)) 0)
        ((<= distance mid) 1) (t 2)))

(defun r41-scenery-signature (candidates profile near mid grass-range)
  ;; Same ordered tile IDs AND exactly the conditions used by the budgeter.
  ;; No rounded position, so crossing any actual visibility/LOD/grass edge
  ;; invalidates immediately. A stock mesh replacement invalidates its costs.
  (list profile
        (and (eq profile :low-end) (fboundp 'lite-stock-meshes) (lite-stock-meshes))
        (loop for item in candidates for d = (car item)
              collect (cons (second item)
                       (logior (r41-scenery-tier d profile near mid)
                               (if (<= d near) 4 0)
                               (if (<= d mid) 8 0)
                               (if (<= d grass-range) 16 0))))))

(defun r40-select-scenery (tiles pos profile mesh-key-fn cost-fn batch-key-fn &optional cache-owner)
  "Build a sorted fixed-landmark reservation before choosing optional plants.
   Every nearby road, shrine and architecture batch remains whole; near solid
   foliage remains visible using the source far LOD if needed. No cutoff ever
   removes collision data, and no mesh is truncated mid-triangle."
  (multiple-value-bind (radius near mid budget) (r40-scenery-profile profile)
    (let* ((candidates
             (stable-sort (loop for tile in tiles for distance = (r40-scenery-distance (car tile) pos)
                                when (<= distance radius) collect (cons distance tile))
                          #'< :key #'car))
           (grass-range (case profile (:low-end 4f0) (:performance 16f0) (otherwise 55f0)))
           (signature (and cache-owner (r41-scenery-signature candidates profile near mid grass-range)))
           (prior (and cache-owner (gethash cache-owner *r41-scenery-selection-cache*)))
           (used 0) (fixed-cost 0) (near-cost 0) (coarsened 0) (omitted 0)
           (result nil) (plants nil) (chosen nil))
      (when (and prior (equal signature (first prior)))
        (incf *r41-scenery-cache-hits*)
        (setf *r40-scenery-stats* (third prior))
        (return-from r40-select-scenery (second prior)))
      (when cache-owner (incf *r41-scenery-cache-misses*))
      (setf chosen (make-hash-table :test #'equal))
      ;; Reserve fixed scenery before discretionary vegetation, regardless of
      ;; budget. This also keeps road connections and multi-mesh lanterns intact.
      (dolist (item candidates)
        (destructuring-bind (distance key &rest levels) item
          (let* ((important (<= distance near))
                 (level (r41-scenery-tier distance profile near mid)))
            (when (and (= level 2) (<= distance mid)) (incf coarsened))
            (dolist (b (nth level levels))
              (let ((n (funcall cost-fn b))
                    (grass (r40-scenery-grass-p (funcall mesh-key-fn b))))
                (cond
                  ((not (r40-scenery-vegetation-p (funcall batch-key-fn b)))
                   (incf used n)
                   (incf fixed-cost n)
                   (setf (gethash key chosen) t)
                   (push b result))
                  ((and important (not grass))
                   (incf used n)
                   (incf near-cost n)
                   (setf (gethash key chosen) t)
                   (push b result))
                  ((and grass (> distance grass-range)) (incf omitted))
                  (t (push (list key b n) plants))))))))
      ;; Nearest optional vegetation wins, after mandatory objects and actors
      ;; have their own reserved budgets. Prefer complete geometry batches.
      (dolist (entry (nreverse plants))
        (destructuring-bind (key b n) entry
          (if (<= (+ used n) budget)
              (progn
                (incf used n)
                (setf (gethash key chosen) t)
                (push b result))
              (incf omitted))))
      (setf *r40-scenery-stats*
            (list :chunks (hash-table-count chosen) :triangles used :fixed fixed-cost
                  :near-solid near-cost :coarse coarsened :omitted omitted :budget budget)
            result (nreverse result))
      (when cache-owner
        (setf (gethash cache-owner *r41-scenery-selection-cache*)
              (list signature result *r40-scenery-stats*)))
      result)))

(defun r40-unpacked-scenery-batches (scenery pos &optional (profile :balanced))
  (if (null (scenery-chunks scenery)) (scenery-batches scenery)
      (multiple-value-bind (radius) (r40-scenery-profile profile)
        (r40-select-scenery
          (spatial-grid-circle-query (scenery-partition (scenery-chunks scenery))
                                     (v3-x pos) (v3-z pos) radius)
          pos profile
          (lambda (b) (mesh-data-key (batch-mesh b)))
          (lambda (b) (* (batch-count b)
                         (r40-lite-mesh-triangles (mesh-data-key (batch-mesh b))
                                                   (mesh-triangle-count (batch-mesh b)) profile)))
          #'batch-key (scenery-chunks scenery)))))

(defun visible-scenery-batches (scenery pos &optional (profile :balanced))
  (r40-unpacked-scenery-batches scenery pos profile))
