;;;; painting.lisp — LAYER 3: colour that lives on the mesh, and the tools that read a mesh's neighbourhoods.
;;;;
;;;; A vertex carries a colour (see +VERTEX-FLOATS+); the renderer multiplies it into the colour of the instance, so a painted mesh
;;;; keeps its markings whatever tint the model gives it. A PAINT is a pure function
;;;;           (x y z  nx ny nz  u v)  ->  (values r g b a)
;;;; of where on the surface you are and which way it faces. The constructors below return paints, and the combinators put
;;;; them on top of each other (alpha-over, like layers in an image editor): paints are values, so they compose.
;;;;
;;;;   (mesh-paint mesh
;;;;     (paint-layers (paint-gradient :y 0 1 (rgb .3 .2 .1) (rgb .7 .5 .3))      ; fur darker below
;;;;                   (paint-spots (rgb .1 .1 .1) :scale 4)                          ; patches on top
;;;;                   (paint-slope (v3 0 1 0) (rgb .5 .7 .3) :threshold .6)))       ; moss where it faces the sky
;;;;
;;;; MESH-CAVITY shades the creases darker (and the ridges lighter) from the mesh's own shape, which is ambient occlusion
;;;; for the price of looking at each vertex's neighbours. MESH-OCCLUDE is the real thing: every vertex asks how much of the
;;;; rest of the shape stands over it, so the underside of a chin, the foot of a wall and the inside of a cup go dark. MESH-RELAX smooths a lumpy mesh. UV projections give a mesh
;;;; texture coordinates for the texture maps of surface.lisp.

(in-package :leaf)

(export-api mesh-paint mesh-cavity mesh-occlude mesh-relax
            paint-solid paint-gradient paint-ramp paint-slope paint-noise paint-spots paint-stripes paint-layers paint-mix paint-where
            mesh-uv-box mesh-uv-planar mesh-uv-cylinder mesh-uv-sphere)

;;; --- Paints ----------------------------------------------------------------------------------------------------------------

