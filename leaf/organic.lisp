;;;; organic.lisp — connected implicit geometry, flexible sweep and skin bindings.
;;;; Core Lisp; independent of Leaf-GL. Meshes are ordinary Leaf indexed meshes.
(in-package :leaf)
(export-api geo-implicit solid-armature armature-bounds geo-armature geo-flex-sweep
            skin-binding skin-binding-p skin-binding-bone-count skin-binding-indices
            skin-binding-weights mesh-bind-skin mesh-pose-skin)

;; Consistent Freudenthal decomposition: all neighboring voxel faces use the
;; same diagonal. Unlike ambiguous marching-cubes cases, every tetra has a
;; unique piecewise-linear isosurface. Cache shared lattice edges.
(defparameter +implicit-tetrahedra+
  '((0 1 3 7) (0 1 5 7) (0 2 3 7) (0 2 6 7) (0 4 5 7) (0 4 6 7)))

(defun geo-implicit (solid &key (size 1.5f0) bounds (resolution 48)
                                (edge-refine 2) (edge-margin 0.04f0) (uv-scale 1f0)
                                (strict t) (key :implicit))
  "Marching tetrahedra with a single vertex per shared grid edge, deterministic
   face diagonals, optional bisection, gradient normals and solid colors.
   STRICT checks that no sampled boundary point is inside the solid.
   EDGE-MARGIN keeps crossings away from lattice corners to avoid extremely
   thin numerical triangles; lower it for precise small features."
  (when (< *mobile-mesh-scale* 1f0) (setf resolution (max 8 (round (* resolution *mobile-mesh-scale*)))))
  (unless (and (integerp resolution) (<= 4 resolution 128)
               (integerp edge-refine) (<= 0 edge-refine 8)
               (<= 0.0 edge-margin 0.15))
    (error "Implicit resolution 4..128, edge-refine 0..8, edge-margin 0..0.15."))
  (destructuring-bind (x0 y0 z0 x1 y1 z1)
      (mapcar (lambda (v) (float v 1f0)) (solid-box-bounds size bounds))
    (unless (and (> x1 x0) (> y1 y0) (> z1 z0)) (error "Invalid implicit bounds."))
    (let* ((cell (/ (max (- x1 x0) (- y1 y0) (- z1 z0)) resolution))
           (nx (max 2 (ceiling (- x1 x0) cell))) (ny (max 2 (ceiling (- y1 y0) cell)))
           (nz (max 2 (ceiling (- z1 z0) cell))) (sx (1+ nx)) (sy (1+ ny)) (plane (* sx sy))
           (f (solid-distance solid))
           (samples (sample-grid f x0 y0 z0 cell nx ny nz))
           (count (length samples))
           (edges (make-hash-table :test #'eql))
           (points (make-array 0 :adjustable t :fill-pointer 0))
           (corner-offsets (vector 0 1 sx (+ 1 sx) plane (+ plane 1) (+ plane sx) (+ 1 plane sx))))
      (labels ((idx (i j k) (+ i (* sx j) (* plane k)))
               (point (id)
                 (multiple-value-bind (k remainder) (floor id plane)
                   (multiple-value-bind (j i) (floor remainder sx)
                     (v3 (+ x0 (* cell i)) (+ y0 (* cell j)) (+ z0 (* cell k))))))
               (inside (i) (< (aref samples i) 0f0))
               (sample (p) (funcall f (v3-x p) (v3-y p) (v3-z p)))
               (centre (ids)
                 (v3* (reduce #'v3+ ids :key #'point) (/ 1f0 (length ids)))))
        (when strict
          (dotimes (k (1+ nz))
            (dotimes (j (1+ ny))
              (dotimes (i (1+ nx))
                (when (and (or (= i 0) (= i nx) (= j 0) (= j ny) (= k 0) (= k nz))
                           (inside (idx i j k)))
                  (error "Implicit solid crosses its sampling bounds near ~S; increase bounds." (point (idx i j k))))))))
        (let ((mesh
                (collect-mesh key
                  (lambda (vertex triangle)
                    (labels ((edge-vertex (a b)
                               (let* ((lo (min a b)) (hi (max a b))
                                      (code (+ lo (* hi count))))
                                 (or (gethash code edges)
                                     (let* ((p (point lo)) (q (point hi))
                                            (d0 (aref samples lo)) (d1 (aref samples hi))
                                            (t0 (clampf (/ d0 (- d0 d1)) 0f0 1f0))
                                            (l 0f0) (h 1f0))
                                       ;; Start from linear intersection; refine via a
                                       ;; bracket with actual field evaluations.
                                       (dotimes (r edge-refine)
                                         (let ((d (sample (v3+ p (v3* (v3- q p) t0)))))
                                           (if (eq (minusp d) (minusp d0)) (setf l t0) (setf h t0))
                                           (setf t0 (* 0.5f0 (+ l h)))))
                                       ;; The final bracket midpoint is less accurate if
                                       ;; linear interpolation was already good. Use the
                                       ;; best of linear and bracket candidate.
                                       (let* ((linear (clampf (/ d0 (- d0 d1)) 0f0 1f0))
                                              (best (if (< (abs (sample (v3+ p (v3* (v3- q p) t0))))
                                                           (abs (sample (v3+ p (v3* (v3- q p) linear))))) t0 linear))
                                              (t1 (clampf best (float edge-margin 1f0) (- 1f0 edge-margin)))
                                              (v (v3+ p (v3* (v3- q p) t1))))
                                         (multiple-value-bind (nx0 ny0 nz0)
                                             (solid-gradient solid (v3-x v) (v3-y v) (v3-z v) (* cell 0.18f0))
                                           (multiple-value-bind (r g b0)
                                               (solid-colour-at solid (v3-x v) (v3-y v) (v3-z v))
                                             (let ((id (funcall vertex (v3-x v) (v3-y v) (v3-z v)
                                                                nx0 ny0 nz0 0f0 0f0 r g b0 1f0)))
                                               (vector-push-extend v points)
                                               (setf (gethash code edges) id)))))))))
                             (emit (a b c outward)
                               (let* ((p (aref points a)) (q (aref points b)) (r (aref points c))
                                      (cross (v3-cross (v3- q p) (v3- r p))))
                                 (if (minusp (v3-dot cross outward))
                                     (funcall triangle a c b) (funcall triangle a b c))))
                             (tetra (ids)
                               (let ((in (remove-if-not #'inside ids)) (out (remove-if #'inside ids)))
                                 (when (and in out)
                                   (let ((dir (v3- (centre out) (centre in))))
                                     (case (length in)
                                       (1 (destructuring-bind (a b c) out
                                            (emit (edge-vertex (first in) a) (edge-vertex (first in) b)
                                                  (edge-vertex (first in) c) dir)))
                                       (3 (destructuring-bind (a b c) in
                                            (emit (edge-vertex a (first out)) (edge-vertex b (first out))
                                                  (edge-vertex c (first out)) dir)))
                                       (2 (destructuring-bind (a b) in
                                            (destructuring-bind (c d) out
                                              (let ((ac (edge-vertex a c)) (ad (edge-vertex a d))
                                                    (bd (edge-vertex b d)) (bc (edge-vertex b c)))
                                                (emit ac ad bd dir) (emit ac bd bc dir)))))))))))
                      (dotimes (k nz)
                        (dotimes (j ny)
                          (dotimes (i nx)
                            (let* ((base (idx i j k))
                                   (mask (loop for n below 8 count (inside (+ base (aref corner-offsets n))))))
                              (when (< 0 mask 8)
                                (dolist (tet +implicit-tetrahedra+)
                                  (tetra (mapcar (lambda (n) (+ base (aref corner-offsets n))) tet)))))))))))))
          (mesh-uv-box mesh :scale uv-scale))))))

(defun armature-nodes (nodes)
  (unless (and (consp nodes) (every (lambda (n) (and (= (length n) 4) (every #'realp n) (> (fourth n) 0))) nodes))
    (error "Armature nodes must be (x y z positive-radius)."))
  (coerce (mapcar (lambda (n) (mapcar (lambda (x) (float x 1f0)) n)) nodes) 'vector))

(defun solid-armature (nodes edges &key (blend 0.05f0))
  "One connected volumetric sculpture from radius-bearing nodes and indexed
   edges. Smoothly blend tapered capsules at arbitrary branch junctions.
   Isolated nodes become spheres. Does not require a tree topology."
  (let* ((nodes (armature-nodes nodes)) (n (length nodes))
         (used (make-array n :initial-element nil)) (parts nil))
    (unless (>= blend 0) (error "Blend must be nonnegative."))
    (dolist (edge edges)
      (destructuring-bind (a b) edge
        (unless (and (integerp a) (integerp b) (<= 0 a (1- n)) (<= 0 b (1- n)) (/= a b))
          (error "Armature edge ~S is invalid." edge))
        (destructuring-bind (ax ay az ar) (aref nodes a)
          (destructuring-bind (bx by bz br) (aref nodes b)
            (push (solid-round-cone ax ay az bx by bz ar br) parts)))
        (setf (aref used a) t (aref used b) t)))
    (dotimes (i n)
      (unless (aref used i)
        (destructuring-bind (x y z r) (aref nodes i)
          (push (solid-move (solid-sphere r) x y z) parts))))
    (apply (if (plusp blend) #'solid-smooth-union #'solid-union)
           (if (plusp blend) (cons (float blend 1f0) (nreverse parts)) (nreverse parts)))))

(defun armature-bounds (nodes &key (blend 0.05f0) (padding 0.12f0))
  "Automatic conservative bounds; extra room protects smooth junctions."
  (let* ((ns (coerce (armature-nodes nodes) 'list))
         (pad (+ (max 0f0 (float padding 1f0)) (* 2f0 (float blend 1f0)))))
    (append (loop for k below 3 collect (- (reduce #'min ns :key (lambda (p) (- (nth k p) (fourth p)))) pad))
            (loop for k below 3 collect (+ (reduce #'max ns :key (lambda (p) (+ (nth k p) (fourth p)))) pad)))))

(defun geo-armature (nodes edges &key (blend 0.05f0) bounds (resolution 48)
                                      (method :tetra) (key :armature))
  "Mesh a branching solid, choosing robust tetrahedra or lighter surface nets."
  (let ((solid (solid-armature nodes edges :blend blend))
        (domain (or bounds (armature-bounds nodes :blend blend))))
    (ecase method
      (:tetra (geo-implicit solid :bounds domain :resolution resolution :key key))
      (:nets (geo-solid solid :bounds domain :resolution resolution :key key)))))

(defun geo-flex-sweep (path section &key (steps 32) (segments 32) (twist (constantly 0f0))
                                           (caps t) (arc-length nil) (key :flex-sweep))
  "Sweep an arbitrary varying radial profile along a 3D path. SECTION(u,a)
   returns (values x y) in the parallel-transported cross-section, with angle
   A in radians. End rings should be convex and nonzero for solid caps.
   TWIST(u) adds optional rotation; :ARC-LENGTH T distributes sections evenly. Normals follow the actual geometry."
  (unless (and (integerp steps) (<= 2 steps 256) (integerp segments) (<= 3 segments 256))
    (error "Flex sweep needs 2..256 steps and 3..256 segments."))
  (let* ((path (if arc-length (arc-length-sampler path :samples (min 4096 (* 8 steps))) path))
         (samples (loop for i to steps collect
                        (multiple-value-list (path-sample path (constantly 1f0) (/ (float i 1f0) steps)))))
         (frames (tube-frames (mapcar #'second samples)))
         (rings (loop for (p tangent) in samples for normal in frames for i from 0
                      for u = (/ (float i 1f0) steps) for turn = (funcall twist u)
                      for binormal = (v3-cross tangent normal)
                      collect (loop for j below segments for a = (* +tau+ (/ (float j 1f0) segments))
                                    collect (multiple-value-bind (x y) (funcall section u a)
                                              (let ((c (cos turn)) (s (sin turn)))
                                                (v3+ p (v3+ (v3* normal (- (* c x) (* s y)))
                                                             (v3* binormal (+ (* s x) (* c y)))))))))))
    (mesh-rekey (geo-loft rings :caps caps) key)))

;;; --- CPU skin weights and posed meshes -------------------------------------------------------
;; Compact four-influence arrays. No dependency on the renderer or animation
;; system. A caller supplies bone bind-to-pose matrices, or bakes pose meshes.
(defstruct (skin-binding (:constructor %make-skin-binding))
  (bone-count 0 :type fixnum)
  (indices #() :type (simple-array (unsigned-byte 16) (*)))
  (weights #() :type (simple-array single-float (*))))

(defun skin-segment-distance2 (p a b)
  (let* ((d (v3- b a)) (pa (v3- p a))
         (s (clampf (/ (v3-dot pa d) (max 1f-12 (v3-len2 d))) 0f0 1f0)))
    (v3-len2 (v3- pa (v3* d s)))))

(defun mesh-bind-skin (mesh bones &key (influences 4) (falloff 2f0) (softness 0.05f0))
  "Automatic smooth weights from bone segments, with at most four influences.
   BONES is a list of (start-v3 end-v3), both in mesh bind coordinates.
   Same-position seams receive identical weights. Bind once, reuse for poses."
  (unless (and (consp bones) (<= (length bones) 65535) (integerp influences) (<= 1 influences 4)
               (> softness 0) (> falloff 0))
    (error "Skin expects 1..65535 bones, 1..4 influences and positive falloff/softness."))
  (let* ((n (mesh-vertex-count mesh)) (indices (make-array (* n 4) :element-type '(unsigned-byte 16) :initial-element 0))
         (weights (make-array (* n 4) :element-type 'single-float :initial-element 0f0))
         (soft2 (* softness softness)))
    (dotimes (i n)
      (let* ((p (vertex-position mesh i))
             (ranked (stable-sort (loop for (a b) in bones for j from 0
                                        collect (cons j (skin-segment-distance2 p a b))) #'< :key #'cdr))
             (nearest (subseq ranked 0 (min influences (length bones))))
             (factors (mapcar (lambda (r) (expt (+ soft2 (cdr r)) (* -0.5f0 falloff))) nearest))
             (total (reduce #'+ factors)))
        (loop for pair in nearest for w in factors for j from 0
              do (setf (aref indices (+ (* i 4) j)) (car pair)
                       (aref weights (+ (* i 4) j)) (float (/ w total) 1f0)))))
    (%make-skin-binding :bone-count (length bones) :indices indices :weights weights)))

(defun mesh-pose-skin (mesh binding matrices &key (key (mesh-data-key mesh)))
  "Linear blend skinning with bind-to-posed affine matrices; returns a mesh
   with original UVs, colors and indices. Normals use per-bone inverse
   transpose. Does not mutate the rest mesh or binding."
  (let* ((mats (coerce matrices 'vector)) (n (mesh-vertex-count mesh))
         (ids (skin-binding-indices binding)) (ws (skin-binding-weights binding)))
    (unless (and (= (length mats) (skin-binding-bone-count binding))
                 (= (* n 4) (length ids)) (= (length ids) (length ws)))
      (error "Skin binding does not match mesh or bone matrix count."))
    (unless (every (lambda (m) (> (mat4-handedness m) 1f-8)) mats)
      (error "Skin matrices must be non-singular and orientation-preserving."))
    (let ((normal-mats (map 'vector (lambda (m) (mat4-transpose (mat4-inverse m))) mats)))
      (collect-mesh key
        (lambda (vertex triangle)
          (dotimes (i n)
            (let ((p (vertex-position mesh i)) (normal (vertex-normal mesh i))
                  (out (v3 0 0 0)) (norm (v3 0 0 0)))
              (dotimes (j 4)
                (let* ((slot (+ (* i 4) j)) (w (aref ws slot)) (id (aref ids slot)))
                  (when (plusp w)
                    (setf out (v3+ out (v3* (mat4-transform-point (aref mats id) p) w))
                          norm (v3+ norm (v3* (mat4-transform-dir (aref normal-mats id) normal) w))))))
              (topo-emit-vertex vertex mesh i out (topo-unit norm normal))))
          (dotimes (i (mesh-triangle-count mesh))
            (funcall triangle (triangle-corner mesh i 0) (triangle-corner mesh i 1) (triangle-corner mesh i 2))))))))

(export-api mesh-lod-key)
(defun mesh-lod-key (distance levels)
  "Select a mesh key from sorted (minimum-distance key) pairs; the first
   level should start at zero. This pure helper lets the game decide which
   baked mesh to batch without modifying the renderer or the rest model."
  (unless levels (error "LOD chain needs a level."))
  (let ((key (second (first levels))))
    (dolist (level levels key)
      (when (>= distance (first level)) (setf key (second level))))))

(export-api geo-sculpted-profile)
(defun geo-sculpted-profile (key profile &key (segments 40) (samples 5)
                                          (depth 1.0) (folds 0) (fold-depth 0.0)
                                          (twist 0.0) (lean 0.0))
  "Smooth closed elliptical profile with longitudinal folds, twist and centreline lean.
   PROFILE is ascending (radius y), beginning/ending at zero radius. Uses
   actual curved topology rather than stacked primitives; normals follow deformation."
  (let* ((base (lathe-mesh key (profile-curve profile :samples samples) :segments segments))
         (lo (second (first profile))) (hi (second (car (last profile)))))
    (mesh-deform base
      (lambda (x y z)
        (let* ((u (saturate (/ (- y lo) (max .001 (- hi lo)))))
               (a (if (> (+ (* x x) (* z z)) 1e-10) (atan z x) 0.0))
               (f (+ 1.0 (* fold-depth (sin (* +pi+ u)) (cos (+ (* folds a) (* twist u)))))))
          (values (* x f) y (+ (* z depth f) (* lean u u)))))
      :key key)))

(export-api geo-anatomy-loft)
(defun geo-anatomy-loft (stations &key (segments 32) (steps 5) (key :anatomy))
  "Build smooth anatomical volumes from ordered (height half-width half-depth
   center-x center-z) stations. Width/depth are independent; centers allow
   forward curvature of spine, chest and jaw. All radii must be positive.
   A compact loft is closed with a cap at either end; unlike a stack of
   primitives it has a single continuous skin and predictable UVs."
  (unless (and (>= (length stations) 2) (<= 8 segments 96) (<= 1 steps 32)
               (every (lambda (s) (and (= (length s) 5) (every #'realp s)
                                       (> (second s) 0) (> (third s) 0))) stations)
               (loop for (a b) on stations while b always (< (first a) (first b))))
    (error "Invalid anatomical stations or resolution."))
  (let* ((stations (mapcar (lambda (s) (mapcar (lambda (x) (float x 1f0)) s)) stations))
         (smooth (loop for (a b) on stations while b
                       append (loop for i below steps for u = (/ i (float steps 1f0))
                                    collect (cons (lerpf (first a) (first b) u)
                                                  (mapcar (lambda (x y) (lerpf x y (smoothstep 0f0 1f0 u)))
                                                          (rest a) (rest b))))))
         (sections (append smooth (last stations))))
    (mesh-rekey
     (geo-loft (loop for (y rx rz cx cz) in sections
                     collect (loop for j below segments for a = (* +tau+ (/ j (float segments 1f0)))
                                   collect (v3 (+ cx (* rx (sin a))) y (+ cz (* rz (cos a))))))
               :caps t) key)))

;;; Render-only skeletal metadata keeps the original baked CPU geometry
;;; authoritative for support contacts, frustum bounds and CPU fallback.
;;; Identity, not a public mesh name, identifies each registered source.
(export-api render-skin-pose render-skin-pose-p render-skin-pose-source
            render-skin-pose-palette render-skin-pose-blend render-skin-source render-skin-source-mesh render-skin-source-attributes
            register-render-skin render-skin-for-mesh)

(defstruct (render-skin-source (:constructor %render-skin-source))
  mesh attributes)
(defstruct (render-skin-pose (:constructor %render-skin-pose))
  source palette (blend 1f0 :type single-float))
(defvar *render-skin-poses* (make-hash-table :test #'eq))

(defun render-skin-source (base binding)
  "Pack four joint indices and four weights as vertex attributes. ES3's
   minimum 256 vec4 vertex uniform slots allows our bounded 16-bone palette."
  (when (and (<= 1 (skin-binding-bone-count binding) 16)
             (= (* 4 (mesh-vertex-count base))
                (length (skin-binding-indices binding))
                (length (skin-binding-weights binding))))
    (let* ((indices (skin-binding-indices binding)) (weights (skin-binding-weights binding))
           (data (make-array (* 2 (length indices)) :element-type 'single-float)))
      (dotimes (i (mesh-vertex-count base))
        (dotimes (j 4)
          (setf (aref data (+ (* i 8) j)) (float (aref indices (+ (* i 4) j)) 1f0)
                (aref data (+ (* i 8) 4 j)) (aref weights (+ (* i 4) j)))))
      (%render-skin-source :mesh base :attributes data))))

(defun register-render-skin (baked source matrices &key (blend 1f0))
  "Associate a CPU-posed reference mesh with a shared GPU rest asset.
   Invalid or oversized rigs keep the baked path without changing simulation."
  (when (and source (<= 1 (length matrices) 16)
             (equalp (mesh-data-indices baked) (mesh-data-indices (render-skin-source-mesh source)))
             (= (mesh-vertex-count baked) (mesh-vertex-count (render-skin-source-mesh source)))
             (every (lambda (m) (> (mat4-handedness m) 1f-8)) matrices))
    (let ((palette (make-array (* 32 (length matrices)) :element-type 'single-float)))
      (loop for m across (coerce matrices 'vector) for offset from 0 by 32
            do (replace palette m :start1 offset)
               (replace palette (mat4-transpose (mat4-inverse m)) :start1 (+ offset 16)))
      (setf (gethash baked *render-skin-poses*)
            (%render-skin-pose :source source :palette palette :blend (clampf blend 0f0 1f0))))))
(defun render-skin-for-mesh (mesh) (gethash mesh *render-skin-poses*))
