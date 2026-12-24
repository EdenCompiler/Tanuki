;;;; fxgeo.lisp — LAYER 3: the geometry of effects.
;;;;
;;;; Effects are not scenery. A slash of light is an arc, not a stretched cylinder; a shield is a shell with an edge that fades; a lightning
;;;; bolt is one branching ribbon, not thirty rods. This file is the part of Leaf that makes those shapes, and it takes three.js as its
;;;; reference: the generators carry three.js's names and parameters (RingGeometry, CircleGeometry, SphereGeometry with phi and theta
;;;; ranges, CylinderGeometry with two radii and open ends, TorusGeometry with an arc, TorusKnotGeometry, the polyhedra with their
;;;; DETAIL), and the lightning follows the vocabulary of three.js's LightningStrike example (straightness, ramification, sub-rays).
;;;;
;;;; Two families, drawn by two materials (see frame.lisp):
;;;;
;;;;   SURFACES   rings, discs, sectors, crescents, spheres, domes, shafts, tori, shards, crystals. They are ordinary meshes whose
;;;;              UV runs (around, across) and whose painted vertex ALPHA is the soft edge, so a ring fades at both rims and a dome
;;;;              fades toward the ground. Drawn by :SHELL, which adds a glowing rim, flowing light and a noisy dissolve.
;;;;
;;;;   RIBBONS    bolts, beams, helices, rays, trails. A ribbon is a line of points, two vertices to each. The NORMAL holds the
;;;;              line's tangent, UV is (along, side), and the painted ALPHA is the thickness there. The vertex shader pushes the
;;;;              two sides apart across the view, so a ribbon always faces the camera and is as wide as the instance asks, in world
;;;;              units, whichever way it points. Drawn by :ENERGY.
;;;;
;;;; Everything is build-time Lisp: pure functions from numbers to a MESH-DATA, made once when the game starts. Meshes are unit sized
;;;; (radius 1, length 1) and placed with the instance matrix, like the rest of the catalogue.
;;;;
;;;; Angles: a point at angle A around a ring is (cos A, y, sin A), so +Z is a quarter turn, and sweeping up from 0 turns toward +Z.

(in-package :leaf)

(export-api mesh-recolor edge-ramp
            fx-ring-mesh fx-circle-mesh fx-sector-mesh fx-sphere-mesh fx-cylinder-mesh fx-torus-mesh fx-plane-mesh fx-torus-knot-mesh
            fx-polyhedron-mesh fx-crystal-mesh fx-crescent-mesh fx-lane-mesh
            fx-volume-loft fx-volume-sweep fx-volume-meshes
            ribbon-mesh fx-ribbon-mesh fx-lightning-mesh fx-rays-mesh fx-wave-path fx-helix-path
            +fx-sector-half-angles+ fx-sector-key fx-mesh-catalogue fx-mesh-keys)

;;; --- Painting a mesh from its own surface --------------------------------------------------------------------------

(defun mesh-recolor (mesh paint &key (key (mesh-data-key mesh)))
  "PURE: MESH with its painted colour multiplied by (PAINT u v) -> (values r g b a), asked at every vertex with its UV. Paints stack, so
a mesh can be given a soft edge by one call and a tint by the next."
  (let* ((src (mesh-data-vertices mesh)) (dst (copy-seq src)))
    (loop for o from 0 below (length src) by +vertex-floats+
          do (multiple-value-bind (r g b a) (funcall paint (aref src (+ o 6)) (aref src (+ o 7)))
               (setf (aref dst (+ o 8)) (* (aref src (+ o 8)) r) (aref dst (+ o 9)) (* (aref src (+ o 9)) g)
                     (aref dst (+ o 10)) (* (aref src (+ o 10)) b) (aref dst (+ o 11)) (* (aref src (+ o 11)) a))))
    (make-mesh-data :key key :vertices dst :indices (mesh-data-indices mesh))))

(defun edge-ramp (x fade-low fade-high)
  "A soft edge: 0 at X = 0 and at X = 1, rising smoothly to 1 within FADE-LOW of the first and FADE-HIGH of the second. 0 turns a side off."
  (* (if (plusp fade-low) (smoothstep 0f0 fade-low x) 1f0)
     (if (plusp fade-high) (smoothstep 0f0 fade-high (- 1f0 x)) 1f0)))

(defun fade-alpha (mesh across fade-low fade-high)
  "MESH with its alpha fading at the ends of one UV axis (:u or :v)."
  (mesh-recolor mesh (lambda (u v) (values 1f0 1f0 1f0 (edge-ramp (if (eq across :u) u v) fade-low fade-high)))))

;;; --- Flat things: RingGeometry, CircleGeometry ---------------------------------------------------------------------

(defun fx-ring-mesh (key &key (inner 0.8f0) (outer 1f0) (theta-start 0f0) (theta-length +tau+) (segments 64) (rings 8) (fade 0.4f0))
  "three.js RingGeometry: a flat annulus in the XZ plane facing +Y, from radius INNER to OUTER, over THETA-LENGTH radians starting at
THETA-START (the default is all the way round). UV is (around 0..1, inner to outer 0..1); the alpha fades FADE of the way in from both rims,
so a thin ring is a soft line of light and not a hard-edged band. Make a number of RINGS across the band for that fade to have something to ride on."
  (fade-alpha (parametric-mesh key
                               (lambda (u v) (let ((a (+ theta-start (* u theta-length))) (r (lerpf inner outer v)))
                                               (values (* r (cos a)) 0f0 (* r (sin a)))))
                               segments rings :flip t)
              :v fade fade))

(defun fx-circle-mesh (key &key (theta-start 0f0) (theta-length +tau+) (segments 64) (rings 6) (fade 0.5f0))
  "three.js CircleGeometry: a filled disc (or a pie slice of one) of radius 1, fading only at its outer rim, so the middle stays lit."
  (fade-alpha (parametric-mesh key
                               (lambda (u v) (let ((a (+ theta-start (* u theta-length)))) (values (* v (cos a)) 0f0 (* v (sin a)))))
                               segments rings :flip t)
              :v 0f0 fade))

