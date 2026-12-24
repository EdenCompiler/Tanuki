;;;; mat4.lisp — LAYER 2 DSL: unrolled 4x4 matrices.
;;;;
;;;; A mat4 is a (simple-array single-float (16)) in column-major order — exactly the
;;;; layout OpenGL wants, so it can be handed to the GPU without conversion.
;;;;
;;;; DEFINE-MAT4-OP is a tiny compiler. You describe ONE element of the result with a
;;;; formula over ROW and COL; the macro instantiates it for all 16 cells and unrolls
;;;; every SUM at macroexpansion time:
;;;;
;;;;   (define-mat4-op mat4-mul (a b)
;;;;     (sum (k 4) (* (a row k) (b k col))))
;;;;
;;;; becomes 16 straight-line expressions of four multiply-adds each. No loops, no
;;;; index arithmetic at runtime.

(in-package :leaf)
(declaim-fast)

(export-api mat4 mat4-identity mat4-mul mat4-transpose mat4-translation mat4-scaling
            mat4-rotation-x mat4-rotation-y mat4-rotation-z mat4-from-quat mat4-trs
            mat4-perspective mat4-ortho mat4-look-at mat4-inverse mat4-transform-point
            mat4-transform-dir mat4-mul-chain mat4-position mat4-from-list define-mat4-op)

