;;;; Tests for the effect geometry kit (leaf/fxgeo.lisp): the three.js-style generators, the ribbons and the lightning.
;;;; They share the leaf-tests suite, so  sbcl --script bin/test.lisp  runs them with everything else.

(in-package :leaf-tests)

;;; --- Helpers -----------------------------------------------------------------------------------------------------

(defun vertex-colour (mesh i) (list (vertex-float mesh i 8) (vertex-float mesh i 9) (vertex-float mesh i 10) (vertex-float mesh i 11)))
(defun vertex-alpha (mesh i) (vertex-float mesh i 11))
(defun vertex-uv (mesh i) (list (vertex-float mesh i 6) (vertex-float mesh i 7)))
(defun every-vertex (predicate mesh) (loop for i below (mesh-vertex-count mesh) always (funcall predicate i)))
(defun radius-xz (mesh i) (sqrt (+ (expt (vertex-float mesh i 0) 2) (expt (vertex-float mesh i 2) 2))))

(defun triangle-corner (mesh tri k) (aref (mesh-data-indices mesh) (+ (* 3 tri) k)))

(defun triangle-flat-normal (mesh tri)
  "The normal of triangle number TRI worked out from its corners, counter-clockwise."
  (let* ((a (vertex-position mesh (triangle-corner mesh tri 0))) (b (vertex-position mesh (triangle-corner mesh tri 1)))
         (c (vertex-position mesh (triangle-corner mesh tri 2))))
    (v3-norm (v3-cross (v3- b a) (v3- c a)))))

(defun triangle-centre (mesh tri)
  (v3* (v3+ (vertex-position mesh (triangle-corner mesh tri 0))
            (v3+ (vertex-position mesh (triangle-corner mesh tri 1)) (vertex-position mesh (triangle-corner mesh tri 2))))
       (/ 1f0 3f0)))

;;; --- The catalogue -----------------------------------------------------------------------------------------------

