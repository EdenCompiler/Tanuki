;;;; terrain.lisp — the land: a pure height function, its mesh, and the regions that shape it.
;;;;
;;;; The analytical terrain generator uses SITES (flat spots for shrines
;;;; and depressions for ponds) and REGIONS (marsh, dunes, peaks). The mesh
;;;; samples that function once. Collision then reads the exact rendered
;;;; triangle planes, except where authored solid pavement stands above
;;;; the recessed ruin foundations. Scenery (flora.lisp) comes from a seeded pure RNG: same seed,
;;;; same world, no global random state.
;;;;
;;;; The land is a great basin. The Hollow lies at its middle, ringed by a low lip with a pass to each far region,
;;;; and the whole thing is closed in by mountains at the edge of the map.

(in-package :tanuki)

(defvar *world-generation-cell-step* nil)
(defparameter *terrain-size* 3600.0 "Width of the square the terrain mesh covers, centred on the origin.")
(defparameter *water-level* -1.5)

(defparameter +side-region-ids+ '(:moon-dojo)
  "Regions that are not on the valley's map: only a mode of the game goes there (the duel). The Hollow opens no pass toward them
and exploring never counts them.")

(define-record site
  "A place where the land is shaped: flat inside RADIUS, blending back to the hills over RAMP."
  (x 0.0 :type single-float) (z 0.0 :type single-float) (radius 10.0 :type single-float)
  (ramp 8.0 :type single-float) (height 0.0 :type single-float))

(define-record terrain
  (height-fn nil :type function) (visual-height-fn nil) (road-plan :legacy) (road-grid nil) (mesh nil) (render-tiles nil) (sites '()) (regions '()) (size 3600.0 :type single-float))

(defun world-radius (terrain)
  "How far from the middle the tanuki may walk: the foot of the mountains that close the map in."
  (- (* 0.5 (terrain-size terrain)) 18.0))

;;; --- Regions -------------------------------------------------------------------------------------------------

(defun region-distance (region x z)
  (sqrt (+ (expt (- x (region-x region)) 2) (expt (- z (region-z region)) 2))))

(defun region-weight (region x z)
  "How much REGION shapes the ground at (X, Z): 1 near its heart, falling smoothly to 0 at its edge."
  (- 1.0 (smoothstep (* 0.45 (region-radius region)) (region-radius region) (region-distance region x z))))

(defun region-at (regions x z)
  "The region that encloses (X, Z) most deeply, or NIL out in the wilds between them."
  (let ((best nil) (best-depth 1.0))
    (dolist (r regions best)
      (let ((depth (/ (region-distance r x z) (region-radius r))))
        (when (< depth best-depth) (setf best r best-depth depth))))))

(defun region-shape (regions x z)
  "PURE: (values lift hills ridge swell u v) at (X, Z): every region's character, weighted by how near its heart
the point lies, blended into the plain hills (lift 0, hills 1, ridge 1) and meadow ground (u v = 0 0)."
  (let ((lift 0.0) (hills 1.0) (ridge 1.0) (swell 0.0) (u 0.0) (v 0.0))
    (dolist (r regions)
      (let ((w (region-weight r x z)))
        (when (> w 0.0)
          (incf lift (* w (region-lift r)))
          (incf hills (* w (- (region-hills r) 1.0)))
          (incf ridge (* w (- (region-ridge r) 1.0)))
          (incf swell (* w (region-swell r)))
          (incf u (* w (float (first (region-ground r)) 1.0)))
          (incf v (* w (float (second (region-ground r)) 1.0))))))
    (values lift (max 0.0 hills) (max 0.0 ridge) swell (min 1.0 u) (min 1.0 v))))

(defun ground-at (regions x z)
  "PURE: (values u v), the point in the ground palette (meadow, sand, marsh, frost) at (X, Z)."
  (multiple-value-bind (lift hills ridge swell u v) (region-shape regions x z)
    (declare (ignore lift hills ridge swell))
    (values u v)))

(defun pass-openness (regions x z)
  "0 along the Hollow's lip, up to 1 in the passes that open it toward each far region."
  (let ((angle (atan z x)) (open 0.0))
    (dolist (r regions open)
      (when (and (> (region-distance r 0.0 0.0) 100.0) (not (member (region-id r) +side-region-ids+)) (not (frontier-region-p (region-id r))))
        (let* ((d (abs (- angle (atan (region-z r) (region-x r))))) (d (min d (- +tau+ d))))
          (setf open (max open (exp (- (expt (/ d 0.42) 2))))))))))

;;; --- Sites and the height function ---------------------------------------------------------------------------

(defun shrine-sites (registry)
  "The flat plateau under every shrine and every ink ring, plus a pond wherever a shrine has a :pool. Far from the
Hollow a plateau stands as high as its region's lift, so a ring in the peaks is not a pit."
  (let ((regions (registry-regions registry)))
    (flet ((floor-at (x z) (max 0.0 (region-shape regions x z))))
      (append (list (make-site :x 0.0 :z 0.0 :radius 11.0 :ramp 9.0))
              (loop for (id name x z theme) in +frontier-villages+
                    collect (make-site :x x :z z :radius 91.0 :ramp 16.0 :height (max 1.0 (floor-at x z))))
              ;; Each settlement is approached by a raised, walkable trail.
              (loop for (id name x z theme) in +frontier-villages+
                    append (loop for t0 from 0.65 to 0.82 by 0.055
                                 collect (make-site :x (* t0 x) :z (* t0 z) :radius 5.5 :ramp 12.0 :height (max 0.5 (floor-at (* t0 x) (* t0 z))))))
              (mapcar (lambda (e) (make-site :x (v3-x (encounter-pos e)) :z (v3-z (encounter-pos e))
                                             :radius (+ (encounter-radius e) 1.5) :ramp 7.0
                                             :height (floor-at (v3-x (encounter-pos e)) (v3-z (encounter-pos e)))))
                      (registry-encounters registry))
              (mapcar (lambda (s) (make-site :x (v3-x (shrine-pos s)) :z (v3-z (shrine-pos s)) :radius 13.0 :ramp 10.0
                                             :height (floor-at (v3-x (shrine-pos s)) (v3-z (shrine-pos s)))))
                      (registry-all-shrines registry))
              (loop for s in (registry-all-shrines registry)
                    append (loop for (kind dx dz) in (shrine-entities s)
                                 when (eq kind :pool)
                                   collect (make-site :x (+ (v3-x (shrine-pos s)) dx) :z (+ (v3-z (shrine-pos s)) dz)
                                                      :radius 4.5 :ramp 4.5 :height -3.4)))))))

(defun make-height-fn (sites &optional (regions '()) (size *terrain-size*))
  "PURE: sites and regions -> a function (x z) -> single-float height."
  ;; Sites are fixed for this terrain. Pre-index their influence footprints
  ;; and retain their insertion order, so larger terrain does not scan
  ;; hundreds of settlement/quest pads for every vertex and normal sample.
  (let ((cells (make-hash-table :test #'equal)) (width 24f0))
    (dolist (site sites)
      (let ((r (+ (site-radius site) (site-ramp site))))
        (loop for x from (floor (- (site-x site) r) width) to (floor (+ (site-x site) r) width) do
          (loop for z from (floor (- (site-z site) r) width) to (floor (+ (site-z site) r) width) do
            (push site (gethash (cons x z) cells))))))
    (maphash (lambda (k v) (setf (gethash k cells) (nreverse v))) cells)
  (lambda (x z)
    (declare (type single-float x z))
    (let ((r (sqrt (+ (* x x) (* z z)))))
      (if (and (> size 2500f0) (> r 780f0))
          (fold (lambda (h s)
                  (let ((d (sqrt (+ (expt (- x (site-x s)) 2) (expt (- z (site-z s)) 2)))))
                    (lerpf (site-height s) h (smoothstep (site-radius s) (+ (site-radius s) (site-ramp s)) d))))
                (continent-height x z) (gethash (cons (floor x width) (floor z width)) cells))
      (multiple-value-bind (lift hill-k ridge-k swell) (region-shape regions x z)
        (let* ((hills (* 4.2 hill-k (fbm (* x 0.022) (* z 0.022) :octaves 4)))
               (ridge (* 3.0 ridge-k (ridged-fbm (+ 31.0 (* x 0.03)) (* z 0.03) :octaves 3)))
               (dunes (if (zerop swell) 0.0
                          (* swell (sin (+ (* 0.15 (+ x (* 0.45 z))) (* 5.0 (fbm (* x 0.012) (* z 0.012) :octaves 2)))))))
               (lip (* 9.0 (exp (- (expt (/ (- r 108.0) 13.0) 2))) (- 1.0 (pass-openness regions x z))))
               (wall (if (> size 2500f0) 0f0 (* 34.0 (smoothstep (- (* 0.5 size) 40.0) (- (* 0.5 size) 2.0) r))))
               (base (+ 1.2 hills ridge lift dunes lip wall)))
          (fold (lambda (h s)
                  (let* ((dx (- x (site-x s))) (dz (- z (site-z s))) (reach (+ (site-radius s) (site-ramp s))))
                    (if (>= (+ (* dx dx) (* dz dz)) (* reach reach))
                        h
                        (lerpf (site-height s) h (smoothstep (site-radius s) reach (sqrt (+ (* dx dx) (* dz dz))))))))
                (if (and (> size 2500f0) (> r 660f0)) (lerpf base (continent-height x z) (smoothstep 660f0 780f0 r)) base) (gethash (cons (floor x width) (floor z width)) cells)))))))))

(defstruct r32-terrain-tile
  cells x z width height min-x min-z max-x max-z indices)

(defun r32-grid-tile-indices (w h)
  (let* ((cols (1+ w))
         (idx (make-array (* w h 6) :element-type '(unsigned-byte 32))) (o 0))
    (dotimes (row h idx)
      (dotimes (col w)
        (let ((a (+ col (* row cols))))
          (setf (aref idx o) a (aref idx (+ o 1)) (+ a cols)
                (aref idx (+ o 2)) (1+ a) (aref idx (+ o 3)) (1+ a)
                (aref idx (+ o 4)) (+ a cols) (aref idx (+ o 5)) (+ a cols 1))
          (incf o 6))))))

(defun r32-terrain-grid-layout (mesh cells &optional (tile-cells 32))
  "Compact tile bounds and shared index templates; no render vertices copied.
   The entire exact source terrain remains available for collision and seeds."
  (let ((source (mesh-data-vertices mesh)) (stride (1+ cells))
        (shared (make-hash-table :test #'equal)) (tiles nil))
    (loop for z from 0 below cells by tile-cells do
      (loop for x from 0 below cells by tile-cells
            for w = (min tile-cells (- cells x)) for h = (min tile-cells (- cells z))
            for first = (* +vertex-floats+ (+ x (* z stride)))
            for last = (* +vertex-floats+ (+ x w (* (+ z h) stride)))
            for dim = (cons w h)
            do (push (make-r32-terrain-tile :cells cells :x x :z z :width w :height h
                       :min-x (aref source first) :min-z (aref source (+ first 2))
                       :max-x (aref source last) :max-z (aref source (+ last 2))
                       :indices (or (gethash dim shared)
                                    (setf (gethash dim shared) (r32-grid-tile-indices w h))))
                     tiles)))
    (nreverse tiles)))

(defun r32-terrain-tile-payload (mesh tile &optional seed)
  "Copy the exact vertex lanes, including normals, UV, colour, shared edges.
   Index storage is read-only and identical for equal tile dimensions."
  (let* ((cols (1+ (r32-terrain-tile-width tile)))
         (rows (1+ (r32-terrain-tile-height tile)))
         (cells (r32-terrain-tile-cells tile)) (stride (1+ cells))
         (x (r32-terrain-tile-x tile)) (z (r32-terrain-tile-z tile))
         (source (mesh-data-vertices mesh))
         (v (make-array (* cols rows +vertex-floats+) :element-type 'single-float))
         (key (list :terrain-tile cells x z)))
    (dotimes (row rows)
      (let ((start (* +vertex-floats+ (+ x (* (+ z row) stride)))))
        (replace v source :start1 (* row cols +vertex-floats+) :start2 start
                   :end2 (+ start (* cols +vertex-floats+)))))
    (batch-of key (make-mesh-data :key (if seed (list key seed) key) :vertices v
                                  :indices (r32-terrain-tile-indices tile))
              :terrain (list (make-draw-inst)))))

(defun r32-terrain-layout-distance (tile pos)
  (let ((dx (max 0f0 (- (r32-terrain-tile-min-x tile) (v3-x pos))
                    (- (v3-x pos) (r32-terrain-tile-max-x tile))))
        (dz (max 0f0 (- (r32-terrain-tile-min-z tile) (v3-z pos))
                    (- (v3-z pos) (r32-terrain-tile-max-z tile)))))
    (sqrt (+ (* dx dx) (* dz dz)))))

(defun tile-terrain-mesh (mesh cells &optional (tile-cells 32))
  "Eager export/testing path; exact indexed tiles with shared edge vertices."
  (mapcar (lambda (tile) (r32-terrain-tile-payload mesh tile))
          (r32-terrain-grid-layout mesh cells tile-cells)))

(defvar *r32-all-terrain-payloads* nil)
(defun terrain-render-batches (terrain)
  "Explicit all-tiles request, used by exporters and the opening cinematic.
   Ordinary gameplay streams visible tiles using the compact layout."
  (let ((tiles (terrain-render-tiles terrain)) (mesh (terrain-mesh terrain)))
    (cond ((and tiles (r32-terrain-tile-p (first tiles)))
           (if (eq mesh (car *r32-all-terrain-payloads*))
               (cdr *r32-all-terrain-payloads*)
               (let ((seed (and (consp (mesh-data-key mesh))
                                (eq (first (mesh-data-key mesh)) :generated-land) (second (mesh-data-key mesh)))))
                 (cdr (setf *r32-all-terrain-payloads*
                            (cons mesh (mapcar (lambda (tile) (r32-terrain-tile-payload mesh tile seed)) tiles)))))))
          (tiles tiles)
          (t (list (batch-of :terrain mesh :terrain (list (make-draw-inst))))))))

(defparameter +wayfarer-formations+
  ;; (x z type base crown). The two larger outer formations reuse exactly
  ;; the same site grammar and collision rules as the training valley.
  '((0.0 32.0 :islet -4.0 .65)
    (0.0 65.0 :crag 1.8 7.8)
    (-16.0 62.0 :stamp 3.0 3.0)
    (-245.0 -155.0 :stamp 4.0 4.0)
    (245.0 145.0 :crag 5.0 11.0)
    (-5.0 365.0 :crag 12.0 18.0)
    (255.0 -258.0 :islet -4.0 .65)))

(defun wayfarer-sites ()
  (loop for (x z kind base crown) in +wayfarer-formations+
        append (ecase kind
                 (:islet (list (make-site :x x :z z :radius 12.0 :ramp 5.0 :height base)
                               (make-site :x x :z z :radius 3.5 :ramp 2.0 :height crown)))
                 (:crag (list (make-site :x x :z z :radius 13.0 :ramp 4.0 :height base)
                              (make-site :x x :z z :radius 5.0 :ramp 2.0 :height crown)))
                 (:stamp (list (make-site :x x :z z :radius 2.5 :ramp 5.0 :height base))))))

(defun mesh-height-sampler-generic (mesh size cells)
  "Sample the actual triangle planes: renderer and physics use the same
   diagonal (b--c), not bilinear interpolation or the analytical noise."
  (let ((vertices (mesh-data-vertices mesh))
        (stride (1+ cells)) (half (* .5f0 size))
        (scale (/ (float cells 1f0) size)))
    (lambda (x z)
      (let* ((gx (clampf (* (+ x half) scale) 0f0 (float cells 1f0)))
             (gz (clampf (* (+ z half) scale) 0f0 (float cells 1f0)))
             (i (min (1- cells) (floor gx))) (j (min (1- cells) (floor gz)))
             (u (- gx i)) (v (- gz j))
             (a (* +vertex-floats+ (+ i (* j stride))))
             (b (+ a +vertex-floats+)) (c (+ a (* stride +vertex-floats+)))
             (d (+ c +vertex-floats+))
             (ha (aref vertices (1+ a))) (hb (aref vertices (1+ b)))
             (hc (aref vertices (1+ c))) (hd (aref vertices (1+ d))))
        (if (<= (+ u v) 1f0)
            (+ ha (* u (- hb ha)) (* v (- hc ha)))
            (+ hd (* (- 1f0 u) (- hc hd)) (* (- 1f0 v) (- hb hd))))))))

(defun mesh-height-sampler-fast (mesh size cells)
  "Exact collision plane sampler with typed vertex and coordinate math."
  (let* ((vertices (mesh-data-vertices mesh))
         (stride (1+ cells)) (half (* .5f0 (float size 1f0)))
         (end (float cells 1f0)) (scale (/ end (float size 1f0))))
    (declare (type (simple-array single-float (*)) vertices)
             (type fixnum stride cells) (type single-float half end scale))
    (lambda (x z)
      (let* ((x (float x 1f0)) (z (float z 1f0))
             (gx (max 0f0 (min end (* (+ x half) scale))))
             (gz (max 0f0 (min end (* (+ z half) scale))))
             (i (min (1- cells) (floor gx))) (j (min (1- cells) (floor gz)))
             (u (- gx (float i 1f0))) (v (- gz (float j 1f0)))
             (a (* +vertex-floats+ (+ i (* j stride))))
             (b (+ a +vertex-floats+)) (c (+ a (* stride +vertex-floats+)))
             (d (+ c +vertex-floats+))
             (ha (aref vertices (1+ a))) (hb (aref vertices (1+ b)))
             (hc (aref vertices (1+ c))) (hd (aref vertices (1+ d))))
        (declare (type fixnum i j a b c d) (type single-float x z gx gz u v ha hb hc hd))
        (if (<= (+ u v) 1f0)
            (+ ha (* u (- hb ha)) (* v (- hc ha)))
            (+ hd (* (- 1f0 u) (- hc hd)) (* (- 1f0 v) (- hb hd))))))))

(defun mesh-height-sampler (mesh size cells)
  "Stock queries use the exact typed plane kernel. The mobile path retains
   its established float coercion, while desktop nonstandard calls retain the
   previous generic function's behavior."
  (cond ((member :leaf-mobile-build *features*)
         (mesh-height-sampler-fast mesh size cells))
        ((and (typep size 'single-float) (typep cells 'fixnum))
         (let ((fast (mesh-height-sampler-fast mesh size cells))
               (generic (mesh-height-sampler-generic mesh size cells)))
           (lambda (x z)
             (if (and (typep x 'single-float) (typep z 'single-float))
                 (funcall fast x z)
                 (funcall generic x z)))))
        (t (mesh-height-sampler-generic mesh size cells))))

(defun world-grid-mesh (height-fn size cells ground)
  "Build once; finite-difference normals reuse cached elevations."
  (let* ((n (1+ cells)) (step (/ size (float cells 1f0)))
         (v (make-array (* n n +vertex-floats+) :element-type 'single-float))
         (ix (make-array (* cells cells 6) :element-type '(unsigned-byte 32))))
    (dotimes (j n)
      (dotimes (i n)
        (let* ((x (- (* i step) (* .5f0 size))) (z (- (* j step) (* .5f0 size)))
               (o (* +vertex-floats+ (+ i (* j n)))))
          (setf (aref v o) x (aref v (+ o 1)) (funcall height-fn x z) (aref v (+ o 2)) z)
          (multiple-value-bind (u w) (funcall ground x z)
            (setf (aref v (+ o 6)) u (aref v (+ o 7)) w))
          (loop for k from 8 to 11 do (setf (aref v (+ o k)) 1f0)))))
    (flet ((h (i j) (aref v (1+ (* +vertex-floats+ (+ i (* j n)))))))
      (dotimes (j n)
        (dotimes (i n)
          (let* ((dx (- (h (min cells (1+ i)) j) (h (max 0 (1- i)) j)))
                 (dz (- (h i (min cells (1+ j))) (h i (max 0 (1- j)))))
                 (normal (v3-norm (v3 (- dx) (* 2f0 step) (- dz))))
                 (o (* +vertex-floats+ (+ i (* j n)))))
            (setf (aref v (+ o 3)) (v3-x normal) (aref v (+ o 4)) (v3-y normal) (aref v (+ o 5)) (v3-z normal))))))
    (dotimes (j cells)
      (dotimes (i cells)
        (let* ((a (+ i (* j n))) (b (1+ a)) (c (+ a n)) (d (1+ c))
               (k (* 6 (+ i (* j cells)))))
          (setf (aref ix k) a (aref ix (+ k 1)) c (aref ix (+ k 2)) b
                (aref ix (+ k 3)) b (aref ix (+ k 4)) c (aref ix (+ k 5)) d))))
    (make-mesh-data :key :terrain :vertices v :indices ix)))

;;; Roadbeds are a graded, crowned surface, not a decal on a plane.
;;; A coarse spatial index makes foot support and shoulder sampling local.
(defun generate-roadbed-segments ()
  (append
   (loop for v in +frontier-villages+ append
     (loop for segment in (village-road-segments v) for i from 0
           collect (append segment (list (if (eq (fifth v) :fen) :boardwalk
                                              (if (eq (village-culture (first v)) :human) :cobble :stone-road))
                                        (list :village-street (first v) i)))))
   (loop for (id name x z theme) in +frontier-villages+ append
     (let* ((length (sqrt (+ (* x x) (* z z))))
            (end (max .46f0 (- 1f0 (/ 85f0 length)))) (start (min .40f0 (- end .12f0)))
            (count (ceiling (* length (- end start)) 12f0)))
       (loop for i below count
             for a = (lerpf start end (/ i (float count 1f0)))
             for b = (lerpf start end (/ (1+ i) (float count 1f0)))
             collect (multiple-value-bind (ax az) (frontier-road-point x z a)
                       (multiple-value-bind (bx bz) (frontier-road-point x z b)
                         (list ax az bx bz 1.85f0 :trail :earth-road (list :village-approach id i)))))))
   (loop for walk in +opening-walks+ for path-id from 0 append
     (loop for (a b) on walk while b for segment-id from 0
           collect (list (first a) (second a) (first b) (second b) 1.75f0 :footpath :earth-road (list :opening-road path-id segment-id))))))

(defvar *roadbed-segments* nil)
(defun roadbed-segments ()
  (or *roadbed-segments* (setf *roadbed-segments* (generate-roadbed-segments))))
(defvar *roadbed-grid* nil)
(defun road-cell-kernel (segments)
  "Compact immutable interleaved road records for the hot
   height sampler. Keep the original segments for mesh/contact queries."
  (let ((data (make-array (* 8 (length segments)) :element-type 'single-float)))
    (declare (type (simple-array single-float (*)) data))
    (loop for segment in segments for i fixnum from 0 by 8
          do (destructuring-bind (ax az bx bz half kind mat &optional key stage) segment
               (declare (ignore mat key))
               (let* ((ax (float ax 1f0)) (az (float az 1f0))
                      (dx (- (float bx 1f0) ax)) (dz (- (float bz 1f0) az))
                      (rise (case stage (1 .046f0) (2 .105f0) (3 .165f0)
                              (otherwise (case kind (:plaza .19f0) (:main .18f0)
                                           ((:side :cross) .15f0) (otherwise .12f0))))))
                 (declare (type single-float ax az dx dz rise))
                 (setf (aref data i) ax (aref data (+ i 1)) az
                       (aref data (+ i 2)) dx (aref data (+ i 3)) dz
                       (aref data (+ i 4)) (+ (* dx dx) (* dz dz))
                       (aref data (+ i 5)) (float half 1f0)
                       (aref data (+ i 6)) rise
                       (aref data (+ i 7)) (if stage 1f0 0f0)))))
    data))

(defun make-roadbed-grid (segments)
  (let ((grid (make-hash-table :test #'equal))
        (kernels (make-hash-table :test #'equal)))
    (dolist (s segments)
      (destructuring-bind (x z xx zz half kind mat &optional key stage) s
        (declare (ignore kind mat key stage))
        (loop for i from (floor (- (min x xx) half 1f0) 24f0) to (floor (+ (max x xx) half 1f0) 24f0) do
          (loop for j from (floor (- (min z zz) half 1f0) 24f0) to (floor (+ (max z zz) half 1f0) 24f0) do
            (push s (gethash (cons i j) grid))))))
    ;; Publish the indexed numeric arrays with the immutable grid. No global
    ;; mutable memoization, and a new road plan gets its own exact kernels.
    (maphash (lambda (cell roads)
               (when (every (lambda (road)
                              (and (plusp (fifth road))
                                   (every (lambda (v) (typep v '(or single-float (signed-byte 24))))
                                          (subseq road 0 5))))
                            roads)
                 (setf (gethash cell kernels) (road-cell-kernel roads))))
             grid)
    (setf (gethash :packed-road-cells grid) kernels)
    grid))
(defun roadbed-grid ()
  (or *roadbed-grid* (setf *roadbed-grid* (make-roadbed-grid (roadbed-segments)))))
(defun roadbed-protected-p (x z)
  (or (opening-plaza-p x z) (ruin-floor-level-at x z)
      (< (+ (expt (+ x 30f0) 2) (expt (- z 18f0) 2)) 25f0)
      (< (+ (expt (- x 23f0) 2) (expt (- z 43f0) 2)) 49f0)))
(defun road-segment-rise (segment x z)
  (destructuring-bind (ax az bx bz half kind mat &optional key stage) segment
    (declare (ignore mat key))
    (let* ((dx (- bx ax)) (dz (- bz az))
           (axial (/ (+ (* (- x ax) dx) (* (- z az) dz)) (max .00001f0 (+ (* dx dx) (* dz dz)))))
           (d (opening-segment-distance x z (list ax az) (list bx bz)))
           (f (/ d half))
           (rise (case stage (1 .046f0) (2 .105f0) (3 .165f0)
                        (otherwise (case kind (:plaza .19f0) (:main .18f0) ((:side :cross) .15f0) (otherwise .12f0))))))
      (if (or (and stage (or (< axial -.0001f0) (> axial 1.0001f0))) (>= f 1f0) (roadbed-protected-p x z)) 0f0
          (* rise (- 1f0 (* .30f0 f f)) (- 1f0 (smoothstep .78f0 1f0 f)))))))
(defun packed-road-height (data x z)
  "Exact crowned road sample without boxed arithmetic or temporary point
   lists. Axial rejection precedes the square root; one protection test is
   performed by the caller for the whole cell."
  (declare (type (simple-array single-float (*)) data)
           (type single-float x z) (optimize (speed 3) (safety 1)))
  (let ((height 0f0))
    (declare (type single-float height))
    (loop for i fixnum from 0 below (length data) by 8
          for ax single-float = (aref data i)
          for az single-float = (aref data (+ i 1))
          for dx single-float = (aref data (+ i 2))
          for dz single-float = (aref data (+ i 3))
          for area single-float = (aref data (+ i 4))
          for half single-float = (aref data (+ i 5))
          for dot single-float = (+ (* (- x ax) dx) (* (- z az) dz))
          unless (and (plusp (aref data (+ i 7)))
                      (let ((axial (/ dot (max .00001f0 area))))
                        (or (< axial -.0001f0) (> axial 1.0001f0))))
          do (let* ((t0 (clampf (/ dot (max .0001f0 area)) 0f0 1f0))
                    (a (- x (+ ax (* t0 dx))))
                    (b (- z (+ az (* t0 dz))))
                    (d2 (+ (* a a) (* b b))))
               (declare (type single-float t0 a b d2))
               (when (< d2 (* half half))
                 (let ((f (/ (sqrt d2) half)))
                   (declare (type single-float f))
                   (when (< f 1f0)
                     (setf height (max height (* (aref data (+ i 6))
                                                 (- 1f0 (* .30f0 f f))
                                                 (- 1f0 (smoothstep .78f0 1f0 f))))))))))
    height))

(defun roadbed-height-offset (x z &optional (grid (roadbed-grid)))
  (let* ((key (cons (floor x 24f0) (floor z 24f0)))
         (kernels (gethash :packed-road-cells grid))
         (packed (and (typep x 'single-float) (typep z 'single-float)
                      kernels (gethash key kernels))))
    (if packed
        (let ((height (packed-road-height packed x z)))
          (if (and (plusp height) (roadbed-protected-p x z)) 0f0 height))
        (let ((height 0f0))
          (dolist (s (gethash key grid) height)
            (setf height (max height (road-segment-rise s x z))))))))

(defun road-culture-material (id)
  (case id (:petalbrook :glyph-paving) (:lotus-landing :boardwalk)
    (:ironvale :forge-paving) (:sunreed :terracotta-road) (:whitepine :frost-paving)
    (:goldgrain :cobble) (otherwise :stone-road)))
(defun road-plan-segment (entry)
  ;; Entry = (key stage ax az bx bz design-half-width kind). Stage controls
  ;; physical width, crown height and material, all shared by map and renderer.
  (destructuring-bind (key stage ax az bx bz half kind) entry
    (list ax az bx bz (case stage (1 (min 1.0f0 (* half .55f0)))
                                 (2 (min 1.8f0 (* half .75f0))) (otherwise half))
          kind (case stage (1 :straw-road) (2 :stone-road) (otherwise (road-culture-material (second key))))
          key stage)))
(defun terrain-with-road-plan (terrain plan)
  (if (or (eq plan (terrain-road-plan terrain)) (null (terrain-visual-height-fn terrain))) terrain
      (let* ((surface (terrain-visual-height-fn terrain))
             (grid (if (eq plan :legacy) (roadbed-grid)
                       (make-roadbed-grid (append (remove-if (lambda (s) (seventh s)) (roadbed-segments))
                                                  (mapcar #'road-plan-segment plan))))))
        (terrain-with terrain :road-plan plan :road-grid grid
          :height-fn (lambda (x z) (max (+ (funcall surface x z) (roadbed-height-offset x z grid))
                                      (or (ruin-floor-level-at x z) most-negative-single-float)))))))
(defun build-terrain (registry &key (size *terrain-size*) (cells 320))
  "PURE: registry -> terrain record (height function, mesh, sites, regions)."
  (let* (;; The authored 3m ponds and walkable pads need a reasonable
         ;; minimum sampling density even when a caller requests fewer cells.
         (cells (max cells (ceiling size (or *world-generation-cell-step* (if (member :leaf-mobile-build *features*) 10f0 5f0)))))
         (sites (append (shrine-sites registry) (wayfarer-sites) (ruin-site-list) (witness-trail-sites) (when (> size 2500f0) (continental-sites))))
         (regions (registry-regions registry))
         ;; Campaign landmarks have dry, broad clearings. Unlike the original
         ;; arenas these are installed in the stock terrain independently of
         ;; mode, so saving never changes the ground under a player.
         (sites (if (>= size 900.0)
                    (append sites (loop for s in +pilgrimage-stages+
                                       when (> (sqrt (+ (expt (pilgrim-x s) 2) (expt (pilgrim-z s) 2))) 65.0)
                                         collect (make-site :x (pilgrim-x s) :z (pilgrim-z s)
                                                            :radius (if (eq (pilgrim-kind s) :battle) 15.0 8.5)
                                                            :ramp 9.0 :height (max .65 (region-shape regions (pilgrim-x s) (pilgrim-z s))))))
                    sites))
         (base-fn (make-height-fn sites regions size))
         ;; Small, dry roadside work/record pads leave the connected path alone.
         (sites (append sites (loop for s in +heritage-sites+ for p = (heritage-pos s)
                                   unless (getf s :local) collect (make-site :x (v3-x p) :z (v3-z p)
                                      :radius 4.0 :ramp 3.5 :height
                                      (max .65 (funcall base-fn (v3-x p) (v3-z p)))))))
         (base-fn (make-height-fn sites regions size))
         (fn (if (< size 900.0) base-fn
                 (lambda (x z)
                   (let* ((h (funcall base-fn x z)) (d (if (< (+ (* x x) (* z z)) 500000f0) (pilgrim-trail-distance x z) 9999f0)))
                     (if (and (< d 8.0) (< h .45) (> (+ (* x x) (* z z)) 3600.0))
                         (lerpf .45 h (smoothstep 2.5 8.0 d)) h)))))
         ;; The authored foundation takes precedence over all terrain sites,
         ;; including pilgrimage roads and encounters added above.
         (visual-fn (lambda (x z)
                      (let* ((h (funcall fn x z))
                             (d (opening-distance x z '(0f0 5f0)))
                             (h (if (< d 24f0) (lerpf .78f0 h (smoothstep 15.8f0 24f0 d)) h)))
                        (ruin-foundation-height h x z))))
         (mesh (paint-opening-terrain
                (world-grid-mesh visual-fn (float size 1.0) cells (lambda (x z) (ground-at regions x z)))))
         (surface (mesh-height-sampler mesh (float size 1f0) cells))
         (physics-fn (lambda (x z)
                       (max (+ (funcall surface x z) (roadbed-height-offset x z))
                            (or (ruin-floor-level-at x z) most-negative-single-float)))))
    (make-terrain :height-fn physics-fn :visual-height-fn surface :sites sites :regions regions :size (float size 1.0)
                  :mesh mesh :render-tiles (r32-terrain-grid-layout mesh cells))))

(defun travel-crag-near-p (x z)
  (loop for (cx cz kind) in +wayfarer-formations+
        thereis (and (eq kind :crag) (< (+ (expt (- x cx) 2) (expt (- z cz) 2)) 81.0))))

(defun terrain-height (terrain x z) (funcall (terrain-height-fn terrain) (float x 1.0) (float z 1.0)))
(defun terrain-visual-height (terrain x z)
  (funcall (or (terrain-visual-height-fn terrain) (terrain-height-fn terrain)) (float x 1.0) (float z 1.0)))
(defun terrain-point (terrain x z &optional (lift 0.0)) (v3 x (+ lift (terrain-height terrain x z)) z))
(defun terrain-region (terrain x z) (region-at (terrain-regions terrain) x z))

;;; --- Scenery ----------------------------------------------------------------------------------------------

(define-record scenery
  "Static decoration: draw batches (built once, so the renderer never re-uploads them) and
circle colliders for the player."
  (batches '()) (colliders '()) (chunks '()) (natural-colliders '()))

(defun scatter (seed count fn)
  "Call FN (rng-state) -> (values item rng-state) COUNT times; returns the list of non-NIL items."
  (remove nil (rng-gen-list (rng-seed seed) count fn)))

(defun near-site-p (sites x z margin)
  (some (lambda (s) (< (sqrt (+ (expt (- x (site-x s)) 2) (expt (- z (site-z s)) 2)))
                       (+ (site-radius s) (* margin (site-ramp s)))))
        sites))

(defun frontier-road-clearance (x z)
  "Distance to the shared winding frontier trail, or a large value far away."
  (let ((best 1000.0))
    (loop for (id name ex ez theme) in +frontier-villages+
          for t0 = (/ (+ (* x ex) (* z ez)) (+ (* ex ex) (* ez ez)))
          when (<= .60 t0 .98)
            do (multiple-value-bind (rx rz) (frontier-road-point ex ez t0)
                 (setf best (min best (sqrt (+ (expt (- x rx) 2) (expt (- z rz) 2)))))))
    best))
(defun scenery-density (kind x z seed)
  "Low-frequency groves and open glades, with species-specific smaller patches.
The same landscape field is shared by all large vegetation; grass is broad."
  (let* ((grove (fbm (+ 17.0 (* x .018)) (- (* z .018) 9.0) :octaves 3))
         (patch (fbm (+ (* x .043) (* .007 (mod seed 997))) (+ 7.0 (* z .043)) :octaves 2))
         (base (+ (* .67 grove) (* .33 patch))))
    (case kind
      ((:pine :snow-pine :round :quote :willow) (clampf (+ .58 (* 1.05 base)) .20 1.0))
      ((:cactus :spire :rock :sandstone :ice-rock) (clampf (+ .68 (* .72 patch)) .30 1.0))
      ((:mushroom :reed) (clampf (+ .58 (* patch 1.10)) .19 1.0))
      (otherwise (clampf (+ .79 (* .54 base)) .42 1.0)))))

(defun scenery-occupancy-key (x z)
  (cons (floor x 5.0) (floor z 5.0)))
(defun scenery-space-p (grid x z radius)
  "Use a bounded hash neighborhood, so thousands of plants do not become O(n²)."
  (let* ((key (scenery-occupancy-key x z)) (cx (car key)) (cz (cdr key)))
    (loop for i from (- cx 1) to (+ cx 1) always
          (loop for j from (- cz 1) to (+ cz 1) always
                (loop for (px pz pr) in (gethash (cons i j) grid)
                      always (>= (+ (expt (- x px) 2) (expt (- z pz) 2))
                                 (expt (+ radius pr .7) 2)))))))
(defun reserve-scenery-space (grid x z radius)
  (push (list x z radius) (gethash (scenery-occupancy-key x z) grid)))

(defun scenery-placement (terrain seed count &key (extent 105.0) (center '(0.0 0.0)) (inside :anywhere)
                              (margin 0.7) (min-h -0.8) (max-h 13.0) kind (radius 0.0) occupancy)
  "Deterministic habitat sampling, with protected settlements, paths, steep slopes
and a cross-species spatial occupancy grid for solid objects."
  (let ((regions (terrain-regions terrain)) (cx (first center)) (cz (second center))
        (grid (or occupancy (make-hash-table :test #'equal))))
    (scatter seed count
             (lambda (state)
               (multiple-value-bind (dx s1) (rng-range state (- extent) extent)
                 (multiple-value-bind (dz s2) (rng-range s1 (- extent) extent)
                   (multiple-value-bind (roll s3) (rng-range s2 0.0 1.0)
                     (let* ((x (+ cx dx)) (z (+ cz dz)) (owner (region-at regions x z))
                            (h (terrain-height terrain x z))
                            (accepted (and (< (+ (* x x) (* z z)) (expt (world-radius terrain) 2))
                                           (or (eq inside :anywhere) (eql inside (and owner (region-id owner))))
                                           (not (opening-area-p x z))
                                           (> (pilgrim-trail-distance x z) (+ 3.4 radius))
                                           (> (frontier-road-clearance x z) (+ 2.5 radius))
                                           (= 0f0 (roadbed-height-offset x z))
                                           (not (railway-clearance-p x z (+ radius 3.25f0)))
                                           (not (near-site-p (terrain-sites terrain) x z margin))
                                           (<= min-h h max-h)
                                           (or (null kind) (< roll (scenery-density kind x z seed)))
                                           (or (not (plusp radius))
                                               (and (scenery-space-p grid x z radius)
                                                    (< (max (abs (- (terrain-height terrain (+ x 1.0) z) h))
                                                            (abs (- (terrain-height terrain x (+ z 1.0)) h))) .92))))))
                       (when (and accepted (plusp radius)) (reserve-scenery-space grid x z radius))
                       (values (and accepted (list x z h)) s3)))))))))

(defun tint (base amount seed)
  "A slightly different shade of BASE for each SEED, so forests are not uniform."
  (let ((k (* amount (- (unit-float (hash2 (floor (* seed 977.0)) 7)) 0.5))))
    (v4 (+ (v4-x base) k) (+ (v4-y base) (* 1.3 k)) (+ (v4-z base) k) 1.0)))

(defun instance-at (x y z sx sy sz color &key (yaw 0.0) (emissive 0.0) (corruptible 1.0) (sway 0.0))
  (make-draw-inst :matrix (mat4-trs (v3 x y z) (quat-axis-angle (v3 0 1 0) yaw) (v3 sx sy sz))
                  :color color :params (v4 emissive corruptible sway 0.0)))

