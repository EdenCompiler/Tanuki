;;;; solid.lisp — LAYER 3: sculpting with signed distance fields.
;;;;
;;;; A SOLID is a pure function  (x y z) -> distance  that is negative inside the shape, zero on its skin and positive outside,
;;;; plus (optionally) a second function that says what colour the skin is at a point. Everything a sculptor does is a function
;;;; of solids that returns a solid:
;;;;
;;;;   shapes      SOLID-SPHERE  SOLID-ELLIPSOID  SOLID-BOX (rounded)  SOLID-CYLINDER  SOLID-TORUS  SOLID-ROUND-CONE (a tapering
;;;;               capsule between two points)  SOLID-CAPSULE  SOLID-CHAIN (a smooth limb through a list of joints)  SOLID-PLANE
;;;;   joining     SOLID-UNION  SOLID-INTERSECT  SOLID-SUBTRACT  and their SMOOTH versions, where two shapes MELT into one with a
;;;;               rounded fillet of the width you choose: this is how a body is grown out of a belly, a neck, a head and a muzzle
;;;;   moving      SOLID-MOVE  SOLID-TURN  SOLID-SCALE  SOLID-STRETCH  SOLID-WARP (any (x y z) -> (x y z) bend or twist)  SOLID-MIRROR (bilateral symmetry)
;;;;   surfaces    SOLID-ROUND (fatten)  SOLID-SHELL (hollow, with a wall)  SOLID-DISPLACE (add noise or any function)
;;;;   colour      SOLID-TINT (one colour)  SOLID-PAINT (any PAINT of painting.lisp; smooth unions blend the colours of what they join)
;;;;   meshing     GEO-SOLID turns a solid into a mesh (surface nets: smooth, watertight, no tables), carrying the colours onto the vertices
;;;;
;;;; This is constructive solid geometry that three.js only gets from add-on libraries, plus smooth blending that it does not have at all.
;;;; A solid is a closure and costs nothing until it is meshed; meshing samples it on a grid (48 cells across takes a fraction of a second).

(in-package :leaf)

(export-api solid solid-p make-solid solid-distance solid-colour solid-distance-at solid-colour-at solid-gradient
            solid-sphere solid-ellipsoid solid-box solid-cylinder solid-torus solid-round-cone solid-capsule solid-chain solid-plane
            solid-union solid-intersect solid-subtract solid-smooth-union solid-smooth-intersect solid-smooth-subtract
            solid-move solid-turn solid-scale solid-stretch solid-warp solid-mirror solid-round solid-shell solid-displace
            solid-tint solid-paint solid-twist solid-bend geo-solid)

(define-record solid (:export t)
  "A signed-distance sculpture: DISTANCE is (x y z) -> number (negative inside); COLOUR is NIL or (x y z) -> (values r g b)."
  (distance (lambda (x y z) (declare (ignore x y z)) 1f9) :type function)
  (colour nil))

(defun solid-distance-at (solid x y z)
  "The signed distance from (x y z) to SOLID's skin: negative inside, positive outside."
  (funcall (solid-distance solid) (float x 1f0) (float y 1f0) (float z 1f0)))

(defun solid-colour-at (solid x y z)
  "(values r g b) of the solid's skin near (x y z); white if it has no colour."
  (if (solid-colour solid) (funcall (solid-colour solid) (float x 1f0) (float y 1f0) (float z 1f0)) (values 1f0 1f0 1f0)))

(defun solid-gradient (solid x y z &optional (eps 1f-3))
  "The unit direction in which the solid's distance grows fastest at (x y z): the surface normal on the skin."
  (let ((f (solid-distance solid)) (x (float x 1f0)) (y (float y 1f0)) (z (float z 1f0)) (eps (float eps 1f0)))
    (declare (type function f) (type single-float x y z eps))
    (let ((gx (- (funcall f (+ x eps) y z) (funcall f (- x eps) y z)))
          (gy (- (funcall f x (+ y eps) z) (funcall f x (- y eps) z)))
          (gz (- (funcall f x y (+ z eps)) (funcall f x y (- z eps)))))
      (normalized gx gy gz))))

