;;;; foundry.lisp — multi-contour solid profiles and bicubic modelling patches.
;;;; Each generator emits ordinary Leaf indexed meshes, compatible with FORGE,
;;;; materials, instance batches and any renderer. No external geometry library.
(in-package :leaf)
(export-api shape-arch geo-extrude-holes bezier-patch-point geo-bezier-patch geo-bezier-shell)

(defun shape-arch (width height &key (bottom 0.0) (segments 32))
  "Counter-clockwise architectural round arch, with a straight base; WIDTH
   is the span, HEIGHT includes the semicircular crown. Bottom is local y."
  (let ((r (* 0.5f0 width)))
    (unless (and (> width 0) (>= height r) (>= segments 4))
      (error "An arch needs positive width, height >= width/2 and at least four segments."))
    (shape-polygon
     (append (list (list (- r) bottom) (list r bottom))
             (loop for i from 0 to segments for a = (* +pi+ (/ (float i 1f0) segments))
                   collect (list (* r (cos a)) (+ bottom (- height r) (* r (sin a)))))))))

(defun foundry-near (a b eps)
  (and (< (abs (- (first a) (first b))) eps) (< (abs (- (second a) (second b))) eps)))

(defun foundry-sorted-unique (xs &optional (eps 1f-5))
  (let ((sorted (sort (copy-list xs) #'<)) (out nil))
    (dolist (x sorted (nreverse out))
      (when (or (null out) (> (abs (- x (first out))) eps)) (push x out)))))

(defun foundry-edges (contours)
  (loop for poly in contours append
        (loop for a in poly for b in (append (rest poly) (list (first poly)))
              unless (foundry-near a b 1f-6) collect (list a b))))

(defun foundry-orient (a b c)
  (- (* (- (first b) (first a)) (- (second c) (second a)))
     (* (- (second b) (second a)) (- (first c) (first a)))))

(defun foundry-on-segment (p a b)
  (and (< (abs (foundry-orient a b p)) 1f-5)
       (<= (- (min (first a) (first b)) 1f-5) (first p) (+ (max (first a) (first b)) 1f-5))
       (<= (- (min (second a) (second b)) 1f-5) (second p) (+ (max (second a) (second b)) 1f-5))))

(defun foundry-cross-p (a b c d)
  (let ((ab-c (foundry-orient a b c)) (ab-d (foundry-orient a b d))
        (cd-a (foundry-orient c d a)) (cd-b (foundry-orient c d b)))
    (or (and (< (* ab-c ab-d) -1f-10) (< (* cd-a cd-b) -1f-10))
        (foundry-on-segment a c d) (foundry-on-segment b c d)
        (foundry-on-segment c a b) (foundry-on-segment d a b))))

(defun foundry-inside-p (p poly)
  (let ((inside nil) (x (first p)) (y (second p)))
    (loop for (a b) in (foundry-edges (list poly))
          when (and (not (eq (> (second a) y) (> (second b) y)))
                    (< x (+ (first a) (* (- (first b) (first a)) (/ (- y (second a)) (- (second b) (second a)))))))
            do (setf inside (not inside)))
    inside))

(defun foundry-contour (poly)
  (let* ((s (shape-polygon poly)) (out nil))
    (dolist (p s) (unless (and out (foundry-near p (first out) 1f-6)) (push p out)))
    (setf out (nreverse out))
    (when (and (> (length out) 1) (foundry-near (first out) (car (last out)) 1f-6))
      (setf out (butlast out)))
    (unless (and (>= (length out) 3) (> (abs (shape-area out)) 1f-6))
      (error "A contour must enclose a nonzero area."))
    out))

(defun foundry-validate (contours)
  "Reject self-intersection, crossing/touching contours and nested voids.
   Every hole must sit strictly inside the single outer boundary."
  (let ((outer (first contours)) (holes (rest contours)))
    (dolist (hole holes)
      (unless (foundry-inside-p (first hole) outer) (error "A hole lies outside the outer profile.")))
    (loop for (a . others) on holes
          do (dolist (b others)
               (when (or (foundry-inside-p (first a) b) (foundry-inside-p (first b) a))
                 (error "Nested hole contours are not allowed."))))
    (loop for (poly . others) on contours
          do (let ((edges (foundry-edges (list poly))))
               (loop for (a . tail) on edges for i from 0 do
                 (loop for b in tail for j from (1+ i)
                       unless (or (= j (1+ i)) (and (zerop i) (= j (1- (length edges)))))
                         do (when (foundry-cross-p (first a) (second a) (first b) (second b))
                              (error "A contour intersects itself."))))
               (dolist (other others)
                 (dolist (a edges)
                   (dolist (b (foundry-edges (list other)))
                     (when (foundry-cross-p (first a) (second a) (first b) (second b))
                       (error "Contours cross or touch; separate the hole from the outer wall."))))))))
  contours)

(defun foundry-edge-y (edge x)
  (destructuring-bind (a b) edge
    (let ((dx (- (first b) (first a))))
      (if (< (abs dx) 1f-8) (second a)
          (+ (second a) (* (- (second b) (second a)) (/ (- x (first a)) dx)))))))

(defun foundry-y-breaks (edges x)
  (foundry-sorted-unique
   (loop for e in edges for a = (first e) for b = (second e)
         when (<= (- (min (first a) (first b)) 1f-5) x (+ (max (first a) (first b)) 1f-5))
           append (if (< (abs (- (first a) (first b))) 1f-6)
                      (list (second a) (second b))
                      (list (foundry-edge-y e (clampf x (min (first a) (first b)) (max (first a) (first b)))))))))

(defun foundry-slab-polygons (edges cuts line-levels)
  "Even-odd planar decomposition into convex trapezoids. Each vertical edge
   is subdivided at all intersections along its x-line, preventing T junctions
   when a hole begins or ends at a slice."
  (loop for (x0 x1) on cuts while x1
        for mid = (* 0.5f0 (+ x0 x1))
        for active = (sort (copy-list (remove-if-not (lambda (e) (< (min (first (first e)) (first (second e))) mid
                                                            (max (first (first e)) (first (second e))))) edges))
                           #'< :key (lambda (e) (foundry-edge-y e mid)))
        append (loop for (low high) on active by #'cddr
                     do (unless high (error "Open or invalid profile at x ~F." mid))
                     collect
                     (let* ((l0 (foundry-edge-y low x0)) (l1 (foundry-edge-y low x1))
                            (h0 (foundry-edge-y high x0)) (h1 (foundry-edge-y high x1))
                            (left (remove-if-not (lambda (y) (< (+ l0 1f-5) y (- h0 1f-5))) (gethash x0 line-levels)))
                            (right (remove-if-not (lambda (y) (< (+ l1 1f-5) y (- h1 1f-5))) (gethash x1 line-levels))))
                       (let ((poly (append (list (list x0 l0) (list x1 l1))
                                           (mapcar (lambda (y) (list x1 y)) right)
                                           (list (list x1 h1) (list x0 h0))
                                           (mapcar (lambda (y) (list x0 y)) (reverse left)))))
                         (remove-duplicates poly :test (lambda (a b) (foundry-near a b 1f-6)) :from-end t))))))

(defun foundry-split-edge (edge cuts levels)
  (destructuring-bind (a b) edge
    (let ((dx (- (first b) (first a))) (dy (- (second b) (second a))))
      (if (< (abs dx) 1f-6)
          (let* ((ys (remove-if-not (lambda (y) (< (+ (min (second a) (second b)) 1f-5) y (- (max (second a) (second b)) 1f-5)))
                                   (gethash (first a) levels))))
            (append (list a) (mapcar (lambda (y) (list (first a) y)) (if (minusp dy) (reverse ys) ys)) (list b)))
          (let ((xs (remove-if-not (lambda (x) (< (+ (min (first a) (first b)) 1f-5) x (- (max (first a) (first b)) 1f-5))) cuts)))
            (append (list a) (mapcar (lambda (x) (list x (foundry-edge-y edge x))) (if (minusp dx) (reverse xs) xs)) (list b)))))))

(defun geo-extrude-holes (outer holes depth &key (centred t) (crease (deg 40)) (key :profile))
  "Extrude one simple outer contour and any number of disjoint inner holes.
   Real closed walls, front/back caps, UVs and angle-aware normals. Unlike
   stacking pieces, the holes are genuinely absent from the cap topology."
  (unless (> depth 0) (error "Extrusion depth must be positive."))
  (let* ((contours (foundry-validate (cons (foundry-contour outer) (mapcar (lambda (h) (reverse (foundry-contour h))) holes))))
         (edges (foundry-edges contours))
         (cuts (foundry-sorted-unique (loop for p in contours append (mapcar #'first p))))
         (levels (make-hash-table)) (z0 (if centred (* -0.5f0 depth) 0f0)) (z1 (+ z0 depth)))
    (dolist (x cuts) (setf (gethash x levels) (foundry-y-breaks edges x)))
    (let ((polys (foundry-slab-polygons edges cuts levels)))
      (multiple-value-bind (minx miny maxx maxy) (shape-bounds (first contours))
        (mesh-crease-normals
         (collect-mesh key
           (lambda (vertex triangle)
             (labels ((cap-vertex (p z nz)
                        (funcall vertex (first p) (second p) z 0 0 nz
                                 (/ (- (first p) minx) (- maxx minx)) (/ (- (second p) miny) (- maxy miny))))
                      (cap (poly z nz)
                        (when (>= (length poly) 3)
                          (let* ((n (length poly)) (centre (list (/ (reduce #'+ poly :key #'first) n) (/ (reduce #'+ poly :key #'second) n)))
                                 (c (cap-vertex centre z nz)) (rim (mapcar (lambda (p) (cap-vertex p z nz)) poly)))
                            (loop for a in rim for b in (append (rest rim) (list (first rim)))
                                  do (if (plusp nz) (funcall triangle c a b) (funcall triangle c b a))))))
                      (wall (a b)
                        (let* ((dx (- (first b) (first a))) (dy (- (second b) (second a))) (len (sqrt (+ (* dx dx) (* dy dy)))))
                          (unless (< len 1f-6)
                            (let* ((nx (/ dy len)) (ny (/ (- dx) len))
                                   (i (funcall vertex (first a) (second a) z0 nx ny 0 0 0))
                                   (j (funcall vertex (first b) (second b) z0 nx ny 0 len 0))
                                   (k (funcall vertex (first b) (second b) z1 nx ny 0 len 1))
                                   (l (funcall vertex (first a) (second a) z1 nx ny 0 0 1)))
                              (funcall triangle i j k) (funcall triangle i k l))))))
               (dolist (poly polys) (cap poly z0 -1f0) (cap poly z1 1f0))
               (dolist (edge edges)
                 (loop for (a b) on (foundry-split-edge edge cuts levels) while b do (wall a b))))))
         :angle crease :epsilon 1f-6 :key key)))))

;;; --- Bicubic surface patches and closed curved skins ----------------------------------

(defun foundry-control-grid (points)
  (unless (and (= (length points) 4) (every (lambda (row) (= (length row) 4)) points))
    (error "A bicubic patch requires four rows of four control points."))
  (map 'vector (lambda (row) (map 'vector (lambda (p) (apply #'v3 (coerce p 'list))) row)) points))

(defun foundry-bernstein (u)
  (let ((s (- 1f0 u))) (vector (* s s s) (* 3f0 s s u) (* 3f0 s u u) (* u u u))))

(defun foundry-patch-evaluate (grid u v)
  (let ((bu (foundry-bernstein u)) (bv (foundry-bernstein v)) (p (v3 0 0 0)))
    (dotimes (r 4 p)
      (dotimes (c 4) (setf p (v3+ p (v3* (aref (aref grid r) c) (* (aref bu c) (aref bv r)))))))))

(defun bezier-patch-point (points u v)
  "A cubic tensor-product Bézier patch. Four rows (v) of four (x y z) controls (u)."
  (foundry-patch-evaluate (foundry-control-grid points) (float u 1f0) (float v 1f0)))

(defun geo-bezier-patch (points &key (u-steps 20) (v-steps 20) flip (key :bezier-patch))
  (let ((grid (foundry-control-grid points)))
    (parametric-mesh key (lambda (u v) (let ((p (foundry-patch-evaluate grid u v))) (values (v3-x p) (v3-y p) (v3-z p))))
                     u-steps v-steps :flip flip)))

(defun geo-bezier-shell (points thickness &key (u-steps 20) (v-steps 20) (key :bezier-shell))
  "Closed two-sided curved sheet with real thickness and capped perimeter.
   Useful for petals, curved roof tiles, armor plates and shaped panels."
  (unless (and (> thickness 0) (> u-steps 0) (> v-steps 0))
    (error "Shell thickness and segment counts must be positive."))
  (let* ((base (geo-bezier-patch points :u-steps u-steps :v-steps v-steps))
         (n (mesh-vertex-count base)) (stride (1+ u-steps)) (front (make-array n)) (back (make-array n)))
    (dotimes (i n)
      (let* ((p (vertex-position base i)) (normal (vertex-normal base i)) (off (v3* normal (* 0.5f0 thickness))))
        (setf (aref front i) (v3+ p off) (aref back i) (v3- p off))))
    (collect-mesh key
      (lambda (vertex triangle)
        (dotimes (i n) (topo-emit-vertex vertex base i (aref front i)))
        (dotimes (i n) (topo-emit-vertex vertex base i (aref back i) (v3-neg (vertex-normal base i))))
        (dotimes (i (mesh-triangle-count base))
          (destructuring-bind (a b c) (topo-face base i)
            (funcall triangle a b c) (funcall triangle (+ n a) (+ n c) (+ n b))))
        ;; We orient each rim quad independently using the outward tangent to
        ;; the sheet boundary, since the base uses dv x du for the front.
        (let ((boundary (append (loop for x from 0 to u-steps collect x)
                                (loop for y from 1 to v-steps collect (+ u-steps (* y stride)))
                                (loop for x downfrom (1- u-steps) to 0 collect (+ x (* v-steps stride)))
                                (loop for y downfrom (1- v-steps) to 1 collect (* y stride)))))
          (loop for a in boundary for b in (append (rest boundary) (list (first boundary)))
                do (let* ((p (aref front a)) (q (aref front b)) (r (aref back b)) (s (aref back a))
                          (norm (topo-unit (v3-cross (v3- q p) (v3- r p))))
                          (i (topo-emit-vertex vertex base a p norm)) (j (topo-emit-vertex vertex base b q norm))
                          (k (topo-emit-vertex vertex base b r norm)) (l (topo-emit-vertex vertex base a s norm)))
                     (funcall triangle i j k) (funcall triangle i k l))))))))
