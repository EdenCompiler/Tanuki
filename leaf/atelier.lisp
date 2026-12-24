;;;; atelier.lisp — LAYER 3: the modelling DSL. Make a shape in one expression.
;;;;
;;;; sculpt.lisp is the toolbox; this file is the workshop bench. A mesh is made by a GENERATOR (a primitive, an extruded
;;;; outline, a lathe, a sweep, a loft, a signed-distance sculpt) and then handed from MODIFIER to MODIFIER, each a pure function
;;;; mesh -> mesh. FORGE writes that pipeline the way a recipe reads:
;;;;
;;;;   (forge :bell
;;;;     (lathe (profile-curve '((0 0) (0.9 0) (1.0 0.25) (0.8 1.0) (0.45 1.3) (0 1.4))) :segments 40)   ; the generator
;;;;     (noise 0.03 3.0)                                      ; every later line is a modifier: (noise ...) = (mesh-noise <mesh> ...)
;;;;     (paint (paint-gradient :y 0 1.4 (rgb 0.55 0.35 0.1) (rgb 0.95 0.8 0.35)))
;;;;     (add (torus 0.6 0.06) (move 0 1.45 0)))              ; ADD builds a second shape the same way and joins it on
;;;;
;;;; GENERATORS  geo-box (rounded)  geo-sphere  geo-ellipsoid  geo-cylinder  geo-cone  geo-capsule  geo-torus  geo-torus-knot
;;;;             geo-plane  geo-disc  geo-icosphere  geo-octahedron  geo-tetrahedron  geo-icosahedron  geo-dodecahedron
;;;;             geo-lathe  geo-extrude (bevelled)  geo-sweep  geo-loft  geo-surface (any formula)  geo-solid (a signed-distance sculpt; sdf.lisp)
;;;; MODIFIERS   mesh-move mesh-turn mesh-scale mesh-union mesh-copies mesh-symmetrize mesh-ground mesh-recentre
;;;;             mesh-inflate mesh-noise mesh-relax mesh-uv-box/-planar/-cylinder/-sphere
;;;;             mesh-paint mesh-cavity     (painting.lisp)
;;;; All of them are PURE: the mesh you pass in is never changed.

(in-package :leaf)

(export-api forge profile-curve loft-section path-through path-arc
            geo-box geo-sphere geo-ellipsoid geo-cylinder geo-cone geo-capsule geo-torus geo-torus-knot geo-plane geo-disc
            geo-icosphere geo-octahedron geo-tetrahedron geo-icosahedron geo-dodecahedron geo-polyhedron
            geo-lathe geo-extrude geo-sweep geo-loft geo-surface geo-from
            mesh-move mesh-turn mesh-scale mesh-union mesh-copies mesh-symmetrize mesh-ground mesh-recentre
            mesh-inflate mesh-noise mesh-relax)

;;; --- The recipe macro ------------------------------------------------------------------------------------------------

(eval-when (:compile-toplevel :load-toplevel :execute)
  (defun forge-symbol (prefix name) (intern (format nil "~A-~A" prefix (symbol-name name)) :leaf))

  (defun forge-chain (generator steps)
    "The nested expression for a generator form followed by modifier forms."
    (let ((mesh (if (eq (first generator) 'from)
                    (second generator)
                    (cons (forge-symbol "GEO" (first generator)) (rest generator)))))
      (dolist (step steps mesh)
        (setf mesh (if (string= (symbol-name (first step)) "ADD")
                       `(mesh-union ,mesh ,(forge-chain (first (rest step)) (rest (rest step))))
                       `(,(forge-symbol "MESH" (first step)) ,mesh ,@(rest step))))))))

(defmacro forge (key generator &rest steps)
  "Build a mesh called KEY from a recipe. GENERATOR is (name args...) and means (geo-name args...); each STEP is
(name args...) and means (mesh-name <the mesh so far> args...). (add GENERATOR STEP...) builds another shape and joins it on;
(from EXPRESSION) starts from a mesh you already have. The result is one MESH-DATA, a pure value."
  `(mesh-rekey ,(forge-chain generator steps) ,key))

;;; --- Small helpers -------------------------------------------------------------------------------------------------------

(defun deg (x) (* x (/ +pi+ 180f0)))
(defun lerp-list (a b s) (mapcar (lambda (x y) (lerpf x y s)) a b))

(defun profile-curve (points &key (samples 6))
  "A smooth lathe profile through POINTS, a list of (r y) from the bottom to the top (Catmull-Rom, SAMPLES points per span).
An entry with :sharp (r y :sharp) stays a crisp corner: the curve is cut there. Feed the result to GEO-LATHE."
  (let ((runs '()) (run '()))
    (dolist (p points)
      (push p run)
      (when (eq (third p) :sharp) (push (nreverse run) runs) (setf run (list p))))
    (when (rest run) (push (nreverse run) runs))
    (when (and (null runs)) (setf runs (list (reverse run))))
    (let ((out '()))
      (dolist (r (nreverse runs))
        (let* ((vec (coerce (mapcar (lambda (p) (v3 (first p) (second p) 0)) r) 'vector)))
          (if (< (length vec) 3)
              (dolist (p r) (push (list (first p) (second p) (and (eq (third p) :sharp) :sharp)) out))
              (dotimes (i (* samples (1- (length vec))))
                (let ((q (spline-point vec (/ (float i 1f0) (* samples (1- (length vec)))))))
                  (push (list (max 0f0 (v3-x q)) (v3-y q)) out)))))
        (let ((last-p (car (last r)))) (push (list (first last-p) (second last-p) (and (eq (third last-p) :sharp) :sharp)) out)))
      (let ((result (remove-duplicates (nreverse out) :test (lambda (a b) (and (< (abs (- (first a) (first b))) 1f-5) (< (abs (- (second a) (second b))) 1f-5)))
                                                       :from-end t)))
        (mapcar (lambda (p) (if (third p) p (list (first p) (second p)))) result)))))

(defun triangle-list (mesh) (loop for i below (mesh-triangle-count mesh) collect (list (triangle-corner mesh i 0) (triangle-corner mesh i 1) (triangle-corner mesh i 2))))

(defun scaled (mesh sx sy sz) (mesh-transform mesh (mat4-scaling (v3 sx sy sz))))

;;; --- Primitives ----------------------------------------------------------------------------------------------------------------

(defun axis-stops (half radius steps interior)
  "Positions from -HALF to +HALF with extra stops in the rounded zones RADIUS wide at each end (so a rounded edge has points to curve through)."
  (let ((r (min radius half)))
    (if (< r 1f-5)
        (loop for i to interior collect (lerpf (- half) half (/ (float i 1f0) interior)))
        (append (loop for i below steps collect (+ (- half) (* r (- 1f0 (cos (* (/ +pi+ 2) (/ (float i 1f0) steps)))))))
                (loop for i to interior collect (lerpf (- r half) (- half r) (/ (float i 1f0) interior)))
                (loop for i from 1 to steps collect (+ (- half r) (* r (sin (* (/ +pi+ 2) (/ (float i 1f0) steps))))))))))

(defun geo-box (width height depth &key (segments 1) (radius 0f0) (round-steps 4))
  "A box centred on the origin. RADIUS rounds every edge and corner (ROUND-STEPS points around each); SEGMENTS cuts each face
into a grid so the box can be bent or displaced. Faces are flat shaded where they are flat, smooth where they round."
  (let* ((half (list (* 0.5f0 width) (* 0.5f0 height) (* 0.5f0 depth))) (r (min radius (reduce #'min half)))
         (inner (mapcar (lambda (h) (- h r)) half))
         (stops (mapcar (lambda (h) (axis-stops h r round-steps segments)) half))
         ;; (axis of the normal, sign, axis of u, axis of v): u x v = the outward normal
         (faces '((0 1 1 2) (0 -1 2 1) (1 1 2 0) (1 -1 0 2) (2 1 0 1) (2 -1 1 0))))
    (collect-mesh :box
      (lambda (add-vertex add-triangle)
        (dolist (face faces)
          (destructuring-bind (na sign ua va) face
            (let* ((us (nth ua stops)) (vs (nth va stops)) (nu (length us)) (nv (length vs)) (first-index nil))
              (loop for vv in vs for j from 0
                    do (loop for uu in us for i from 0
                             do (let ((p (make-list 3)))
                                  (setf (nth na p) (* sign (nth na half)) (nth ua p) uu (nth va p) vv)
                                  (let* ((q (loop for c in p for h in inner collect (clampf c (- h) h)))
                                         (d (mapcar #'- p q)) (len (sqrt (reduce #'+ (mapcar #'* d d)))))
                                    (multiple-value-bind (pos n)
                                        (if (and (> r 1f-6) (> len 1f-6))
                                            (values (loop for qc in q for dc in d collect (+ qc (* r (/ dc len)))) (mapcar (lambda (dc) (/ dc len)) d))
                                            (values p (let ((n (list 0f0 0f0 0f0))) (setf (nth na n) (float sign 1f0)) n)))
                                      (let ((index (funcall add-vertex (first pos) (second pos) (third pos) (first n) (second n) (third n)
                                                            (/ (float i 1f0) (1- nu)) (/ (float j 1f0) (1- nv)))))
                                        (unless first-index (setf first-index index))))))))
              (dotimes (j (1- nv))
                (dotimes (i (1- nu))
                  (let ((a (+ first-index i (* j nu))) (b (+ first-index i 1 (* j nu)))
                        (c (+ first-index i (* (1+ j) nu))) (d (+ first-index i 1 (* (1+ j) nu))))
                    (funcall add-triangle a b d) (funcall add-triangle a d c)))))))))))

(defun geo-sphere (radius &key (segments 24) (rings 16)) (scaled (make-sphere-mesh :sphere segments rings) radius radius radius))
(defun geo-ellipsoid (rx ry rz &key (segments 24) (rings 16)) (scaled (make-sphere-mesh :ellipsoid segments rings) rx ry rz))

(defun geo-cylinder (top bottom height &key (segments 24) (rings 1) (centred nil))
  "A cylinder (or a truncated cone) with radius TOP at the top and BOTTOM at the bottom, capped, standing on y = 0
(or centred on the origin). RINGS cuts the side into more bands."
  (let* ((profile (append (list (list 0 0))
                          (when (plusp bottom) (list (list bottom 0 :sharp)))            ; a cone has no rim where it comes to a point
                          (loop for i from 1 below rings collect (list (lerpf bottom top (/ (float i 1f0) rings)) (* height (/ (float i 1f0) rings))))
                          (when (plusp top) (list (list top height :sharp)))
                          (list (list 0 height))))
         (mesh (lathe-mesh :cylinder profile :segments segments)))
    (if centred (mesh-move mesh 0 (* -0.5f0 height) 0) mesh)))

(defun geo-cone (radius height &key (segments 24)) (geo-cylinder 0f0 radius height :segments segments))

(defun geo-capsule (radius length &key (segments 20) (arc-steps 6))
  "A pill: a cylinder of LENGTH between two hemispheres of RADIUS, standing on y = 0 (so its height is LENGTH + 2 RADIUS)."
  (lathe-mesh :capsule
              (append (loop for i from 0 to arc-steps collect (let ((a (* (/ +pi+ 2) (- (/ (float i 1f0) arc-steps) 1f0))))
                                                                (list (* radius (cos a)) (+ radius (* radius (sin a))))))
                      (loop for i from 0 to arc-steps collect (let ((a (* (/ +pi+ 2) (/ (float i 1f0) arc-steps))))
                                                                (list (* radius (cos a)) (+ radius length (* radius (sin a)))))))
              :segments segments))

(defun geo-torus (major minor &key (segments 32) (sides 14) (arc +tau+))
  "A ring of tube radius MINOR around a circle of radius MAJOR in the XZ plane (ARC < tau makes a horseshoe)."
  (parametric-mesh :torus
                   (lambda (u v) (let ((a (* arc u)) (b (* +tau+ v)))
                                   (values (* (+ major (* minor (cos b))) (cos a)) (* minor (sin b)) (* (+ major (* minor (cos b))) (sin a)))))
                   segments sides :flip t))

(defun geo-torus-knot (p q &key (radius 1f0) (tube 0.18f0) (segments 128) (sides 10))
  "The (P,Q) torus knot, a tube of radius TUBE winding P times round the axis and Q times through the hole; RADIUS sizes it."
  (tube-mesh :knot (lambda (u)
                     (let* ((a (* +tau+ p u)) (b (* +tau+ q u)) (r (* radius (+ 0.6f0 (* 0.25f0 (cos b))))))
                       (values (* r (cos a)) (* radius 0.25f0 (sin b)) (* r (sin a)))))
             (constantly tube) :segments sides :steps segments :caps nil))

(defun geo-plane (width depth &key (wsegments 1) (dsegments 1))
  "A flat sheet in the XZ plane facing +Y, centred on the origin."
  (parametric-mesh :plane (lambda (u v) (values (* width (- u 0.5f0)) 0f0 (* depth (- v 0.5f0)))) wsegments dsegments))

(defun geo-disc (radius &key (segments 32)) (scaled (make-disc-mesh :disc segments) radius 1f0 radius))

;;; --- Polyhedra (the three.js set) -----------------------------------------------------------------------------------------

(defun subdivide-faces (vertices faces detail)
  "Cut every triangle into four DETAIL times, pushing the new corners out onto the unit sphere. VERTICES is a vector of (x y z) on
the unit sphere, FACES a list of (a b c). Returns (values vertices faces)."
  (let ((vertices (copy-seq vertices)) (faces faces))
    (dotimes (step detail)
      (let ((cache (make-hash-table :test 'equal)) (extra '()) (next '()) (base (length vertices)))
        (flet ((mid (i j)
                 (let ((edge (cons (min i j) (max i j))))
                   (or (gethash edge cache)
                       (setf (gethash edge cache)
                             (let* ((a (aref vertices i)) (b (aref vertices j))
                                    (m (list (/ (+ (first a) (first b)) 2) (/ (+ (second a) (second b)) 2) (/ (+ (third a) (third b)) 2)))
                                    (len (sqrt (reduce #'+ (mapcar #'* m m)))))
                               (push (mapcar (lambda (c) (/ c len)) m) extra)
                               (+ base (1- (length extra)))))))))
          (dolist (f faces)
            (destructuring-bind (a b c) f
              (let ((ab (mid a b)) (bc (mid b c)) (ca (mid c a)))
                (push (list a ab ca) next) (push (list ab b bc) next) (push (list ca bc c) next) (push (list ab bc ca) next)))))
        (setf vertices (concatenate 'vector vertices (nreverse extra)) faces (nreverse next))))
    (values vertices faces)))

(defun geo-polyhedron (vertices faces &key (radius 1f0) (detail 0) flat)
  "A polyhedron from VERTICES (a list of (x y z), projected onto a sphere of RADIUS) and triangular FACES (index triples, counter-clockwise
from outside). DETAIL subdivides every face DETAIL times (more of them make it rounder); FLAT shades each face on its own."
  (multiple-value-bind (vs fs)
      (subdivide-faces (map 'vector (lambda (v) (let ((len (sqrt (reduce #'+ (mapcar #'* v v))))) (mapcar (lambda (c) (/ c len)) v))) vertices) faces detail)
    (let ((smooth (collect-mesh :polyhedron
                    (lambda (add-vertex add-triangle)
                      (loop for v across vs
                            do (destructuring-bind (x y z) v
                                 (funcall add-vertex (* radius x) (* radius y) (* radius z) x y z
                                          (+ 0.5f0 (/ (atan z x) +tau+)) (/ (acos (clampf y -1f0 1f0)) +pi+))))
                      (dolist (f fs) (apply add-triangle f))))))
      (if flat (mesh-flat-normals smooth) smooth))))

(defparameter +phi+ (/ (+ 1f0 (sqrt 5f0)) 2f0))

(defun geo-tetrahedron (radius &key (detail 0) flat)
  (geo-polyhedron '((1 1 1) (-1 -1 1) (-1 1 -1) (1 -1 -1)) '((0 2 1) (0 1 3) (0 3 2) (1 2 3)) :radius radius :detail detail :flat flat))

(defun geo-octahedron (radius &key (detail 0) flat)
  (geo-polyhedron '((1 0 0) (-1 0 0) (0 1 0) (0 -1 0) (0 0 1) (0 0 -1))
                  '((0 2 4) (4 2 1) (1 2 5) (5 2 0) (4 3 0) (1 3 4) (5 3 1) (0 3 5)) :radius radius :detail detail :flat flat))

(defparameter +icosahedron-vertices+
  (let ((p +phi+)) (list (list -1 p 0) (list 1 p 0) (list -1 (- p) 0) (list 1 (- p) 0) (list 0 -1 p) (list 0 1 p)
                         (list 0 -1 (- p)) (list 0 1 (- p)) (list p 0 -1) (list p 0 1) (list (- p) 0 -1) (list (- p) 0 1))))
(defparameter +icosahedron-faces+
  '((0 11 5) (0 5 1) (0 1 7) (0 7 10) (0 10 11) (1 5 9) (5 11 4) (11 10 2) (10 7 6) (7 1 8)
    (3 9 4) (3 4 2) (3 2 6) (3 6 8) (3 8 9) (4 9 5) (2 4 11) (6 2 10) (8 6 7) (9 8 1)))

(defun geo-icosahedron (radius &key (detail 0) flat)
  (geo-polyhedron +icosahedron-vertices+ +icosahedron-faces+ :radius radius :detail detail :flat flat))

(defun geo-icosphere (radius &key (detail 2))
  "A sphere made of nearly equal triangles (the three.js IcosahedronGeometry with detail): better than a UV sphere for sculpting, rocks and planets."
  (geo-polyhedron +icosahedron-vertices+ +icosahedron-faces+ :radius radius :detail detail))

(defun geo-dodecahedron (radius &key flat)
  "Twelve pentagons: the dual of the icosahedron (one corner at the middle of each of its faces)."
  (let* ((vs (map 'vector (lambda (v) (let ((len (sqrt (reduce #'+ (mapcar #'* v v))))) (mapcar (lambda (c) (/ c len)) v))) +icosahedron-vertices+))
         (centres (mapcar (lambda (f) (let ((m (apply #'mapcar #'+ (mapcar (lambda (i) (aref vs i)) f)))) (let ((len (sqrt (reduce #'+ (mapcar #'* m m))))) (mapcar (lambda (c) (/ c len)) m))))
                          +icosahedron-faces+))
         (faces '()))
    (dotimes (v 12)
      (let* ((around (loop for f in +icosahedron-faces+ for k from 0 when (member v f) collect k))
             (axis (aref vs v))
             (e1 (let ((c (nth (first around) centres))) (let* ((d (reduce #'+ (mapcar #'* c axis))) (w (mapcar (lambda (ci ai) (- ci (* d ai))) c axis)) (len (sqrt (reduce #'+ (mapcar #'* w w))))) (mapcar (lambda (c) (/ c len)) w))))
             (e2 (list (- (* (second axis) (third e1)) (* (third axis) (second e1))) (- (* (third axis) (first e1)) (* (first axis) (third e1))) (- (* (first axis) (second e1)) (* (second axis) (first e1)))))
             (ordered (sort (copy-list around) #'< :key (lambda (k) (let ((c (nth k centres))) (atan (reduce #'+ (mapcar #'* c e2)) (reduce #'+ (mapcar #'* c e1))))))))
        (loop for (a b) on (rest ordered) while b do (push (list (first ordered) a b) faces))))
    (let ((mesh (geo-polyhedron centres (nreverse faces) :radius radius :flat flat)))
      mesh)))

;;; --- Spinning, extruding, sweeping, lofting -------------------------------------------------------------------------------

(defun geo-lathe (profile &key (segments 28)) (lathe-mesh :lathe profile :segments segments))

(defun geo-surface (fn nu nv &key flip)
  "Any surface formula FN (u v) -> (values x y z), u and v in [0,1], as an NU x NV grid (see PARAMETRIC-MESH)."
  (parametric-mesh :surface fn nu nv :flip flip))

(defun geo-from (mesh) mesh)

(defun outline-normals (shape crease)
  "The wall records of SHAPE: a list of (point-index normal break-p). A smooth point gives one record; a corner sharper than CREASE
radians gives two (the normal of the edge before it, then of the edge after, the second with BREAK-P true), so that an extruded wall
keeps a crisp edge there and no polygon is stretched across the corner."
  (let* ((n (length shape)) (vec (coerce shape 'vector)) (records '()))
    (dotimes (i n)
      (let* ((prev (aref vec (mod (1- i) n))) (here (aref vec i)) (next (aref vec (mod (1+ i) n)))
             (n1 (edge-normal prev here)) (n2 (edge-normal here next))
             (turn (acos (clampf (+ (* (first n1) (first n2)) (* (second n1) (second n2))) -1f0 1f0))))
        (if (> turn crease)
            (progn (push (list i n1 nil) records) (push (list i n2 t) records))
            (let* ((mx (+ (first n1) (first n2))) (my (+ (second n1) (second n2))) (ml (max 1f-6 (sqrt (+ (* mx mx) (* my my))))))
              (push (list i (list (/ mx ml) (/ my ml)) nil) records)))))
    (nreverse records)))

(defun extrude-layers (depth bevel bevel-steps steps z0)
  "The rows an extrusion is built from, back to front: (z inset normal-z normal-out). A bevel is a quarter circle at each end."
  (let ((b bevel))
    (if (<= b 0f0)
        (loop for k from 0 to steps collect (list (+ z0 (* depth (/ (float k 1f0) steps))) 0f0 0f0 1f0))
        (append (loop for k from 0 to bevel-steps
                      collect (let ((phi (* (/ +pi+ 2) (/ (float k 1f0) bevel-steps))))
                                (list (+ z0 (* b (- 1f0 (cos phi)))) (* b (- 1f0 (sin phi))) (- (cos phi)) (sin phi))))
                (loop for k from 1 below steps
                      collect (list (+ z0 b (* (- depth (* 2 b)) (/ (float k 1f0) steps))) 0f0 0f0 1f0))
                (loop for k from bevel-steps downto 0
                      collect (let ((phi (* (/ +pi+ 2) (/ (float k 1f0) bevel-steps))))
                                (list (+ z0 (- depth (* b (- 1f0 (cos phi))))) (* b (- 1f0 (sin phi))) (cos phi) (sin phi))))))))

(defun geo-extrude (shape depth &key (bevel 0f0) (bevel-steps 3) (steps 1) (crease (deg 35)) (centred t))
  "Push SHAPE (see shape2d.lisp) straight through DEPTH units of Z (centred on z = 0 unless CENTRED is NIL), with flat caps at both
ends. BEVEL rounds the rim of each cap with a quarter circle of that radius over BEVEL-STEPS rows; STEPS cuts the straight part
into bands; corners sharper than CREASE radians keep a crisp edge on the walls."
  (let* ((shape (shape-ccw shape)) (b (min bevel (* 0.45f0 depth))) (z0 (if centred (* -0.5f0 depth) 0f0))
         (layers (extrude-layers depth b bevel-steps steps z0))
         (records (outline-normals shape crease)) (count (length records))
         (inset-shapes (loop for layer in layers collect (let ((inset (second layer))) (coerce (if (> inset 1f-6) (shape-offset shape (- inset)) shape) 'vector))))
         (arcs (let ((total 0f0) (vec (coerce shape 'vector)))
                 (loop for (i) in records for k from 0
                       collect (progn (when (and (> k 0) (/= i (first (nth (1- k) records))))
                                        (let ((a (aref vec (first (nth (1- k) records)))) (c (aref vec i)))
                                          (incf total (sqrt (+ (expt (- (first c) (first a)) 2) (expt (- (second c) (second a)) 2))))))
                                      total)))))
    (collect-mesh :extrude
      (lambda (add-vertex add-triangle)
        (let ((firsts (loop for layer in layers for ring in inset-shapes
                            collect (destructuring-bind (z inset nz nout) layer
                                      (declare (ignore inset))
                                      (let ((first-id nil))
                                        (loop for (i normal) in records for arc in arcs
                                              do (let* ((p (aref ring i))
                                                        (id (funcall add-vertex (first p) (second p) z (* nout (first normal)) (* nout (second normal)) nz
                                                                     arc (/ (- z z0) (max 1f-6 depth)))))
                                                   (unless first-id (setf first-id id))))
                                        first-id)))))
          (loop for (lo hi) on firsts while hi
                do (dotimes (k count)
                     (let ((next (mod (1+ k) count)))
                       (unless (third (nth next records))
                         (funcall add-triangle (+ lo k) (+ lo next) (+ hi next))
                         (funcall add-triangle (+ lo k) (+ hi next) (+ hi k)))))))
        (flet ((cap (z nz)
                 (let* ((outline (if (> b 1f-6) (shape-offset shape (- b)) shape))
                        (ids (loop for (x y) in outline collect (funcall add-vertex x y z 0f0 0f0 nz x y))))
                   (dolist (tri (shape-triangulate outline))
                     (destructuring-bind (i j k) tri
                       (if (plusp nz)
                           (funcall add-triangle (nth i ids) (nth j ids) (nth k ids))
                           (funcall add-triangle (nth i ids) (nth k ids) (nth j ids))))))))
          (cap z0 -1f0)
          (cap (+ z0 depth) 1f0))))))

;;; --- Paths: the curves that GEO-SWEEP follows --------------------------------------------------------------------------------

(defun path-through (points)
  "A path (u -> (values x y z), u from 0 to 1) that bends smoothly through POINTS, a list of V3s: the spine of a tail, a vine, a rope."
  (let ((vec (coerce points 'vector)))
    (lambda (u) (let ((p (spline-point vec u))) (values (v3-x p) (v3-y p) (v3-z p))))))

(defun path-arc (radius from to &key (plane :xy))
  "A path along a circle of RADIUS about the origin from angle FROM to TO (radians), in the XY, XZ or YZ plane."
  (lambda (u)
    (let* ((a (lerpf (float from 1f0) (float to 1f0) u)) (c (* (float radius 1f0) (cos a))) (s (* (float radius 1f0) (sin a))))
      (ecase plane (:xy (values c s 0f0)) (:xz (values c 0f0 s)) (:yz (values 0f0 c s))))))

;;; --- Sweeping and lofting --------------------------------------------------------------------------------------------------

(defun geo-sweep (shape path &key (steps 24) (scale (constantly 1f0)) (twist (constantly 0f0)) (caps t) (crease (deg 35)))
  "Drag SHAPE (a 2D outline, see shape2d.lisp) along PATH, a function u -> (values x y z) for u in [0,1]. The outline stays square to
the curve and is carried round bends without twisting (parallel transport). SCALE (u -> number) swells or narrows it along the way
and TWIST (u -> radians) turns it: a tapering tail, a screw, a ribbon, a rope, a horn with a star section.
CAPS closes the ends with flat faces. Corners sharper than CREASE radians keep a crisp edge along the sweep."
  (let* ((shape (shape-ccw shape))
         (samples (loop for i from 0 to steps collect (multiple-value-list (path-sample path scale (/ (float i 1f0) steps)))))
         (frames (tube-frames (mapcar #'second samples)))
         (records (outline-normals shape crease)) (count (length records))
         (vec (coerce shape 'vector))
         (arcs (let ((total 0f0))
                 (loop for (i) in records for k from 0
                       collect (progn (when (and (> k 0) (/= i (first (nth (1- k) records))))
                                        (let ((a (aref vec (first (nth (1- k) records)))) (c (aref vec i)))
                                          (incf total (sqrt (+ (expt (- (first c) (first a)) 2) (expt (- (second c) (second a)) 2))))))
                                      total)))))
    (flet ((place (frame tangent position scale-value angle x y)
             (let* ((binormal (v3-cross tangent frame)) (c (cos angle)) (s (sin angle))
                    (a (- (* c x) (* s y))) (b (+ (* s x) (* c y))))
               (v3+ position (v3* (v3+ (v3* frame a) (v3* binormal b)) scale-value)))))
      (collect-mesh :sweep
        (lambda (add-vertex add-triangle)
          (let ((firsts '()))
            (loop for (position tangent scale-value slope) in samples for frame in frames for i from 0
                  do (let* ((u (/ (float i 1f0) steps)) (angle (funcall twist u)) (first-id nil))
                       (loop for (idx normal) in records for arc in arcs
                             do (let* ((point (aref vec idx)) (p (place frame tangent position scale-value angle (first point) (second point)))
                                       (c (cos angle)) (s (sin angle)) (binormal (v3-cross tangent frame))
                                       (dir (v3+ (v3* frame (- (* c (first normal)) (* s (second normal))))
                                                 (v3* binormal (+ (* s (first normal)) (* c (second normal))))))
                                       (reach (sqrt (+ (expt (first point) 2) (expt (second point) 2))))
                                       (n (v3-norm (v3- dir (v3* tangent (* slope reach)))))
                                       (id (funcall add-vertex (v3-x p) (v3-y p) (v3-z p) (v3-x n) (v3-y n) (v3-z n) arc u)))
                                  (unless first-id (setf first-id id))))
                       (push first-id firsts)))
            (loop for (lo hi) on (nreverse firsts) while hi
                  do (dotimes (k count)
                       (let ((next (mod (1+ k) count)))
                         (unless (third (nth next records))
                           (funcall add-triangle (+ lo k) (+ lo next) (+ hi next))
                           (funcall add-triangle (+ lo k) (+ hi next) (+ hi k)))))))
          (when caps
            (loop for end in '(:start :end)
                  do (destructuring-bind (position tangent scale-value slope) (if (eq end :start) (first samples) (car (last samples)))
                       (declare (ignore slope))
                       (let* ((frame (if (eq end :start) (first frames) (car (last frames))))
                              (angle (funcall twist (if (eq end :start) 0f0 1f0))) (out (if (eq end :start) (v3-neg tangent) tangent))
                              (ids (loop for (x y) in shape
                                         collect (let ((p (place frame tangent position scale-value angle x y)))
                                                   (funcall add-vertex (v3-x p) (v3-y p) (v3-z p) (v3-x out) (v3-y out) (v3-z out) x y)))))
                         (dolist (tri (shape-triangulate shape))
                           (destructuring-bind (i j k) tri
                             (if (eq end :end)
                                 (funcall add-triangle (nth i ids) (nth j ids) (nth k ids))
                                 (funcall add-triangle (nth i ids) (nth k ids) (nth j ids))))))))))))))

(defun loft-section (shape matrix)
  "SHAPE (a 2D outline) placed in space by MATRIX: one ring of V3 points for GEO-LOFT. The outline lies in the matrix's XY plane."
  (mapcar (lambda (p) (mat4-transform-point matrix (v3 (first p) (second p) 0f0))) (shape-ccw shape)))

(defun geo-loft (rings &key (caps t))
  "Skin a surface through RINGS, a list of closed rings of V3 points, all with the same number of points and all running the same way
round (counter-clockwise seen from the direction the loft travels). Build the rings with LOFT-SECTION, or by hand. Where a sweep keeps
one outline and moves it, a loft lets every ring be a different shape: a body that goes from a round neck to a broad back, a fish, a hull."
  (let* ((n-rings (length rings)) (n (length (first rings)))
         (grid (coerce (mapcar (lambda (r) (coerce r 'vector)) rings) 'vector)))
    (flet ((p (i j) (aref (aref grid (max 0 (min (1- n-rings) i))) (mod j n))))
      (collect-mesh :loft
        (lambda (add-vertex add-triangle)
          (dotimes (i n-rings)
            (dotimes (j n)
              (let* ((here (p i j)) (around (v3- (p i (1+ j)) (p i (1- j)))) (along (v3- (p (1+ i) j) (p (1- i) j)))
                     (nrm (v3-cross around along)) (nrm (if (< (v3-len2 nrm) 1f-14) (v3 0 1 0) (v3-norm nrm))))
                (funcall add-vertex (v3-x here) (v3-y here) (v3-z here) (v3-x nrm) (v3-y nrm) (v3-z nrm)
                         (/ (float j 1f0) n) (/ (float i 1f0) (max 1 (1- n-rings)))))))
          (dotimes (i (1- n-rings))
            (dotimes (j n)
              (let ((a (+ (* i n) j)) (b (+ (* i n) (mod (1+ j) n))) (c (+ (* (1+ i) n) j)) (d (+ (* (1+ i) n) (mod (1+ j) n))))
                (funcall add-triangle a b d) (funcall add-triangle a d c))))
          (when caps
            (dolist (end '(:start :end))
              (let* ((ring (aref grid (if (eq end :start) 0 (1- n-rings))))
                     (centre (v3* (reduce #'v3+ (coerce ring 'list)) (/ 1f0 n)))
                     (a (aref ring 0)) (b (aref ring (floor n 3))) (c (aref ring (floor (* 2 n) 3)))
                     (face (v3-norm (v3-cross (v3- b a) (v3- c a)))) (out (if (eq end :start) (v3-neg face) face))
                     (hub (funcall add-vertex (v3-x centre) (v3-y centre) (v3-z centre) (v3-x out) (v3-y out) (v3-z out) 0.5 0.5))
                     (ids (loop for q across ring collect (funcall add-vertex (v3-x q) (v3-y q) (v3-z q) (v3-x out) (v3-y out) (v3-z out) 0.5 0.5))))
                (dotimes (j n)
                  (let ((i0 (nth j ids)) (i1 (nth (mod (1+ j) n) ids)))
                    (if (eq end :end) (funcall add-triangle hub i0 i1) (funcall add-triangle hub i1 i0))))))))))))

;;; --- Placing, joining and repeating -------------------------------------------------------------------------------------------

(defun mesh-move (mesh x y z) (mesh-transform mesh (mat4-translation (v3 x y z))))
(defun mesh-turn (mesh rx ry rz)
  "MESH turned by RX about X, then RY about Y, then RZ about Z (radians)."
  (mesh-transform mesh (mat4-mul-chain (mat4-rotation-z rz) (mat4-rotation-y ry) (mat4-rotation-x rx))))
(defun mesh-scale (mesh sx &optional (sy sx) (sz sx)) (mesh-transform mesh (mat4-scaling (v3 sx sy sz))))
(defun mesh-union (mesh &rest others) (merge-meshes (mesh-data-key mesh) (cons mesh others)))

(defun mesh-copies (mesh count placement)
  "COUNT copies of MESH joined into one, copy I placed by the matrix (PLACEMENT i). A ring of petals, a row of teeth, a fan of spikes:
  (mesh-copies petal 8 (lambda (i) (mat4-rotation-y (* i (/ +tau+ 8)))))"
  (merge-meshes (mesh-data-key mesh) (loop for i below count collect (mesh-transform mesh (funcall placement i)))))

(defun mesh-symmetrize (mesh &optional (axis :x))
  "MESH together with its reflection across AXIS: model half a face, get a whole one."
  (mesh-union mesh (mesh-mirror mesh axis)))

(defun mesh-ground (mesh)
  "MESH slid up or down so its lowest point rests on y = 0."
  (mesh-move mesh 0 (- (v3-y (mesh-bounds mesh))) 0))

(defun mesh-recentre (mesh)
  "MESH slid so the middle of its bounding box is the origin."
  (multiple-value-bind (lo hi) (mesh-bounds mesh)
    (mesh-move mesh (* -0.5f0 (+ (v3-x lo) (v3-x hi))) (* -0.5f0 (+ (v3-y lo) (v3-y hi))) (* -0.5f0 (+ (v3-z lo) (v3-z hi))))))

(defun mesh-inflate (mesh distance)
  "MESH with every vertex pushed DISTANCE along its normal (negative shrinks): a shell, a puffy version, an outline mesh."
  (mesh-displace mesh (constantly 1f0) distance))

(defun mesh-noise (mesh amount scale &key (octaves 3) (seed 0))
  "MESH roughened: every vertex pushed along its normal by AMOUNT times fractal noise whose features are about 1/SCALE across.
Subdivide first (and smooth the normals) when the mesh has too few vertices to roughen. Rock, bark, bumpy skin, hammered metal."
  (mesh-displace mesh (lambda (x y z) (fbm3 (* x scale) (* y scale) (* z scale) :octaves octaves :seed seed)) amount))