(defun fx-lane-mesh (key &key (across 6) (along 8) (fade 0.3f0))
  "A strip of ground for a line attack to land on: x from -1 to 1, z from 0 to 1, facing +Y. UV is (across, along). The alpha fades at both
long edges and at the far end, so a lane is a bar of light that melts into the dust, not a stencil."
  (mesh-recolor (parametric-mesh key (lambda (u v) (values (- (* 2f0 u) 1f0) 0f0 v)) across along)
                (lambda (u v) (values 1f0 1f0 1f0 (* (edge-ramp u fade fade) (edge-ramp v 0f0 fade))))))

(defparameter +fx-sector-half-angles+ '(0.15f0 0.3f0 0.45f0 0.6f0 0.75f0 0.9f0 1.05f0 1.2f0)
  "The half-angles (radians) fans come in. A fan the game asks for is drawn with the nearest one, so it needs only these meshes.")

(defun fx-sector-mesh (key half-angle &key (rings 6))
  "A pie slice of radius 1 centred on +Z and HALF-ANGLE either side of it: the floor under a cone attack or a breath."
  (fx-circle-mesh key :theta-start (- +half-pi+ half-angle) :theta-length (* 2f0 half-angle)
                      :segments (max 6 (ceiling (* 2f0 half-angle 14f0))) :rings rings))

