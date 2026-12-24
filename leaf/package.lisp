;;;; package.lisp — one package for the whole engine.
;;;;
;;;; Each file begins with (export-api ...) listing what it offers the outside world,
;;;; so the head of a file doubles as its table of contents.

(eval-when (:compile-toplevel :load-toplevel :execute)
  ;; Not DEFPACKAGE: EXPORT-API grows the export list at compile time, and a later DEFPACKAGE
  ;; (when the fasl loads) would complain about the difference.
  (unless (find-package :leaf)
    (make-package :leaf :use '(:cl))))

(in-package :leaf)

(defmacro export-api (&rest names)
  "Export NAMES from :LEAF (at compile time and at load time)."
  `(eval-when (:compile-toplevel :load-toplevel :execute)
     (export ',names :leaf)))

(export-api export-api)

;;; --- Build policy --------------------------------------------------------------
;;; Layer 1 is "highly optimized Lisp": SBCL, typed single-floats, inline accessors.
;;; Push :leaf-debug onto *features* before loading to keep full type checks.

(defmacro declaim-fast ()
  "Put at the top of any file whose code is hot. Safety 0 unless :leaf-debug is set."
  `(progn
     (declaim (optimize (speed 3) (debug 0) (safety #+leaf-debug 1 #-leaf-debug 0)))
     #+sbcl (declaim (sb-ext:muffle-conditions sb-ext:compiler-note))
     #-sbcl (progn)))

(export-api declaim-fast)

(deftype f32 () 'single-float)
(export-api f32)

(defmacro show-expansion (form)
  "Print one macroexpansion step of FORM — handy for exploring Leaf's DSL layers."
  `(let ((*print-pretty* t) (*print-right-margin* 100) (*print-case* :downcase))
     (pprint (macroexpand-1 ',form))
     (values)))

(export-api show-expansion)

(defmacro define-load-time-global (name value)
  #+sbcl `(sb-ext:define-load-time-global ,name ,value)
  #-sbcl `(defparameter ,name ,value))
