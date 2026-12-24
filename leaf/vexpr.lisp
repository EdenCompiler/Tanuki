;;;; vexpr.lisp — LAYER 2 DSL: the vector-expression compiler.
;;;;
;;;; You write math the way a shader would:
;;;;
;;;;   (define-vfn v3-lerp ((a :v3) (b :v3) (s :f)) :v3
;;;;     (+ a (* (- b a) s)))
;;;;
;;;; and the macro below compiles it into scalar single-float code. Every vector is
;;;; opened into its components at the top, every operator becomes one float operation
;;;; per component, and exactly ONE struct is allocated at the end:
;;;;
;;;;   (let* ((ax (v3-x a)) ... (r0 (+ ax (* (- bx ax) s))) ...)
;;;;     (%make-v3 r0 r1 r2))
;;;;
;;;; Shapes:  :f scalar, :v2 :v3 :v4 vectors, :bool (comparison results).
;;;; Operators: + - * /  dot cross length length2 normalize lerp mix clamp saturate
;;;;            smoothstep min max abs sqrt sin cos tan exp floor fract sign
;;;;            swizzles (.x .xy .xyz .zx ...)  v2/v3/v4 constructors  let let* if
;;;;            comparisons  and or not  (lisp form)  and calls to other VFNs, which are
;;;;            inlined at DSL level (no struct is built between them).
;;;; Scalars broadcast over vectors, as in GLSL: (* v 2.0), (+ v 1.0).

(in-package :leaf)
(export-api vexpr define-vfn)