(defmacro paint-lambda (&body body)
  "A paint: BODY sees x y z nx ny nz u v and returns (values r g b a)."
  `(lambda (x y z nx ny nz u v) (declare (ignorable x y z nx ny nz u v)) ,@body))

(defun colour-values (c) (values (v4-x c) (v4-y c) (v4-z c) (v4-w c)))
(defun axis-value (axis x y z) (ecase axis (:x x) (:y y) (:z z)))

(defun colour-mix (ca cb s) (values (lerpf (v4-x ca) (v4-x cb) s) (lerpf (v4-y ca) (v4-y cb) s) (lerpf (v4-z ca) (v4-z cb) s) 1f0))

(defun paint-solid (colour) (paint-lambda (colour-values colour)))

(defun paint-gradient (axis from to colour-a colour-b)
  "COLOUR-A where the AXIS coordinate (:x :y or :z) is FROM, fading to COLOUR-B at TO."
  (paint-lambda (colour-mix colour-a colour-b (saturate (/ (- (axis-value axis x y z) from) (if (= from to) 1f0 (- to from)))))))

(defun paint-ramp (axis stops)
  "A multi-stop gradient: STOPS is a list of (value colour), ascending in value."
  (paint-lambda
    (let ((c (axis-value axis x y z)))
      (cond ((<= c (first (first stops))) (colour-values (second (first stops))))
            ((>= c (first (car (last stops)))) (colour-values (second (car (last stops)))))
            (t (loop for ((v0 c0) (v1 c1)) on stops while c1
                     when (<= v0 c v1) return (colour-mix c0 c1 (/ (- c v0) (max 1f-9 (- v1 v0))))))))))

(defun paint-slope (direction colour &key (threshold 0.5f0) (softness 0.15f0))
  "COLOUR on every part of the surface that faces DIRECTION (a V3): where the normal's dot with it passes THRESHOLD (blurred by SOFTNESS).
Alpha-blends over what is beneath: snow on top, moss on the sunny side, mud on the underside."
  (let ((d (v3-norm direction)))
    (paint-lambda (multiple-value-bind (r g b) (colour-values colour)
                    (values r g b (* (v4-w colour) (smoothstep (- threshold softness) (+ threshold softness) (+ (* nx (v3-x d)) (* ny (v3-y d)) (* nz (v3-z d))))))))))

(defun paint-noise (colour-a colour-b &key (scale 2f0) (seed 0) (octaves 3))
  "Cloudy mottling between two colours; features are about 1/SCALE across."
  (paint-lambda (colour-mix colour-a colour-b (saturate (+ 0.5f0 (* 0.6f0 (fbm3 (* x scale) (* y scale) (* z scale) :octaves octaves :seed seed)))))))

(defun paint-spots (colour &key (scale 3f0) (size 0.3f0) (softness 0.08f0) (seed 0))
  "Round patches of COLOUR scattered over the surface (cells of cell size 1/SCALE; SIZE is how much of each cell a patch fills)."
  (paint-lambda (multiple-value-bind (r g b) (colour-values colour)
                  (values r g b (* (v4-w colour) (- 1f0 (smoothstep size (+ size softness) (worley3 (* x scale) (* y scale) (* z scale) seed))))))))

(defun paint-stripes (axis colour &key (period 0.3f0) (duty 0.5f0) (softness 0.04f0) (phase 0f0))
  "Bands of COLOUR across the AXIS coordinate: PERIOD apart, each DUTY (0..1) of the period wide."
  (paint-lambda (multiple-value-bind (r g b) (colour-values colour)
                  (let* ((f (fract (+ phase (/ (axis-value axis x y z) period)))) (d (abs (- f 0.5f0))))
                    (values r g b (* (v4-w colour) (- 1f0 (smoothstep (- (* 0.5f0 duty) softness) (+ (* 0.5f0 duty) softness) d))))))))

(defun paint-over (base layer)
  (paint-lambda (multiple-value-bind (r1 g1 b1) (funcall base x y z nx ny nz u v)
                  (multiple-value-bind (r2 g2 b2 a2) (funcall layer x y z nx ny nz u v)
                    (values (lerpf r1 r2 a2) (lerpf g1 g2 a2) (lerpf b1 b2 a2) 1f0)))))

(defun paint-layers (base &rest layers)
  "BASE with each of LAYERS laid over it in turn (a layer's alpha says how much of it shows)."
  (reduce #'paint-over layers :initial-value base))

(defun paint-mix (a b field)
  "A where FIELD (x y z) -> 0..1 is 0, B where it is 1: any scalar function of position makes a blend."
  (paint-lambda (multiple-value-bind (r1 g1 b1) (funcall a x y z nx ny nz u v)
                  (multiple-value-bind (r2 g2 b2) (funcall b x y z nx ny nz u v)
                    (let ((s (saturate (funcall field x y z)))) (values (lerpf r1 r2 s) (lerpf g1 g2 s) (lerpf b1 b2 s) 1f0))))))

(defun paint-where (predicate paint)
  "PAINT only where PREDICATE (x y z nx ny nz) is true, transparent elsewhere (so it can be a layer)."
  (paint-lambda (multiple-value-bind (r g b a) (funcall paint x y z nx ny nz u v)
                  (values r g b (if (funcall predicate x y z nx ny nz) a 0f0)))))

(defun mesh-paint (mesh paint &key (mode :over))
  "MESH with its vertex colours painted by PAINT. MODE :over (the default) lays the paint over the colours already there by its
alpha; :multiply darkens or tints what is there."
  (let* ((src (mesh-data-vertices mesh)) (dst (copy-seq src)))
    (loop for o from 0 below (length src) by +vertex-floats+
          do (multiple-value-bind (r g b a)
                 (funcall paint (aref src o) (aref src (+ o 1)) (aref src (+ o 2)) (aref src (+ o 3)) (aref src (+ o 4)) (aref src (+ o 5))
                          (aref src (+ o 6)) (aref src (+ o 7)))
               (ecase mode
                 (:over (setf (aref dst (+ o 8)) (float (lerpf (aref src (+ o 8)) r a) 1f0) (aref dst (+ o 9)) (float (lerpf (aref src (+ o 9)) g a) 1f0)
                              (aref dst (+ o 10)) (float (lerpf (aref src (+ o 10)) b a) 1f0)))
                 (:multiply (setf (aref dst (+ o 8)) (* (aref src (+ o 8)) r) (aref dst (+ o 9)) (* (aref src (+ o 9)) g)
                                  (aref dst (+ o 10)) (* (aref src (+ o 10)) b))))))
    (make-mesh-data :key (mesh-data-key mesh) :vertices dst :indices (mesh-data-indices mesh))))

;;; --- Neighbourhoods: relaxing and cavity shading -----------------------------------------------------------------------------

(defun welded-neighbours (mesh)
  "(values neighbours positions): for every place in the mesh (corners that coincide are one place), the list of places it shares an edge with,
and its position as a V3. Both are hash tables keyed by position key."
  (let ((neighbours (make-hash-table :test 'equal)) (positions (make-hash-table :test 'equal)))
    (dotimes (i (mesh-vertex-count mesh)) (setf (gethash (position-key mesh i) positions) (vertex-position mesh i)))
    (flet ((link (a b) (let ((ka (position-key mesh a)) (kb (position-key mesh b)))
                         (unless (equal ka kb) (pushnew kb (gethash ka neighbours) :test 'equal) (pushnew ka (gethash kb neighbours) :test 'equal)))))
      (dotimes (tri (mesh-triangle-count mesh))
        (let ((a (triangle-corner mesh tri 0)) (b (triangle-corner mesh tri 1)) (c (triangle-corner mesh tri 2)))
          (link a b) (link b c) (link c a))))
    (values neighbours positions)))

(defun neighbour-average (key neighbours positions)
  (let ((around (gethash key neighbours)))
    (if around
        (v3* (reduce #'v3+ (mapcar (lambda (k) (gethash k positions)) around)) (/ 1f0 (length around)))
        (gethash key positions))))

(defun mesh-relax (mesh &key (iterations 1) (amount 0.5f0))
  "MESH with each vertex moved AMOUNT of the way toward the average of its neighbours, ITERATIONS times (Laplacian smoothing), and the
normals recomputed smooth. Takes the lumps and stair-steps out of a displaced or sculpted mesh; it also shrinks it a little, and
rounds every crisp edge, so use it on organic shapes."
  (multiple-value-bind (neighbours positions) (welded-neighbours mesh)
    (dotimes (k iterations)
      (let ((next (make-hash-table :test 'equal)))
        (maphash (lambda (key p) (setf (gethash key next) (v3-lerp p (neighbour-average key neighbours positions) amount))) positions)
        (setf positions next)))
    (let ((dst (copy-seq (mesh-data-vertices mesh))))
      (dotimes (i (mesh-vertex-count mesh))
        (let ((p (gethash (position-key mesh i) positions)) (o (* i +vertex-floats+)))
          (setf (aref dst o) (v3-x p) (aref dst (+ o 1)) (v3-y p) (aref dst (+ o 2)) (v3-z p))))
      (mesh-smooth-normals (make-mesh-data :key (mesh-data-key mesh) :vertices dst :indices (mesh-data-indices mesh))))))

(defun mesh-cavity (mesh &key (darken 0.6f0) (lighten 0.15f0) (scale 0.06f0))
  "MESH with its vertex colours multiplied by how hollow or how proud each vertex is, judged by its neighbours: a vertex that sits below
the average of its neighbours (in a crease, a pit, between two forms) is darkened by up to DARKEN, one that stands above them (a ridge, a
knuckle) lightened by up to LIGHTEN. SCALE is the depth, in model units, that counts as fully hollow. Cheap ambient occlusion baked into the paint."
  (multiple-value-bind (neighbours positions) (welded-neighbours mesh)
    (let ((dst (copy-seq (mesh-data-vertices mesh))))
      (dotimes (i (mesh-vertex-count mesh))
        (let* ((key (position-key mesh i)) (o (* i +vertex-floats+))
               (offset (v3- (neighbour-average key neighbours positions) (gethash key positions)))
               (hollow (/ (v3-dot offset (vertex-normal mesh i)) scale))
               (factor (if (plusp hollow) (- 1f0 (* darken (min 1f0 hollow))) (+ 1f0 (* lighten (min 1f0 (- hollow)))))))
          (dotimes (c 3) (setf (aref dst (+ o 8 c)) (* (aref dst (+ o 8 c)) factor)))))
      (make-mesh-data :key (mesh-data-key mesh) :vertices dst :indices (mesh-data-indices mesh)))))

;;; --- Ambient occlusion from the whole shape -------------------------------------------------------------------------------------

(defun surfels-of (mesh radius)
  "PURE: MESH as little discs of (centre normal area). A triangle much longer than RADIUS is cut into a K-by-K mesh of smaller ones first, so that
a box with one big face a side shades its surroundings as truly as a finely made one."
  (let ((out '()))
    (dotimes (tri (mesh-triangle-count mesh))
      (let* ((a (vertex-position mesh (triangle-corner mesh tri 0))) (b (vertex-position mesh (triangle-corner mesh tri 1)))
             (c (vertex-position mesh (triangle-corner mesh tri 2))) (cross (v3-cross (v3- b a) (v3- c a))) (twice (v3-len cross))
             (longest (max (v3-len (v3- b a)) (v3-len (v3- c a)) (v3-len (v3- c b))))
             (k (max 1 (min 8 (ceiling longest (* 0.25f0 radius))))) (normal (if (> twice 1f-12) (v3* cross (/ 1f0 twice)) (v3 0f0 1f0 0f0)))
             (area (/ (* 0.5f0 twice) (* k k))))
        (flet ((add (u v)
                 (push (list (v3+ a (v3+ (v3* (v3- b a) (/ u k)) (v3* (v3- c a) (/ v k)))) normal area) out)))
          (dotimes (i k)
            (dotimes (j (- k i))
              (add (+ i (/ 1f0 3f0)) (+ j (/ 1f0 3f0)))
              (when (< (+ i j 1) k) (add (+ i (/ 2f0 3f0)) (+ j (/ 2f0 3f0)))))))))
    (coerce out 'vector)))

(defun surfel-cell (point radius)
  (list (floor (v3-x point) radius) (floor (v3-y point) radius) (floor (v3-z point) radius)))

(defun surfel-grid (surfels radius)
  "A hash table from grid cell (RADIUS wide) to the indices of the surfels whose centres lie in it."
  (let ((grid (make-hash-table :test 'equal)))
    (dotimes (i (length surfels) grid)
      (push i (gethash (surfel-cell (first (aref surfels i)) radius) grid)))))

(defun occlusion-at (surfels grid point normal radius)
  "PURE: how much of the shape stands over POINT (whose surface faces NORMAL), within RADIUS: the sum, over the discs around it, of how much of
the point's hemisphere each one covers (Bunnell's disc approximation), fading to nothing at RADIUS. About 0 on open ground, 1 deep in a crease."
  (destructuring-bind (cx cy cz) (surfel-cell point radius)
    (let ((total 0f0) (r2 (* radius radius)))
      (loop for dx from -1 to 1
            do (loop for dy from -1 to 1
                     do (loop for dz from -1 to 1
                              do (dolist (i (gethash (list (+ cx dx) (+ cy dy) (+ cz dz)) grid))
                                   (destructuring-bind (centre normal-q area) (aref surfels i)
                                     (let* ((d (v3- centre point)) (d2 (v3-len2 d)))
                                       (when (< (* 1f-4 r2) d2 r2)
                                         (let* ((dist (sqrt d2)) (dir (v3* d (/ 1f0 dist))) (cos-p (v3-dot normal dir)) (cos-q (- (v3-dot normal-q dir))))
                                           (when (and (plusp cos-p) (plusp cos-q))
                                             (incf total (* (/ (* area cos-p cos-q) (+ (* +pi+ d2) area)) (expt (- 1f0 (/ dist radius)) 2))))))))))))
      total)))

(defun mesh-occlude (mesh &key (radius 0.5f0) (darken 0.7f0) (strength 3f0))
  "MESH with its vertex colours darkened where the rest of the shape stands over them: the cheap, baked kind of ambient occlusion every
modelling tool offers. RADIUS is how far (in model units) a neighbour can shade a vertex, DARKEN the most it can dim it (0 to 1), STRENGTH how
quickly it gets there. Unlike MESH-CAVITY, which looks at a vertex's neighbours on the same skin, this sees across gaps: the ground at the foot
of a wall, the hollow under an ear, the inside of a cup. Do it after the pieces are joined with MESH-UNION, so they can shade one another."
  (let* ((surfels (surfels-of mesh radius)) (grid (surfel-grid surfels radius)) (dst (copy-seq (mesh-data-vertices mesh))))
    (dotimes (i (mesh-vertex-count mesh))
      (let* ((o (* i +vertex-floats+))
             (shade (min 1f0 (* strength (occlusion-at surfels grid (vertex-position mesh i) (vertex-normal mesh i) radius))))
             (factor (- 1f0 (* darken shade))))
        (dotimes (c 3) (setf (aref dst (+ o 8 c)) (* (aref dst (+ o 8 c)) factor)))))
    (make-mesh-data :key (mesh-data-key mesh) :vertices dst :indices (mesh-data-indices mesh))))

;;; --- UV projections ------------------------------------------------------------------------------------------------------------

(defun with-uvs (mesh fn)
  "A copy of MESH whose uv at each vertex is (FN x y z nx ny nz) -> (values u v)."
  (let* ((src (mesh-data-vertices mesh)) (dst (copy-seq src)))
    (loop for o from 0 below (length src) by +vertex-floats+
          do (multiple-value-bind (u v) (funcall fn (aref src o) (aref src (+ o 1)) (aref src (+ o 2)) (aref src (+ o 3)) (aref src (+ o 4)) (aref src (+ o 5)))
               (setf (aref dst (+ o 6)) (float u 1f0) (aref dst (+ o 7)) (float v 1f0))))
    (make-mesh-data :key (mesh-data-key mesh) :vertices dst :indices (mesh-data-indices mesh))))

(defun mesh-uv-box (mesh &key (scale 1f0))
  "Texture coordinates by box projection: each vertex is flattened along whichever axis its normal points most along, so every face of a blocky or
lumpy shape gets an undistorted patch. SCALE is how many texture repeats per model unit."
  (with-uvs mesh (lambda (x y z nx ny nz)
                   (let ((ax (abs nx)) (ay (abs ny)) (az (abs nz)))
                     (cond ((and (>= ax ay) (>= ax az)) (values (* scale z) (* scale y)))
                           ((>= ay az) (values (* scale x) (* scale z)))
                           (t (values (* scale x) (* scale y))))))))

(defun mesh-uv-planar (mesh axis &key (scale 1f0))
  "Texture coordinates projected straight along AXIS (:x :y or :z): a decal, a leaf's face, a floor."
  (with-uvs mesh (lambda (x y z nx ny nz) (declare (ignore nx ny nz))
                   (ecase axis (:y (values (* scale x) (* scale z))) (:z (values (* scale x) (* scale y))) (:x (values (* scale z) (* scale y)))))))

(defun mesh-uv-cylinder (mesh &key (turns 1f0))
  "Texture coordinates wrapped round the Y axis: u runs round TURNS times, v runs from the bottom (0) to the top (1). For trunks, pots, horns.
(The seam where u wraps shows as one stretched column of triangles unless the mesh already has a seam there.)"
  (multiple-value-bind (lo hi) (mesh-bounds mesh)
    (let ((y0 (v3-y lo)) (span (max 1f-6 (- (v3-y hi) (v3-y lo)))))
      (with-uvs mesh (lambda (x y z nx ny nz) (declare (ignore nx ny nz))
                       (values (* turns (+ 0.5f0 (/ (atan z x) +tau+))) (/ (- y y0) span)))))))

(defun mesh-uv-sphere (mesh)
  "Texture coordinates by longitude and latitude about the middle of the mesh's bounding box: planets, eyes, fruit, round heads."
  (multiple-value-bind (lo hi) (mesh-bounds mesh)
    (let ((cx (* 0.5f0 (+ (v3-x lo) (v3-x hi)))) (cy (* 0.5f0 (+ (v3-y lo) (v3-y hi)))) (cz (* 0.5f0 (+ (v3-z lo) (v3-z hi))))
          (ry (max 1f-6 (* 0.5f0 (- (v3-y hi) (v3-y lo))))))
      (with-uvs mesh (lambda (x y z nx ny nz) (declare (ignore nx ny nz))
                       (values (+ 0.5f0 (/ (atan (- z cz) (- x cx)) +tau+)) (/ (acos (clampf (/ (- y cy) ry) -1f0 1f0)) +pi+)))))))
