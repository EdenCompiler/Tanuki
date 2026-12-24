;;;; font.lisp — antialiased native UI with two generated font faces.
;;;; Atlas cells retain the original 8x8 virtual units (now 64 sample pixels);
;;;; the upper bank is rounded Nunito, lower bank is hand-lettered Caveat.
(in-package :leaf-gl)
(defconstant +atlas-cell+ 64)
(defconstant +atlas-width+ 1024)
(defconstant +atlas-height+ 1024)
(defparameter +accent-glyphs+ "ÁÀÂÃÉÊÍÓÔÕÚÜÇáàâãéêíóôõúüçºª°’“”")

(defun make-font-atlas ()
  (let ((atlas (make-array (* +atlas-width+ +atlas-height+) :element-type '(unsigned-byte 8))) (i 0))
    (loop for j from 0 below (length *storybook-font-rle*) by 2
          for n = (aref *storybook-font-rle* j) for value = (aref *storybook-font-rle* (1+ j))
          do (fill atlas value :start i :end (+ i n)) (incf i n))
    (assert (= i (length atlas)))
    atlas))

(defun glyph-uv (char &optional display)
  (let* ((extra (position char +accent-glyphs+))
         (index (or extra (let ((c (- (char-code char) 32))) (if (<= 0 c 94) c 31))))
         (x (* +atlas-cell+ (mod index 16)))
         (y (* +atlas-cell+ (+ (floor index 16) (if extra (if display 14 12) (if display 6 0))))))
    (list (/ x (float +atlas-width+ 1f0)) (/ y (float +atlas-height+ 1f0))
          (/ (+ x +atlas-cell+) (float +atlas-width+ 1f0)) (/ (+ y +atlas-cell+) (float +atlas-height+ 1f0)))))

(defun solid-uv ()
  (let ((u (/ (+ (* 15 +atlas-cell+) 32f0) +atlas-width+))
        (v (/ (+ (* 5 +atlas-cell+) 32f0) +atlas-height+))) (list u v u v)))

(defun round-points (x y w h radius)
  "Convex rounded rectangle; screen coordinates, clockwise."
  (let ((r (min radius (* 0.5 w) (* 0.5 h))))
    (loop for (cx cy start) in (list (list (+ x w (- r)) (+ y r) -1.5707963)
                                      (list (+ x w (- r)) (+ y h (- r)) 0.0)
                                      (list (+ x r) (+ y h (- r)) 1.5707963)
                                      (list (+ x r) (+ y r) 3.1415926))
          append (loop for i from 0 to 6 for a = (+ start (* i (/ 1.5707963 6.0)))
                       collect (list (+ cx (* r (cos a))) (+ cy (* r (sin a))))))))

(defun ui-convex-p (points)
  (let* ((p (coerce points 'vector)) (n (length p)) (sign 0))
    (dotimes (i n t)
      (destructuring-bind (ax ay) (aref p i)
        (destructuring-bind (bx by) (aref p (mod (1+ i) n))
          (destructuring-bind (cx cy) (aref p (mod (+ i 2) n))
            (let ((cross (- (* (- bx ax) (- cy by)) (* (- by ay) (- cx bx)))))
              (when (> (abs cross) .00001)
                (let ((turn (if (plusp cross) 1 -1)))
                  (when (and (not (zerop sign)) (/= turn sign)) (return-from ui-convex-p nil))
                  (setf sign turn))))))))))

(defun tessellate-ui-items (items)
  "Pack identical ordered UI triangles into a typed contiguous buffer. Reserve eight floats at a time instead of eight adjustable-vector pushes."
  (let ((out (make-array (if (cdr items) 65536 512) :element-type 'single-float))
        (cursor 0))
    (declare (type (simple-array single-float (*)) out) (type fixnum cursor))
    (labels ((vertex (x y u v color)
               (when (> (+ cursor 8) (length out))
                 (let ((new (make-array (* 2 (length out)) :element-type 'single-float)))
                   (replace new out :end2 cursor)
                   (setf out new)))
               (with-v4 (r g b a) color
                 (setf (aref out cursor) (float x 1f0)
                       (aref out (+ cursor 1)) (float y 1f0)
                       (aref out (+ cursor 2)) (float u 1f0)
                       (aref out (+ cursor 3)) (float v 1f0)
                       (aref out (+ cursor 4)) r
                       (aref out (+ cursor 5)) g
                       (aref out (+ cursor 6)) b
                       (aref out (+ cursor 7)) a)
                 (incf cursor 8)))
             (quad (x y w h uv color)
               (destructuring-bind (u0 v0 u1 v1) uv
                 (let ((x1 (+ x w)) (y1 (+ y h)))
                   (vertex x y u0 v0 color) (vertex x1 y u1 v0 color) (vertex x y1 u0 v1 color)
                   (vertex x1 y u1 v0 color) (vertex x1 y1 u1 v1 color) (vertex x y1 u0 v1 color))))
             (polygon (points color)
               (when (>= (length points) 3)
                 (destructuring-bind (u v &rest ignored) (solid-uv)
                   (declare (ignore ignored))
                   (if (ui-convex-p points)
                       (loop for (b c) on (rest points) while c
                             do (vertex (caar points) (cadar points) u v color)
                                (vertex (first b) (second b) u v color)
                                (vertex (first c) (second c) u v color))
                       (let* ((outline (shape-ccw points)) (vec (coerce outline 'vector)))
                         (dolist (triangle (shape-triangulate outline))
                           (dolist (idx triangle)
                             (let ((p (aref vec idx))) (vertex (first p) (second p) u v color))))))))))
      (dolist (item items)
        (ecase (first item)
          (:rect (destructuring-bind (x y w h color) (rest item) (quad x y w h (solid-uv) color)))
          (:round (destructuring-bind (x y w h r color) (rest item) (polygon (round-points x y w h r) color)))
          (:disc (destructuring-bind (x y r color) (rest item)
                   (let ((segments (min 80 (max 12 (ceiling (* 7.1 (sqrt (max 0.0 r))))))))
                     (polygon (loop for i below segments for a = (* 6.2831853 (/ (float i 1f0) segments))
                                    collect (list (+ x (* r (cos a))) (+ y (* r (sin a))))) color))))
          (:poly (destructuring-bind (points color) (rest item) (polygon points color)))
          (:gradient-triangle
           (destructuring-bind (points colors) (rest item)
             (destructuring-bind (u v &rest ignored) (solid-uv)
               (declare (ignore ignored))
               (loop for p in points for c in colors
                     do (vertex (first p) (second p) u v c)))))
          (:text (destructuring-bind (x y scale string color) (rest item)
                   (loop for char across string for i from 0
                         unless (char= char #\Space)
                           do (quad (+ x (* i 6 scale) (- scale)) y (* 8 scale) (* 8 scale) (glyph-uv char (>= scale 2.4)) color)))))))
    (if (= cursor (length out)) out (subseq out 0 cursor))))


(defun ui-vertices (items)
  (tessellate-ui-items items))