(defmacro distance-lambda (&body body) `(lambda (x y z) (declare (type single-float x y z) (ignorable x y z)) (the single-float (progn ,@body))))

;;; --- Shapes ------------------------------------------------------------------------------------------------------------------

(defun solid-sphere (radius)
  (make-solid :distance (distance-lambda (- (sqrt (+ (* x x) (* y y) (* z z))) radius))))

(defun solid-ellipsoid (rx ry rz)
  "An ellipsoid with semi-axes RX RY RZ (its distances are approximate, which is all a sculpt needs)."
  (let ((m (min rx ry rz)))
    (make-solid :distance (distance-lambda (* m (- (sqrt (+ (expt (/ x rx) 2) (expt (/ y ry) 2) (expt (/ z rz) 2))) 1f0))))))

(defun solid-box (hx hy hz &key (round 0f0))
  "A box with half-extents HX HY HZ, its edges rounded by ROUND."
  (let ((ex (- hx round)) (ey (- hy round)) (ez (- hz round)))
    (make-solid :distance (distance-lambda
                            (let ((qx (- (abs x) ex)) (qy (- (abs y) ey)) (qz (- (abs z) ez)))
                              (- (+ (sqrt (+ (expt (max qx 0f0) 2) (expt (max qy 0f0) 2) (expt (max qz 0f0) 2))) (min (max qx qy qz) 0f0)) round))))))

(defun solid-cylinder (radius half-height &key (round 0f0))
  "A cylinder along the Y axis, RADIUS wide and 2 x HALF-HEIGHT tall, centred on the origin."
  (let ((r (- radius round)) (h (- half-height round)))
    (make-solid :distance (distance-lambda
                            (let ((dx (- (sqrt (+ (* x x) (* z z))) r)) (dy (- (abs y) h)))
                              (- (+ (min (max dx dy) 0f0) (sqrt (+ (expt (max dx 0f0) 2) (expt (max dy 0f0) 2)))) round))))))

(defun solid-torus (major minor)
  "A ring in the XZ plane: MAJOR is the radius of its circle, MINOR the radius of its tube."
  (make-solid :distance (distance-lambda (let ((q (- (sqrt (+ (* x x) (* z z))) major))) (- (sqrt (+ (* q q) (* y y))) minor)))))

(defun solid-plane (nx ny nz &optional (offset 0f0))
  "Everything below the plane through the origin square to (NX NY NZ), pushed OFFSET along it: a floor to cut against."
  (multiple-value-bind (ux uy uz) (normalized nx ny nz)
    (make-solid :distance (distance-lambda (- (+ (* x ux) (* y uy) (* z uz)) offset)))))

(defun solid-round-cone (ax ay az bx by bz ra rb)
  "A capsule from A to B whose radius shrinks (or grows) from RA to RB: a tapering limb, a claw, a tail section, a horn."
  (let* ((bax (- bx ax)) (bay (- by ay)) (baz (- bz az)) (l2 (max 1f-9 (+ (* bax bax) (* bay bay) (* baz baz))))
         (rr (- ra rb)) (a2 (- l2 (* rr rr))) (il2 (/ 1f0 l2)))
    (if (<= a2 1f-6)                                          ; one end swallows the other: just the bigger ball
        (if (>= ra rb) (solid-move (solid-sphere ra) ax ay az) (solid-move (solid-sphere rb) bx by bz))
        (make-solid
     :distance (distance-lambda
                 (let* ((pax (- x ax)) (pay (- y ay)) (paz (- z az))
                        (yy (+ (* pax bax) (* pay bay) (* paz baz))) (zz (- yy l2))
                        (cx (- (* pax l2) (* bax yy))) (cy (- (* pay l2) (* bay yy))) (cz (- (* paz l2) (* baz yy)))
                        (x2 (+ (* cx cx) (* cy cy) (* cz cz))) (y2 (* yy yy l2)) (z2 (* zz zz l2))
                        (k (* (signum rr) rr rr x2)))
                   (cond ((> (* (signum zz) a2 z2) k) (- (* (sqrt (+ x2 z2)) il2) rb))
                         ((< (* (signum yy) a2 y2) k) (- (* (sqrt (+ x2 y2)) il2) ra))
                         (t (- (* (+ (sqrt (* x2 a2 il2)) (* yy rr)) il2) ra)))))))))

(defun solid-capsule (ax ay az bx by bz radius) (solid-round-cone ax ay az bx by bz radius radius))

;;; --- Joining ------------------------------------------------------------------------------------------------------------------

(defun smooth-min-2 (a b k)
  "The smaller of A and B with a rounded join K wide (polynomial smooth minimum)."
  (declare (type single-float a b k))
  (if (<= k 0f0) (min a b)
      (let ((h (/ (max (- k (abs (- a b))) 0f0) k))) (- (min a b) (* h h k 0.25f0)))))

(defun blend-colours (children distances-fn temperature &key (nearest #'min))
  "A colour function for a solid made of CHILDREN: at each point the children's colours are mixed with weights that fall off
exponentially with how far each one's own distance is from the winning one (TEMPERATURE wide); a child with no colour counts as white.
NEAREST says which distance wins (min for unions, max for intersections)."
  (when (some #'solid-colour children)
    (let ((tau (max 1f-4 temperature)))
      (lambda (x y z)
        (let* ((ds (funcall distances-fn x y z)) (best (reduce nearest ds)) (wsum 0f0) (r 0f0) (g 0f0) (b 0f0))
          (loop for child in children for d in ds
                do (let ((w (exp (max -30f0 (- (/ (abs (- d best)) tau))))))
                     (multiple-value-bind (cr cg cb) (solid-colour-at child x y z)
                       (incf wsum w) (incf r (* w cr)) (incf g (* w cg)) (incf b (* w cb)))))
          (values (/ r wsum) (/ g wsum) (/ b wsum)))))))

(defun distances-of (children) (lambda (x y z) (mapcar (lambda (c) (funcall (solid-distance c) x y z)) children)))

(defun combine (children blend fold nearest)
  (let ((fns (mapcar #'solid-distance children)) (k (float blend 1f0)))
    (make-solid :distance (distance-lambda
                            (let ((d (funcall (first fns) x y z)))
                              (dolist (f (rest fns) d) (setf d (funcall fold d (funcall f x y z) k)))))
                :colour (blend-colours children (distances-of children) (* 0.5f0 k) :nearest nearest))))

(defun solid-union (&rest solids) "The shapes together." (combine solids 0f0 #'smooth-min-2 #'min))
(defun solid-smooth-union (blend &rest solids)
  "The shapes together, melting into each other with a fillet BLEND wide where they meet (and their colours melting too)."
  (combine solids blend #'smooth-min-2 #'min))

(defun smooth-max-2 (a b k) (- (smooth-min-2 (- a) (- b) k)))
(defun solid-intersect (&rest solids) "Only where all the shapes overlap." (combine solids 0f0 #'smooth-max-2 #'max))
(defun solid-smooth-intersect (blend &rest solids) (combine solids blend #'smooth-max-2 #'max))

(defun complement-of (solid)
  (make-solid :distance (let ((f (solid-distance solid))) (distance-lambda (- (funcall f x y z)))) :colour (solid-colour solid)))

(defun solid-subtract (shape cutter &key (blend 0f0))
  "SHAPE with CUTTER bitten out of it (the cut face takes the cutter's colour, if it has one); BLEND rounds the rim of the cut."
  (combine (list shape (complement-of cutter)) blend #'smooth-max-2 #'max))
(defun solid-smooth-subtract (blend shape cutter) (solid-subtract shape cutter :blend blend))

;;; --- Moving ---------------------------------------------------------------------------------------------------------------------

(defun solid-warp (solid warp &key (lipschitz 1f0))
  "SOLID seen through WARP, a function (x y z) -> (values x y z) that says where each point of space is sampled from: a bend, a twist, a
swirl. LIPSCHITZ shrinks the distances by that factor where the warp stretches space (1 is right for rigid moves, 0.5 for a hard twist)."
  (let ((f (solid-distance solid)) (c (solid-colour solid)))
    (make-solid :distance (distance-lambda (multiple-value-bind (wx wy wz) (funcall warp x y z) (* lipschitz (funcall f wx wy wz))))
                :colour (and c (lambda (x y z) (multiple-value-bind (wx wy wz) (funcall warp x y z) (funcall c wx wy wz)))))))

(defun solid-move (solid dx dy dz)
  (solid-warp solid (lambda (x y z) (values (- x dx) (- y dy) (- z dz)))))

(defun unturn-point (x y z rx ry rz)
  "(values x y z) with the turn RX-then-RY-then-RZ undone: the point of the unturned shape that a turned shape sees at (x y z)."
  (let* ((c (cos (- rz))) (s (sin (- rz))) (x1 (- (* c x) (* s y))) (y1 (+ (* s x) (* c y)))          ; about Z
         (c (cos (- ry))) (s (sin (- ry))) (x2 (+ (* c x1) (* s z))) (z2 (+ (* (- s) x1) (* c z)))    ; about Y
         (c (cos (- rx))) (s (sin (- rx))) (y3 (- (* c y1) (* s z2))) (z3 (+ (* s y1) (* c z2))))      ; about X
    (values x2 y3 z3)))

(defun solid-turn (solid rx ry rz)
  "SOLID turned by RX about X, then RY about Y, then RZ about Z (radians), like MESH-TURN."
  (solid-warp solid (lambda (x y z) (unturn-point x y z rx ry rz))))

(defun solid-scale (solid factor)
  "SOLID scaled by FACTOR about the origin."
  (let ((f (solid-distance solid)) (c (solid-colour solid)) (inv (/ 1f0 factor)))
    (make-solid :distance (distance-lambda (* factor (funcall f (* x inv) (* y inv) (* z inv))))
                :colour (and c (lambda (x y z) (funcall c (* x inv) (* y inv) (* z inv)))))))

(defun solid-stretch (solid sx sy sz)
  "SOLID stretched by SX SY SZ along the axes (distances become approximate)."
  (solid-warp solid (lambda (x y z) (values (/ x sx) (/ y sy) (/ z sz))) :lipschitz (min sx sy sz)))

(defun solid-mirror (solid &optional (axis :x))
  "SOLID and its reflection across the plane square to AXIS, so only one half need be sculpted. Parts that cross the plane join up."
  (solid-warp solid (ecase axis (:x (lambda (x y z) (values (abs x) y z))) (:y (lambda (x y z) (values x (abs y) z))) (:z (lambda (x y z) (values x y (abs z)))))))

(defun solid-twist (solid rate)
  "SOLID twisted about the Y axis by RATE radians for each unit of height."
  (solid-warp solid (lambda (x y z) (let* ((a (* -1 rate y)) (c (cos a)) (s (sin a))) (values (- (* c x) (* s z)) y (+ (* s x) (* c z))))) :lipschitz 0.7f0))

(defun solid-bend (solid curvature)
  "SOLID bent about the Z axis: the Y axis curls toward +X with CURVATURE radians per unit of length."
  (solid-warp solid (lambda (x y z) (let* ((a (* -1 curvature x)) (c (cos a)) (s (sin a))) (values (- (* c x) (* s y)) (+ (* s x) (* c y)) z))) :lipschitz 0.7f0))

;;; --- Surfaces -------------------------------------------------------------------------------------------------------------------

(defun with-distance (solid fn)
  "A solid with the same colour as SOLID and distance (FN old-distance x y z)."
  (let ((f (solid-distance solid)))
    (make-solid :distance (distance-lambda (funcall fn (funcall f x y z) x y z)) :colour (solid-colour solid))))

(defun solid-round (solid radius) "SOLID fattened (or thinned, when negative) by RADIUS: every corner rounded off by it." (with-distance solid (lambda (d x y z) (declare (ignore x y z)) (- d radius))))
(defun solid-shell (solid thickness) "Only a skin THICKNESS thick, the inside hollowed out." (with-distance solid (lambda (d x y z) (declare (ignore x y z)) (- (abs d) (* 0.5f0 thickness)))))

(defun solid-displace (solid fn amount)
  "SOLID with its skin pushed in and out by AMOUNT x (FN x y z), FN being a function to about -1..1 (noise): rock, bark, scales, hammered metal."
  (with-distance solid (lambda (d x y z) (+ d (* amount (funcall fn x y z))))))

;;; --- Colour ---------------------------------------------------------------------------------------------------------------------

(defun solid-paint (solid paint)
  "SOLID coloured by PAINT (see painting.lisp), which is asked at each point of the skin with the surface normal; a paint's alpha lays it over
the colour the solid already has, so paints stack."
  (let ((old (solid-colour solid)))
    (make-solid :distance (solid-distance solid)
                :colour (lambda (x y z)
                          (multiple-value-bind (nx ny nz) (solid-gradient solid x y z 2f-3)
                            (multiple-value-bind (r g b a) (funcall paint x y z nx ny nz 0f0 0f0)
                              (multiple-value-bind (r0 g0 b0) (if old (funcall old x y z) (values 1f0 1f0 1f0))
                                (values (lerpf r0 r a) (lerpf g0 g a) (lerpf b0 b a)))))))))

(defun solid-tint (solid colour) "SOLID coloured COLOUR (a V4)." (solid-paint solid (paint-solid colour)))

;;; --- Chains: a limb through a list of joints -----------------------------------------------------------------------------------

(defun solid-chain (points radii &key (blend 0.05f0))
  "A smooth limb through POINTS (a list of V3 joints) whose thickness at each joint is the matching number in RADII: a union of tapering
capsules, melted at the joints by BLEND. Tails, arms, necks, tentacles, whiskers, roots."
  (apply #'solid-smooth-union blend
         (loop for (a b) on points for (ra rb) on radii while b
               collect (solid-round-cone (v3-x a) (v3-y a) (v3-z a) (v3-x b) (v3-y b) (v3-z b) ra rb))))

;;; --- Meshing: surface nets -----------------------------------------------------------------------------------------------------
;;;
;;; Sample the solid on a regular grid. Every grid cell the skin passes through gets ONE vertex (the average of the points where the skin
;;; crosses the cell's edges), and every grid edge the skin crosses gets one quad joining the four cells around it. The result is smooth,
;;; closed and needs no lookup tables; the winding is read off which end of the edge is inside.

(defun cell-edges ()
  "The 12 edges of a grid cell as (x y z axis): the corner each starts at and the axis it runs along."
  '((0 0 0 0) (0 1 0 0) (0 0 1 0) (0 1 1 0)
    (0 0 0 1) (1 0 0 1) (0 0 1 1) (1 0 1 1)
    (0 0 0 2) (1 0 0 2) (0 1 0 2) (1 1 0 2)))

(defun quad-cells (axis)
  "The four cells around a grid edge running along AXIS, as offsets from the edge's first sample, counter-clockwise about +AXIS."
  (ecase axis
    (0 '((0 -1 -1) (0 0 -1) (0 0 0) (0 -1 0)))
    (1 '((-1 0 -1) (-1 0 0) (0 0 0) (0 0 -1)))
    (2 '((-1 -1 0) (0 -1 0) (0 0 0) (-1 0 0)))))

(defun sample-grid (f x0 y0 z0 cell nx ny nz)
  "The distances of F at the (NX+1) x (NY+1) x (NZ+1) grid points spaced CELL apart from (X0 Y0 Z0), as one flat array with x varying fastest."
  (declare (type function f) (type fixnum nx ny nz) (type single-float x0 y0 z0 cell))
  (let ((samples (make-array (* (1+ nx) (1+ ny) (1+ nz)) :element-type 'single-float)) (n 0))
    (declare (type fixnum n))
    (dotimes (k (1+ nz) samples)
      (dotimes (j (1+ ny))
        (dotimes (i (1+ nx))
          (setf (aref samples n) (float (funcall f (+ x0 (* i cell)) (+ y0 (* j cell)) (+ z0 (* k cell))) 1f0))
          (incf n))))))

(defun grid-at (samples nx ny i j k) (aref samples (+ i (* (1+ nx) (+ j (* (1+ ny) k))))))

(defun net-cell-point (samples nx ny i j k)
  "(values x y z) in grid units: where, on average, the skin crosses the edges of cell (I J K); NIL if it misses the cell."
  (let ((sx 0f0) (sy 0f0) (sz 0f0) (crossings 0))
    (loop for (ox oy oz axis) in (cell-edges)
          do (let ((d0 (grid-at samples nx ny (+ i ox) (+ j oy) (+ k oz)))
                   (d1 (grid-at samples nx ny (+ i ox (if (= axis 0) 1 0)) (+ j oy (if (= axis 1) 1 0)) (+ k oz (if (= axis 2) 1 0)))))
               (unless (eq (minusp d0) (minusp d1))
                 (let ((along (/ d0 (- d0 d1))))
                   (incf sx (+ ox (if (= axis 0) along 0f0))) (incf sy (+ oy (if (= axis 1) along 0f0))) (incf sz (+ oz (if (= axis 2) along 0f0)))
                   (incf crossings)))))
    (when (plusp crossings) (values (+ i (/ sx crossings)) (+ j (/ sy crossings)) (+ k (/ sz crossings))))))

(defun net-vertices (samples nx ny nz)
  "(values ids points): POINTS lists the grid-unit position (x y z) of the vertex in each cell the skin passes through; IDS maps a cell's
flat index to its place in POINTS (or -1)."
  (let ((ids (make-array (* nx ny nz) :element-type 'fixnum :initial-element -1)) (points '()) (count 0))
    (dotimes (k nz)
      (dotimes (j ny)
        (dotimes (i nx)
          (multiple-value-bind (x y z) (net-cell-point samples nx ny i j k)
            (when x
              (setf (aref ids (+ i (* nx (+ j (* ny k))))) count)
              (push (list x y z) points) (incf count))))))
    (values ids (coerce (nreverse points) 'vector))))

(defun net-triangles (samples ids nx ny nz)
  "Triangles (a b c), as vertex numbers, for every grid edge the skin crosses: two for each, wound counter-clockwise seen from outside."
  (let ((triangles '()))
    (flet ((cell-id (i j k) (and (< -1 i nx) (< -1 j ny) (< -1 k nz) (let ((id (aref ids (+ i (* nx (+ j (* ny k))))))) (and (>= id 0) id)))))
      (dotimes (k (1+ nz))
        (dotimes (j (1+ ny))
          (dotimes (i (1+ nx))
            (dotimes (axis 3)
              (let ((i2 (+ i (if (= axis 0) 1 0))) (j2 (+ j (if (= axis 1) 1 0))) (k2 (+ k (if (= axis 2) 1 0))))
                (when (and (<= i2 nx) (<= j2 ny) (<= k2 nz)
                           (not (eq (minusp (grid-at samples nx ny i j k)) (minusp (grid-at samples nx ny i2 j2 k2)))))
                  (let ((quad (loop for (ox oy oz) in (quad-cells axis) collect (cell-id (+ i ox) (+ j oy) (+ k oz)))))
                    (when (every #'identity quad)
                      (destructuring-bind (a b c d) (if (minusp (grid-at samples nx ny i j k)) quad (reverse quad))
                        (push (list a b c) triangles) (push (list a c d) triangles)))))))))))
    (nreverse triangles)))

(defun solid-box-bounds (size bounds)
  "(x0 y0 z0 x1 y1 z1) from either BOUNDS or SIZE (a half-extent, or a list of three)."
  (or bounds (destructuring-bind (sx sy sz) (if (listp size) size (list size size size))
               (list (- sx) (- sy) (- sz) sx sy sz))))

(defvar *mobile-mesh-scale* (if (member :leaf-mobile-build *features*) .42f0 1f0))

(defun geo-solid (solid &key (size 1.5f0) bounds (resolution 48) (project t) (uv-scale 1f0) (key :solid))
  "Mesh SOLID. SIZE is the half-extent of the cube sampled around the origin (a number, or a list (sx sy sz)), or BOUNDS gives (x0 y0 z0 x1 y1 z1);
the shape has to fit inside with a cell to spare, or it comes out open where it leaves. RESOLUTION is how many cells span the longest side: more
makes finer detail and a heavier mesh. Vertices lie on the skin (PROJECT nudges each one onto it), normals are the skin's own gradient, vertex
colours are the solid's colour, and texture coordinates are a box projection with UV-SCALE repeats per unit. The mesh is closed and smooth;
for hard creases build it from primitives (GEO-BOX, GEO-EXTRUDE) instead."
  (when (< *mobile-mesh-scale* 1f0) (setf resolution (max 12 (round (* resolution *mobile-mesh-scale*)))))
  (destructuring-bind (x0 y0 z0 x1 y1 z1) (mapcar (lambda (v) (float v 1f0)) (solid-box-bounds size bounds))
    (let* ((cell (/ (max (- x1 x0) (- y1 y0) (- z1 z0)) resolution))
           (nx (max 2 (ceiling (- x1 x0) cell))) (ny (max 2 (ceiling (- y1 y0) cell))) (nz (max 2 (ceiling (- z1 z0) cell)))
           (samples (sample-grid (solid-distance solid) x0 y0 z0 cell nx ny nz)))
      (multiple-value-bind (ids points) (net-vertices samples nx ny nz)
        (flet ((world (point) (destructuring-bind (gx gy gz) point (values (+ x0 (* cell gx)) (+ y0 (* cell gy)) (+ z0 (* cell gz)))))
               (settle (x y z)                                ; one step along the gradient puts a vertex on the skin
                 (let ((d (funcall (solid-distance solid) x y z)))
                   (multiple-value-bind (gx gy gz) (solid-gradient solid x y z (* 0.25f0 cell))
                     (let ((step (clampf d (* -0.75f0 cell) (* 0.75f0 cell))))
                       (values (- x (* step gx)) (- y (* step gy)) (- z (* step gz))))))))
          (let ((mesh (collect-mesh key
                        (lambda (add-vertex add-triangle)
                          (loop for point across points
                                do (multiple-value-bind (x y z) (world point)
                                     (when project (multiple-value-setq (x y z) (settle x y z)))
                                     (multiple-value-bind (ux uy uz) (solid-gradient solid x y z (* 0.25f0 cell))
                                       (multiple-value-bind (r g b) (solid-colour-at solid x y z)
                                         (funcall add-vertex x y z ux uy uz 0f0 0f0 r g b 1f0)))))
                          (dolist (tri (net-triangles samples ids nx ny nz)) (apply add-triangle tri))))))
            (mesh-uv-box mesh :scale uv-scale)))))))
