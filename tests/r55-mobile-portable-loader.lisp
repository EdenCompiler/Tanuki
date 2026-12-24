;;;; Host ECL fallback for actual release portable modules; not device/GPU emulation.
(require :asdf)
(require :cmp)
(defparameter *host-copy*
  (unless (fboundp 'si::call-cfun)
    (compile nil '(lambda (raw dest)
      (ffi:c-inline (raw dest (length raw)) (:object :object :unsigned-long) :void
                    "__builtin_memcpy((#1)->vector.self.b8,(#0)->vector.self.b8,#2)" :one-liner t) dest))))
(pushnew :android *features*) (pushnew :leaf-mobile-build *features*) (pushnew :dffi *features*)
(setf *print-case* :upcase)
(defparameter *mod-dir* (truename "dist/android/precompiled/"))
(dolist (f (getf (with-open-file (in (merge-pathnames "manifest.sexp" *mod-dir*)) (read in)) :modules))
  (when (and *host-copy* (find-package :leaf))
    (let ((sym (find-symbol "*MOBILE-BULK-COPY*" :leaf)))
      (when (and sym (boundp sym)) (setf (symbol-value sym) *host-copy*))))
  (load (merge-pathnames f *mod-dir*) :verbose nil :print nil))
(format t "~&Portable manifest loaded.~%")
(dolist (f '("low-memory" "performance-r14" "performance-r15" "performance-r16" "streaming" "fast-shaders" "geometry-budget" "simulation-budget" "frame-meter"
             "parallel-runtime" "responsive-loop" "ui-cache" "packed-submit" "passive-render" "renderer-budget" "performance-r13"))
  (load (format nil "mobile/~A.lisp" f) :verbose nil :print nil))