(defun fx-sector-key (half-angle)
  "PURE: the catalogue key (:FX-SECTOR-0 ... :FX-SECTOR-7) of the fan nearest to HALF-ANGLE."
  (let ((best (loop with best = 0 for h in +fx-sector-half-angles+ for i from 0
                    when (< (abs (- h half-angle)) (abs (- (nth best +fx-sector-half-angles+) half-angle))) do (setf best i)
                    finally (return best))))
    (aref #(:fx-sector-0 :fx-sector-1 :fx-sector-2 :fx-sector-3 :fx-sector-4 :fx-sector-5 :fx-sector-6 :fx-sector-7) best)))

(defun fx-crescent-mesh (key &key (theta-length +pi+) (width 0.5f0) (horn 0.12f0) (segments 48) (rings 6))
  "A sword-trail: an arc of radius 1 in the XZ plane, centred on +Z, as long as THETA-LENGTH and fattest in the middle (WIDTH deep) where it is
cut from a crescent, running to a point at each end; HORN lifts the tips off the plane so it curls. UV is (along, across); the alpha climbs
along the arc, so the head is bright and the tail dissolves. Spin the instance about Y and the crescent sweeps through its own arc."
  (let ((mesh (parametric-mesh key
                               (lambda (u v)
                                 (let* ((a (+ (- +half-pi+ (* 0.5f0 theta-length)) (* u theta-length)))
                                        (w (* width (expt (max 0f0 (sin (* +pi+ u))) 0.8f0)))
                                        (r (lerpf (- 1f0 w) 1f0 v)))
                                   (values (* r (cos a)) (* horn (expt (abs (- (* 2f0 u) 1f0)) 3f0)) (* r (sin a)))))
                               segments rings :flip t)))
    (mesh-recolor mesh (lambda (u v) (values 1f0 1f0 1f0 (* (edge-ramp v 0.5f0 0.5f0) (lerpf 0.15f0 1f0 (expt u 1.4f0))))))))

;;; --- Round things: SphereGeometry, CylinderGeometry, TorusGeometry --------------------------------------------------

(defun fx-sphere-mesh (key &key (width-segments 32) (height-segments 16) (phi-start 0f0) (phi-length +tau+) (theta-start 0f0) (theta-length +pi+)
                             (fade-top 0f0) (fade-bottom 0f0))
  "three.js SphereGeometry: a sphere of radius 1, outward normals, swept PHI-LENGTH around the Y axis from PHI-START and THETA-LENGTH down from
THETA-START (0 is the top pole, pi the bottom): a hemisphere is theta 0..pi/2, a band is a slice of both. UV is (around, top to bottom);
FADE-TOP and FADE-BOTTOM fade the alpha toward those edges."
  (fade-alpha (parametric-mesh key
                               (lambda (u v) (let ((phi (+ phi-start (* u phi-length))) (theta (+ theta-start (* v theta-length))))
                                               (values (* (cos phi) (sin theta)) (cos theta) (* (sin phi) (sin theta)))))
                               width-segments height-segments :flip t)
              :v fade-top fade-bottom))

(defun fx-cylinder-mesh (key &key (radius-top 1f0) (radius-bottom 1f0) (height 1f0) (radial-segments 32) (height-segments 8) (open-ended t)
                               (theta-start 0f0) (theta-length +tau+) (fade-bottom 0f0) (fade-top 0f0))
  "three.js CylinderGeometry: from y = 0 (RADIUS-BOTTOM) up to y = HEIGHT (RADIUS-TOP). A top radius of 0 is a cone, a wide bottom and narrow top is a
shaft of light; OPEN-ENDED leaves out the caps; THETA-START and THETA-LENGTH take a wedge. UV is (around, bottom to top), and the alpha
fades toward either end so a shaft melts into the air at its top and its foot."
  (let* ((side (fade-alpha (parametric-mesh :side
                                            (lambda (u v) (let ((a (+ theta-start (* u theta-length))) (r (lerpf radius-bottom radius-top v)))
                                                            (values (* r (cos a)) (* v height) (* r (sin a)))))
                                            radial-segments height-segments)
                           :v fade-bottom fade-top))
         (cap (lambda (radius y up)
                (parametric-mesh :cap (lambda (u v) (let ((a (+ theta-start (* u theta-length)))) (values (* v radius (cos a)) y (* v radius (sin a)))))
                                 radial-segments 1 :flip up))))
    (if open-ended
        (mesh-rekey side key)
        (merge-meshes key (list side (funcall cap radius-top height t) (funcall cap radius-bottom 0f0 nil))))))

(defun fx-torus-mesh (key &key (radius 1f0) (tube 0.1f0) (radial-segments 12) (tubular-segments 64) (arc +tau+))
  "three.js TorusGeometry: a ring of major RADIUS lying in the XZ plane with a round section of radius TUBE, ARC radians of it (a full ring by default)."
  (parametric-mesh key
                   (lambda (u v) (let ((a (* u arc)) (b (* v +tau+)))
                                   (values (* (+ radius (* tube (cos b))) (cos a)) (* tube (sin b)) (* (+ radius (* tube (cos b))) (sin a)))))
                   tubular-segments radial-segments))

(defun fx-plane-mesh (key &key (width 1f0) (height 1f0) (width-segments 1) (height-segments 1))
  "three.js PlaneGeometry: a flat sheet in the XY plane facing +Z, from -WIDTH/2 to WIDTH/2 across and 0 to HEIGHT up; UV is (across, up)."
  (parametric-mesh key (lambda (u v) (values (* width (- u 0.5f0)) (* height v) 0f0)) width-segments height-segments :flip t))

(defun fx-torus-knot-mesh (key &key (radius 1f0) (tube 0.06f0) (tubular-segments 160) (radial-segments 6) (p 2) (q 3))
  "three.js TorusKnotGeometry: a tube of radius TUBE following the (P, Q) knot of major RADIUS, lying roughly flat in the XZ plane. (2 3) is the trefoil.
A knot is the one effect shape that looks complicated and costs one line."
  (flet ((path (u)
           (let* ((a (* u p +tau+)) (cs (cos (* (/ (float q 1f0) p) a))) (k (* radius (+ 2f0 cs) 0.5f0)))
             (values (* k (cos a)) (* radius (sin (* (/ (float q 1f0) p) a)) 0.5f0) (* k (sin a))))))
    (tube-mesh key #'path (constantly tube) :segments radial-segments :steps tubular-segments :caps nil)))

;;; --- Faceted things: the polyhedra ------------------------------------------------------------------------------------

(defun polyhedron-base (kind)
  "(values corners faces) of the starting solid, as vectors of (x y z) and lists of corner indices."
  (ecase kind
    (:tetrahedron (values '((1 1 1) (-1 -1 1) (-1 1 -1) (1 -1 -1)) '((2 1 0) (0 3 2) (1 3 0) (2 3 1))))
    (:octahedron (values '((1 0 0) (-1 0 0) (0 1 0) (0 -1 0) (0 0 1) (0 0 -1))
                         '((0 2 4) (0 4 3) (0 3 5) (0 5 2) (1 2 5) (1 5 3) (1 3 4) (1 4 2))))
    (:icosahedron (let ((tt (/ (+ 1f0 (sqrt 5f0)) 2f0)))
                    (values `((-1 ,tt 0) (1 ,tt 0) (-1 ,(- tt) 0) (1 ,(- tt) 0) (0 -1 ,tt) (0 1 ,tt) (0 -1 ,(- tt)) (0 1 ,(- tt))
                              (,tt 0 -1) (,tt 0 1) (,(- tt) 0 -1) (,(- tt) 0 1))
                            '((0 11 5) (0 5 1) (0 1 7) (0 7 10) (0 10 11) (1 5 9) (5 11 4) (11 10 2) (10 7 6) (7 1 8)
                              (3 9 4) (3 4 2) (3 2 6) (3 6 8) (3 8 9) (4 9 5) (2 4 11) (6 2 10) (8 6 7) (9 8 1))))))) 

(defun outward-corners (corners centre)
  "(values CORNERS NORMAL) for the triangle or polygon CORNERS (V3s), listed so that it winds counter-clockwise seen from the side away from CENTRE."
  (let* ((p (first corners)) (q (second corners)) (r (third corners)) (normal (v3-norm (v3-cross (v3- q p) (v3- r p))))
         (middle (v3* (reduce #'v3+ corners) (/ 1f0 (length corners)))))
    (if (minusp (v3-dot normal (v3- middle centre)))
        (values (reverse corners) (v3-neg normal))
        (values corners normal))))

(defun add-flat-face (add-vertex add-triangle corners centre colour-fn)
  "Add the polygon CORNERS as one flat-shaded face facing away from CENTRE. COLOUR-FN is (point) -> (values r g b a) for its painted colour."
  (multiple-value-bind (ordered normal) (outward-corners corners centre)
    (let ((base nil))
      (dolist (c ordered)
        (multiple-value-bind (r g b a) (funcall colour-fn c)
          (let ((index (funcall add-vertex (v3-x c) (v3-y c) (v3-z c) (v3-x normal) (v3-y normal) (v3-z normal)
                                (+ 0.5f0 (/ (atan (v3-z c) (v3-x c)) +tau+)) (/ (acos (clampf (v3-y c) -1f0 1f0)) +pi+) r g b a)))
            (unless base (setf base index)))))
      (loop for k from 1 below (1- (length ordered)) do (funcall add-triangle base (+ base k) (+ base k 1))))))

(defun fx-polyhedron-mesh (key kind &key (detail 0))
  "three.js PolyhedronGeometry: KIND (:tetrahedron :octahedron :icosahedron) with every edge cut into DETAIL + 1 pieces and every corner pushed out to the
unit sphere, flat shaded, so its facets catch the light separately: shards, gems, a cut stone. Triangles wind outward."
  (multiple-value-bind (corners faces) (polyhedron-base kind)
    (let ((points (map 'vector (lambda (c) (v3-norm (apply #'v3 (mapcar (lambda (x) (float x 1f0)) c)))) corners))
          (n (1+ detail)) (centre (v3 0f0 0f0 0f0)))
      (collect-mesh key
        (lambda (add-vertex add-triangle)
          (dolist (face faces)
            (destructuring-bind (a b c) (mapcar (lambda (i) (aref points i)) face)
              (flet ((at (i j) (v3-norm (v3+ a (v3+ (v3* (v3- b a) (/ (float i 1f0) n)) (v3* (v3- c a) (/ (float j 1f0) n)))))))
                (flet ((emit (&rest triangle) (add-flat-face add-vertex add-triangle triangle centre (lambda (p) (declare (ignore p)) (values 1f0 1f0 1f0 1f0)))))
                  (dotimes (i n)
                    (dotimes (j (- n i))
                      (emit (at i j) (at (1+ i) j) (at i (1+ j)))
                      (when (< j (- n i 1)) (emit (at (1+ i) j) (at (1+ i) (1+ j)) (at i (1+ j))))))))))))))) 

(defun fx-crystal-mesh (key &key (sides 6) (radius 0.3f0) (foot 0.2f0) (tip 0.3f0))
  "A crystal standing on the ground: a prism of SIDES facets and RADIUS, from y = 0 to y = 1, pointed at both ends (FOOT and TIP are how much of the
height each point takes up), flat shaded. It is lit like a stone and, drawn as light, shines like a gem. Darker at the foot, bright at the tip."
  (let ((top (- 1f0 tip)) (centre (v3 0f0 0.5f0 0f0)))
    (flet ((corner (i y) (let ((a (* +tau+ (/ (float i 1f0) sides)))) (v3 (* radius (cos a)) y (* radius (sin a)))))
           (shade (p) (let ((y (v3-y p))) (values (lerpf 0.55f0 1f0 y) (lerpf 0.55f0 1f0 y) (lerpf 0.6f0 1f0 y) 1f0))))
      (collect-mesh key
        (lambda (add-vertex add-triangle)
          (dotimes (i sides)
            (let ((j (mod (1+ i) sides)))
              (add-flat-face add-vertex add-triangle (list (corner i foot) (corner j foot) (corner j top) (corner i top)) centre #'shade)
              (add-flat-face add-vertex add-triangle (list (v3 0f0 0f0 0f0) (corner j foot) (corner i foot)) centre #'shade)
              (add-flat-face add-vertex add-triangle (list (v3 0f0 1f0 0f0) (corner i top) (corner j top)) centre #'shade))))))))

;;; --- Ribbons: lines that always face the camera -------------------------------------------------------------------------

(defun polyline-tangents (points)
  "Unit tangents along POINTS (a list of V3): the direction from the point before to the point after, one-sided at the ends."
  (let ((v (coerce points 'vector)))
    (loop for i below (length v)
          collect (v3-norm (v3- (aref v (min (1- (length v)) (1+ i))) (aref v (max 0 (1- i))))))))

(defun ribbon-mesh (key strips)
  "PURE: a mesh of camera-facing ribbons. Each strip in STRIPS is a list of (point thickness along shade): the centre line, how thick the ribbon is
there (0..1, times the instance's width), how far along it is (0..1, for the flowing light) and how bright. Every point becomes two vertices at the
same place with the line's tangent as their normal and UV (along, 0) and (along, 1); the :ENERGY vertex shader slides them apart."
  (collect-mesh key
    (lambda (add-vertex add-triangle)
      (dolist (strip strips)
        (let ((first-index nil))
          (loop for (p thickness along shade) in strip for tangent in (polyline-tangents (mapcar #'first strip))
                do (dotimes (side 2)
                     (let ((index (funcall add-vertex (v3-x p) (v3-y p) (v3-z p) (v3-x tangent) (v3-y tangent) (v3-z tangent) along side
                                           shade shade shade thickness)))
                       (unless first-index (setf first-index index)))))
          (dotimes (k (1- (length strip)))
            (let ((o (+ first-index (* 2 k))))
              (funcall add-triangle o (+ o 1) (+ o 2))
              (funcall add-triangle (+ o 1) (+ o 3) (+ o 2)))))))))

(defun fx-ribbon-mesh (key path &key (steps 24) (arc-length nil) (thickness (lambda (u) (declare (ignore u)) 1f0)))
  "One ribbon along PATH, a function u -> (values x y z) for u in 0..1, as thick as (THICKNESS u) at each point."
  (let ((path (if arc-length (arc-length-sampler path :samples (min 2048 (* 8 steps))) path)))
  (ribbon-mesh key (list (loop for i from 0 to steps
                               collect (let ((u (/ (float i 1f0) steps)))
                                         (list (multiple-value-bind (x y z) (funcall path u) (v3 x y z)) (funcall thickness u) u 1f0)))))))

(defun fx-wave-path (&key (amplitude 0.05f0) (waves 3f0) (phase 0f0))
  "A path for FX-RIBBON-MESH: a line from the origin up to (0 1 0) that weaves from side to side, pinned at both ends. A beam."
  (lambda (u) (let ((envelope (sin (* +pi+ u))) (a (+ phase (* waves +tau+ u))))
                (values (* amplitude envelope (sin a)) u (* amplitude envelope (cos (* 0.7f0 a)))))))

(defun fx-helix-path (&key (turns 2f0) (radius 1f0) (height 1f0))
  "A path for FX-RIBBON-MESH: a spiral of TURNS turns round the Y axis, climbing HEIGHT. Healing light, a screw of wind."
  (lambda (u) (let ((a (* turns +tau+ u))) (values (* radius (cos a)) (* height u) (* radius (sin a))))))

;;; --- Lightning ------------------------------------------------------------------------------------------------------------

(defun noise-signed (seed i k)
  "A repeatable number in -1..1 for the lattice point (SEED, I, K)."
  (- (* 2f0 (unit-float (hash2 (+ (* 7919 seed) i) k))) 1f0))

(defun bolt-strand (origin direction length &key seed segments straightness depth branches thickness u-start)
  "Every strip of one strand of lightning and of the strands that fork from it. A strand is SEGMENTS straight pieces from ORIGIN along DIRECTION for
LENGTH, thrown sideways by (1 - STRAIGHTNESS) of its length and pinned at both ends. It forks BRANCHES times between a quarter and three quarters of
the way along; each fork leans away at a random bearing, is shorter, thinner and crookeder, and may fork again while DEPTH lasts."
  (let* ((side-a (any-perpendicular direction)) (side-b (v3-cross direction side-a)) (amp (* (- 1f0 straightness) 0.5f0 length))
         (points (loop for i from 0 to segments
                       collect (let* ((u (/ (float i 1f0) segments)) (pin (expt (max 0f0 (sin (* +pi+ u))) 0.7f0)))
                                 (v3+ (v3+ origin (v3* direction (* length u)))
                                      (v3+ (v3* side-a (* amp pin (noise-signed seed i 1))) (v3* side-b (* amp pin (noise-signed seed i 2))))))))
         (strip (loop for p in points for i from 0
                      collect (let ((u (/ (float i 1f0) segments)))
                                (list p (* thickness (if (plusp depth) (lerpf 1f0 0.35f0 (expt u 1.5f0)) (- 1f0 (expt u 0.8f0)))) (+ u-start (* 0.4f0 u)) (if (plusp depth) 1f0 0.8f0))))))
    (cons strip
          (loop for k below branches
                append (let* ((u (+ 0.25f0 (* 0.5f0 (/ (+ k (* 0.5f0 (1+ (noise-signed seed k 3)))) (max 1 branches)))))
                              (i (round (* u segments))) (from (nth i points))
                              (bearing (* +tau+ (unit-float (hash2 (+ (* 31 seed) k) 4)))) (lean (+ 0.45f0 (* 0.5f0 (unit-float (hash2 (+ (* 31 seed) k) 5)))))
                              (dir (v3-norm (v3+ (v3* direction (cos lean)) (v3* (v3+ (v3* side-a (cos bearing)) (v3* side-b (sin bearing))) (sin lean)))))
                              (reach (* length (+ 0.28f0 (* 0.2f0 (unit-float (hash2 (+ (* 31 seed) k) 6)))))))
                         (bolt-strand from dir reach :seed (+ seed 11 (* 5 k)) :segments (max 3 (floor segments 3)) :straightness (* 0.8f0 straightness)
                                                     :depth (1- depth) :branches (if (> depth 1) (floor branches 2) 0) :thickness (* 0.7f0 thickness)
                                                     :u-start (+ u-start (* 0.4f0 u))))))))

(defun fx-lightning-mesh (key &key (seed 1) (segments 12) (straightness 0.7f0) (branches 3) (depth 1))
  "One bolt of lightning as a single mesh of ribbons, from the origin to (0 1 0): three.js's LightningStrike, frozen at one instant. STRAIGHTNESS
(0..1) is how little the main path wanders, BRANCHES how many forks leave it, DEPTH how many generations of forking there are (the forks of
forks). The seed makes the shape: the game keeps a few seeds and cycles them, and the bolt flickers."
  (ribbon-mesh key (bolt-strand (v3 0f0 0f0 0f0) (v3 0f0 1f0 0f0) 1f0 :seed seed :segments segments :straightness straightness :depth depth
                                                                      :branches branches :thickness 1f0 :u-start 0f0)))

(defun fx-rays-mesh (key &key (count 14) (inner 0.25f0) (outer 1f0) (seed 3))
  "A starburst: COUNT tapering rays pointing evenly over the whole sphere (spread by the golden angle) and a little crooked, running from radius INNER
to OUTER. Fat at the root, a point at the tip, they flash out of a hit."
  (ribbon-mesh key
               (loop for i below count
                     collect (let* ((y (- 1f0 (* 2f0 (/ (+ i 0.5f0) count)))) (r (sqrt (max 0f0 (- 1f0 (* y y))))) (a (* i 2.399963f0))
                                    (dir (v3 (* r (cos a)) y (* r (sin a)))) (length (lerpf 0.6f0 1f0 (unit-float (hash2 seed i)))))
                               (loop for k from 0 to 3
                                     collect (let ((u (/ (float k 1f0) 3)))
                                               (list (v3* dir (lerpf inner (* outer length) u)) (- 1f0 (expt u 1.3f0)) u 1f0)))))))

;;; --- Hand-painted spell silhouettes -------------------------------------------------------------
(defun fx-brush-circle-mesh (key)
  "Uneven calligraphic stroke with tapered edges and intentional gaps."
  (mesh-recolor
   (parametric-mesh key
     (lambda (u v)
       (let* ((a (* +tau+ u))
              (w (+ .035f0 (* .022f0 (sin (+ (* a 5f0) .4f0))) (* .013f0 (sin (* a 13f0)))))
              (r (+ 1f0 (* .012f0 (sin (* a 7f0))) (* w (- (* 2f0 v) 1f0)))))
         (values (* r (cos a)) 0f0 (* r (sin a)))))
     72 3 :flip t)
   (lambda (u v)
     (let* ((a (* +tau+ u)) (gap (smoothstep -.94f0 -.65f0 (cos (* 4f0 a)))))
       (values 1f0 .93f0 .87f0 (* gap (edge-ramp v .35f0 .35f0)))))))

(defun fx-water-crown-mesh (key)
  "An open rising sheet, scalloped like a painted splash, not a sphere."
  (mesh-recolor
   (parametric-mesh key
     (lambda (u v)
       (let* ((a (* +tau+ u))
              (crest (+ .12f0 (* .16f0 (+ 1f0 (sin (* 7f0 a)))) (* .09f0 (sin (* 11f0 a)))))
              (r (+ .42f0 (* .66f0 v) (* .055f0 (sin (* 6f0 a)) v))))
         (values (* r (cos a)) (* (+ .20f0 crest) (expt v 1.6f0)) (* r (sin a)))))
     48 6 :flip t)
   (lambda (u v)
     (declare (ignore u))
     (values (lerpf .17f0 .85f0 v) (lerpf .59f0 1f0 v) 1f0
             (* .85f0 (edge-ramp v .18f0 .14f0))))))

(defun fx-comet-stroke (key &optional (turns 0.75f0))
  "Open rising calligraphic spiral, with a broad head and a pointed tail."
  (fx-ribbon-mesh key
    (lambda (u)
      (let* ((a (* +tau+ turns u)) (r (lerpf .46f0 1f0 u)))
        (values (* r (cos a)) (* .68f0 u u) (* r (sin a)))))
    :steps 30 :thickness (lambda (u) (* (sin (* +pi+ u)) (+ .25f0 (* .75f0 u))))))

(defun fx-flame-tongue-mesh (key)
  "Curved tapered flame stroke; camera-facing ribbon with a pointed tip."
  (fx-ribbon-mesh key
    (lambda (u) (values (* .24f0 (sin (* +tau+ u)) u) u (* .12f0 (sin (* +pi+ u)))))
    :steps 18 :thickness (lambda (u) (* (sin (* +pi+ u)) (- 1f0 (* .68f0 u))))))

(defun fx-snow-sigil-mesh (key)
  "Six-fold ice rune, three branches per arm. Only 18 short ribbon strips."
  (ribbon-mesh key
    (loop for k below 6
          for a = (* (/ +tau+ 6f0) k)
          for dir = (v3 (cos a) 0f0 (sin a))
          append
          (cons (list (list (v3* dir .13f0) .65f0 0f0 1f0)
                      (list (v3* dir .62f0) 1f0 .6f0 1f0)
                      (list dir .12f0 1f0 1f0))
                (loop for sign in '(-1f0 1f0)
                      collect (let ((p (v3* dir .66f0))
                                    (b (+ a (* sign .72f0))))
                                (list (list p .75f0 0f0 1f0)
                                      (list (v3+ p (v3 (* .28f0 (cos b)) 0f0 (* .28f0 (sin b)))) .12f0 1f0 1f0))))))))

(defun fx-inkstorm-meshes ()
  (list (fx-brush-circle-mesh :fx-brush-circle)
        (fx-water-crown-mesh :fx-water-crown)
        (fx-comet-stroke :fx-comet-stroke)
        (fx-comet-stroke :fx-vortex-stroke 1.5f0)
        (fx-flame-tongue-mesh :fx-flame-tongue)
        (fx-snow-sigil-mesh :fx-snow-sigil)))

;;; --- Volumetric spell modelling --------------------------------------------------
;; The following are ordinary indexed 3D surfaces, with spatial normals, not
;; camera-facing ribbons. Each mesh is built once and shared by all instances.
(defun fx-volume-loft (key profile &key (segments 20) (levels 18))
  "Loft a shaped volume around Y. PROFILE (u, height) returns radius-X,
radius-Z and center X/Z components. Zero-width end sections close the surface."
  (parametric-mesh key
    (lambda (u v)
      (multiple-value-bind (rx rz cx cz) (funcall profile u v)
        (let ((a (* +tau+ u)))
          (values (+ cx (* rx (cos a))) v (+ cz (* rz (sin a)))))))
    segments levels))

(defun fx-volume-sweep (key path radius &key (segments 10) (steps 18) (flatten 1f0))
  "Sweep an elliptical tube along a parametric centerline (V3). A local
orthonormal frame follows the path; radii may taper at both ends. This creates
a view-independent cross-section and normals suitable for lighting."
  (parametric-mesh key
    (lambda (u v)
      (let* ((eps .002f0) (p (funcall path v))
             (tangent (v3-norm (v3- (funcall path (min 1f0 (+ v eps)))
                                      (funcall path (max 0f0 (- v eps))))))
             (reference (if (> (abs (v3-z tangent)) .93f0) (v3 1 0 0) (v3 0 0 1)))
             (a (v3-norm (v3-cross tangent reference)))
             (b (v3-norm (v3-cross a tangent)))
             (angle (* +tau+ u)) (r (funcall radius v))
             (q (v3+ p (v3+ (v3* a (* r (cos angle))) (v3* b (* r flatten (sin angle)))))))
        (values (v3-x q) (v3-y q) (v3-z q))))
    segments steps))

(defun fx-flame-volume (key phase)
  "Slender, asymmetrical flame with a broad root, waists and a sharp swept
tip. The small lobes are sculpted rather than unrelated blobs; vertex motion
in the spell shader will smoothly bend the tip."
  (fx-volume-loft key
    (lambda (u h)
      (let* ((a (* +tau+ u))
             (envelope (* (expt (max 0f0 (sin (* +pi+ h))) .52f0)
                          (expt (max 0f0 (- 1f0 h)) .65f0)))
             (waist (+ .74f0 (* .16f0 (sin (+ (* 11f0 h) phase)))
                            (* .10f0 (cos (+ (* 3f0 a) (* 8f0 h) phase)))))
             (r (* .49f0 envelope waist))
             (bend (* h h (+ .18f0 (* .10f0 (sin phase))))))
        (values (* r (+ 1f0 (* .12f0 (cos (* 2f0 a)))))
                (* r .60f0 (+ 1f0 (* .14f0 (sin (+ (* 3f0 a) (* 9f0 h))))))
                (* bend (sin (+ phase (* 3.5f0 h))))
                (* bend (cos (+ phase (* 3f0 h)))))))
    :segments 24 :levels 24))

(defun fx-droplet-volume (key &optional (tail .0f0))
  (fx-volume-loft key
    (lambda (u h)
      (declare (ignore u))
      (let ((r (* .39f0 (expt (max 0f0 (sin (* +pi+ h))) .8f0) (- 1.22f0 (* .83f0 h)))))
        (values r r (* tail h h) 0f0)))))

(defun water-crest-height (a)
  (+ .42f0 (* .37f0 (expt (+ .5f0 (* .5f0 (sin (+ (* 4f0 a) .7f0)))) 1.18f0))
     (* .09f0 (sin (+ (* 7f0 a) 1.3f0)))))
(defun water-crest-radius (a) (+ 1.06f0 (* .055f0 (sin (+ (* 4f0 a) 2.7f0)))))

(defun fx-wave-volume (key)
  "Connected splash crown: an outward sheet with a curling irregular lip.
A cross-section travels up its exterior and down its interior, joining
both at the root and rim. No tubes or interlocked spiral noodles."
  (mesh-recolor
    (parametric-mesh key
      (lambda (u v)
        (let* ((a (* +tau+ u)) (cross (* +tau+ v))
               (h (* .5f0 (- 1f0 (cos cross))))
               (thick (* .039f0 (sin cross)))
               (crest (water-crest-height a))
               (r (+ .19f0 (* .76f0 h) (* .13f0 (sin (* +pi+ h)))
                     (* .11f0 (expt h 6f0)) thick
                     (* .055f0 h (sin (+ (* 4f0 a) 2.7f0)))))
               (y (+ .018f0 (* crest (expt h 1.64f0)) (* .02f0 (sin cross)))))
          (values (* r (cos a)) y (* r (sin a)))))
      64 18)
    (lambda (u v)
      (let* ((h (* .5f0 (- 1f0 (cos (* +tau+ v)))))
             (crest (smoothstep .86f0 .99f0 h))
             (patch (+ .9f0 (* .1f0 (sin (* 18f0 u))))))
        (values (lerpf .28f0 .92f0 (* crest patch))
                (lerpf .73f0 1f0 crest) 1f0 (lerpf .92f0 .62f0 crest))))))

(defun fx-water-foam-lip (key)
  "Foam clings to the real crown's crest, in uneven short segments.
Its geometry uses exactly the crown's height/radius functions."
  (mesh-recolor
    (parametric-mesh key
      (lambda (u v)
        (let* ((a (* +tau+ u)) (b (* +tau+ v))
               (r (+ (water-crest-radius a) (* .018f0 (cos b))))
               (height (+ .018f0 (water-crest-height a) (* .022f0 (sin b)))))
          (values (* r (cos a)) height (* r (sin a)))))
      64 8)
    (lambda (u v)
      (declare (ignore v))
      (values .90f0 1f0 1f0 (* .95f0 (smoothstep -.62f0 -.28f0 (sin (+ (* +tau+ 6f0 u) .55f0))))))))

(defun fx-vapor-volume (key)
  ;; Single connected lobed body, not a string of fog billboards.
  (fx-volume-loft key
    (lambda (u h)
      (let* ((a (* +tau+ u)) (r (* .63f0 (max 0f0 (sin (* +pi+ h)))))
             (l (+ 1f0 (* .19f0 (sin (+ (* 4f0 a) (* 10f0 h))))
                       (* .12f0 (cos (+ (* 7f0 a) (* 16f0 h)))))))
        (values (* r l) (* r l) (* .18f0 (sin (* 7f0 h)) h) (* .10f0 (cos (* 7f0 h)) h))))))

(defun fx-pool-volume (key)
  ;; Closed shallow irregular puddle: radial surface and underside share rim.
  (parametric-mesh key
    (lambda (u v)
      (let* ((a (* +tau+ u)) (r (* (sin (* +pi+ v)) (+ .88f0 (* .10f0 (sin (* 5f0 a)))
                                                           (* .05f0 (cos (* 9f0 a))))))
             (y (* .07f0 (cos (* +pi+ v)))))
        (values (* r (cos a)) (+ .07f0 y (* .016f0 (sin (* 12f0 r)) (sin (* +pi+ v))))
                (* r (sin a)))))
    40 14 :flip t))

(defun fx-ice-spire-cluster (key)
  ;; Seven individually faceted crystal prisms share one static batch.
  (merge-meshes key
    (loop for i below 7
          for a = (* i 2.399963f0)
          for length = (if (zerop i) 1.0f0 (+ .38f0 (* .42f0 (unit-float (hash2 i 19)))))
          for r = (if (zerop i) 0f0 .34f0)
          collect (mesh-transform (fx-crystal-mesh :ice-fragment :sides (if (zerop i) 6 5)
                                                   :radius .26f0 :foot .12f0 :tip .37f0)
                      (mat4-trs (v3 (* r (cos a)) 0 (* r (sin a)))
                                (quat-axis-angle (v3 (- (sin a)) 0 (cos a)) (if (zerop i) 0f0 .34f0))
                                (v3 length length length))))))

(defun fx-bolt-volume-path (key seed)
  ;; Each branch is a short irregular solid tube, merged into ONE mesh.
  (labels ((zig (v amp phase)
             (let* ((q (* 9f0 v)) (i (floor q)) (f (- q i))
                    (x0 (- (* 2f0 (unit-float (hash2 (+ seed i) phase))) 1f0))
                    (x1 (- (* 2f0 (unit-float (hash2 (+ seed i 1) phase))) 1f0)))
               (* amp (sin (* +pi+ v)) (lerpf x0 x1 f))))
           (main (v) (v3 (zig v .14f0 11) v (zig v .12f0 29))))
    (merge-meshes key
      (cons (fx-volume-sweep :main #'main (lambda (v) (* .034f0 (+ .25f0 (* .75f0 (sin (* +pi+ v))))))
                             :segments 8 :steps 36)
            (loop for i below 3
                  for h = (+ .23f0 (* .22f0 i)) for p = (main h)
                  for a = (+ (* seed .37f0) (* i 2.1f0))
                  collect
                  (let ((base p) (angle a))
                    (fx-volume-sweep :branch
                      (lambda (v) (v3+ base (v3 (* (cos angle) .34f0 v) (* v .22f0)
                                                 (+ (* (sin angle) .34f0 v) (zig v .06f0 53)))))
                      (lambda (v) (* .020f0 (- 1f0 v))) :segments 6 :steps 12)))))))

(defun fx-wind-ribbon-volume (key)
  (fx-volume-sweep key
    (lambda (v)
      (let* ((a (* 4.6f0 v)) (r (+ .12f0 (* .82f0 (expt v 1.42f0)))))
        (v3 (* r (cos a)) v (* r (sin a)))))
    (lambda (v) (* .115f0 (expt (max 0f0 (sin (* +pi+ v))) .54f0)))
    :segments 12 :steps 34 :flatten .50f0))

(defun fx-leaf-volume (key)
  (mesh-recolor (fx-volume-loft key
    (lambda (u h)
      (let ((r (* .45f0 (expt (max 0f0 (sin (* +pi+ h))) .82f0))))
        (values r (* .13f0 r) (* .14f0 h h) (* .21f0 h h))))
    :segments 12 :levels 16)
    (lambda (u h) (values (lerpf .40f0 .83f0 h) 1f0 (+ .30f0 (* .18f0 (sin (* +tau+ u)))) 1f0))))
(defun fx-volume-meshes ()
  (append (list (fx-flame-volume :fx-volume-flame-a 0f0) (fx-flame-volume :fx-volume-flame-b 2.1f0)
                (fx-droplet-volume :fx-volume-droplet) (fx-droplet-volume :fx-volume-comet .14f0)
                (fx-wave-volume :fx-volume-wave) (fx-water-foam-lip :fx-water-foam) (fx-vapor-volume :fx-volume-vapor)
                (fx-pool-volume :fx-volume-pool) (fx-ice-spire-cluster :fx-volume-ice)
                (fx-leaf-volume :fx-volume-leaf) (fx-polyhedron-mesh :fx-volume-ward :icosahedron :detail 0)
                (fx-wind-ribbon-volume :fx-volume-wind))
          (loop for i below 3 collect (fx-bolt-volume-path (intern (format nil "FX-VOLUME-BOLT-~D" i) :keyword) (+ 31 (* i 23))))))

;;; --- The catalogue ----------------------------------------------------------------------------------------------------------

(defun fx-meshes ()
  "Every effect mesh, as a list of MESH-DATA."
  (append
   (fx-inkstorm-meshes)
   (fx-volume-meshes)
   (list (fx-ring-mesh :fx-ring :inner 0.84f0) (fx-ring-mesh :fx-ring-thin :inner 0.94f0) (fx-ring-mesh :fx-ring-wide :inner 0.55f0)
         (fx-ring-mesh :fx-arc :inner 0.8f0 :theta-length +pi+ :segments 32)
         (fx-circle-mesh :fx-disc) (fx-lane-mesh :fx-lane)
         (fx-lane-mesh :fx-calligraphy-stroke :across 2 :along 4 :fade .20f0)
         (fx-crescent-mesh :fx-crescent) (fx-crescent-mesh :fx-crescent-wide :theta-length (* 1.4f0 +pi+) :width 0.7f0 :horn 0.2f0)
         (fx-sphere-mesh :fx-orb) (fx-sphere-mesh :fx-dome :theta-length +half-pi+ :height-segments 12 :fade-bottom 0.4f0)
         (fx-cylinder-mesh :fx-shaft :radius-top 0.5f0 :fade-bottom 0.15f0 :fade-top 0.5f0)
         (fx-cylinder-mesh :fx-column :fade-bottom 0.1f0 :fade-top 0.35f0)
         (fx-torus-mesh :fx-torus :tube 0.05f0) (fx-torus-knot-mesh :fx-knot :radius 1f0 :tube 0.035f0)
         (fx-polyhedron-mesh :fx-tetra :tetrahedron) (fx-polyhedron-mesh :fx-octa :octahedron) (fx-polyhedron-mesh :fx-ico :icosahedron :detail 1)
         (fx-crystal-mesh :fx-crystal) (fx-crystal-mesh :fx-crystal-fat :sides 5 :radius 0.42f0 :foot 0.12f0 :tip 0.22f0)
         (fx-ribbon-mesh :fx-helix (fx-helix-path :turns 2.2f0 :radius 1f0 :height 1f0) :arc-length t :steps 48
                         :thickness (lambda (u) (* (sin (* +pi+ u)) 0.9f0)))
         (fx-rays-mesh :fx-rays))
   (loop for i below 3 collect (fx-ribbon-mesh (intern (format nil "FX-BEAM-~D" i) :keyword)
                                               (fx-wave-path :amplitude (+ 0.03f0 (* 0.012f0 i)) :waves (+ 2.5f0 i) :phase (* 2.1f0 i)) :steps 28
                                               :thickness (lambda (u) (+ 0.55f0 (* 0.45f0 (sin (* +pi+ u)))))))
   (loop for i below 6 collect (fx-lightning-mesh (intern (format nil "FX-BOLT-~D" i) :keyword) :seed (+ 1 (* 13 i))
                                                  :segments (+ 10 (mod i 3)) :straightness (+ 0.62f0 (* 0.03f0 (mod i 4))) :branches (+ 2 (mod i 3))))
   (loop for i below 3 collect (fx-lightning-mesh (intern (format nil "FX-FORK-~D" i) :keyword) :seed (+ 200 (* 7 i)) :segments 6 :straightness 0.6f0
                                                  :branches 0 :depth 0))
   (loop for half in +fx-sector-half-angles+ for i from 0
         collect (fx-sector-mesh (intern (format nil "FX-SECTOR-~D" i) :keyword) half))))

(defun fx-mesh-catalogue ()
  "PURE: map effect mesh keys. Older mobile caches remain usable; append
   newly introduced brush geometry if the baked R46 group lacks it."
  (let ((group (with-baked-mesh-group :fx-meshes (fx-meshes))))
    (unless (find :fx-calligraphy-stroke group :key #'mesh-data-key)
      (setf group (cons (fx-lane-mesh :fx-calligraphy-stroke :across 2 :along 4 :fade .20f0) group)))
    (pmap-from-alist (mapcar (lambda (m) (cons (mesh-data-key m) m)) group))))

(defun fx-mesh-keys ()
  "PURE: the keys of the effect meshes, in the order they are made."
  (mapcar #'mesh-data-key (fx-meshes)))
