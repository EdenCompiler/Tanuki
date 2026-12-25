;;;; run.lisp — play the game straight from the source: no executable, no build step.
;;;;
;;;;     sbcl --script run.lisp [--mods FOLDER] [--no-mods] [--saves FOLDER]
;;;;
;;;; Needs SBCL, CFFI, GLFW 3 and an OpenGL 3.3 driver. Mods are read from ./mods/ unless told otherwise.
;;;; ASDF keeps the compiled code in its cache, so only the very first run (or the first run after you
;;;; edit a source file) spends a minute compiling; every other run just loads it. To get a program you
;;;; can hand to somebody who has no Lisp, use build-linux.lisp or build-windows.lisp instead.

(require :asdf)
(load (merge-pathnames "load.lisp" *load-truename*))

(format *error-output* "~&Loading Tanuki and the Quoted Moon 1.0 (incremental source cache)...~%")
(let ((*compile-verbose* nil) (*compile-print* nil) (*load-verbose* nil))     ; real warnings still show
  (handler-bind ((style-warning #'muffle-warning))
    (asdf:load-system :tanuki/play)))

(let ((native (merge-pathnames "dist/native/libleaf_kernels.so" (uiop:pathname-directory-pathname *load-truename*))))
  (when (probe-file native) (leaf-gl::enable-native-kernels native)))

(multiple-value-bind (mods help saves graphics version) (tanuki::parse-executable-arguments (rest sb-ext:*posix-argv*))
  (cond (help (write-line tanuki::+executable-usage+))
        (version (write-line (tanuki::public-game-label)))
        (t (tanuki:play :mods-directory (if (eq mods :default) tanuki::*default-mods-directory* mods)
                        :save-directory (if (eq saves :default) (tanuki:default-save-directory) saves)
                        :graphics graphics :width (if graphics 960 1280) :height (if graphics 540 720)))))
