;;;; Tests for the geometry atelier: generators, 2D shapes, forge, vertex paint, noise fields and signed-distance solids.
;;;; They share the leaf-tests suite, so  sbcl --script bin/test.lisp  runs them with everything else.

(in-package :leaf-tests)

;;; --- Helpers: what "a good mesh" means -----------------------------------------------------------------------

(defun welded-id-table (mesh)
  "(values ids count): for each vertex the number of the distinct position it sits at (vertices that share a spot, as on seams, share a number)."
  (let ((table (make-hash-table :test #'equal)) (ids (make-array (mesh-vertex-count mesh))) (count 0))
    (dotimes (i (mesh-vertex-count mesh))
      (let* ((p (vertex-position mesh i))
             (key (list (round (* 2000 (v3-x p))) (round (* 2000 (v3-y p))) (round (* 2000 (v3-z p))))))
        (setf (aref ids i) (or (gethash key table) (setf (gethash key table) (prog1 count (incf count)))))))
    (values ids count)))

(defun mesh-triangles (mesh)
  (loop for k from 0 below (length (mesh-data-indices mesh)) by 3
        collect (list (aref (mesh-data-indices mesh) k) (aref (mesh-data-indices mesh) (+ k 1)) (aref (mesh-data-indices mesh) (+ k 2)))))

(defun proper-triangles (mesh ids)
  "The triangles of MESH that have area: poles and cap centres are rings of vertices at one point, whose collapsed triangles do not count."
  (remove-if (lambda (tri) (let ((a (aref ids (first tri))) (b (aref ids (second tri))) (c (aref ids (third tri)))) (or (= a b) (= b c) (= a c))))
             (mesh-triangles mesh)))

(defun edge-use-counts (mesh)
  "A hash table from welded edge (a . b) to how many triangles use it (either direction)."
  (let ((ids (welded-id-table mesh)) (edges (make-hash-table :test #'equal)))
    (dolist (tri (proper-triangles mesh ids) edges)
      (loop for (a b) on (append tri (list (first tri))) while b
            do (let ((x (aref ids a)) (y (aref ids b)))
                 (incf (gethash (cons (min x y) (max x y)) edges 0)))))))

(defun watertight-p (mesh)
  "True when every edge belongs to exactly two triangles, vertices that share a position counting as one."
  (let ((edges (edge-use-counts mesh))) (loop for n being the hash-values of edges always (= n 2))))

(defun euler-characteristic (mesh)
  "V - E + F of the welded mesh: 2 for a ball, 0 for a doughnut."
  (multiple-value-bind (ids vertices) (welded-id-table mesh)
    (- (+ vertices (length (proper-triangles mesh ids))) (hash-table-count (edge-use-counts mesh)))))

(defun facing-agreement (mesh)
  "The fraction of triangles whose winding (counter-clockwise from outside) agrees with the vertex normals they carry."
  (let ((good 0) (total 0))
    (dolist (tri (mesh-triangles mesh))
      (destructuring-bind (a b c) tri
        (let* ((pa (vertex-position mesh a)) (pb (vertex-position mesh b)) (pc (vertex-position mesh c))
               (geometric (v3-cross (v3- pb pa) (v3- pc pa)))
               (shading (v3+ (v3+ (vertex-normal mesh a) (vertex-normal mesh b)) (vertex-normal mesh c))))
          (when (> (v3-len2 geometric) 1f-14) (incf total) (when (plusp (v3-dot geometric shading)) (incf good))))))
    (if (zerop total) 1f0 (/ (float good 1f0) total))))

(defun outward-fraction (mesh &optional (centre (v3 0 0 0)))
  "The fraction of vertices whose normal points away from CENTRE (right for any convex or star-shaped body)."
  (let ((good 0))
    (dotimes (i (mesh-vertex-count mesh))
      (when (plusp (v3-dot (vertex-normal mesh i) (v3- (vertex-position mesh i) centre))) (incf good)))
    (/ (float good 1f0) (mesh-vertex-count mesh))))

(defun extent (mesh axis)
  (multiple-value-bind (lo hi) (mesh-bounds mesh)
    (ecase axis (:x (- (v3-x hi) (v3-x lo))) (:y (- (v3-y hi) (v3-y lo))) (:z (- (v3-z hi) (v3-z lo))))))

(defun vertex-colour (mesh i) (list (vertex-float mesh i 8) (vertex-float mesh i 9) (vertex-float mesh i 10) (vertex-float mesh i 11)))

;;; --- Generators ---------------------------------------------------------------------------------------------------

(deftest generators-make-sound-meshes
  (dolist (mesh (list (geo-box 1 1 1) (geo-box 1 2 3 :radius .2) (geo-sphere 1) (geo-ellipsoid 1 2 1) (geo-cylinder 1 1 2) (geo-cone 1 2)
                      (geo-capsule .5 2) (geo-torus 1 .3) (geo-torus-knot 2 3) (geo-plane 2 2) (geo-disc 1) (geo-icosphere 1 :detail 2)
                      (geo-octahedron 1) (geo-tetrahedron 1) (geo-icosahedron 1) (geo-dodecahedron 1)
                      (geo-lathe '((0 0) (1 0) (1 1) (0.5 2))) (geo-extrude (shape-star 5 1 .5) .3 :bevel .05)))
    (check (null (mesh-problems mesh)) (format nil "~A" (mesh-problems mesh)))
    (check (plusp (mesh-triangle-count mesh)))))

(deftest generators-have-the-size-you-ask-for
  (let ((box (geo-box 2 4 6)))
    (check-approx 2 (extent box :x) 1f-3) (check-approx 4 (extent box :y) 1f-3) (check-approx 6 (extent box :z) 1f-3))
  (let ((rounded (geo-box 2 4 6 :radius .5)))
    (check-approx 2 (extent rounded :x) 1f-3) (check-approx 6 (extent rounded :z) 1f-3)
    (check (> (mesh-vertex-count rounded) 24) "rounding adds vertices"))
  (let ((sphere (geo-sphere 1.5))) (check-approx 3 (extent sphere :x) 1f-2) (check-approx 3 (extent sphere :y) 1f-2))
  (let ((e (geo-ellipsoid 1 2 .5))) (check-approx 2 (extent e :x) 1f-2) (check-approx 4 (extent e :y) 1f-2) (check-approx 1 (extent e :z) 1f-2))
  (let ((cylinder (geo-cylinder 1 1 2))) (check-approx 2 (extent cylinder :y) 1f-3) (check-approx 2 (extent cylinder :x) 2f-2))
  (let ((torus (geo-torus 1 .25))) (check-approx 2.5 (extent torus :x) 2f-2) (check-approx .5 (extent torus :y) 2f-2)))

(deftest generators-face-outward
  (dolist (mesh (list (geo-box 1 1 1) (geo-box 1 1 1 :radius .2) (geo-sphere 1) (geo-cylinder 1 1 2) (geo-cone 1 2) (geo-capsule .5 2)
                      (geo-icosphere 1) (geo-octahedron 1) (geo-icosahedron 1) (geo-dodecahedron 1) (geo-torus 1 .3)))
    (check (> (facing-agreement mesh) .98) (format nil "winding disagrees with normals: ~A" (facing-agreement mesh))))
  (dolist (mesh (list (geo-sphere 1) (geo-icosphere 1) (geo-box 1 1 1)))
    (check (> (outward-fraction mesh) .98))))

(deftest closed-generators-are-watertight
  (dolist (mesh (list (geo-box 1 1 1) (geo-box 1 1 1 :radius .2) (geo-sphere 1) (geo-cylinder 1 1 2) (geo-cone 1 2) (geo-capsule .5 2)
                      (geo-icosphere 1) (geo-octahedron 1) (geo-icosahedron 1) (geo-dodecahedron 1) (geo-torus 1 .3)))
    (check (watertight-p mesh) "a generator left a hole or a doubled edge"))
  (check= 2 (euler-characteristic (geo-icosphere 1 :detail 1)))
  (check= 2 (euler-characteristic (geo-box 1 1 1)))
  (check= 0 (euler-characteristic (geo-torus 1 .3))))

(deftest polyhedra-have-the-right-counts
  (check= 4 (mesh-triangle-count (geo-tetrahedron 1)))
  (check= 8 (mesh-triangle-count (geo-octahedron 1)))
  (check= 20 (mesh-triangle-count (geo-icosahedron 1)))
  (check (< (* 3 (mesh-triangle-count (geo-icosphere 1 :detail 1))) (* 3 (mesh-triangle-count (geo-icosphere 1 :detail 2))))
         "more detail, more triangles"))

(deftest lathe-spins-a-profile
  (let ((vase (geo-lathe '((0 0) (1 0 :sharp) (1.4 1) (.6 2) (.7 2.4)))))
    (check-approx 2.8 (extent vase :x) 5f-2) (check-approx 2.4 (extent vase :y) 1f-3)
    (check (null (mesh-problems vase)))))

(deftest profile-curve-is-smooth-and-hits-its-points
  (let* ((points '((0 0) (1 0.5) (0.6 1.5) (0 2))) (curve (profile-curve points :samples 6)))
    (check (> (length curve) (length points)) "smoothing adds points")
    (check (find-if (lambda (p) (and (< (abs (- (first p) 1)) .02) (< (abs (- (second p) .5)) .02))) curve) "the curve passes through its points")))

;;; --- Flat shapes -----------------------------------------------------------------------------------------------------

(deftest shapes-have-the-right-area
  (check-approx 6 (shape-area (shape-rect 2 3)) 1f-4)
  (check (plusp (shape-area (shape-star 5 1 .4))) "shapes run counter-clockwise")
  (check (< (abs (- (shape-area (shape-circle 1 :segments 64)) +pi+)) .01))
  (check (plusp (shape-area (shape-polygon '((0 0) (0 1) (1 1) (1 0))))) "a clockwise polygon is turned round")
  (check (< (shape-area (shape-rect 2 3 :radius .5)) 6) "rounded corners lose area"))

(deftest ear-clipping-fills-any-simple-outline
  (dolist (shape (list (shape-rect 2 1) (shape-star 5 1 .4) (shape-star 8 1 .3) (shape-circle 1 :segments 17)
                       (shape-polygon '((0 0) (3 0) (3 1) (1 1) (1 2) (3 2) (3 3) (0 3)))))      ; a C shape
    (let* ((triangles (shape-triangulate shape)) (vec (coerce shape 'vector))
           (area (loop for (a b c) in triangles sum (* .5 (leaf::cross-2d (aref vec a) (aref vec b) (aref vec c))))))
      (check= (- (length shape) 2) (length triangles))
      (check-approx (shape-area shape) area 1f-3))))

(deftest shape-edits
  (let ((rect (shape-rect 2 2)))
    (check (> (shape-area (shape-offset rect .5)) (shape-area rect)) "growing")
    (check (< (shape-area (shape-offset rect -.3)) (shape-area rect)) "shrinking")
    (check-approx (shape-area rect) (shape-area (shape-turn rect 1.0)) 1f-4)
    (check-approx (* 4 (shape-area rect)) (shape-area (shape-scale rect 2)) 1f-3)
    (multiple-value-bind (x0 y0 x1 y1) (shape-bounds (shape-move rect 3 4))
      (check-approx 2 x0) (check-approx 3 y0) (check-approx 4 x1) (check-approx 5 y1)))
  (let ((half (shape-mirror-x '((0 1) (1 0.5) (1 -0.5) (0 -1)))))
    (check (plusp (shape-area half)))
    (multiple-value-bind (x0 y0 x1 y1) (shape-bounds half) (declare (ignore y0 y1)) (check-approx (- x0) x1)))
  (check= 12 (length (shape-resample (shape-rect 2 1) 12)))
  (let ((path (shape-path '((:move 0 0) (:line 2 0) (:curve 3 0 3 2 1 2) (:line 0 1)))))
    (check (> (length path) 6)) (check (plusp (shape-area path)))))

;;; --- Extrude, sweep, loft ------------------------------------------------------------------------------------------

(deftest extrude-gives-a-solid-slab
  (let ((slab (geo-extrude (shape-rect 2 1) .4)))
    (check (null (mesh-problems slab)))
    (check-approx .4 (extent slab :z) 1f-3) (check-approx 2 (extent slab :x) 1f-3)
    (check (watertight-p slab)) (check (> (facing-agreement slab) .98)))
  (let ((star (geo-extrude (shape-star 5 1 .45) .3 :bevel .05)))
    (check (null (mesh-problems star))) (check (watertight-p star)) (check (> (facing-agreement star) .98))
    (check-approx .3 (extent star :z) 2f-2)))

(deftest sweep-follows-a-path
  (let* ((spine (path-through (list (v3 0 0 0) (v3 1 1 0) (v3 2 1 1) (v3 3 0 1))))
         (rope (geo-sweep (shape-circle .2) spine)))
    (check (null (mesh-problems rope))) (check (watertight-p rope)) (check (> (facing-agreement rope) .98))
    (check (> (extent rope :x) 3) "it runs the length of the path"))
  (let ((tail (geo-sweep (shape-circle .3) (path-arc 1 0 (* .5 +pi+)) :scale (lambda (u) (- 1f0 (* .9 u))))))
    (check (null (mesh-problems tail)))
    (check (< (extent tail :z) .7) "the arc stays in its plane, the tube has its width")))

(deftest loft-joins-sections
  (let ((horn (geo-loft (loop for i from 0 to 4
                              collect (loft-section (shape-circle (- 1f0 (* .2 i))) (mat4-mul-chain (mat4-translation (v3 0 (* .5 i) 0)) (mat4-rotation-x (/ +pi+ 2))))))))
    (check (null (mesh-problems horn)))
    (check-approx 2 (extent horn :y) 1f-2)))

;;; --- Forge ---------------------------------------------------------------------------------------------------------

(deftest forge-threads-a-recipe
  (let ((m (forge :bean (sphere 1) (move 1 0 0) (scale 2))))
    (check (eq :bean (mesh-data-key m)))
    (check-approx 4 (extent m :x) 5f-2)
    (multiple-value-bind (lo hi) (mesh-bounds m) (check-approx 0 (v3-x lo) 5f-2) (check-approx 4 (v3-x hi) 5f-2)))
  (let ((one (forge :a (box 1 1 1)))
        (two (forge :b (box 1 1 1) (add (box 1 1 1) (move 3 0 0)))))
    (check= (* 2 (mesh-triangle-count one)) (mesh-triangle-count two))
    (check-approx 4 (extent two :x) 1f-3))
  (let ((from (forge :c (from (geo-sphere 1)) (ground))))
    (multiple-value-bind (lo hi) (mesh-bounds from) (declare (ignore hi)) (check-approx 0 (v3-y lo) 1f-3))))

(deftest copies-symmetry-and-noise
  (let* ((petal (mesh-move (geo-ellipsoid .3 .05 .8) 0 0 1))
         (flower (mesh-copies petal 6 (lambda (i) (mat4-rotation-y (* i (/ +tau+ 6)))))))
    (check= (* 6 (mesh-triangle-count petal)) (mesh-triangle-count flower))
    (check (and (> (extent flower :x) 2.5) (> (extent flower :z) 3)) "six petals reach out all round"))
  (let* ((half (mesh-move (geo-sphere .5) 1 0 0)) (both (mesh-symmetrize half :x)))
    (check= (* 2 (mesh-triangle-count half)) (mesh-triangle-count both))
    (multiple-value-bind (lo hi) (mesh-bounds both) (check-approx (- (v3-x lo)) (v3-x hi) 1f-3)))
  (let* ((ball (geo-icosphere 1 :detail 2)) (lumpy (mesh-noise ball .2 2f0)) (again (mesh-noise ball .2 2f0)))
    (check (null (mesh-problems lumpy)))
    (check (not (equalp (mesh-data-vertices ball) (mesh-data-vertices lumpy))) "noise moves vertices")
    (check (equalp (mesh-data-vertices lumpy) (mesh-data-vertices again)) "and it is deterministic")))

(deftest relax-smooths-and-inflate-swells
  (flet ((spread (mesh) (let ((rs (loop for i below (mesh-vertex-count mesh) collect (v3-len (vertex-position mesh i)))))
                          (- (reduce #'max rs) (reduce #'min rs)))))
    (let* ((lumpy (mesh-noise (geo-icosphere 1 :detail 2) .3 2f0)) (smooth (mesh-relax lumpy :iterations 3)))
      (check (< (spread smooth) (spread lumpy)) "relaxing narrows the bumps")))
  (check (> (extent (mesh-inflate (geo-sphere 1) .5) :x) (extent (geo-sphere 1) :x))))

;;; --- Paint -------------------------------------------------------------------------------------------------------------

(deftest paint-colours-the-vertices
  (let ((plain (geo-sphere 1)) (red (mesh-paint (geo-sphere 1) (paint-solid (rgb 1 0 0)))))
    (check= '(1f0 1f0 1f0 1f0) (vertex-colour plain 3))
    (dotimes (i (mesh-vertex-count red)) (check= '(1f0 0f0 0f0 1f0) (vertex-colour red i)))
    (check (null (mesh-problems red)))))

(deftest gradients-and-layers
  (let* ((ball (geo-sphere 1)) (shaded (mesh-paint ball (paint-gradient :y -1 1 (rgb 0 0 0) (rgb 1 1 1))))
         (low (position-if (lambda (i) (< (v3-y (vertex-position shaded i)) -.95)) (loop for i below (mesh-vertex-count shaded) collect i)))
         (high (position-if (lambda (i) (> (v3-y (vertex-position shaded i)) .95)) (loop for i below (mesh-vertex-count shaded) collect i))))
    (check (< (first (vertex-colour shaded low)) .1)) (check (> (first (vertex-colour shaded high)) .9)))
  (let ((layered (mesh-paint (geo-sphere 1) (paint-layers (paint-solid (rgb 0 0 1)) (paint-slope (v3 0 1 0) (rgb 1 1 1) :threshold .7)))))
    (let ((tops (loop for i below (mesh-vertex-count layered) when (> (v3-y (vertex-normal layered i)) .95) collect (vertex-colour layered i)))
          (sides (loop for i below (mesh-vertex-count layered) when (< (abs (v3-y (vertex-normal layered i))) .2) collect (vertex-colour layered i))))
      (check (and tops (every (lambda (c) (> (first c) .8)) tops)) "snow on the top")
      (check (and sides (every (lambda (c) (< (first c) .2)) sides)) "blue on the sides"))))

(deftest cavity-darkens-creases
  (let* ((dent (mesh-cavity (mesh-noise (geo-icosphere 1 :detail 3) .25 3f0))) (shades (loop for i below (mesh-vertex-count dent) collect (first (vertex-colour dent i)))))
    (check (> (- (reduce #'max shades) (reduce #'min shades)) .2) "cavity gives light and dark")))

(deftest uv-projections-fill-the-unit-square
  (dolist (mesh (list (mesh-uv-sphere (geo-sphere 1)) (mesh-uv-cylinder (geo-cylinder 1 1 2))))
    (let ((us (loop for i below (mesh-vertex-count mesh) collect (vertex-float mesh i 6))) (vs (loop for i below (mesh-vertex-count mesh) collect (vertex-float mesh i 7))))
      (check (and (>= (reduce #'min us) -.001) (<= (reduce #'max us) 1.001))) (check (> (- (reduce #'max vs) (reduce #'min vs)) .5))))
  (let* ((box (mesh-uv-box (geo-box 1 1 1) :scale 2)) (us (loop for i below (mesh-vertex-count box) collect (vertex-float box i 6))))
    (check (> (- (reduce #'max us) (reduce #'min us)) .5) "box projection varies across the faces")))

;;; --- Noise fields ----------------------------------------------------------------------------------------------------

(deftest noise-fields-have-range-and-repeat
  (let ((values (loop for i below 400 collect (noise3 (* i .37) (* i .11) (* i .53)))))
    (check (every (lambda (v) (<= -1.01 v 1.01)) values)) (check (> (reduce #'max values) .3)) (check (< (reduce #'min values) -.3)))
  (check-approx (noise3 .3 .4 .5) (noise3 .3 .4 .5)) (check (/= (noise3 .3 .4 .5 1) (noise3 .3 .4 .5 2)) "seeds differ")
  (check (every (lambda (i) (<= 0 (worley3 (* i .31) (* i .17) (* i .23)) 1.5)) (loop for i below 100 collect i)))
  (dolist (u '(.0 .13 .5 .77))
    (check-approx (tile-noise u .3 4) (tile-noise (+ u 4) .3 4) 1f-4)
    (check-approx (tile-noise .3 u 4) (tile-noise .3 (+ u 4) 4) 1f-4)
    (check-approx (tile-fbm u .21 4) (tile-fbm (+ u 4) .21 4) 1f-4)
    (check-approx (tile-worley u .62 5) (tile-worley (+ u 5) .62 5) 1f-4)))

;;; --- Solids -----------------------------------------------------------------------------------------------------------

(deftest solid-distances
  (let ((ball (solid-sphere 1)) (box (solid-box 1 1 1)))
    (check-approx -1 (solid-distance-at ball 0 0 0)) (check-approx 0 (solid-distance-at ball 1 0 0)) (check-approx 2 (solid-distance-at ball 3 0 0))
    (check-approx 1 (solid-distance-at box 2 0 0)) (check-approx -1 (solid-distance-at box 0 0 0)) (check-approx 0 (solid-distance-at box 1 1 0))
    (check-approx (sqrt 2) (solid-distance-at box 2 2 0) 1f-3)
    (check (> (solid-distance-at (solid-box 1 1 1 :round .4) 1 1 1) 0) "a rounded box cuts the corner off"))
  (check-approx 0 (solid-distance-at (solid-cylinder 1 1) 1 0 0)) (check-approx 0 (solid-distance-at (solid-cylinder 1 1) 0 1 0))
  (check-approx 0 (solid-distance-at (solid-torus 1 .25) 1.25 0 0)) (check (plusp (solid-distance-at (solid-torus 1 .25) 0 0 0)) "a ring has a hole")
  (check-approx -1 (solid-distance-at (solid-plane 0 1 0) 0 -1 0)) (check-approx 2 (solid-distance-at (solid-plane 0 1 0) 0 2 0))
  (let ((limb (solid-round-cone 0 0 0 0 2 0 .5 .25)))
    (check-approx 0 (solid-distance-at limb .5 0 0) 2f-2) (check-approx 0 (solid-distance-at limb .25 2 0) 2f-2)
    (check-approx 0 (solid-distance-at limb 0 -.5 0) 2f-2) (check (< (solid-distance-at limb 0 1 0) 0)))
  (check (< (solid-distance-at (solid-ellipsoid 2 1 1) 1.5 0 0) 0)) (check (> (solid-distance-at (solid-ellipsoid 2 1 1) 0 1.5 0) 0)))

(deftest solid-booleans
  (let* ((a (solid-sphere 1)) (b (solid-move (solid-sphere 1) 1.5 0 0)))
    (check-approx (min (solid-distance-at a .5 0 0) (solid-distance-at b .5 0 0)) (solid-distance-at (solid-union a b) .5 0 0))
    (check-approx (max (solid-distance-at a .75 0 0) (solid-distance-at b .75 0 0)) (solid-distance-at (solid-intersect a b) .75 0 0))
    (check (> (solid-distance-at (solid-intersect a b) -.5 0 0) 0) "outside the overlap")
    (check (> (solid-distance-at (solid-subtract a b) 1 0 0) 0) "the bite is empty")
    (check (< (solid-distance-at (solid-subtract a b) -.5 0 0) 0) "the rest stays")
    (check (<= (solid-distance-at (solid-smooth-union .5 a b) .75 .9 0) (solid-distance-at (solid-union a b) .75 .9 0)) "smooth fills the crease")
    (check-approx (solid-distance-at (solid-union a b) -2 0 0) (solid-distance-at (solid-smooth-union .5 a b) -2 0 0) 2f-2)
    (check (>= (solid-distance-at (solid-smooth-intersect .5 a b) .75 0 0) (solid-distance-at (solid-intersect a b) .75 0 0)))))

(deftest solid-transforms
  (let ((box (solid-box 1 .2 .2)))
    (check (< (solid-distance-at box .9 0 0) 0))
    (check (> (solid-distance-at (solid-turn box 0 0 (/ +pi+ 2)) .9 0 0) 0) "turned a quarter, its length lies along y")
    (check (< (solid-distance-at (solid-turn box 0 0 (/ +pi+ 2)) 0 .9 0) 0))
    (check (< (solid-distance-at (solid-move box 3 0 0) 3.9 0 0) 0))
    (check (< (solid-distance-at (solid-scale box 2) 1.9 0 0) 0)) (check (> (solid-distance-at (solid-scale box 2) 2.1 0 0) 0))
    (check (< (solid-distance-at (solid-stretch (solid-sphere 1) 1 3 1) 0 2.5 0) 0))
    (let ((m (solid-mirror (solid-move (solid-sphere .5) 1 0 0) :x)))
      (check (< (solid-distance-at m 1 0 0) 0)) (check (< (solid-distance-at m -1 0 0) 0) "the reflection appears"))
    (check (< (solid-distance-at (solid-turn (solid-move (solid-sphere .2) 1 0 0) 0 (/ +pi+ 2) 0) 0 0 -1) 0) "a quarter turn about y takes +x to -z")))

(deftest solid-surfaces
  (let ((ball (solid-sphere 1)))
    (check (< (solid-distance-at (solid-round ball .5) 1.4 0 0) 0)) (check (> (solid-distance-at (solid-round ball -.5) .6 0 0) 0))
    (let ((shell (solid-shell ball .2))) (check (> (solid-distance-at shell 0 0 0) 0) "hollow") (check (< (solid-distance-at shell 1 0 0) 0) "the wall"))
    (check (/= (solid-distance-at ball 1 0 0) (solid-distance-at (solid-displace ball (lambda (x y z) (noise3 (* 3 x) (* 3 y) (* 3 z))) .2) .6 .6 .5)))
    (let ((n (multiple-value-list (solid-gradient ball 2 0 0)))) (check-approx 1 (first n) 1f-2) (check-approx 0 (second n) 1f-2))))

(deftest solid-chains-follow-their-joints
  (let ((arm (solid-chain (list (v3 0 0 0) (v3 1 1 0) (v3 2 1 0)) '(.3 .2 .1) :blend .1)))
    (check (< (solid-distance-at arm 0 0 0) 0)) (check (< (solid-distance-at arm 1 1 0) 0)) (check (< (solid-distance-at arm 2 1 0) 0))
    (check (> (solid-distance-at arm 0 2 0) 0)) (check (> (solid-distance-at arm 2 0 0) 0))))

(deftest solid-colour-blends-across-joins
  (let* ((red (solid-tint (solid-sphere 1) (rgb 1 0 0))) (blue (solid-tint (solid-move (solid-sphere 1) 2 0 0) (rgb 0 0 1)))
         (hard (solid-union red blue)) (soft (solid-smooth-union 1.0 red blue)))
    (multiple-value-bind (r g b) (solid-colour-at hard -.9 0 0) (declare (ignore g)) (check (> r .95)) (check (< b .05)))
    (multiple-value-bind (r g b) (solid-colour-at hard 2.9 0 0) (declare (ignore g)) (check (< r .05)) (check (> b .95)))
    (multiple-value-bind (r g b) (solid-colour-at soft 1 0 0) (declare (ignore g)) (check (< .2 r .8)) (check (< .2 b .8)) (check-approx 1 (+ r b) 5f-2)))
  (multiple-value-bind (r g b) (solid-colour-at (solid-sphere 1) 1 0 0) (check= '(1f0 1f0 1f0) (list r g b)))
  (let ((painted (solid-paint (solid-sphere 1) (paint-gradient :y -1 1 (rgb 0 0 0) (rgb 1 1 1)))))
    (check (< (solid-colour-at painted 0 -1 0) .1)) (check (> (solid-colour-at painted 0 1 0) .9)))
  (multiple-value-bind (r g b) (solid-colour-at (solid-subtract (solid-tint (solid-sphere 1) (rgb 1 0 0)) (solid-tint (solid-move (solid-sphere .6) 1 0 0) (rgb 0 1 0))) .5 0 0)
    (declare (ignore b)) (check (> g r) "the face of the cut takes the cutter's colour")))

;;; --- Meshing solids -------------------------------------------------------------------------------------------------

(deftest surface-nets-mesh-a-sphere
  (let ((mesh (geo-solid (solid-sphere 1) :size 1.5 :resolution 24)))
    (check (null (mesh-problems mesh)) (format nil "~A" (mesh-problems mesh)))
    (check (watertight-p mesh) "closed") (check= 2 (euler-characteristic mesh))
    (check (> (facing-agreement mesh) .98)) (check (> (outward-fraction mesh) .99))
    (check-approx 2 (extent mesh :x) 5f-2) (check-approx 2 (extent mesh :y) 5f-2)
    (dotimes (i (mesh-vertex-count mesh))
      (let ((p (vertex-position mesh i))) (unless (< (abs (- (v3-len p) 1)) .02) (check nil "a vertex is off the skin"))))))

(deftest surface-nets-mesh-a-doughnut-and-a-blend
  (let ((ring (geo-solid (solid-torus 1 .35) :size '(1.6 .6 1.6) :resolution 40)))
    (check (null (mesh-problems ring))) (check (watertight-p ring)) (check= 0 (euler-characteristic ring)) (check (> (facing-agreement ring) .98)))
  (let ((blob (geo-solid (solid-smooth-union .4 (solid-sphere .7) (solid-move (solid-sphere .5) 1 0 0)) :size 2 :resolution 32)))
    (check (null (mesh-problems blob))) (check (watertight-p blob)) (check= 2 (euler-characteristic blob)))
  (let ((apart (geo-solid (solid-union (solid-move (solid-sphere .4) -1 0 0) (solid-move (solid-sphere .4) 1 0 0)) :size 2 :resolution 32)))
    (check (= 4 (euler-characteristic apart)) "two separate balls")))

(deftest surface-nets-carry-colour-and-uvs
  (let* ((solid (solid-smooth-union .3 (solid-tint (solid-sphere .8) (rgb 1 0 0)) (solid-tint (solid-move (solid-sphere .6) 1.2 0 0) (rgb 0 0 1))))
         (mesh (geo-solid solid :size '(2 1.2 1.2) :resolution 36)) (reds 0) (blues 0))
    (dotimes (i (mesh-vertex-count mesh))
      (destructuring-bind (r g b a) (vertex-colour mesh i) (declare (ignore g a)) (when (> r .8) (incf reds)) (when (> b .8) (incf blues))))
    (check (and (plusp reds) (plusp blues)) "both colours reach the mesh"))
  (let ((mesh (geo-solid (solid-sphere 1) :resolution 16 :uv-scale 2)) (us '()))
    (dotimes (i (mesh-vertex-count mesh)) (push (vertex-float mesh i 6) us))
    (check (> (- (reduce #'max us) (reduce #'min us)) 1) "box projected")))

(deftest surface-nets-cut-holes
  (let* ((bowl (solid-subtract (solid-sphere 1) (solid-move (solid-sphere .8) 0 .5 0) :blend .1))
         (mesh (geo-solid bowl :size 1.4 :resolution 48)))
    (check (null (mesh-problems mesh))) (check (watertight-p mesh))
    (check (< (extent mesh :y) 2.01))
    (let ((tops (loop for i below (mesh-vertex-count mesh) when (> (v3-y (vertex-position mesh i)) .95) count t)))
      (check (< tops 30) "the top of the ball was carved away"))))

;;; --- Baked ambient occlusion -----------------------------------------------------------------------------------------------------

(defun brightness (mesh i) (vertex-float mesh i 8))

(deftest planes-face-up
  "GEO-PLANE promises a sheet facing +Y: the vertex normals say so, and so does the winding of the triangles."
  (let ((plane (geo-plane 2 2)))
    (dotimes (i (mesh-vertex-count plane)) (check (> (v3-y (vertex-normal plane i)) 0.99)))
    (dotimes (tri (mesh-triangle-count plane))
      (flet ((corner (k) (vertex-position plane (aref (mesh-data-indices plane) (+ (* 3 tri) k)))))
        (let ((a (corner 0)) (b (corner 1)) (c (corner 2)))
          (check (> (v3-y (v3-cross (v3- b a) (v3- c a))) 0.0)))))))

(deftest occlusion-leaves-open-shapes-alone
  "Nothing stands over a ball or a box, so baking occlusion into them changes no colour."
  (dolist (mesh (list (geo-sphere 0.5) (geo-icosphere 0.5 :detail 2) (geo-box 1 1 1)))
    (let ((baked (mesh-occlude mesh)))
      (dotimes (i (mesh-vertex-count baked)) (check-approx 1.0 (brightness baked i) 1f-4)))))

(deftest occlusion-darkens-where-shapes-meet
  "The ground at the foot of a wall is shaded, the open ground far away is not, and nothing but the colours changes."
  (let* ((ground (geo-plane 3 3 :wsegments 12 :dsegments 12)) (block (mesh-move (geo-box 0.8 0.8 0.8) 0 0.4 0))
         (scene (mesh-union ground block)) (baked (mesh-occlude scene :radius 0.6)) (near 1.0) (far 1.0))
    (dotimes (i (mesh-vertex-count baked))
      (let ((p (vertex-position baked i)) (n (vertex-normal baked i)))
        (when (and (> (v3-y n) 0.9) (< (v3-y p) 0.01))
          (let ((d (max (abs (v3-x p)) (abs (v3-z p)))))
            (when (< 0.4 d 0.65) (setf near (min near (brightness baked i))))
            (when (> d 1.2) (setf far (min far (brightness baked i))))))))
    (check (< near 0.8) "shaded at the foot of the wall")
    (check-approx 1.0 far 1f-4)
    (check= (mesh-vertex-count scene) (mesh-vertex-count baked))
    (check (equalp (mesh-data-indices scene) (mesh-data-indices baked)))
    (check (null (mesh-problems baked)))
    ;; positions and normals untouched; the original mesh is not altered
    (dotimes (i (mesh-vertex-count scene))
      (dotimes (k 6) (check= (vertex-float scene i k) (vertex-float baked i k)))
      (check-approx 1.0 (brightness scene i) 1f-6))))

(deftest occlusion-respects-its-limits
  "DARKEN caps how dark a vertex can get, and the bake multiplies the paint that is already there."
  (let* ((scene (mesh-union (geo-plane 3 3 :wsegments 12 :dsegments 12) (mesh-move (geo-box 0.8 0.8 0.8) 0 0.4 0)))
         (gentle (mesh-occlude scene :radius 0.6 :darken 0.2 :strength 10.0))
         (painted (mesh-occlude (mesh-paint scene (paint-solid (rgb 0.5 0.5 0.5))) :radius 0.6 :darken 0.2 :strength 10.0)))
    (dotimes (i (mesh-vertex-count gentle))
      (check (>= (brightness gentle i) 0.8))
      (check-approx (* 0.5 (brightness gentle i)) (brightness painted i) 1f-4))))

;;; --- Leaf Foundry: solid multi-contour profiles and topology ----------------
(deftest topology-reports-real-closed-and-open-surfaces
  (let ((closed (mesh-topology (geo-box 2 3 4))) (open (mesh-topology (geo-plane 2 2))))
    (check (getf closed :watertight))
    (check= 8 (getf closed :welded-vertices))
    (check= 2 (getf closed :euler))
    (check-approx 24.0 (getf closed :signed-volume) 0.01)
    (check (not (getf open :watertight)))
    (check= 4 (getf open :boundary-edges))))

(deftest repairing-removes-duplicate-and-degenerate-faces
  (let* ((box (geo-box 1 1 1))
         (ids (coerce (concatenate 'vector (mesh-data-indices box) #(0 0 0 0 1 3))
                      '(simple-array (unsigned-byte 32) (*))))
         (bad (mesh-data-with box :indices ids))
         (clean (mesh-clean bad))
         (report (mesh-topology clean)))
    (check= 1 (getf (mesh-topology bad) :degenerate-triangles))
    (check (getf report :watertight))
    (check= 12 (mesh-triangle-count clean))
    (check= 24 (mesh-vertex-count (mesh-weld box)))))

(deftest loop-subdivision-really-smooths-and-keeps-hard-boxes
  (let* ((base (geo-icosahedron 1 :detail 0))
         (smooth (mesh-loop-subdivide base :crease +pi+))
         (box (mesh-loop-subdivide (geo-box 2 3 4) :crease (* +pi+ (/ 35.0 180.0)))))
    (check= (* 4 (mesh-triangle-count base)) (mesh-triangle-count smooth))
    (check (getf (mesh-topology smooth) :watertight))
    (check (> (facing-agreement smooth) 0.98))
    (check (< (getf (mesh-topology smooth) :signed-volume) (getf (mesh-topology base) :signed-volume)))
    (check-approx 2.0 (extent box :x) 0.001)
    (check-approx 3.0 (extent box :y) 0.001)
    (check-approx 4.0 (extent box :z) 0.001)
    (check (getf (mesh-topology box) :watertight))))

(deftest multi-hole-profile-volume-and-topology
  (let* ((outer (shape-rect 8 6)) (holes (list (shape-move (shape-circle 1 :segments 24) -2 0)
                                              (shape-move (shape-arch 1.5 1.8 :bottom -0.9) 2 0)))
         (m (forge :window (extrude-holes outer holes 0.5)))
         (r (mesh-topology m)))
    (check (null (mesh-problems m)))
    (check (getf r :watertight))
    (check= -2 (getf r :euler))
    (check-approx (* 0.5 (- (shape-area outer) (reduce #'+ holes :key #'shape-area))) (getf r :signed-volume) 0.02)
    (check (> (facing-agreement m) 0.98))))

(deftest multiple-hole-lattice-and-concave-outer-can-be-built
  (let* ((outer (shape-star 6 3 2))
         (holes (list (shape-circle 0.65 :segments 18)
                      (shape-move (shape-rect 0.4 0.45) 1.1 0.0)))
         (m (geo-extrude-holes outer holes 0.25)))
    (check (getf (mesh-topology m) :watertight))
    (check= -2 (getf (mesh-topology m) :euler))
    (check (null (mesh-problems m)))))

(deftest hole-validation-rejects-overlapping-or-exterior-voids
  (check (handler-case (progn (geo-extrude-holes (shape-rect 2 2) (list (shape-move (shape-circle .5) 2 0)) .2) nil) (error () t)))
  (check (handler-case (progn (geo-extrude-holes (shape-rect 4 4)
                                               (list (shape-circle .5) (shape-move (shape-circle .6) .4 0)) .2) nil) (error () t))))

(defun test-patch-grid ()
  (loop for y below 4 collect (loop for x below 4 collect (list (/ x 3.0) (* 0.16 (sin (+ x y))) (/ y 3.0)))))

(deftest bezier-patch-interpolates-corners-and-closed-skin
  (let* ((grid (test-patch-grid))
         (p0 (bezier-patch-point grid 0.0 0.0))
         (p1 (bezier-patch-point grid 1.0 1.0))
         (sheet (geo-bezier-patch grid :u-steps 8 :v-steps 8))
         (shell (forge :petal (bezier-shell grid 0.07 :u-steps 8 :v-steps 8))))
    (check-approx 0.0 (v3-x p0)) (check-approx 1.0 (v3-x p1)) (check-approx 1.0 (v3-z p1))
    (check (not (getf (mesh-topology sheet) :watertight)))
    (check (getf (mesh-topology shell) :watertight))
    (check (> (facing-agreement shell) 0.98))
    (check (null (mesh-problems shell)))))

(deftest obj-exports-one-based-indices-normals-and-uvs
  (let ((txt (with-output-to-string (s) (mesh-write-obj (geo-box 1 1 1) s))))
    (check (search "o BOX" txt))
    (check (search "vt " txt))
    (check (search "vn " txt))
    (check (search "f 1/1/1" txt))))

(deftest closely-spaced-arch-slices-keep-their-topology
  (let ((m (geo-extrude-holes (shape-arch 9.6 8.3)
                               (list (shape-arch 6.4 7.1 :bottom 0.18)) 0.72)))
    (check (getf (mesh-topology m) :watertight))
    (check= 0 (getf (mesh-topology m) :degenerate-triangles))))

;;; Leaf Sculptor — real depth, interpolation and seam-stable deformation.
(deftest relief-stamps-compose-and-carve
  (let* ((ridge (relief-stroke '((-1 0) (1 0)) 0.2 0.4))
         (cut (relief-disc 0 0 0.5 -0.1))
         (sum (relief-combine (list ridge cut))))
    (check-approx 0.4 (funcall ridge 0 0))
    (check-approx 0.0 (funcall ridge 0 0.5))
    (check-approx 0.3 (funcall sum 0 0))
    (check-approx 0.4 (funcall (relief-combine (list ridge cut) :mode :max) 0 0))
    (check-error (relief-stroke '((0 0)) 0.2 0.4))))

(deftest relief-geometry-is-closed-and-has-real-depth
  (let ((field (relief-combine (list (relief-disc 0 0 0.3 0.2)
                                    (relief-disc 0.5 0.3 0.12 -0.1)))))
    (dolist (m (list (geo-relief-panel 2 2 0.15 field :x-steps 40 :y-steps 40)
                     (geo-relief-medallion 1.0 0.15 field :segments 64 :rings 24)))
      (check (getf (mesh-topology m) :watertight))
      (check= 0 (getf (mesh-topology m) :degenerate-triangles))
      (check (null (mesh-problems m)))
      (check-approx 0.35 (extent m :z) 0.001)
      (check (> (facing-agreement m) 0.98)))))

(deftest deep-relief-clamps-before-breaking-through
  (let ((m (geo-relief-panel 1 2 0.1 (constantly -8.0) :x-steps 5 :y-steps 6)))
    (check (getf (mesh-topology m) :watertight))
    (check-approx 0.002 (extent m :z) 0.00001)
    (check-error (geo-relief-medallion 1 0 (constantly 0)))))

(deftest morph-loft-interpolates-sections-and-seals-ends
  (let* ((rings (loop for z in '(0 0.3 1.0 1.8) for r in '(0.2 0.6 0.8 0.3)
                      collect (loft-section (shape-circle r :segments 24) (mat4-translation (v3 0 0 z)))))
         (m (geo-morph-loft rings :samples 6)))
    (check (getf (mesh-topology m) :watertight))
    (check (null (mesh-problems m)))
    (check (> (mesh-triangle-count m) (* 4 (mesh-triangle-count (geo-loft rings)))))
    (check-approx 1.8 (extent m :z) 0.001)
    (check (> (facing-agreement m) 0.97))
    (check-error (geo-morph-loft (list (first rings) (butlast (second rings)))))))

(deftest lattice-deforms-without-seam-cracks
  (let* ((base (geo-box 2 2 2 :segments 5))
         (m (mesh-lattice base (lambda (i j k) (declare (ignore i k)) (v3 (* 0.2 j) 0 0))))
         (report (mesh-topology m)))
    (check (getf report :watertight))
    (check-approx 2.6 (extent m :x) 0.001)
    (check-approx 8.0 (getf report :signed-volume) 0.01)
    (check-approx 2.0 (extent base :x) 0.001)
    (check (> (facing-agreement m) 0.99))))

(deftest radial-sculpt-changes-actual-silhouette
  (let* ((base (geo-icosahedron 1 :detail 2))
         (m (mesh-radial-relief base (lambda (angle y) (* (cos (* 8 angle)) (- 1 (abs y)))) :amount 0.2)))
    (check (getf (mesh-topology m) :watertight))
    (check (null (mesh-problems m)))
    (check (> (extent m :x) (extent base :x)))
    (check (> (facing-agreement m) 0.94))))

(deftest sculpt-displacement-keeps-uv-and-normal-seams-closed
  (let* ((base (geo-box 2 2 2 :segments 8))
         (m (mesh-surface-displace base (lambda (x y z) (sin (+ (* 8 x) (* 5 y) z))) 0.03)))
    (check (getf (mesh-topology m) :watertight))
    (check (null (mesh-problems m)))
    (check (> (extent m :x) 2.0))
    (check (> (facing-agreement m) 0.97))
    (check-approx 2.0 (extent base :x))))

;;; Leaf Organic — implicit surfaces, branched armatures and continuous skins.
(deftest tetra-implicit-sphere-is-closed-and-accurate
  (let* ((m (geo-implicit (solid-sphere 1.0) :size 1.30 :resolution 30))
         (r (mesh-topology m)))
    (check (getf r :watertight))
    (check= 2 (getf r :euler))
    (check= 0 (getf r :degenerate-triangles))
    (check (null (mesh-problems m)))
    (check-approx (/ (* 4 +pi+) 3) (getf r :signed-volume) 0.06)
    (check (> (facing-agreement m) 0.98))
    (check-error (geo-implicit (solid-sphere 1.0) :size 0.8 :resolution 20))))

(deftest tetra-implicit-manifold-torus-has-hole
  (let* ((m (geo-implicit (solid-torus 0.73 0.23) :size 1.15 :resolution 34))
         (r (mesh-topology m)))
    (check (getf r :watertight))
    (check= 0 (getf r :euler))
    (check= 0 (getf r :inconsistent-edges))
    (check (> (facing-agreement m) 0.96))))

(deftest branched-armature-fuses-junctions
  (let* ((nodes '((0 0 0 .3) (0 .8 0 .2) (.6 1.3 0 .09) (-.5 1.2 .15 .1) (0 1.6 .1 .08)))
         (edges '((0 1) (1 2) (1 3) (1 4)))
         (m (geo-armature nodes edges :resolution 36))
         (r (mesh-topology m)))
    (check (getf r :watertight))
    (check= 1 (getf r :components))
    (check= 2 (getf r :euler))
    (check (null (mesh-problems m)))
    (check (> (extent m :y) 1.5))
    (check-error (geo-armature nodes '((0 9))))
    (check (minusp (solid-distance-at (solid-armature nodes edges) 0 .8 0)))))

(deftest flex-sweep-varies-both-cross-section-axes
  (let* ((m (geo-flex-sweep (path-through (list (v3 0 0 0) (v3 0 0 1) (v3 .25 0 2)))
                            (lambda (u a) (values (* (- .33 (* .2 u)) (cos a)) (* (+ .1 (* .08 u)) (sin a))))
                            :steps 20 :segments 28 :twist (lambda (u) (* u 0.5)))))
    (check (getf (mesh-topology m) :watertight))
    (check (null (mesh-problems m)))
    (check (> (facing-agreement m) 0.98))
    (check (> (extent m :z) 1.99))
    (check-error (geo-flex-sweep (constantly 0) (constantly 0) :steps 1))))

(deftest skins-use-four-packed-normalized-influences
  (let* ((base (geo-box 1 2 1 :segments 3))
         (bones (list (list (v3 0 -1 0) (v3 0 0 0))
                      (list (v3 0 0 0) (v3 0 1 0))))
         (binding (mesh-bind-skin base bones :influences 2))
         (ws (skin-binding-weights binding))
         (p (mesh-pose-skin base binding (list (mat4-identity) (mat4-identity)))))
    (check= 2 (skin-binding-bone-count binding))
    (check= (* 4 (mesh-vertex-count base)) (length ws))
    (dotimes (i (mesh-vertex-count base))
      (check-approx 1.0 (loop for j below 4 sum (aref ws (+ (* i 4) j))) 0.00001)
      (check (< (v3-len (v3- (vertex-position p i) (vertex-position base i))) 1e-5)))
    (check (getf (mesh-topology p) :watertight))
    (check-error (mesh-pose-skin base binding (list (mat4-identity))))))

(deftest blended-pose-keeps-seams-and-follows-bone
  (let* ((base (geo-box 1 2 1 :segments 5))
         (binding (mesh-bind-skin base (list (list (v3 0 -1 0) (v3 0 0 0))
                                           (list (v3 0 0 0) (v3 0 1 0))) :influences 2 :falloff 3))
         (posed (mesh-pose-skin base binding (list (mat4-identity) (mat4-translation (v3 0.4 0 0))))))
    (check (getf (mesh-topology posed) :watertight))
    (check (null (mesh-problems posed)))
    (check (> (extent posed :x) 1.2))
    (check-approx 1.0 (extent base :x))
    (check (> (facing-agreement posed) 0.95))))

(deftest lod-chooses-baked-mesh-by-distance
  (let ((levels '((0 :high) (10 :medium) (30 :low))))
    (check= :high (mesh-lod-key 2 levels))
    (check= :medium (mesh-lod-key 10 levels))
    (check= :low (mesh-lod-key 35 levels))))

;;; Architect standalone grammar and geometry.
(deftest grammar-seeded-repetition-and-choice
  (let ((rule '(:seq :door (:repeat 2 4 (:pick (3 :window) (1 :wall))) (:maybe 1 :trim))))
    (multiple-value-bind (a next) (grammar-expand rule 12345)
      (check (equal a (grammar-expand rule 12345)))
      (check (integerp next))
      (check= :door (first a))
      (check= :trim (car (last a)))
      (check (<= 4 (length a) 6))
      (check-error (grammar-expand '(:repeat 0 100 :wall) 0)))))

(deftest grammar-fit-respects-fixed-widths-and-coverage
  (let* ((modules (list (make-grammar-module :name :door :width 1.2 :min-width 1.2 :max-width 1.2)
                        (make-grammar-module :name :wall :width 1.0 :min-width .5 :max-width 2.0)))
         (spans (grammar-fit '(:wall :door :wall) modules 3.7)))
    (check= 3 (length spans))
    (check-approx 1.2 (module-span-width (second spans)))
    (check-approx 3.7 (reduce #'+ spans :key #'module-span-width))
    (check-approx (module-span-width (first spans)) (module-span-start (second spans)))
    (check (null (grammar-fit '(:wall :door :wall) modules 20.0)))
    (check-error (grammar-layout :door modules 20.0 2))))

(deftest facade-scopes-rotate-and-cover
  (let* ((scope (make-arch-scope :width 6.0 :height 3.0 :depth 4.0))
         (faces (loop for side in '(:front :back :left :right) collect (scope-face scope side)))
         (splits (scope-split scope :x '(1 2 1))))
    (check= '(6.0 6.0 4.0 4.0) (mapcar #'arch-scope-width faces))
    (check-approx 2.0 (v3-z (mat4-position (arch-scope-root (first faces)))))
    (check-approx -3.0 (v3-x (mat4-position (arch-scope-root (third faces)))))
    (check-approx 6.0 (reduce #'+ splits :key #'arch-scope-width))
    (check-approx 1.5 (arch-scope-width (first splits)))))

(deftest architect-real-apertures-and-inserts
  (let* ((m (geo-wall-panel 2 3 .2 '((:arch 0 0 1.0 1.8)))) (r (mesh-topology m))
         (frame (geo-opening-frame :arch 0 0 1.0 1.8 .12))
         (insert (geo-opening-insert :arch 0 0 1.0 1.8 .08)))
    (check (getf r :watertight))
    (check= 0 (getf r :euler))
    (check (getf (mesh-topology frame) :watertight))
    (check (getf (mesh-topology insert) :watertight))
    (check (< (getf r :signed-volume) (* 2 3 .2)))
    (check-error (geo-wall-panel 1 1 .1 '((:rect 0 0 2 2))))))

(deftest roof-and-stair-generators-are-closed
  (dolist (ridge '(0.0 .6 1.0))
    (let ((m (geo-hip-roof 4 5 2 :ridge ridge)))
      (check (getf (mesh-topology m) :watertight))
      (check-approx 2.0 (extent m :y))
      (check (> (facing-agreement m) .99))))
  (let ((m (geo-staircase 1.2 .8 1.5 5)))
    (check (getf (mesh-topology m) :watertight))
    (check-approx 1.2 (extent m :x))
    (check-approx .8 (extent m :y))
    (check-approx 1.5 (extent m :z))
    (check (> (facing-agreement m) .99))))

(deftest population-seeded-fields-are-independent
  (let ((a (seeded-traits 12 '((:kindness 1 0.1 0.9) (:patience 2 0.2 1.0))))
        (b (seeded-traits 12 '((:patience 2 0.2 1.0) (:new 5 0 1) (:kindness 1 0.1 0.9)))))
    (check-approx (getf a :kindness) (getf b :kindness))
    (check-approx (getf a :patience) (getf b :patience))
    (check= (seeded-choice 41 7 '(:warm :bold :wary)) (seeded-choice 41 7 '(:warm :bold :wary)))
    (check (<= .1 (getf a :kindness) .9))))

(deftest cyclic-schedule-is-deterministic
  (let ((schedule '((0.0 :home) (.2 :work) (.5 :meal) (.65 :work) (.9 :home))))
    (check= :home (schedule-phase schedule 10.0 100.0))
    (check= :work (schedule-phase schedule 30.0 100.0))
    (check= :meal (schedule-phase schedule 55.0 100.0))
    (check= :meal (schedule-phase schedule 155.0 100.0))
    (check= :meal (schedule-phase schedule 10.0 100.0 45.0))))

(deftest street-route-turns-at-intersection-and-reaches-target
  (let* ((start '(-16.2 -12.0)) (goal '(17.1 15.0))
         (route (orthogonal-route start goal '(-18.5 0 18.5) '(-22.0 0.0 22.0))))
    (check= goal (car (last route)))
    (loop for (a b) on (cons start route) while b
          do (check (or (= (first a) (first b)) (= (second a) (second b)))))
    (check (null (orthogonal-route '(0 0) '(0 0) '(0) '(0))))))
