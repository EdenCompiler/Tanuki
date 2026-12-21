;;;; glsl.lisp — LAYER 3 DSL: shaders as s-expressions.
;;;;
;;;; Shaders are written in Lisp syntax and compiled to GLSL text at macroexpansion time
;;;; (so they are plain strings in the fasl, and a typo in the DSL is a *compile* error, not
;;;; a runtime GL log). The translator is a few small pure functions — easy to extend.
;;;;
;;;;   (define-shader toon
;;;;     (:vertex
;;;;       (in 0 vec3 a-pos)  (uniform mat4 view-proj)  (out vec3 v-pos)
;;;;       (defun main () void
;;;;         (setf v-pos a-pos)
;;;;         (setf gl-position (* view-proj (vec4 a-pos 1.0)))))
;;;;     (:fragment ...))
;;;;
;;;; Naming: FOO-BAR becomes foo_bar. A few built-ins have aliases (GL-POSITION ->
;;;; gl_Position); anything else with lower-case letters (|texelFetch|) is passed through.
;;;;
;;;; Expressions: numbers, symbols, (+ - * /) infix, comparisons, AND OR NOT, IF as ?:,
;;;;   (.xyz v) swizzles, (aref a i), and any other (f args...) is a GLSL call.
;;;; Statements: LET (type name init), SETF, INCF DECF MULF, IF, WHEN, FOR (i from to),
;;;;   RETURN DISCARD BREAK CONTINUE PROGN.
;;;; Top level: UNIFORM IN OUT FLAT-IN FLAT-OUT CONST DEFUN INCLUDE.

(in-package :leaf)

(export-api shader-spec shader-spec-p make-shader-spec shader-spec-name shader-spec-vertex
            shader-spec-fragment define-shader define-glsl-chunk glsl-expr glsl-program-source)

(define-record shader-spec (:export t)
  "The two GLSL source strings of a program. Pure data; the renderer compiles it."
  (name nil) (vertex "" :type string) (fragment "" :type string))

