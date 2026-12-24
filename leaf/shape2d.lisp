;;;; shape2d.lisp — LAYER 3: flat outlines, for extruding and sweeping.
;;;;
;;;; A SHAPE is a closed outline: a list of (x y) points running counter-clockwise (seen with +x to the right and
;;;; +y up). Every constructor here returns one, so shapes combine freely and the ATELIER's EXTRUDE and SWEEP take any of them.
;;;;
;;;;   making     SHAPE-RECT (rounded corners)  SHAPE-CIRCLE  SHAPE-ELLIPSE  SHAPE-NGON  SHAPE-STAR
;;;;              SHAPE-POLYGON  SHAPE-SMOOTH (a curve through your points)  SHAPE-PATH (lines and Beziers, like an SVG path)
;;;;              SHAPE-MIRROR-X (draw half, get the whole)
;;;;   changing   SHAPE-MOVE  SHAPE-TURN  SHAPE-SCALE  SHAPE-OFFSET (grow or shrink the outline)
;;;;   measuring  SHAPE-AREA  SHAPE-BOUNDS
;;;;   filling    SHAPE-TRIANGULATE (ear clipping: the triangles of any simple outline, as index triples)

(in-package :leaf)

(export-api shape-area shape-bounds shape-ccw shape-polygon shape-rect shape-circle shape-ellipse shape-ngon shape-star
            shape-smooth shape-path shape-mirror-x shape-move shape-turn shape-scale shape-offset shape-triangulate shape-resample)

(defun shape-area (shape)
  "Signed area of SHAPE: positive when it runs counter-clockwise."
  (* 0.5f0 (loop for (a b) on (append shape (list (first shape))) while b
                 sum (- (* (first a) (second b)) (* (first b) (second a))))))

(defun shape-ccw (shape) (if (minusp (shape-area shape)) (reverse shape) shape))

(defun shape-polygon (points)
  "The outline through POINTS (a list of (x y)), turned counter-clockwise if it was clockwise."
  (shape-ccw (mapcar (lambda (p) (list (float (first p) 1f0) (float (second p) 1f0))) points)))

