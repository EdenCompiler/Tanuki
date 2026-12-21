;;;; micro.lisp — LAYER 1 DSL: micro structs.
;;;;
;;;; A "micro struct" is a tiny immutable struct made only of single-floats. SBCL stores
;;;; such slots unboxed (raw), so reading a component is one machine load and a struct is
;;;; one small allocation. DEFINE-MICRO writes all of that boilerplate once:
;;;;
;;;;   (define-micro v3 (x y z))
;;;;
;;;; generates   the struct V3 (read-only slots)        the constructor (v3 1 2 3)
;;;;             accessors V3-X V3-Y V3-Z                (with-v3 (x y z) value ...)
;;;;             (v3->list v) (write-v3! buffer i v) (v3-map fn v), a printer.
;;;;
;;;; It also records the type's shape at compile time so the vector-expression
;;;; compiler (vexpr.lisp) can open and close these structs without allocating.

(in-package :leaf)

(export-api define-micro micro-info)

(eval-when (:compile-toplevel :load-toplevel :execute)
  (defun micro-info (type)
    "Compile-time facts about a micro struct: (:make fn :accessors list :slots list)."
    (get type 'micro-info))

  (defun micro-sym (control &rest args)
    (intern (string-upcase (apply #'format nil control args)) *package*))

  (defun expand-with-micro (accessors vars form body)
    "Expansion of (with-<micro> (vars...) form body...): bind each component to a variable."
    (assert (= (length vars) (length accessors)) (vars)
            "with-micro needs exactly ~D variables, got ~S" (length accessors) vars)
    (let ((v (gensym "MICRO")))
      `(let* ((,v ,form)
              ,@(mapcar (lambda (var acc) `(,var (,acc ,v))) vars accessors))
         (declare (type single-float ,@vars) (ignorable ,@vars))
         ,@body))))

(defmacro define-micro (name (&rest slots))
  (let* ((make (micro-sym "%MAKE-~A" name))
         (accessors (mapcar (lambda (s) (micro-sym "~A-~A" name s)) slots))
         (with (micro-sym "WITH-~A" name))
         (->list (micro-sym "~A->LIST" name))
         (write! (micro-sym "WRITE-~A!" name))
         (map-fn (micro-sym "~A-MAP" name))
         (pred (micro-sym "~A-P" name)))
    `(progn
       (eval-when (:compile-toplevel :load-toplevel :execute)
         (setf (get ',name 'micro-info) '(:make ,make :accessors ,accessors :slots ,slots)))
       (defstruct (,name (:constructor ,make ,slots) (:copier nil) (:predicate ,pred))
         ,@(mapcar (lambda (s) `(,s 0f0 :type single-float :read-only t)) slots))
       (declaim (inline ,name ,->list ,write! ,map-fn))
       (defun ,name ,slots
         ,(format nil "Construct a ~A from real numbers (coerced to single-float)." name)
         (,make ,@(mapcar (lambda (s) `(float ,s 1f0)) slots)))
       (defmacro ,with ((&rest vars) form &body body)
         (expand-with-micro ',accessors vars form body))
       (defun ,->list (value) (list ,@(mapcar (lambda (a) `(,a value)) accessors)))
       (defun ,write! (buffer index value)
         "Impure on purpose: serialise VALUE into a float BUFFER at INDEX (GPU upload helper)."
         (declare (type (simple-array single-float (*)) buffer) (type fixnum index) (type ,name value))
         ,@(loop for a in accessors for i from 0
                 collect `(setf (aref buffer (+ index ,i)) (,a value)))
         buffer)
       (defun ,map-fn (fn value)
         (,name ,@(mapcar (lambda (a) `(funcall fn (,a value))) accessors)))
       (defmethod print-object ((value ,name) stream)
         (format stream "#<~A~{ ~,3F~}>" ',name (,->list value)))
       (eval-when (:compile-toplevel :load-toplevel :execute)
         (export '(,name ,with ,->list ,write! ,map-fn ,pred ,@accessors)))
       ',name)))