(deftest fx-catalogue-is-sound
  "Every effect mesh has triangles, passes the soundness check, and is filed under its own key."
  (let* ((catalogue (fx-mesh-catalogue)) (keys (fx-mesh-keys)))
    (check= (length keys) (length (remove-duplicates keys)))
    (check (>= (length keys) 35))
    (dolist (key keys)
      (let ((mesh (pmap-get catalogue key)))
        (check mesh (format nil "~A is in the catalogue" key))
        (when mesh
          (check= key (mesh-data-key mesh))
          (check (plusp (mesh-triangle-count mesh)) (format nil "~A has triangles" key))
          (check= nil (mesh-problems mesh)))))
    (dolist (key '(:fx-ring :fx-disc :fx-crescent :fx-dome :fx-shaft :fx-knot :fx-crystal :fx-bolt-0 :fx-fork-0 :fx-beam-0 :fx-helix :fx-rays :fx-sector-0 :fx-sector-7))
      (check (pmap-get catalogue key) (format nil "~A exists" key)))))

(deftest fx-sector-keys-pick-the-nearest-fan
  "A fan of any half-angle is drawn with the closest of the eight standard sectors."
  (check= :fx-sector-0 (fx-sector-key 0.0))
  (check= :fx-sector-0 (fx-sector-key 0.2))
  (check= :fx-sector-1 (fx-sector-key 0.31))
  (check= :fx-sector-3 (fx-sector-key 0.62))
  (check= :fx-sector-5 (fx-sector-key 0.9))
  (check= :fx-sector-7 (fx-sector-key 5.0))
  (check= 8 (length +fx-sector-half-angles+))
  (loop for half in +fx-sector-half-angles+ for i from 0
        do (check= (intern (format nil "FX-SECTOR-~D" i) :keyword) (fx-sector-key half))))

;;; --- Flat things -------------------------------------------------------------------------------------------------

(deftest edge-ramp-is-a-soft-edge
  "0 at both edges, 1 well inside, rising monotonically; a fade of 0 switches that side's softness off."
  (check-approx 0.0 (edge-ramp 0.0 0.3 0.3))
  (check-approx 0.0 (edge-ramp 1.0 0.3 0.3))
  (check-approx 1.0 (edge-ramp 0.5 0.3 0.3))
  (check-approx 1.0 (edge-ramp 0.0 0.0 0.3) 1f-6)
  (check-approx 0.0 (edge-ramp 1.0 0.0 0.3))
  (check (loop for x from 0.0 below 0.3 by 0.05 always (<= (edge-ramp x 0.3 0.0) (edge-ramp (+ x 0.05) 0.3 0.0)))))

(deftest ring-covers-the-arc-it-was-asked-for
  "RingGeometry: radii between inner and outer, only the swept angles, facing up, with the rims faded out."
  (let ((ring (fx-ring-mesh :r :inner 0.5 :outer 1.0 :theta-start 0.0 :theta-length (/ +pi+ 2) :segments 16 :rings 8 :fade 0.4)))
    (check= nil (mesh-problems ring))
    (check (every-vertex (lambda (i) (and (< (abs (vertex-float ring i 1)) 1f-5) (<= 0.4999 (radius-xz ring i) 1.0001))) ring))
    (check (every-vertex (lambda (i) (and (>= (vertex-float ring i 0) -1f-5) (>= (vertex-float ring i 2) -1f-5))) ring) "only the first quarter turn")
    (check (every-vertex (lambda (i) (> (vertex-float ring i 4) 0.99)) ring) "facing +Y")
    (check (some (lambda (i) (> (radius-xz ring i) 0.99)) (loop for i below (mesh-vertex-count ring) collect i)) "reaches the outer radius")
    (check (every-vertex (lambda (i) (if (member (second (vertex-uv ring i)) '(0.0 1.0)) (< (vertex-alpha ring i) 1f-5) t)) ring) "rims are faded out")
    (check (some (lambda (i) (> (vertex-alpha ring i) 0.99)) (loop for i below (mesh-vertex-count ring) collect i)) "the middle of the band is solid")
    (let ((full (fx-ring-mesh :full :segments 16)))
      (check (some (lambda (i) (< (vertex-float full i 0) -0.5)) (loop for i below (mesh-vertex-count full) collect i)) "the default is all the way round"))))

(deftest circle-fades-only-at-its-outer-edge
  "CircleGeometry: the middle stays lit, the rim is transparent."
  (let ((disc (fx-circle-mesh :d :segments 12 :rings 4)))
    (check= nil (mesh-problems disc))
    (check (every-vertex (lambda (i) (let ((r (radius-xz disc i))) (cond ((< r 1f-5) (> (vertex-alpha disc i) 0.99)) ((> r 0.9999) (< (vertex-alpha disc i) 1f-5)) (t t)))) disc))
    (check (every-vertex (lambda (i) (<= (radius-xz disc i) 1.0001)) disc))))

(deftest lane-lies-on-the-ground-and-melts-at-its-far-end
  "A lane runs from z = 0 to 1, two wide, facing up, transparent along its long edges and at the far end."
  (let ((lane (fx-lane-mesh :l :across 4 :along 4 :fade 0.3)))
    (check= nil (mesh-problems lane))
    (multiple-value-bind (lo hi) (mesh-bounds lane)
      (check-approx -1.0 (v3-x lo)) (check-approx 1.0 (v3-x hi)) (check-approx 0.0 (v3-z lo)) (check-approx 1.0 (v3-z hi)) (check-approx 0.0 (v3-y hi)))
    (check (every-vertex (lambda (i) (> (vertex-float lane i 4) 0.99)) lane))
    (check (every-vertex (lambda (i) (if (> (abs (vertex-float lane i 0)) 0.999) (< (vertex-alpha lane i) 1f-5) t)) lane) "side edges melt")
    (check (every-vertex (lambda (i) (if (> (vertex-float lane i 2) 0.999) (< (vertex-alpha lane i) 1f-5) t)) lane) "far end melts")
    (check (some (lambda (i) (and (< (vertex-float lane i 2) 1f-5) (> (vertex-alpha lane i) 0.1))) (loop for i below (mesh-vertex-count lane) collect i)) "the near end is lit")))

(deftest sectors-fan-out-from-the-origin-toward-plus-z
  "A sector is centred on +Z and spans its half-angle either side."
  (let ((fan (fx-sector-mesh :s 0.6)))
    (multiple-value-bind (lo hi) (mesh-bounds fan)
      (check (>= (v3-z lo) -1f-4) "nothing behind the origin")
      (check-approx 1.0 (v3-z hi) 1f-3)
      (check-approx (sin 0.6) (v3-x hi) 0.02)
      (check-approx (- (sin 0.6)) (v3-x lo) 0.02))))

(deftest crescent-is-a-pointed-arc
  "The slash: an arc centred on +Z that narrows to a point at each end, brighter toward its head."
  (let ((moon (fx-crescent-mesh :m :theta-length +pi+ :width 0.5 :horn 0.1 :segments 24 :rings 4)))
    (check= nil (mesh-problems moon))
    (multiple-value-bind (lo hi) (mesh-bounds moon)
      (check (> (v3-x hi) 0.95) "reaches out to the right")
      (check (< (v3-x lo) -0.95) "and to the left")
      (check (> (v3-y hi) 0.05) "the tips curl up off the plane"))
    (flet ((width-at (u) (let ((rs (loop for i below (mesh-vertex-count moon) when (< (abs (- (first (vertex-uv moon i)) u)) 1f-4) collect (radius-xz moon i))))
                           (- (reduce #'max rs) (reduce #'min rs)))))
      (check (< (width-at 0.0) 0.01) "a point at the start")
      (check (< (width-at 1.0) 0.01) "and at the end")
      (check (> (width-at 0.5) 0.4) "fat in the middle"))
    (flet ((best-alpha (u) (loop for i below (mesh-vertex-count moon) when (< (abs (- (first (vertex-uv moon i)) u)) 1f-4) maximize (vertex-alpha moon i))))
      (check (> (best-alpha 0.875) (best-alpha 0.25)) "the head is brighter than the tail"))))

;;; --- Round things ---------------------------------------------------------------------------------------------------------

(deftest sphere-normals-face-outward-and-ranges-are-honoured
  "SphereGeometry: unit radius, normals that equal the position, and phi/theta ranges that cut it down."
  (let ((ball (fx-sphere-mesh :b :width-segments 16 :height-segments 8)))
    (check= nil (mesh-problems ball))
    (check (every-vertex (lambda (i) (< (v3-dist (vertex-position ball i) (v3-scale-free (vertex-normal ball i))) 0.02)) ball) "normals point out")
    (check (every-vertex (lambda (i) (< (abs (- 1.0 (v3-len (vertex-position ball i)))) 1f-4)) ball) "unit radius"))
  (let ((bowl (fx-sphere-mesh :h :theta-length (/ +pi+ 2) :height-segments 6)))
    (check (every-vertex (lambda (i) (>= (vertex-float bowl i 1) -1f-5)) bowl) "a hemisphere stays above the ground"))
  (let ((wedge (fx-sphere-mesh :w :phi-length (/ +pi+ 2) :width-segments 8)))
    (check (every-vertex (lambda (i) (and (>= (vertex-float wedge i 0) -1f-5) (>= (vertex-float wedge i 2) -1f-5))) wedge) "a quarter turn of phi"))
  (let ((faded (fx-sphere-mesh :f :theta-length (/ +pi+ 2) :height-segments 8 :fade-bottom 0.4)))
    (check (every-vertex (lambda (i) (if (< (vertex-float faded i 1) 1f-5) (< (vertex-alpha faded i) 1f-5) t)) faded) "the rim on the ground is transparent")
    (check (some (lambda (i) (> (vertex-float faded i 1) 0.95)) (loop for i below (mesh-vertex-count faded) collect i)) "the crown is there")))

(defun v3-scale-free (v) "V itself; names the intent that a unit normal on a unit sphere equals the position." v)

(deftest cylinder-has-two-radii-and-optional-caps
  "CylinderGeometry: radius-bottom at y = 0, radius-top at y = height, caps only when asked for."
  (let ((shaft (fx-cylinder-mesh :s :radius-top 0.25 :radius-bottom 1.0 :height 2.0 :radial-segments 12 :height-segments 4 :open-ended t))
        (closed (fx-cylinder-mesh :c :radius-top 0.25 :radius-bottom 1.0 :height 2.0 :radial-segments 12 :height-segments 4 :open-ended nil)))
    (check= nil (mesh-problems shaft))
    (check= nil (mesh-problems closed))
    (check (every-vertex (lambda (i) (let ((y (vertex-float shaft i 1))) (< (abs (- (radius-xz shaft i) (lerpf 1.0 0.25 (/ y 2.0)))) 1f-4))) shaft) "the radius runs from bottom to top")
    (check (> (mesh-triangle-count closed) (mesh-triangle-count shaft)) "caps add triangles")
    (check (some (lambda (i) (> (vertex-float closed i 4) 0.99)) (loop for i below (mesh-vertex-count closed) collect i)) "an upward cap")
    (check (some (lambda (i) (< (vertex-float closed i 4) -0.99)) (loop for i below (mesh-vertex-count closed) collect i)) "a downward cap")
    (check (every-vertex (lambda (i) (> (+ (* (vertex-float shaft i 3) (vertex-float shaft i 0)) (* (vertex-float shaft i 5) (vertex-float shaft i 2))) 0.0)) shaft)
           "the sides face outward"))
  (let ((cone (fx-cylinder-mesh :k :radius-top 0.0 :height 1.0 :height-segments 4)))
    (check (some (lambda (i) (and (> (vertex-float cone i 1) 0.999) (< (radius-xz cone i) 1f-5))) (loop for i below (mesh-vertex-count cone) collect i)) "radius-top 0 is a point"))
  (let ((wedge (fx-cylinder-mesh :w :theta-length +pi+ :radial-segments 8)))
    (check (every-vertex (lambda (i) (>= (vertex-float wedge i 2) -1f-5)) wedge) "a half cylinder"))
  (let ((ends (fx-cylinder-mesh :e :fade-bottom 0.2 :fade-top 0.2 :height-segments 8)))
    (check (every-vertex (lambda (i) (if (or (< (vertex-float ends i 1) 1f-5) (> (vertex-float ends i 1) 0.9999)) (< (vertex-alpha ends i) 1f-5) t)) ends) "both ends melt away")))

(deftest torus-takes-an-arc-and-the-knot-is-one-tube
  "TorusGeometry with an arc, and TorusKnotGeometry."
  (let ((half (fx-torus-mesh :t :radius 1.0 :tube 0.1 :arc +pi+ :tubular-segments 16 :radial-segments 6)))
    (check= nil (mesh-problems half))
    (check (every-vertex (lambda (i) (>= (vertex-float half i 2) -1f-4)) half) "half a ring")
    (check (every-vertex (lambda (i) (<= (abs (vertex-float half i 1)) 0.1001)) half) "the section is round"))
  (let ((knot (fx-torus-knot-mesh :k :radius 1.0 :tube 0.05 :tubular-segments 64 :radial-segments 5)))
    (check= nil (mesh-problems knot))
    (check= (* 65 6) (mesh-vertex-count knot))
    (multiple-value-bind (lo hi) (mesh-bounds knot)
      (check (< (v3-len (v3+ lo hi)) 0.4) "roughly centred")
      (check (> (- (v3-x hi) (v3-x lo)) 1.5) "about as wide as its radius allows")
      (check (< (- (v3-y hi) (v3-y lo)) 1.2) "and lies fairly flat"))))

(deftest plane-faces-the-camera-side
  "PlaneGeometry: in the XY plane, facing +Z, its UV going 0..1."
  (let ((sheet (fx-plane-mesh :p :width 2.0 :height 3.0 :width-segments 2 :height-segments 3)))
    (check= nil (mesh-problems sheet))
    (check= 12 (mesh-vertex-count sheet))
    (check (every-vertex (lambda (i) (> (vertex-float sheet i 5) 0.99)) sheet))
    (multiple-value-bind (lo hi) (mesh-bounds sheet)
      (check-approx -1.0 (v3-x lo)) (check-approx 1.0 (v3-x hi)) (check-approx 0.0 (v3-y lo)) (check-approx 3.0 (v3-y hi)))))

;;; --- Faceted things ----------------------------------------------------------------------------------------------------------

(deftest polyhedra-are-flat-shaded-and-wind-outward
  "The three solids, with their faces cut into (detail + 1)^2 pieces, every corner on the unit sphere."
  (loop for (kind faces) in '((:tetrahedron 4) (:octahedron 8) (:icosahedron 20))
        do (loop for detail from 0 to 2
                 do (let ((mesh (fx-polyhedron-mesh :p kind :detail detail)))
                      (check= nil (mesh-problems mesh))
                      (check= (* faces (expt (1+ detail) 2)) (mesh-triangle-count mesh) :test #'=)
                      (check (every-vertex (lambda (i) (< (abs (- 1.0 (v3-len (vertex-position mesh i)))) 1f-4)) mesh) "corners on the sphere")
                      (check (loop for tri below (mesh-triangle-count mesh)
                                   always (let ((n (triangle-flat-normal mesh tri)) (c (triangle-centre mesh tri)))
                                            (and (> (v3-dot n c) 0.0)
                                                 (loop for k below 3 always (< (v3-dist n (vertex-normal mesh (triangle-corner mesh tri k))) 1f-3)))))
                             "outward, with the face's own normal at every corner")))))

(deftest crystals-are-pointed-prisms
  "A crystal runs from a point at y = 0 to a point at y = 1, flat shaded and facing out, darker at the foot."
  (let ((gem (fx-crystal-mesh :g :sides 6 :radius 0.3 :foot 0.2 :tip 0.3)))
    (check= nil (mesh-problems gem))
    (check= (* 6 (+ 2 1 1)) (mesh-triangle-count gem) :test #'=)
    (multiple-value-bind (lo hi) (mesh-bounds gem)
      (check-approx 0.0 (v3-y lo)) (check-approx 1.0 (v3-y hi)) (check (<= (v3-x hi) 0.3001)))
    (check (loop for tri below (mesh-triangle-count gem)
                 always (> (v3-dot (triangle-flat-normal gem tri) (v3- (triangle-centre gem tri) (v3 0 0.5 0))) 0.0)))
    (check (loop for tri below (mesh-triangle-count gem)
                 always (loop for k below 3 always (< (v3-dist (triangle-flat-normal gem tri) (vertex-normal gem (triangle-corner gem tri k))) 1f-3))))
    (let ((low (find-if (lambda (i) (< (vertex-float gem i 1) 1f-5)) (loop for i below (mesh-vertex-count gem) collect i)))
          (high (find-if (lambda (i) (> (vertex-float gem i 1) 0.9999)) (loop for i below (mesh-vertex-count gem) collect i))))
      (check (< (first (vertex-colour gem low)) (first (vertex-colour gem high))) "dark at the foot, bright at the tip"))))

;;; --- Ribbons ---------------------------------------------------------------------------------------------------------------

(deftest ribbons-are-two-vertices-to-a-point
  "A ribbon point is two vertices in one place: the tangent as normal, (along, side) as UV, thickness as alpha."
  (let* ((line (fx-ribbon-mesh :line (lambda (u) (values 0.0 u 0.0)) :steps 4 :thickness (lambda (u) (- 1.0 u)))))
    (check= nil (mesh-problems line))
    (check= 10 (mesh-vertex-count line))
    (check= 8 (mesh-triangle-count line))
    (dotimes (k 5)
      (let ((a (* 2 k)) (b (1+ (* 2 k))))
        (check (< (v3-dist (vertex-position line a) (vertex-position line b)) 1f-6) "both sides start together")
        (check-approx 0.0 (second (vertex-uv line a))) (check-approx 1.0 (second (vertex-uv line b)))
        (check-approx (/ k 4.0) (first (vertex-uv line a)))
        (check-approx (- 1.0 (/ k 4.0)) (vertex-alpha line a))
        (check-approx 1.0 (vertex-float line a 4))))))

(deftest paths-for-ribbons-are-pinned-and-shaped
  "The wave starts at the origin and ends at (0 1 0); the helix keeps its radius and climbs."
  (let ((wave (fx-wave-path :amplitude 0.1 :waves 3.0)))
    (multiple-value-bind (x y z) (funcall wave 0.0) (check-approx 0.0 x) (check-approx 0.0 y) (check-approx 0.0 z))
    (multiple-value-bind (x y z) (funcall wave 1.0) (check-approx 0.0 x 1f-5) (check-approx 1.0 y) (check-approx 0.0 z 1f-5))
    (check (loop for u from 0.0 to 1.0 by 0.05 always (multiple-value-bind (x y z) (funcall wave u) (declare (ignore y)) (<= (sqrt (+ (* x x) (* z z))) 0.1415)))))
  (let ((helix (fx-helix-path :turns 2.0 :radius 0.8 :height 3.0)))
    (check (loop for u from 0.0 to 1.0 by 0.1 always (multiple-value-bind (x y z) (funcall helix u) (and (< (abs (- 0.8 (sqrt (+ (* x x) (* z z))))) 1f-4) (< (abs (- y (* 3.0 u))) 1f-4)))))))

(deftest lightning-is-repeatable-and-shaped-by-its-parameters
  "Same seed, same bolt; the main strand runs from (0 0 0) to (0 1 0); straightness tames it; ramification adds forks."
  (let ((a (fx-lightning-mesh :a :seed 5)) (b (fx-lightning-mesh :b :seed 5)) (c (fx-lightning-mesh :c :seed 6)))
    (check= nil (mesh-problems a))
    (check (equalp (mesh-data-vertices a) (mesh-data-vertices b)) "deterministic")
    (check (not (equalp (mesh-data-vertices a) (mesh-data-vertices c))) "the seed changes the shape")
    (check (< (v3-dist (vertex-position a 0) (v3 0 0 0)) 1f-5) "starts at the origin")
    (check (< (v3-dist (vertex-position a 24) (v3 0 1 0)) 1e-4) "the 13th point of 13 is the far end"))
  (flet ((wander (straightness) (let ((m (fx-lightning-mesh :w :seed 9 :straightness straightness :branches 0 :depth 0 :segments 16)))
                                  (loop for i below (mesh-vertex-count m) maximize (radius-xz m i)))))
    (check (< (wander 0.95) (wander 0.4)) "a straighter bolt strays less")
    (check (< (wander 0.95) 0.1)))
  (let ((bare (fx-lightning-mesh :n :seed 3 :branches 0 :depth 0)) (forked (fx-lightning-mesh :f :seed 3 :branches 4 :depth 1))
        (deep (fx-lightning-mesh :d :seed 3 :branches 4 :depth 2)))
    (check (> (mesh-vertex-count forked) (mesh-vertex-count bare)) "branches add ribbons")
    (check (> (mesh-vertex-count deep) (mesh-vertex-count forked)) "forks of forks add more")
    (check (every-vertex (lambda (i) (<= 0.0 (vertex-alpha deep i) 1.0)) deep) "thickness stays in 0..1")
    (multiple-value-bind (lo hi) (mesh-bounds deep)
      (check (and (> (v3-y lo) -0.3) (< (v3-y hi) 1.3) (< (max (abs (v3-x lo)) (abs (v3-x hi)) (abs (v3-z lo)) (abs (v3-z hi))) 0.9)) "stays near its line"))
    (check (every-vertex (lambda (i) (< (abs (- 1.0 (v3-len (vertex-normal deep i)))) 1f-3)) deep) "every tangent is a unit vector")))

(deftest rays-radiate-and-taper
  "A starburst's rays start at the inner radius, end at or before the outer radius, and thin to a point."
  (let ((burst (fx-rays-mesh :r :count 10 :inner 0.3 :outer 1.0)))
    (check= nil (mesh-problems burst))
    (check= (* 10 4 2) (mesh-vertex-count burst))
    (check (every-vertex (lambda (i) (<= 0.2999 (v3-len (vertex-position burst i)) 1.0001)) burst))
    (check (every-vertex (lambda (i) (if (> (first (vertex-uv burst i)) 0.999) (< (vertex-alpha burst i) 0.01) t)) burst) "the tips are points")))

(deftest recolouring-stacks
  "MESH-RECOLOR multiplies, so two soft edges and a tint combine."
  (let* ((disc (fx-circle-mesh :d :segments 8 :rings 2 :fade 0.0))
         (tinted (mesh-recolor (mesh-recolor disc (lambda (u v) (declare (ignore u v)) (values 0.5 1.0 1.0 0.5)))
                               (lambda (u v) (declare (ignore u v)) (values 1.0 0.5 1.0 0.5)))))
    (check= (mesh-vertex-count disc) (mesh-vertex-count tinted))
    (check-approx 0.5 (first (vertex-colour tinted 0))) (check-approx 0.5 (second (vertex-colour tinted 0)))
    (check-approx 0.25 (fourth (vertex-colour tinted 0)))
    (check-approx 1.0 (fourth (vertex-colour disc 0)))))
