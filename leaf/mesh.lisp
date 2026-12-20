;;;; mesh.lisp — LAYER 3: procedural meshes.
;;;;
;;;; Every mesh in the game is generated from a *function*. PARAMETRIC-MESH takes a
;;;; surface  (u v) -> (x y z)  and tessellates it, deriving normals numerically from the
;;;; surface itself (the cross product of its two tangent directions). Spheres, cones,
;;;; cylinders, rings and the whole terrain are the same ten lines with a different lambda.
;;;;
;;;; A mesh is plain immutable-by-convention data (MESH-DATA). The renderer uploads it
;;;; to the GPU the first time it sees its KEY; the engine never touches GL.

(in-package :leaf)
(declaim-fast)

(export-api +vertex-floats+ parametric-mesh merge-meshes make-sphere-mesh make-cylinder-mesh
            make-cone-mesh make-box-mesh make-disc-mesh make-ring-mesh make-quad-mesh
            make-heightfield-mesh mesh-with-uvs)

(defconstant +vertex-floats+ 12 "Vertex layout: position(3) normal(3) uv(2) colour(4). The colour is painted on the surface and multiplies the\ncolour of the instance; it is white (1 1 1 1) unless a mesh was painted (see atelier.lisp).")

(define-record mesh-data (:export t)
  "Vertex and index arrays. KEY identifies the mesh to the renderer's GPU cache."
  (key nil)
  (vertices (make-array 0 :element-type 'single-float) :type (simple-array single-float (*)))
  (indices (make-array 0 :element-type '(unsigned-byte 32)) :type (simple-array (unsigned-byte 32) (*))))

(defun surface-normal (surface u v eps flip)
  "Unit normal of SURFACE at (u,v): cross product of the finite-difference tangents.
Sampling is clamped away from the edges so poles and apexes (where a tangent collapses)
still get a sensible normal."
  (declare (type function surface) (type f32 u v eps))
  (let ((uc (clampf u eps (- 1f0 eps))) (vc (clampf v eps (- 1f0 eps))))
    (flet ((p (uu vv) (multiple-value-bind (x y z) (funcall surface uu vv) (v3 x y z))))
      (let* ((du (v3- (p (+ uc eps) vc) (p (- uc eps) vc)))
             (dv (v3- (p uc (+ vc eps)) (p uc (- vc eps))))
             (n (v3-cross dv du))
             (n (if flip (v3-neg n) n)))
        (if (< (v3-len2 n) 1f-16) (v3 0 1 0) (v3-norm n))))))

(defun parametric-mesh (key surface nu nv &key flip (normal-eps 1f-3))
  "Tessellate SURFACE ((u v) -> (values x y z), u and v in [0,1]) into an NU x NV quad grid.
FLIP reverses the normals and winding for surfaces parameterised inside-out."
  (declare (type fixnum nu nv))
  (let ((vertices (make-array (* (1+ nu) (1+ nv) +vertex-floats+) :element-type 'single-float))
        (indices (make-array (* nu nv 6) :element-type '(unsigned-byte 32)))
        (w (1+ nu)) (k 0))
    (declare (type fixnum w k))
    (dotimes (j (1+ nv))
      (dotimes (i (1+ nu))
        (let ((u (/ (float i 1f0) nu)) (v (/ (float j 1f0) nv)))
          (multiple-value-bind (x y z) (funcall surface u v)
            (let ((n (surface-normal surface u v normal-eps flip)) (o (* (+ i (* j w)) +vertex-floats+)))
              (declare (type fixnum o))
              (setf (aref vertices o) (float x 1f0) (aref vertices (+ o 1)) (float y 1f0) (aref vertices (+ o 2)) (float z 1f0)
                    (aref vertices (+ o 3)) (v3-x n) (aref vertices (+ o 4)) (v3-y n)
                    (aref vertices (+ o 5)) (v3-z n)
                    (aref vertices (+ o 6)) u (aref vertices (+ o 7)) v
                    (aref vertices (+ o 8)) 1f0 (aref vertices (+ o 9)) 1f0 (aref vertices (+ o 10)) 1f0 (aref vertices (+ o 11)) 1f0))))))
    (dotimes (j nv)
      (dotimes (i nu)
        (let ((a (+ i (* j w))) (b (+ i 1 (* j w))) (c (+ i (* (1+ j) w))) (d (+ i 1 (* (1+ j) w))))
          (if flip
              (setf (aref indices k) a (aref indices (+ k 1)) b (aref indices (+ k 2)) c
                    (aref indices (+ k 3)) b (aref indices (+ k 4)) d (aref indices (+ k 5)) c)
              (setf (aref indices k) a (aref indices (+ k 1)) c (aref indices (+ k 2)) b
                    (aref indices (+ k 3)) b (aref indices (+ k 4)) c (aref indices (+ k 5)) d))
          (incf k 6))))
    (make-mesh-data :key key :vertices vertices :indices indices)))

(defun merge-meshes (key meshes)
  "Concatenate MESHES into one (vertex indices are re-based)."
  (let* ((vcount (reduce #'+ meshes :key (lambda (m) (length (mesh-data-vertices m)))))
         (icount (reduce #'+ meshes :key (lambda (m) (length (mesh-data-indices m)))))
         (vertices (make-array vcount :element-type 'single-float))
         (indices (make-array icount :element-type '(unsigned-byte 32)))
         (vo 0) (io 0) (base 0))
    (dolist (m meshes)
      (replace vertices (mesh-data-vertices m) :start1 vo)
      (loop for idx across (mesh-data-indices m) do (setf (aref indices io) (+ base idx)) (incf io))
      (incf vo (length (mesh-data-vertices m)))
      (incf base (floor (length (mesh-data-vertices m)) +vertex-floats+)))
    (make-mesh-data :key key :vertices vertices :indices indices)))

;;; --- The unit primitives (radius / half-extent 1) -------------------------------------------------

(defun make-sphere-mesh (&optional (key :sphere) (segments 20) (rings 14))
  (parametric-mesh key
                   (lambda (u v) (let ((a (* +tau+ u)) (b (* +pi+ v)))
                                   (values (* (cos a) (sin b)) (cos b) (* (sin a) (sin b)))))
                   segments rings :flip t))

(defun make-disc-mesh (&optional (key :disc) (segments 24) (up t))
  "Flat disc of radius 1 in the XZ plane, normal +Y (or -Y when UP is NIL)."
  (parametric-mesh key (lambda (u v) (let ((a (* +tau+ u))) (values (* v (cos a)) 0f0 (* v (sin a)))))
                   segments 1 :flip up))

(defun make-ring-mesh (&optional (key :ring) (inner 0.9f0) (segments 64))
  "Flat annulus (outer radius 1, inner radius INNER) in the XZ plane; used for mandala rings."
  (parametric-mesh key (lambda (u v) (let ((a (* +tau+ u)) (r (lerpf inner 1f0 v)))
                                       (values (* r (cos a)) 0f0 (* r (sin a)))))
                   segments 1 :flip t))

(defun make-cylinder-mesh (&optional (key :cylinder) (segments 16))
  "Radius 1, from y=0 to y=1, with caps."
  (merge-meshes key (list (parametric-mesh :side (lambda (u v) (let ((a (* +tau+ u))) (values (cos a) v (sin a)))) segments 1)
                          (merge-meshes :cap-top
                                        (list (parametric-mesh :c (lambda (u v) (let ((a (* +tau+ u))) (values (* v (cos a)) 1f0 (* v (sin a))))) segments 1 :flip t)))
                          (parametric-mesh :cap-bottom (lambda (u v) (let ((a (* +tau+ u))) (values (* v (cos a)) 0f0 (* v (sin a))))) segments 1))))

(defun make-cone-mesh (&optional (key :cone) (segments 16))
  "Base radius 1 at y=0, apex at y=1, with a base cap."
  (merge-meshes key (list (parametric-mesh :side (lambda (u v) (let ((a (* +tau+ u)) (r (- 1f0 v))) (values (* r (cos a)) v (* r (sin a))))) segments 4)
                          (parametric-mesh :base (lambda (u v) (let ((a (* +tau+ u))) (values (* v (cos a)) 0f0 (* v (sin a))))) segments 1))))

(defun make-quad-mesh (&optional (key :quad))
  "Square from -1..1 in XY facing +Z (billboards, UI)."
  (parametric-mesh key (lambda (u v) (values (- (* 2f0 u) 1f0) (- (* 2f0 v) 1f0) 0f0)) 1 1))

(defun make-box-mesh (&optional (key :box))
  "Cube with half-extent 1 and flat-shaded faces."
  (let ((faces '(((1 0 0) (0 0 -1) (0 1 0)) ((-1 0 0) (0 0 1) (0 1 0)) ((0 1 0) (1 0 0) (0 0 -1))
                 ((0 -1 0) (1 0 0) (0 0 1)) ((0 0 1) (1 0 0) (0 1 0)) ((0 0 -1) (-1 0 0) (0 1 0)))))
    (merge-meshes key
                  (mapcar (lambda (face)
                            (destructuring-bind (n su sv) face
                              (parametric-mesh :face
                                               (lambda (u v)
                                                 (let ((a (- (* 2f0 u) 1f0)) (b (- (* 2f0 v) 1f0)))
                                                   (values (+ (first n) (* a (first su)) (* b (first sv)))
                                                           (+ (second n) (* a (second su)) (* b (second sv)))
                                                           (+ (third n) (* a (third su)) (* b (third sv))))))
                                               1 1 :normal-eps 1f-2 :flip t)))
                          faces))))

(defun mesh-with-uvs (mesh uv-fn)
  "PURE: a copy of MESH whose texture coordinates are (UV-FN x z) -> (values u v), asked at every vertex."
  (declare (type function uv-fn))
  (let* ((source (mesh-data-vertices mesh)) (vertices (copy-seq source)))
    (loop for o fixnum from 0 below (length vertices) by +vertex-floats+
          do (multiple-value-bind (u v) (funcall uv-fn (aref source o) (aref source (+ o 2)))
               (setf (aref vertices (+ o 6)) (float u 1f0) (aref vertices (+ o 7)) (float v 1f0))))
    (make-mesh-data :key (mesh-data-key mesh) :vertices vertices :indices (mesh-data-indices mesh))))

(defun make-heightfield-mesh (key height-fn size cells &optional ground)
  "Terrain: HEIGHT-FN is (x z) -> y, a pure function. The mesh covers SIZE x SIZE world units
centred on the origin, tessellated into CELLS x CELLS quads. GROUND, if given, is (x z) -> (values u v): the texture
coordinates the terrain shader reads as a point in its ground palette."
  (declare (type function height-fn) (type f32 size) (type fixnum cells))
  (let ((mesh (parametric-mesh key
                               (lambda (u v) (let ((x (* size (- u 0.5f0))) (z (* size (- v 0.5f0))))
                                               (values x (funcall height-fn x z) z)))
                               cells cells :normal-eps (/ 0.5f0 cells))))
    (if ground (mesh-with-uvs mesh ground) mesh)))
