;;;; bin/test.lisp — run the engine and game test suites; exit status 1 if anything fails.
;;;;     sbcl --script bin/test.lisp            (release build: safety 0 in the hot files)
;;;;     sbcl --script bin/test.lisp debug      (safety 1: type errors are caught and reported)

(require :asdf)
(when (equal (second sb-ext:*posix-argv*) "debug") (push :leaf-debug *features*))
(load (merge-pathnames "../load.lisp" *load-truename*))
(handler-bind ((style-warning #'muffle-warning))
  ;; always recompile: cached fasls do not know which build mode (:leaf-debug) made them
  (asdf:load-system :leaf :force t)
  (asdf:load-system :tanuki/tests :force t)
  (asdf:load-system :leaf/tests))
(let ((engine (uiop:symbol-call :leaf-tests :run))
      (game (uiop:symbol-call :tanuki-tests :run)))
  (uiop:quit (if (and engine game) 0 1)))