(defun shape-bounds (shape)
  "(values min-x min-y max-x max-y)."
  (values (reduce #'min shape :key #'first) (reduce #'min shape :key #'second)
          (reduce #'max shape :key #'first) (reduce #'max shape :key #'second)))

(defun shape-circle (radius &key (segments 24))
  (shape-polygon (loop for i below segments collect (let ((a (* +tau+ (/ (float i 1f0) segments)))) (list (* radius (cos a)) (* radius (sin a)))))))

(defun shape-ellipse (rx ry &key (segments 28))
  (shape-polygon (loop for i below segments collect (let ((a (* +tau+ (/ (float i 1f0) segments)))) (list (* rx (cos a)) (* ry (sin a)))))))

(defun shape-ngon (sides radius &key (phase 0f0))
  "A regular polygon with SIDES corners on a circle of RADIUS; PHASE turns it (radians)."
  (shape-polygon (loop for i below sides collect (let ((a (+ phase (* +tau+ (/ (float i 1f0) sides)))))
                                                   (list (* radius (cos a)) (* radius (sin a)))))))

(defun shape-star (points outer inner &key (phase (/ +pi+ 2)))
  "A star with POINTS tips at radius OUTER and valleys at INNER; the first tip points up unless PHASE says otherwise."
  (shape-polygon (loop for i below (* 2 points)
                       collect (let ((a (+ phase (* +pi+ (/ (float i 1f0) points)))) (r (if (evenp i) outer inner)))
                                 (list (* r (cos a)) (* r (sin a)))))))

(defun shape-rect (width height &key (radius 0f0) (steps 4))
  "A rectangle centred on the origin; RADIUS rounds its corners (STEPS points per corner)."
  (let* ((hw (* 0.5f0 width)) (hh (* 0.5f0 height)) (r (min radius hw hh)))
    (if (<= r 1f-5)
        (shape-polygon (list (list (- hw) (- hh)) (list hw (- hh)) (list hw hh) (list (- hw) hh)))
        (shape-polygon
         (loop for (cx cy start) in (list (list (- hw r) (- r hh) (- (/ +pi+ 2)))        ; bottom right, then counter-clockwise
                                          (list (- hw r) (- hh r) 0f0)
                                          (list (- r hw) (- hh r) (/ +pi+ 2))
                                          (list (- r hw) (- r hh) +pi+))
               append (loop for i from 0 to steps
                            collect (let ((a (+ start (* (/ +pi+ 2) (/ (float i 1f0) steps)))))
                                      (list (+ cx (* r (cos a))) (+ cy (* r (sin a)))))))))))

(defun shape-smooth (points &key (samples 8))
  "A smooth closed curve through POINTS (Catmull-Rom), SAMPLES outline points per control point."
  (let ((n (* samples (length points))))
    (shape-polygon (loop for i below n collect (multiple-value-list (outline-point points (/ (float i 1f0) n)))))))

(defun shape-path (commands &key (steps 8))
  "An outline drawn like an SVG path. COMMANDS: (:move x y) first, then any of (:line x y), (:quad cx cy x y),
(:curve c1x c1y c2x c2y x y); the outline closes itself. Curves are cut into STEPS segments.
  (shape-path '((:move 0 0) (:line 2 0) (:curve 3 0 3 2 1 2) (:line 0 1)))"
  (let ((points '()) (here nil))
    (dolist (c commands)
      (ecase (first c)
        (:move (setf here (list (second c) (third c))) (push here points))
        (:line (setf here (list (second c) (third c))) (push here points))
        (:quad (destructuring-bind (cx cy x y) (rest c)
                 (loop for i from 1 to steps
                       do (let* ((u (/ (float i 1f0) steps)) (v (- 1f0 u)))
                            (push (list (+ (* v v (first here)) (* 2 v u cx) (* u u x)) (+ (* v v (second here)) (* 2 v u cy) (* u u y))) points)))
                 (setf here (list x y))))
        (:curve (destructuring-bind (c1x c1y c2x c2y x y) (rest c)
                  (loop for i from 1 to steps
                        do (let* ((u (/ (float i 1f0) steps)) (v (- 1f0 u)))
                             (push (list (+ (* v v v (first here)) (* 3 v v u c1x) (* 3 v u u c2x) (* u u u x))
                                         (+ (* v v v (second here)) (* 3 v v u c1y) (* 3 v u u c2y) (* u u u y)))
                                   points)))
                  (setf here (list x y))))))
    (let ((points (nreverse points)))
      (when (and (cdr points) (< (+ (expt (- (first (first points)) (first (car (last points)))) 2)
                                    (expt (- (second (first points)) (second (car (last points)))) 2)) 1f-10))
        (setf points (butlast points)))
      (shape-polygon points))))

(defun shape-mirror-x (half)
  "The whole shape from its right half. HALF runs from the top of the axis (x = 0) down the right side to the bottom
of the axis; the left side is its reflection."
  (shape-polygon (append half (reverse (loop for (x y) in (butlast (rest half)) collect (list (- x) y))))))

(defun shape-move (shape dx dy) (mapcar (lambda (p) (list (+ (first p) dx) (+ (second p) dy))) shape))
(defun shape-scale (shape sx &optional (sy sx)) (mapcar (lambda (p) (list (* (first p) sx) (* (second p) sy))) shape))
(defun shape-turn (shape angle)
  (let ((c (cos angle)) (s (sin angle)))
    (mapcar (lambda (p) (list (- (* c (first p)) (* s (second p))) (+ (* s (first p)) (* c (second p))))) shape)))

(defun edge-normal (a b)
  "The outward unit normal of the counter-clockwise edge A -> B."
  (let* ((dx (- (first b) (first a))) (dy (- (second b) (second a))) (len (max 1f-9 (sqrt (+ (* dx dx) (* dy dy))))))
    (list (/ dy len) (/ (- dx) len))))

(defun shape-offset (shape distance)
  "SHAPE grown outward by DISTANCE (shrunk when negative): every point slides along the bisector of its two edges, by
enough to move both edges DISTANCE. Fine for rounded outlines; a very sharp corner gets a long spike (the miter is limited to 3x)."
  (let ((n (length shape)) (vec (coerce shape 'vector)))
    (loop for i below n
          collect (let* ((prev (aref vec (mod (1- i) n))) (here (aref vec i)) (next (aref vec (mod (1+ i) n)))
                         (n1 (edge-normal prev here)) (n2 (edge-normal here next))
                         (mx (+ (first n1) (first n2))) (my (+ (second n1) (second n2)))
                         (ml (max 1f-6 (sqrt (+ (* mx mx) (* my my))))) (mx (/ mx ml)) (my (/ my ml))
                         (cosine (max 0.33f0 (+ (* mx (first n1)) (* my (second n1))))))
                    (list (+ (first here) (* distance (/ mx cosine))) (+ (second here) (* distance (/ my cosine))))))))

(defun shape-resample (shape count)
  "SHAPE as COUNT points evenly spaced along its length (so two shapes of different detail can be lofted together)."
  (let* ((closed (append shape (list (first shape))))
         (lengths (loop for (a b) on closed while b collect (sqrt (+ (expt (- (first b) (first a)) 2) (expt (- (second b) (second a)) 2)))))
         (total (max 1f-9 (reduce #'+ lengths))))
    (loop for i below count
          collect (let ((target (* total (/ (float i 1f0) count))) (walked 0f0))
                    (loop for (a b) on closed for len in lengths
                          do (when (<= target (+ walked len))
                               (let ((s (if (< len 1f-9) 0f0 (/ (- target walked) len))))
                                 (return (list (lerpf (first a) (first b) s) (lerpf (second a) (second b) s)))))
                             (incf walked len)
                          finally (return (copy-list (first shape))))))))

;;; --- Ear clipping ------------------------------------------------------------------------------------------------

(defun cross-2d (o a b)
  (- (* (- (first a) (first o)) (- (second b) (second o))) (* (- (second a) (second o)) (- (first b) (first o)))))

(defun point-in-triangle-p (p a b c)
  (let ((d1 (cross-2d a b p)) (d2 (cross-2d b c p)) (d3 (cross-2d c a p)))
    (not (or (and (< d1 0) (or (> d2 0) (> d3 0))) (and (> d1 0) (or (< d2 0) (< d3 0)))))))

(defun shape-triangulate (shape)
  "The triangles of SHAPE (counter-clockwise, no holes) as a list of (i j k) indices into its points, by ear clipping.
Convex or concave, a simple outline always gets n-2 triangles."
  (let* ((vec (coerce (shape-ccw shape) 'vector)) (remaining (loop for i below (length vec) collect i)) (triangles '()))
    (flet ((point (i) (aref vec i)))
      (loop while (> (length remaining) 3)
            do (let* ((n (length remaining))
                      (ear (loop for k below n
                                 for ia = (nth (mod (1- k) n) remaining) for ib = (nth k remaining) for ic = (nth (mod (1+ k) n) remaining)
                                 when (and (> (cross-2d (point ia) (point ib) (point ic)) 1f-9)
                                           (notany (lambda (j) (and (not (member j (list ia ib ic)))
                                                                    (point-in-triangle-p (point j) (point ia) (point ib) (point ic))))
                                                   remaining))
                                   return k)))
                 (let ((k (or ear 0)))                       ; a degenerate outline: clip anything, never loop forever
                   (push (list (nth (mod (1- k) n) remaining) (nth k remaining) (nth (mod (1+ k) n) remaining)) triangles)
                   (setf remaining (append (subseq remaining 0 k) (subseq remaining (1+ k)))))))
      (when (= (length remaining) 3) (push (copy-list remaining) triangles)))
    (nreverse triangles)))
