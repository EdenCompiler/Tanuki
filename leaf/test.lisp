;;;; test.lisp — a deliberately tiny test framework (no dependencies).
;;;;
;;;;   (deftest vec-lerp (check-approx 5.0 (v3-x (v3-lerp a b 0.5))))
;;;;   (run-tests 'my-suite)       ; or (leaf-tests:run) from bin/test.lisp
;;;;
;;;; Tests are registered on a symbol property per suite — the one piece of registry-style
;;;; global state in Leaf, and it exists only to find tests.

(in-package :leaf)

(export-api deftest check check= check-approx check-error run-tests *failures*)

(defvar *failures* nil "Bound by RUN-TESTS; CHECK pushes failure descriptions here.")
(defvar *current-test* nil)

(defmacro deftest (name &body body)
  "Define a test in the suite named by the current package."
  `(progn
     (defun ,name () ,@body)
     (pushnew ',name (get (intern (package-name *package*) :keyword) 'tests))
     ',name))

(defun note-failure (control &rest args)
  (push (format nil "~A: ~?" *current-test* control args) *failures*))

(defmacro check (form &optional description)
  `(unless ,form (note-failure "~S failed~@[ (~A)~]" ',form ,description)))

(defmacro check= (expected actual &key (test '#'equal))
  `(let ((e ,expected) (a ,actual))
     (unless (funcall ,test e a) (note-failure "expected ~S but got ~S from ~S" e a ',actual))))

(defmacro check-approx (expected actual &optional (epsilon 1f-4))
  `(let ((e ,expected) (a ,actual))
     (unless (and (realp a) (< (abs (- e a)) ,epsilon)) (note-failure "expected ~S ~~ ~S from ~S" e a ',actual))))

(defmacro check-error (form &optional (condition-type 'error))
  `(handler-case (progn ,form (note-failure "~S should have signalled ~S" ',form ',condition-type))
     (,condition-type () nil)))

(defun run-tests (suite-package)
  "Run every test registered by SUITE-PACKAGE (a package designator). Returns T when all pass."
  (let* ((tests (reverse (get (intern (string-upcase (string suite-package)) :keyword) 'tests)))
         (*failures* '()) (passed 0))
    (dolist (test tests)
      (let ((before (length *failures*)) (*current-test* test))
        (handler-case (funcall test)
          (error (e) (note-failure "signalled ~A" e)))
        (if (= before (length *failures*)) (incf passed) (format t "  FAIL ~A~%" test))))
    (dolist (f (reverse *failures*)) (format t "    ~A~%" f))
    (format t "~&~A: ~D/~D tests passed~%" suite-package passed (length tests))
    (null *failures*)))