(eval-when (:compile-toplevel :load-toplevel :execute)

  (defparameter *glsl-aliases*
    '(("GL-POSITION" . "gl_Position") ("GL-FRAG-COORD" . "gl_FragCoord")
      ("GL-INSTANCE-ID" . "gl_InstanceID") ("GL-VERTEX-ID" . "gl_VertexID")
      ("GL-POINT-COORD" . "gl_PointCoord") ("GL-POINT-SIZE" . "gl_PointSize")
      ("TEXEL-FETCH" . "texelFetch") ("TEXTURE-SIZE" . "textureSize")
      ("SAMPLER2D" . "sampler2D") ("EXPT" . "pow") ("SQRT" . "sqrt")))

  (defun glsl-name (sym)
    (let* ((n (symbol-name sym)) (alias (assoc n *glsl-aliases* :test #'string=)))
      (cond (alias (cdr alias))
            ((some #'lower-case-p n) n)                 ; |camelCase| written with bars: verbatim
            (t (substitute #\_ #\- (string-downcase n))))))

  (defun glsl-number (x)
    (etypecase x
      (integer (format nil "~D" x))
      (float (let ((*read-default-float-format* 'single-float))
               (prin1-to-string (float x 1f0))))))

  (defun glsl-join (strings separator)
    (with-output-to-string (s)
      (loop for (item . more) on strings do (write-string item s) (when more (write-string separator s)))))

  (defun glsl-expr (form)
    (cond
      ((null form) "false")
      ((eq form t) "true")
      ((numberp form) (glsl-number form))
      ((symbolp form) (glsl-name form))
      ((stringp form) form)                              ; raw GLSL escape hatch
      (t (destructuring-bind (op &rest args) form
           (let ((name (and (symbolp op) (symbol-name op))))
             (flet ((is (&rest names) (member name names :test #'string=))
                    (ex (f) (glsl-expr f)))
               (cond
                 ((is "+" "*" "/") (format nil "(~A)" (glsl-join (mapcar #'ex args) (format nil " ~A " name))))
                 ((is "-") (if (cdr args)
                               (format nil "(~A)" (glsl-join (mapcar #'ex args) " - "))
                               (format nil "(-~A)" (ex (first args)))))
                 ((is "<" ">" "<=" ">=" "!=") (format nil "(~A ~A ~A)" (ex (first args)) name (ex (second args))))
                 ((is "==" "=") (format nil "(~A == ~A)" (ex (first args)) (ex (second args))))
                 ((is "AND") (format nil "(~A)" (glsl-join (mapcar #'ex args) " && ")))
                 ((is "OR") (format nil "(~A)" (glsl-join (mapcar #'ex args) " || ")))
                 ((is "NOT") (format nil "(!~A)" (ex (first args))))
                 ((is "IF") (format nil "(~A ? ~A : ~A)" (ex (first args)) (ex (second args)) (ex (third args))))
                 ((is "AREF") (format nil "~A[~A]" (ex (first args)) (ex (second args))))
                 ((and name (> (length name) 1) (char= (char name 0) #\.))
                  (format nil "~A.~A" (ex (first args)) (string-downcase (subseq name 1))))
                 (t (format nil "~A(~A)" (glsl-name op) (glsl-join (mapcar #'ex args) ", "))))))))))

  (defun glsl-pad (depth) (make-string (* 2 depth) :initial-element #\Space))

  (defun glsl-stmts (forms depth) (mapcan (lambda (f) (glsl-stmt f depth)) forms))

  (defun glsl-block (form depth)
    "Statements of a branch: a PROGN contributes its body, anything else is one statement."
    (if (and (consp form) (symbolp (car form)) (string= (symbol-name (car form)) "PROGN"))
        (glsl-stmts (cdr form) depth)
        (glsl-stmt form depth)))

  (defun glsl-stmt (form depth)
    "Returns a list of source lines."
    (let ((pad (glsl-pad depth)))
      (flet ((line (control &rest args) (list (concatenate 'string pad (apply #'format nil control args)))))
        (if (atom form)
            (line "~A;" (glsl-expr form))
            (let ((name (and (symbolp (car form)) (symbol-name (car form)))) (args (cdr form)))
              (flet ((is (&rest names) (member name names :test #'string=)))
                (cond
                  ((is "LET" "LET*")
                   (append (line "{")
                           (mapcan (lambda (b) (destructuring-bind (type var init) b
                                                 (line "  ~A ~A = ~A;" (glsl-name type) (glsl-name var) (glsl-expr init))))
                                   (first args))
                           (glsl-stmts (rest args) (1+ depth))
                           (line "}")))
                  ((is "SETF") (loop for (place value) on args by #'cddr
                                     append (line "~A = ~A;" (glsl-expr place) (glsl-expr value))))
                  ((is "INCF") (line "~A += ~A;" (glsl-expr (first args)) (if (cdr args) (glsl-expr (second args)) "1")))
                  ((is "DECF") (line "~A -= ~A;" (glsl-expr (first args)) (if (cdr args) (glsl-expr (second args)) "1")))
                  ((is "MULF") (line "~A *= ~A;" (glsl-expr (first args)) (glsl-expr (second args))))
                  ((is "IF")
                   (append (line "if (~A) {" (glsl-expr (first args)))
                           (glsl-block (second args) (1+ depth))
                           (if (cddr args)
                               (append (line "} else {") (glsl-block (third args) (1+ depth)) (line "}"))
                               (line "}"))))
                  ((is "WHEN")
                   (append (line "if (~A) {" (glsl-expr (first args))) (glsl-stmts (rest args) (1+ depth)) (line "}")))
                  ((is "FOR")
                   (destructuring-bind ((var from to) &rest body) args
                     (append (line "for (int ~A = ~A; ~A < ~A; ~A++) {" (glsl-name var) (glsl-expr from)
                                   (glsl-name var) (glsl-expr to) (glsl-name var))
                             (glsl-stmts body (1+ depth)) (line "}"))))
                  ((is "RETURN") (if args (line "return ~A;" (glsl-expr (first args))) (line "return;")))
                  ((is "DISCARD") (line "discard;"))
                  ((is "BREAK") (line "break;"))
                  ((is "CONTINUE") (line "continue;"))
                  ((is "PROGN") (glsl-stmts args depth))
                  (t (line "~A;" (glsl-expr form))))))))))

  (defun glsl-param (p)
    (if (= (length p) 3)
        (format nil "~A ~A ~A" (glsl-name (first p)) (glsl-name (second p)) (glsl-name (third p)))
        (format nil "~A ~A" (glsl-name (first p)) (glsl-name (second p)))))

  (defun glsl-toplevel (form)
    "Returns a list of source lines for one top-level declaration."
    (let ((name (symbol-name (car form))) (args (cdr form)))
      (flet ((is (&rest names) (member name names :test #'string=)))
        (cond
          ((is "UNIFORM") (destructuring-bind (type var &optional count) args
                            (list (if count (format nil "uniform ~A ~A[~D];" (glsl-name type) (glsl-name var) count)
                                      (format nil "uniform ~A ~A;" (glsl-name type) (glsl-name var))))))
          ((is "IN" "OUT" "FLAT-IN" "FLAT-OUT")
           (let* ((location (and (integerp (first args)) (pop args)))
                  (dir (if (is "IN" "FLAT-IN") "in" "out"))
                  (flat (if (is "FLAT-IN" "FLAT-OUT") "flat " "")))
             (list (format nil "~@[layout(location = ~D) ~]~A~A ~A ~A;" location flat dir (glsl-name (first args)) (glsl-name (second args))))))
          ((is "CONST") (destructuring-bind (type var init) args
                          (list (format nil "const ~A ~A = ~A;" (glsl-name type) (glsl-name var) (glsl-expr init)))))
          ((is "DEFUN")
           (destructuring-bind (fname params ret &rest body) args
             (append (list (format nil "~A ~A(~A) {" (glsl-name ret) (glsl-name fname) (glsl-join (mapcar #'glsl-param params) ", ")))
                     (glsl-stmts body 1)
                     (list "}" ""))))
          (t (error "glsl: unknown top-level form ~S" form))))))

  (defun glsl-expand-includes (forms &optional stack)
    (mapcan (lambda (f)
              (if (and (consp f) (symbolp (car f)) (string= (symbol-name (car f)) "INCLUDE"))
                  (mapcan (lambda (chunk)
                            (when (member chunk stack) (error "glsl: cyclic include ~{~S~^ -> ~}" (reverse (cons chunk stack))))
                            (when (> (length stack) 64) (error "glsl: include nesting exceeds 64"))
                            (glsl-expand-includes (or (get chunk 'glsl-chunk) (error "glsl: unknown chunk ~S" chunk)) (cons chunk stack)))
                          (cdr f))
                  (list f)))
            forms))

  (defun glsl-program-source (forms &optional (version "330 core"))
    "Compile top-level shader FORMS to a GLSL source string."
    (format nil "#version ~A~%~{~A~%~}" version (mapcan #'glsl-toplevel (glsl-expand-includes forms)))))

(defmacro define-glsl-chunk (name &body forms)
  "A reusable block of top-level GLSL (noise functions, lighting) for (include NAME)."
  `(eval-when (:compile-toplevel :load-toplevel :execute)
     (setf (get ',name 'glsl-chunk) ',forms)
     ',name))

(defmacro define-shader (name &body clauses)
  "Define (NAME) => a SHADER-SPEC. CLAUSES: (:vertex forms...) (:fragment forms...).
The GLSL is generated while this form is compiled."
  (let ((vertex (cdr (assoc :vertex clauses))) (fragment (cdr (assoc :fragment clauses))))
    `(defun ,name ()
       (make-shader-spec :name ',name
                         :vertex ,(glsl-program-source vertex)
                         :fragment ,(glsl-program-source fragment)))))
