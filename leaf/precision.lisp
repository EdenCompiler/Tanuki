;;;; precision.lisp — procedural precision parts and rich architectural detail.
;;;; Meshes remain renderer-independent, compact indexed geometry.
(in-package :leaf)
(export-api geo-annular-profile geo-toothed-wheel geo-fluted-column geo-masonry-panel)

(defun geo-annular-profile (profile &key (segments 64) (radial-scale (lambda (i a) (declare (ignore i a)) 1f0)) (key :annular-profile))
  "Revolve a CLOSED polygonal cross-section of (radius z) pairs about Z.
PROFILE ordered clockwise in the radius/Z plane; radius must stay positive.
RADIAL-SCALE(profile-index, angle) allows toothed or lobed rim sections while
preserving bore shape. Produces welded, closed geometry with sharp edges."
  (unless (and (>= (length profile) 3) (<= 3 segments 512)
               (every (lambda (p) (and (= (length p) 2) (plusp (first p)))) profile))
    (error "Annular profile requires 3+ positive-radius rings and 3..512 segments."))
  (let ((n (length profile)))
    (labels ((point (i j)
               (let* ((i (mod i n)) (a (* +tau+ (/ (float (mod j segments) 1f0) segments)))
                      (p (nth i profile)) (r (* (first p) (funcall radial-scale i a))))
                 (v3 (* r (cos a)) (* r (sin a)) (second p)))))
      (collect-mesh key
        (lambda (vertex triangle)
          (dotimes (i n)
            (dotimes (j segments)
              (let* ((p0 (point i j)) (p1 (point (1+ i) j))
                     (p2 (point (1+ i) (1+ j))) (p3 (point i (1+ j)))
                     (normal (v3-norm (v3-cross (v3- p1 p0) (v3- p3 p0))))
                     (ids (loop for p in (list p0 p1 p2 p3) for k below 4
                                collect (funcall vertex (v3-x p) (v3-y p) (v3-z p)
                                                 (v3-x normal) (v3-y normal) (v3-z normal)
                                                 (if (member k '(0 1)) (/ (float j 1f0) segments) (/ (float (1+ j) 1f0) segments))
                                                 (if (member k '(0 3)) 0f0 1f0)))))
                (funcall triangle (first ids) (second ids) (third ids))
                (funcall triangle (first ids) (third ids) (fourth ids))))))))))

(defun geo-toothed-wheel (&key (radius 1f0) (teeth 16) (root-ratio .82f0) (bore .27f0) (thickness .18f0) (bevel .025f0) (key :toothed-wheel))
  "Solid beveled gear with a true through-bore, tooth shoulders and tip flats.
Radii are world units. This is a visual/mechanical model, not a certified
manufacturing involute. 4 angular points per tooth keeps draw cost small."
  (unless (and (<= 6 teeth 96) (plusp radius) (<= .55 root-ratio .95)
               (< 0 bore (* radius root-ratio .7)) (> thickness (* 2 bevel)) (>= bevel 0))
    (error "Invalid gear dimensions."))
  (let* ((h (* .5f0 thickness))
         (bz (min bevel (* .2f0 thickness)))
         (inner (+ bore bz))
         ;; front inner -> front outer -> rear outer -> rear inner -> bore.
         (profile (list (list inner h) (list (- radius bz) h) (list radius (- h bz))
                        (list radius (+ (- h) bz)) (list (- radius bz) (- h))
                        (list inner (- h)) (list bore (+ (- h) bz)) (list bore (- h bz)))))
    (geo-annular-profile profile :segments (* 4 teeth) :key key
      :radial-scale (lambda (i a)
        (if (member i '(1 2 3 4))
            (let ((phase (mod (round (* 4 teeth (/ a +tau+))) 4)))
              (if (member phase '(0 3)) root-ratio 1f0))
            1f0)))))

(defun geo-fluted-column (&key (radius 1f0) (height 3f0) (flutes 12) (depth .10f0)
                               (taper .14f0) (steps 32) (segments 96) (key :fluted-column))
  "Closed, tapered column with continuous scalloped channels and molded ends.
Useful for stone columns, ribbed pipes and decorative architectural supports."
  (unless (and (plusp radius) (plusp height) (<= 3 flutes 48) (< 0 depth .38) (<= 0 taper .6))
    (error "Invalid fluted column dimensions."))
  (geo-flex-sweep (lambda (u) (values 0f0 (* height u) 0f0))
    (lambda (u a)
      (let* ((end (max (- 1f0 (smoothstep 0f0 .10f0 u)) (smoothstep .90f0 1f0 u)))
             (ring (+ (* .15f0 end) (* .03f0 (cos (* +tau+ 2f0 u)))))
             (r (* radius (- 1f0 (* taper u)) (+ 1f0 ring (* (- 1f0 end) (- depth) (+ .5f0 (* .5f0 (cos (* flutes a)))))))))
        (values (* r (cos a)) (* r (sin a)))))
    :steps steps :segments segments :key key))

(defun geo-masonry-panel (&key (width 4f0) (height 3f0) (brick-width .75f0) (brick-height .33f0)
                               (depth .12f0) (mortar .025f0) (bevel .014f0) (seed 17) (key :masonry-panel))
  "Actual staggered bevel-edged brick geometry. Boundary rows/bricks are
clipped to the exact panel dimensions. Vertex tones are seeded and can be
overridden by an instance material. No textures or foreign assets required."
  (unless (and (> width brick-width) (> height brick-height)
               (> brick-width (* 2 mortar)) (> brick-height (* 2 mortar))
               (plusp depth) (>= bevel 0)) (error "Invalid masonry dimensions."))
  (let ((parts nil) (rows (ceiling height brick-height)))
    (dotimes (row rows)
      (let* ((y0 (* row brick-height)) (y1 (min height (+ y0 brick-height)))
             (offset (if (oddp row) (* -.5f0 brick-width) 0f0)))
        (loop for col from 0 for x0 = (+ offset (* col brick-width))
              while (< x0 width)
              for lo = (max 0f0 x0) for hi = (min width (+ x0 brick-width))
              for w = (- hi lo mortar) for h = (- y1 y0 mortar)
              when (and (> w mortar) (> h mortar)) do
                (let* ((shade (+ .82f0 (* .17f0 (unit-float (hash2 (+ seed col) row)))))
                       (mesh (geo-box w h depth :radius (min bevel (* .20f0 (min w h depth))) :round-steps 2)))
                  (push (mesh-move (mesh-paint mesh (lambda (x y z nx ny nz u v)
                            (declare (ignore x y z nx ny nz u v)) (values shade (* shade .96f0) (* shade .92f0) 1f0)))
                            (- (* .5f0 (+ hi lo)) (* .5f0 width))
                            (- (* .5f0 (+ y0 y1)) (* .5f0 height)) 0f0) parts)))))
    (merge-meshes key (nreverse parts))))