(deftype mat4 () '(simple-array single-float (16)))

(eval-when (:compile-toplevel :load-toplevel :execute)
  (defun m4-const (form env)
    "Evaluate an index expression (integers, bound symbols, + - *) at macroexpansion time."
    (cond ((integerp form) form)
          ((symbolp form) (let ((b (assoc form env))) (if b (cdr b) (error "mat4 op: unbound index ~S" form))))
          (t (apply (ecase (car form) (+ #'+) (- #'-) (* #'*))
                    (mapcar (lambda (f) (m4-const f env)) (cdr form))))))

  (defun m4-walk (form args env)
    (cond ((symbolp form) (let ((b (assoc form env))) (if b (cdr b) form)))
          ((atom form) form)
          ((eq (car form) 'sum)                       ; (sum (k n) body) => (+ body[k=0] ... body[k=n-1])
           (destructuring-bind ((var n) body) (cdr form)
             `(+ ,@(loop for i below n collect (m4-walk body args (acons var i env))))))
          ((member (car form) args)                   ; (a row col) => (aref a <literal index>)
           `(aref ,(car form) ,(+ (* 4 (m4-const (third form) env)) (m4-const (second form) env))))
          (t (cons (car form) (mapcar (lambda (f) (m4-walk f args env)) (cdr form)))))))

(defmacro define-mat4-op (name (&rest args) element-formula)
  "Define NAME over mat4 ARGS from the formula for a single element (see file header)."
  `(defun ,name ,args
     (declare (type mat4 ,@args))
     (let ((out (make-array 16 :element-type 'single-float)))
       ,@(loop for col below 4
               append (loop for row below 4
                            collect `(setf (aref out ,(+ (* 4 col) row))
                                           (the f32 ,(m4-walk element-formula args `((row . ,row) (col . ,col)))))))
       out)))

(define-mat4-op mat4-mul (a b) (sum (k 4) (* (a row k) (b k col))))
(define-mat4-op mat4-transpose (a) (a col row))

(defun mat4-from-list (&rest elements)
  "Column-major elements. Mostly for tests."
  (make-array 16 :element-type 'single-float :initial-contents (mapcar (lambda (e) (float e 1f0)) elements)))

(defun mat4-identity ()
  (let ((m (make-array 16 :element-type 'single-float :initial-element 0f0)))
    (setf (aref m 0) 1f0 (aref m 5) 1f0 (aref m 10) 1f0 (aref m 15) 1f0)
    m))

(defun mat4-mul-chain (&rest matrices)
  "Left-to-right product: (mat4-mul-chain a b c) = a·b·c, i.e. c is applied first."
  (reduce #'mat4-mul matrices))

(defun mat4-translation (v)
  (declare (type v3 v))
  (let ((m (mat4-identity)))
    (setf (aref m 12) (v3-x v) (aref m 13) (v3-y v) (aref m 14) (v3-z v))
    m))

(defun mat4-scaling (v)
  (declare (type v3 v))
  (let ((m (mat4-identity)))
    (setf (aref m 0) (v3-x v) (aref m 5) (v3-y v) (aref m 10) (v3-z v))
    m))

(defun mat4-rotation-x (a)
  (declare (type f32 a))
  (let ((m (mat4-identity)) (c (cos a)) (s (sin a)))
    (setf (aref m 5) c (aref m 9) (- s) (aref m 6) s (aref m 10) c)
    m))

(defun mat4-rotation-y (a)
  (declare (type f32 a))
  (let ((m (mat4-identity)) (c (cos a)) (s (sin a)))
    (setf (aref m 0) c (aref m 8) s (aref m 2) (- s) (aref m 10) c)
    m))

(defun mat4-rotation-z (a)
  (declare (type f32 a))
  (let ((m (mat4-identity)) (c (cos a)) (s (sin a)))
    (setf (aref m 0) c (aref m 4) (- s) (aref m 1) s (aref m 5) c)
    m))

(defun mat4-translate-after (parent pos)
  "Compose a local translation without creating a temporary 4x4 matrix."
  (declare (type mat4 parent) (type v3 pos))
  (let ((out (copy-seq parent))
        (x (v3-x pos)) (y (v3-y pos)) (z (v3-z pos)))
    (declare (type mat4 out) (type f32 x y z))
    (dotimes (row 4 out)
      (setf (aref out (+ 12 row))
            (+ (* (aref parent row) x) (* (aref parent (+ row 4)) y)
               (* (aref parent (+ row 8)) z) (aref parent (+ row 12)))))))

(defun mat4-scale-after (parent scale)
  "Compose a local scale. The parent and translation remain untouched."
  (declare (type mat4 parent) (type v3 scale))
  (let ((out (copy-seq parent))
        (sx (v3-x scale)) (sy (v3-y scale)) (sz (v3-z scale)))
    (declare (type mat4 out) (type f32 sx sy sz))
    (dotimes (row 4 out)
      (setf (aref out row) (* (aref parent row) sx)
            (aref out (+ 4 row)) (* (aref parent (+ 4 row)) sy)
            (aref out (+ 8 row)) (* (aref parent (+ 8 row)) sz)))))

(defun mat4-euler-node (parent pos rx ry rz)
  "Compose parent * T * Ry * Rx * Rz with one local transform allocation.
   Authored angle units, order and hierarchy are exactly the existing DSL."
  (declare (type mat4 parent) (type v3 pos) (type f32 rx ry rz))
  (let* ((cx (cos rx)) (sx (sin rx)) (cy (cos ry)) (sy (sin ry))
         (cz (cos rz)) (sz (sin rz))
         (r00 (+ (* cy cz) (* sy sx sz))) (r01 (+ (* (- cy) sz) (* sy sx cz)))
         (r02 (* sy cx)) (r10 (* cx sz)) (r11 (* cx cz)) (r12 (- sx))
         (r20 (+ (* (- sy) cz) (* cy sx sz))) (r21 (+ (* sy sz) (* cy sx cz)))
         (r22 (* cy cx))
         (px (v3-x pos)) (py (v3-y pos)) (pz (v3-z pos))
         (out (make-array 16 :element-type 'single-float)))
    (declare (type mat4 out) (type f32 cx sx cy sy cz sz r00 r01 r02 r10 r11 r12 r20 r21 r22 px py pz))
    (dotimes (row 4 out)
      (let ((a (aref parent row)) (b (aref parent (+ 4 row)))
            (c (aref parent (+ 8 row))) (d (aref parent (+ 12 row))))
        (declare (type f32 a b c d))
        (setf (aref out row) (+ (* a r00) (* b r10) (* c r20))
              (aref out (+ 4 row)) (+ (* a r01) (* b r11) (* c r21))
              (aref out (+ 8 row)) (+ (* a r02) (* b r12) (* c r22))
              (aref out (+ 12 row)) (+ (* a px) (* b py) (* c pz) d))))))

(defun mat4-from-quat (q)
  (declare (type quat q))
  (with-quat (x y z w) q
    (let ((m (mat4-identity)))
      (setf (aref m 0) (- 1f0 (* 2f0 (+ (* y y) (* z z))))
            (aref m 1) (* 2f0 (+ (* x y) (* z w)))
            (aref m 2) (* 2f0 (- (* x z) (* y w)))
            (aref m 4) (* 2f0 (- (* x y) (* z w)))
            (aref m 5) (- 1f0 (* 2f0 (+ (* x x) (* z z))))
            (aref m 6) (* 2f0 (+ (* y z) (* x w)))
            (aref m 8) (* 2f0 (+ (* x z) (* y w)))
            (aref m 9) (* 2f0 (- (* y z) (* x w)))
            (aref m 10) (- 1f0 (* 2f0 (+ (* x x) (* y y)))))
      m)))

(defun mat4-trs (translation rotation scale)
  "Translate · Rotate(quaternion) · Scale — the standard object-to-world matrix."
  (declare (type v3 translation scale) (type quat rotation))
  (let ((m (mat4-from-quat rotation)))
    (with-v3 (sx sy sz) scale
      (loop for i below 3 do (setf (aref m i) (* (aref m i) sx)
                                   (aref m (+ 4 i)) (* (aref m (+ 4 i)) sy)
                                   (aref m (+ 8 i)) (* (aref m (+ 8 i)) sz))))
    (setf (aref m 12) (v3-x translation) (aref m 13) (v3-y translation) (aref m 14) (v3-z translation))
    m))

(defun mat4-perspective (fov-y aspect near far)
  "OpenGL-style right-handed perspective projection (clip z in [-1,1])."
  (declare (type f32 fov-y aspect near far))
  (let ((m (make-array 16 :element-type 'single-float :initial-element 0f0))
        (f (/ 1f0 (tan (* 0.5f0 fov-y)))))
    (setf (aref m 0) (/ f aspect) (aref m 5) f
          (aref m 10) (/ (+ far near) (- near far)) (aref m 11) -1f0
          (aref m 14) (/ (* 2f0 far near) (- near far)))
    m))

(defun mat4-ortho (left right bottom top near far)
  (declare (type f32 left right bottom top near far))
  (let ((m (mat4-identity)))
    (setf (aref m 0) (/ 2f0 (- right left)) (aref m 5) (/ 2f0 (- top bottom))
          (aref m 10) (/ -2f0 (- far near))
          (aref m 12) (- (/ (+ right left) (- right left)))
          (aref m 13) (- (/ (+ top bottom) (- top bottom)))
          (aref m 14) (- (/ (+ far near) (- far near))))
    m))

(defun mat4-look-at (eye target up)
  "View matrix for a camera at EYE looking at TARGET."
  (declare (type v3 eye target up))
  (let* ((f (v3-norm (v3- target eye)))
         (s (v3-norm (v3-cross f up)))
         (u (v3-cross s f))
         (m (mat4-identity)))
    (setf (aref m 0) (v3-x s) (aref m 4) (v3-y s) (aref m 8) (v3-z s)
          (aref m 1) (v3-x u) (aref m 5) (v3-y u) (aref m 9) (v3-z u)
          (aref m 2) (- (v3-x f)) (aref m 6) (- (v3-y f)) (aref m 10) (- (v3-z f))
          (aref m 12) (- (v3-dot s eye)) (aref m 13) (- (v3-dot u eye)) (aref m 14) (v3-dot f eye))
    m))

(defun mat4-inverse (m)
  "General inverse by Gauss-Jordan elimination with partial pivoting (in double precision).
Returns the identity for a singular matrix rather than signalling."
  (declare (type mat4 m))
  (let ((a (make-array '(4 8) :element-type 'double-float :initial-element 0d0)))
    (dotimes (r 4)
      (dotimes (c 4) (setf (aref a r c) (float (aref m (+ (* 4 c) r)) 1d0)))
      (setf (aref a r (+ 4 r)) 1d0))
    (dotimes (col 4)
      (let ((pivot (loop with best = col
                         for r from col below 4
                         when (> (abs (aref a r col)) (abs (aref a best col))) do (setf best r)
                         finally (return best))))
        (when (< (abs (aref a pivot col)) 1d-12) (return-from mat4-inverse (mat4-identity)))
        (dotimes (c 8) (rotatef (aref a col c) (aref a pivot c)))
        (let ((d (aref a col col))) (dotimes (c 8) (setf (aref a col c) (/ (aref a col c) d))))
        (dotimes (r 4)
          (unless (= r col)
            (let ((f (aref a r col)))
              (dotimes (c 8) (decf (aref a r c) (* f (aref a col c)))))))))
    (let ((out (make-array 16 :element-type 'single-float)))
      (dotimes (r 4) (dotimes (c 4) (setf (aref out (+ (* 4 c) r)) (float (aref a r (+ 4 c)) 1f0))))
      out)))

(defun mat4-transform-point (m p)
  "Transform point P (w = 1) and divide by w."
  (declare (type mat4 m) (type v3 p))
  (with-v3 (x y z) p
    (let* ((w (+ (* x (aref m 3)) (* y (aref m 7)) (* z (aref m 11)) (aref m 15)))
           (iw (if (< (abs w) 1f-12) 1f0 (/ 1f0 w))))
      (%make-v3 (* iw (+ (* x (aref m 0)) (* y (aref m 4)) (* z (aref m 8)) (aref m 12)))
                (* iw (+ (* x (aref m 1)) (* y (aref m 5)) (* z (aref m 9)) (aref m 13)))
                (* iw (+ (* x (aref m 2)) (* y (aref m 6)) (* z (aref m 10)) (aref m 14)))))))

(defun mat4-transform-dir (m d)
  "Transform direction D (w = 0): rotation and scale only."
  (declare (type mat4 m) (type v3 d))
  (with-v3 (x y z) d
    (%make-v3 (+ (* x (aref m 0)) (* y (aref m 4)) (* z (aref m 8)))
              (+ (* x (aref m 1)) (* y (aref m 5)) (* z (aref m 9)))
              (+ (* x (aref m 2)) (* y (aref m 6)) (* z (aref m 10))))))

(defun mat4-position (m)
  "The translation column."
  (declare (type mat4 m))
  (%make-v3 (aref m 12) (aref m 13) (aref m 14)))