(eval-when (:compile-toplevel :load-toplevel :execute)

  (defun vx-size (shape)
    (ecase shape ((:f :bool) 1) (:v2 2) (:v3 3) (:v4 4)))

  (defun vx-type (shape) (ecase shape (:v2 'v2) (:v3 'v3) (:v4 'v4)))

  (defun vx-atom-p (form) (or (symbolp form) (numberp form)))

  (defun vx-atomize (comps)
    "Make every component an atom (bind complex ones to temporaries), because a component
that is used twice must not be computed twice. Returns (values atoms bindings)."
    (let ((bindings '()))
      (values (mapcar (lambda (c)
                        (if (vx-atom-p c)
                            c
                            (let ((g (gensym "T"))) (push (list g c 'f32) bindings) g)))
                      comps)
              (nreverse bindings))))

  (defun vx-args (args env)
    "Compile each argument. Returns (values shapes comps-list bindings)."
    (let ((shapes '()) (comps '()) (binds '()))
      (dolist (a args)
        (multiple-value-bind (s c b) (vx a env)
          (push s shapes) (push c comps) (setf binds (append binds b))))
      (values (nreverse shapes) (nreverse comps) binds)))

  (defun vx-unify (shapes comps)
    "Broadcast scalars up to the common vector shape. Returns (values shape comps bindings)."
    (let* ((vec-shapes (remove :f shapes))
           (shape (if vec-shapes (first vec-shapes) :f))
           (n (vx-size shape))
           (binds '()))
      (unless (every (lambda (s) (eq s shape)) vec-shapes)
        (error "vexpr: cannot combine shapes ~S" shapes))
      (values shape
              (mapcar (lambda (s c)
                        (if (and (eq s :f) (> n 1))
                            (multiple-value-bind (atoms b) (vx-atomize c)
                              (setf binds (append binds b))
                              (make-list n :initial-element (first atoms)))
                            c))
                      shapes comps)
              binds)))

  (defun vx-map-op (fn args env)
    "Apply FN (components -> form) across the components of broadcast ARGS."
    (multiple-value-bind (shapes comps binds) (vx-args args env)
      (multiple-value-bind (shape comps2 b2) (vx-unify shapes comps)
        (values shape (apply #'mapcar (lambda (&rest cs) `(the f32 ,(apply fn cs))) comps2)
                (append binds b2)))))

  (defun vx-sum (forms) (if (cdr forms) `(+ ,@forms) (first forms)))

  (defun vx-sum-squares (comps)
    "Returns (values form bindings) for the sum of squares of COMPS."
    (multiple-value-bind (atoms binds) (vx-atomize comps)
      (values (vx-sum (mapcar (lambda (c) `(* ,c ,c)) atoms)) binds)))

  (defun vx-swizzle-indices (name)
    "\".xy\" -> (0 1), \".zx\" -> (2 0), \".rgb\" -> (0 1 2); NIL if NAME is not a swizzle."
    (when (and (> (length name) 1) (char= (char name 0) #\.))
      (let ((idx (map 'list (lambda (c) (position c "XYZW")) (string-upcase (subseq name 1)))))
        (or (and (notany #'null idx) idx)
            (let ((rgba (map 'list (lambda (c) (position c "RGBA")) (string-upcase (subseq name 1)))))
              (and (notany #'null rgba) rgba))))))

  (defun vx-shape-for-size (n) (ecase n (1 :f) (2 :v2) (3 :v3) (4 :v4)))

  (defparameter *vx-unary-math*
    '(("SIN" . sin) ("COS" . cos) ("TAN" . tan) ("EXP" . exp) ("ABS" . abs)
      ("FLOOR" . ffloor) ("CEIL" . fceiling) ("ASIN" . asin) ("ACOS" . acos)))

  (defun vx (expr env)
    "Compile one vexpr expression. Returns (values shape components bindings)."
    (cond
      ((numberp expr) (values :f (list (float expr 1f0)) '()))
      ((symbolp expr)
       (let ((entry (assoc expr env)))
         (cond (entry (values (second entry) (cddr entry) '()))
               ((constantp expr) (values :f (list expr) '()))
               (t (error "vexpr: unknown variable ~S" expr)))))
      ((atom expr) (error "vexpr: cannot compile ~S" expr))
      (t (vx-form (car expr) (cdr expr) env))))

  (defun vx-let (bindings body env sequential)
    (let ((new-env env) (all-binds '()))
      (dolist (b bindings)
        (destructuring-bind (name init) b
          (multiple-value-bind (shape comps binds) (vx init (if sequential new-env env))
            (multiple-value-bind (atoms atom-binds) (if (eq shape :bool) (values comps '()) (vx-atomize comps))
              (setf all-binds (append all-binds binds atom-binds))
              (push (list* name shape atoms) new-env)))))
      (multiple-value-bind (shape comps binds) (vx (car (last body)) new-env)
        (values shape comps (append all-binds binds)))))

  (defun vx-construct (shape args env)
    (multiple-value-bind (shapes comps binds) (vx-args args env)
      (declare (ignore shapes))
      (let* ((flat (apply #'append comps)) (n (vx-size shape)))
        (cond ((= (length flat) n) (values shape flat binds))
              ((= (length flat) 1)
               (multiple-value-bind (atoms b) (vx-atomize flat)
                 (values shape (make-list n :initial-element (first atoms)) (append binds b))))
              (t (error "vexpr: ~S needs ~D components, got ~D" shape n (length flat)))))))

  (defun vx-form (op args env)
    (let ((name (and (symbolp op) (symbol-name op))))
      (flet ((is (&rest names) (member name names :test #'string=)))
        (cond
          ;; --- arithmetic --------------------------------------------------------------
          ((is "+") (vx-fold-op '+ args env))
          ((is "*") (vx-fold-op '* args env))
          ((is "-") (if (cdr args) (vx-fold-op '- args env) (vx-map-op (lambda (c) `(- ,c)) args env)))
          ((is "/") (vx-fold-op '/ args env))
          ((is "MIN") (vx-map-op (lambda (a b) `(min ,a ,b)) args env))
          ((is "MAX") (vx-map-op (lambda (a b) `(max ,a ,b)) args env))
          ((is "SQRT") (vx-map-op (lambda (c) `(sqrt (max 0f0 ,c))) args env))
          ((is "FRACT") (vx-map-op (lambda (c) `(- ,c (ffloor ,c))) args env))
          ((is "SIGN") (vx-map-op (lambda (c) `(cond ((> ,c 0f0) 1f0) ((< ,c 0f0) -1f0) (t 0f0))) args env))
          ((is "SATURATE") (vx-map-op (lambda (c) `(max 0f0 (min 1f0 ,c))) args env))
          ((is "CLAMP") (vx-map-op (lambda (x lo hi) `(max ,lo (min ,hi ,x))) args env))
          ((is "POW") (vx-map-op (lambda (a b) `(expt (max 0f0 ,a) ,b)) args env))
          ((is "ATAN2") (vx-map-op (lambda (y x) `(atan ,y ,x)) args env))
          ((assoc name *vx-unary-math* :test #'string=)
           (let ((fn (cdr (assoc name *vx-unary-math* :test #'string=))))
             (vx-map-op (lambda (c) `(,fn ,c)) args env)))
          ;; --- vector algebra ------------------------------------------------------------
          ((is "DOT")
           (multiple-value-bind (shapes comps binds) (vx-args args env)
             (unless (and (eq (first shapes) (second shapes))) (error "vexpr: dot needs equal shapes"))
             (values :f (list `(the f32 ,(vx-sum (mapcar (lambda (a b) `(* ,a ,b)) (first comps) (second comps)))))
                     binds)))
          ((is "CROSS")
           (multiple-value-bind (shapes comps binds) (vx-args args env)
             (unless (equal shapes '(:v3 :v3)) (error "vexpr: cross needs two :v3"))
             (multiple-value-bind (a ba) (vx-atomize (first comps))
               (multiple-value-bind (b bb) (vx-atomize (second comps))
                 (destructuring-bind (ax ay az) a
                   (destructuring-bind (bx by bz) b
                     (values :v3
                             (list `(- (* ,ay ,bz) (* ,az ,by))
                                   `(- (* ,az ,bx) (* ,ax ,bz))
                                   `(- (* ,ax ,by) (* ,ay ,bx)))
                             (append binds ba bb))))))))
          ((is "LENGTH2" "LEN2")
           (multiple-value-bind (shapes comps binds) (vx-args args env)
             (declare (ignore shapes))
             (multiple-value-bind (form b) (vx-sum-squares (first comps))
               (values :f (list form) (append binds b)))))
          ((is "LENGTH" "LEN")
           (multiple-value-bind (shapes comps binds) (vx-args args env)
             (declare (ignore shapes))
             (multiple-value-bind (form b) (vx-sum-squares (first comps))
               (values :f (list `(sqrt (the (single-float 0f0) ,form))) (append binds b)))))
          ((is "NORMALIZE")
           (multiple-value-bind (shapes comps binds) (vx-args args env)
             (multiple-value-bind (atoms ab) (vx-atomize (first comps))
               (let ((inv (gensym "INV")))
                 (values (first shapes)
                         (mapcar (lambda (c) `(* ,c ,inv)) atoms)
                         (append binds ab
                                 (list (list inv `(/ 1f0 (sqrt (max 1f-20 ,(vx-sum (mapcar (lambda (c) `(* ,c ,c)) atoms))))) 'f32)))))))) 
          ((is "LERP" "MIX")
           (destructuring-bind (a b s) args
             (let ((ga (gensym "A")) (gb (gensym "B")) (gs (gensym "S")))
               (vx `(let ((,ga ,a) (,gb ,b) (,gs ,s)) (+ ,ga (* (- ,gb ,ga) ,gs))) env))))
          ((is "SMOOTHSTEP")
           (destructuring-bind (e0 e1 x) args
             (let ((g0 (gensym "E")) (g1 (gensym "E")) (gt (gensym "T")))
               (vx `(let* ((,g0 ,e0) (,g1 ,e1) (,gt (saturate (/ (- ,x ,g0) (- ,g1 ,g0)))))
                      (* ,gt ,gt (- 3.0 (* 2.0 ,gt))))
                   env))))
          ;; --- constructors, swizzles, binding forms ----------------------------------------
          ((is "V2") (vx-construct :v2 args env))
          ((is "V3") (vx-construct :v3 args env))
          ((is "V4") (vx-construct :v4 args env))
          ((is "LISP") (values :f (list `(the f32 ,(first args))) '()))
          ((is "LET") (vx-let (first args) (rest args) env nil))
          ((is "LET*") (vx-let (first args) (rest args) env t))
          ((and name (vx-swizzle-indices name))
           (multiple-value-bind (shape comps binds) (vx (first args) env)
             (declare (ignore shape))
             (let ((idx (vx-swizzle-indices name)))
               (values (vx-shape-for-size (length idx)) (mapcar (lambda (i) (nth i comps)) idx) binds))))
          ;; --- comparisons and conditionals ----------------------------------------------------
          ((is "<" ">" "<=" ">=" "=")
           (multiple-value-bind (shapes comps binds) (vx-args args env)
             (declare (ignore shapes))
             (values :bool (list `(,(intern name :cl) ,(first (first comps)) ,(first (second comps)))) binds)))
          ((is "AND" "OR" "NOT")
           (multiple-value-bind (shapes comps binds) (vx-args args env)
             (declare (ignore shapes))
             (values :bool (list `(,(intern name :cl) ,@(mapcar #'first comps))) binds)))
          ((is "IF")
           (destructuring-bind (test then else) args
             (multiple-value-bind (ts tc tb) (vx test env)
               (declare (ignore ts))
               (multiple-value-bind (shapes comps binds) (vx-args (list then else) env)
                 (unless (eq (first shapes) (second shapes)) (error "vexpr: IF branches differ in shape"))
                 (let ((g (gensym "COND")))
                   (values (first shapes)
                           (mapcar (lambda (a b) `(the f32 (if ,g ,a ,b))) (first comps) (second comps))
                           (append tb binds (list (list g (first tc) 't)))))))))
          ;; --- calls to other VFNs: inlined by substitution ----------------------------------------
          ((and (symbolp op) (get op 'vfn))
           (destructuring-bind (params shapes result-shape &rest body) (get op 'vfn)
             (declare (ignore shapes result-shape))
             (unless (= (length params) (length args)) (error "vexpr: ~S takes ~D arguments" op (length params)))
             (vx `(let ,(mapcar #'list params args) ,@body) env)))
          (t (error "vexpr: unknown operator ~S" op))))))

  (defun vx-fold-op (op args env)
    "n-ary + - * / over broadcast arguments."
    (multiple-value-bind (shapes comps binds) (vx-args args env)
      (multiple-value-bind (shape comps2 b2) (vx-unify shapes comps)
        (values shape (apply #'mapcar (lambda (&rest cs) `(the f32 (,op ,@cs))) comps2)
                (append binds b2)))))

  (defun vx-build (params result-shape body)
    "The code generator behind VEXPR: open params, run the body, close the result."
    (let ((env '()) (open-binds '()))
      (dolist (p params)
        (destructuring-bind (name shape) p
          (if (member shape '(:f :bool))
              (push (list name shape name) env)
              (let* ((info (micro-info (vx-type shape)))
                     (atoms (mapcar (lambda (acc) (declare (ignore acc)) (gensym (symbol-name name)))
                                    (getf info :accessors))))
                (loop for a in atoms for acc in (getf info :accessors)
                      do (push (list a `(,acc ,name) 'f32) open-binds))
                (push (list* name shape atoms) env)))))
      (multiple-value-bind (shape comps binds) (vx body env)
        (unless (eq shape result-shape)
          (error "vexpr: body has shape ~S but ~S was declared" shape result-shape))
        (let* ((all (append (reverse open-binds) binds))
               (f32-vars (loop for (v nil type) in all when (eq type 'f32) collect v))
               (result (ecase result-shape
                         (:f `(the f32 ,(first comps)))
                         (:bool (first comps))
                         ((:v2 :v3 :v4) `(,(getf (micro-info (vx-type result-shape)) :make) ,@comps)))))
          `(let* ,(mapcar (lambda (b) (list (first b) (second b))) all)
             (declare (type f32 ,@f32-vars) (ignorable ,@(mapcar #'first all)))
             ,result))))))

(defmacro vexpr (params result-shape body)
  "Compile one vector expression in place:
  (vexpr ((a :v3) (s :f)) :v3 (* (normalize a) s))"
  (vx-build params result-shape body))

(defmacro define-vfn (name (&rest params) result-shape &body body)
  "Define NAME as an inline function whose body is compiled by the vexpr compiler.
PARAMS are (name shape) pairs. The definition is also remembered at compile time so
other vexpr bodies can call NAME and have it inlined without building a struct."
  (let ((doc (when (and (stringp (car body)) (cdr body)) (pop body)))
        (names (mapcar #'first params)))
    `(progn
       (eval-when (:compile-toplevel :load-toplevel :execute)
         (setf (get ',name 'vfn) '(,names ,(mapcar #'second params) ,result-shape ,@body)))
       (declaim (inline ,name))
       (defun ,name ,names
         ,@(when doc (list doc))
         (declare ,@(loop for (n shape) in params
                          collect (case shape ((:f) `(type f32 ,n)) ((:bool) `(ignorable ,n)) (t `(type ,(vx-type shape) ,n)))))
         (vexpr ,params ,result-shape ,(car (last body))))
       (eval-when (:compile-toplevel :load-toplevel :execute) (export ',name))
       ',name)))
