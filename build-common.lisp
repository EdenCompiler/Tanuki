;;;; build-common.lisp — what the platform build scripts share. Load it; do not run it.
;;;;
;;;; An SBCL executable is the running Lisp image written to disk, so a build is:
;;;;   1. compile changed modules and their dependencies (or clean on request),
;;;;   2. collect the files that travel with it: mods/, the README and the platform's libraries,
;;;;   3. save the image with TANUKI:EXECUTABLE-MAIN as its entry point.
;;;; Because the executable *is* the image, it can only be made on the platform it is for: run
;;;; build-linux.lisp on Linux and build-windows.lisp on Windows.

(require :asdf)

(defun host-platform ()
  (cond ((member :win32 *features*) :windows)
        ((member :linux *features*) :linux)
        (t :unsupported)))

(defun die (control &rest arguments)
  "Print a one-line explanation and stop with a failing exit status (no backtrace for a user mistake)."
  (format *error-output* "~&build: ~?~%" control arguments)
  (finish-output *error-output*)
  (uiop:quit 1))

(defun directory-of (file)
  (make-pathname :name nil :type nil :version nil :defaults file))

(defun copy-folder (from to)
  "Copy the folder FROM (and everything under it) to the folder TO."
  (ensure-directories-exist to)
  (dolist (file (uiop:directory-files from))
    (uiop:copy-file file (merge-pathnames (file-namestring file) to)))
  (dolist (folder (uiop:subdirectories from))
    (copy-folder folder (merge-pathnames (make-pathname :directory (list :relative (first (last (pathname-directory folder))))) to))))

(defun find-library (name root platform)
  "A library file NAME the project ships next to the sources (./, ./libs/ or ./libs/PLATFORM/), or NIL."
  (find-if #'probe-file
           (list (merge-pathnames name root)
                 (merge-pathnames (format nil "libs/~A" name) root)
                 (merge-pathnames (format nil "libs/~(~A~)/~A" platform name) root))))

(defun build-game (&key platform root executable-name libraries compress clean notes)
  "Compile the game and write ROOT/dist/PLATFORM/EXECUTABLE-NAME with its mods, README and LIBRARIES.
NOTES are lines printed at the end of the build, for whoever has to run the result."
  (unless (eq platform (host-platform))
    (die "this script builds the ~(~A~) version, and SBCL cannot cross-compile: it saves the Lisp image ~
it is running in. Run it with SBCL on ~(~A~) (this machine is ~(~A~))." platform platform (host-platform)))
  (when (member :leaf-debug *features*)
    (die "a release build must not have :leaf-debug in *features*."))
  (load (merge-pathnames "load.lisp" root))
  (let ((output (merge-pathnames (format nil "dist/~(~A~)/" platform) root)))
    (format t "~&== Compiling the game (~A) ==~%" (if clean "clean build" "incremental cache"))
    (let ((*compile-verbose* nil) (*compile-print* nil) (*load-verbose* nil))   ; real warnings still show
      (handler-bind ((style-warning #'muffle-warning))
        (asdf:load-system :tanuki/play :force (when clean '(:leaf :leaf-gl :leaf-audio :tanuki :tanuki/play)))))

    (format t "~&== Packaging ~A ==~%" (uiop:symbol-call :tanuki :public-game-label))
    (format t "~&== Collecting files into ~A ==~%" output)
    (uiop:delete-directory-tree output :validate t :if-does-not-exist :ignore)
    (ensure-directories-exist output)
    (copy-folder (merge-pathnames "mods/" root) (merge-pathnames "mods/" output))
    (uiop:copy-file (merge-pathnames "README.md" root) (merge-pathnames "README.md" output))
    (when (and (eq platform :linux) (probe-file (merge-pathnames "tools/run-cpu.sh" root)))
      (let ((script (merge-pathnames "run-cpu.sh" output)))
        (uiop:copy-file (merge-pathnames "tools/run-cpu.sh" root) script)
        (uiop:run-program (list "chmod" "+x" (namestring script)))))
    (when (probe-file (merge-pathnames "assets/tanuki-icon.svg" root))
      (copy-folder (merge-pathnames "assets/" root) (merge-pathnames "assets/" output)))
    (let ((native (merge-pathnames "dist/native/libleaf_kernels.so" root)))
      (when (and (eq platform :linux) (probe-file native))
        (uiop:copy-file native (merge-pathnames "libleaf_kernels.so" output))))
    (dolist (library libraries)
      (let ((found (find-library library root platform)))
        (if found
            (progn (uiop:copy-file found (merge-pathnames library output)) (format t "   copied ~A~%" library))
            (format t "   NOTE: ~A was not found in ./, ./libs/ or ./libs/~(~A~)/ - add it next to the executable.~%" library platform))))

    (let* ((executable (merge-pathnames executable-name output))
           (entry (fdefinition (uiop:find-symbol* :executable-main :tanuki)))
           (compression (and (find :sb-core-compression *features*) compress)))
      (when (and compress (not compression))
        (format t "   NOTE: this SBCL has no core compression; writing an uncompressed executable.~%"))
      (format t "~&== Writing ~A ==~%" executable)
      (format t "~{   ~A~%~}" notes)
      (finish-output)
      ;; The saved image is the Lisp that is running right now, so nothing after this call runs.
      (apply #'sb-ext:save-lisp-and-die (sb-ext:native-namestring executable)
             :executable t :toplevel entry :save-runtime-options t
             (when compression (list :compression compression))))))
