;;;; loader.lisp — legacy files, multi-file manifests, and isolated validation.
;;;; Cooperative mod guard rails, NOT a security boundary for hostile code.
(in-package :tanuki)
(defvar *mod-load-serial* 0)
(defparameter *mod-origins* (make-hash-table :test #'eq :weakness :key))
(defparameter +mod-authoring-symbols+ '(cl:defun cl:defparameter))

(defun mod-package (&optional path)
  "Each load gets its own namespace. Helpers in separate mods may share names."
  (make-mod-package (if path (format nil "TANUKI-MOD/~D" (incf *mod-load-serial*)) :tanuki-mod)
                    :use '(:tanuki-api) :allow (append *safe-cl-symbols* +mod-authoring-symbols+)))

(defun mod-allowed-symbol-p (symbol)
  (or (api-symbol-p symbol) (member symbol +mod-authoring-symbols+)))

(defun verify-mod-definitions (forms package)
  ;; A local helper may not redefine a public API or COMMON-LISP function.
  ;; The symbol audit is still only a cooperative guard rail.
  (labels ((walk (form)
             (when (consp form)
               (when (member (first form) '(cl:defun cl:defparameter define-model))
                 (let ((symbol (second form)))
                   (unless (and (symbolp symbol) (eq (symbol-package symbol) package))
                     (error "A mod can only define its own helpers, not ~S." symbol))))
               (walk (car form)) (walk (cdr form)))))
    (dolist (form forms) (walk form)))
  forms)

(defun read-mod-file (path &optional (package (mod-package path)))
  "Read and vet a single UTF-8 source file without evaluation."
  (verify-mod-definitions
   (read-mod-forms path package :allowed-packages (list package) :allowed-symbol-p #'mod-allowed-symbol-p)
   package))

(defun mod-manifest-path (folder) (merge-pathnames "manifest.sexp" folder))
(defun read-mod-manifest (folder)
  "Optional, data-only authoring manifest. Files are loaded in declared order."
  (let ((path (mod-manifest-path folder)))
    (when (probe-file path)
      (let ((*read-eval* nil) (*package* (find-package :keyword)))
        (with-open-file (in path :external-format :utf-8)
          (let ((data (read in nil nil)))
            (unless (and (listp data) (integerp (getf data :api 1))
                         (<= 1 (getf data :api 1) +mod-api-version+)
                         (keywordp (getf data :id)) (getf data :id)
                         (listp (getf data :files)) (<= 1 (length (getf data :files)) 32)
                         (every #'stringp (getf data :files)) (null (read in nil nil)))
              (error "Invalid manifest: use (:id :my-mod :api 2 :files (\"models.lisp\" \"mod.lisp\"))."))
            data))))))

(defun safe-mod-source (folder name)
  "A manifest may load only Lisp sources physically inside its own folder."
  (let* ((relative (pathname name)) (dir (pathname-directory relative)))
    (unless (and (string-equal (or (pathname-type relative) "") "lisp")
                 (pathname-name relative)
                 (not (wild-pathname-p relative))
                 (member (pathname-device relative) '(nil :unspecific))
                 (or (null dir) (and (eq (first dir) :relative)
                                     (every (lambda (p) (and (stringp p) (not (member p '("." "..") :test #'string=)))) (rest dir))))
                 (not (or (search "\\" name) (search ":" name))))
      (error "Manifest source must be a relative .lisp path: ~S" name))
    (let* ((file (merge-pathnames relative folder))
           (real-folder (truename folder)) (real-file (truename file))
           (a (pathname-directory real-folder)) (b (pathname-directory real-file)))
      (unless (and (<= (length a) (length b)) (equal a (subseq b 0 (length a))))
        (error "Manifest source escapes its mod folder: ~S" name))
      real-file)))

(defun check-mod-metadata (mod)
  (unless (and (game-mod-p mod) (keywordp (game-mod-name mod))
               (not (member (game-mod-name mod) '(nil :nameless)))
               (stringp (game-mod-version mod)) (plusp (length (game-mod-version mod)))
               (listp (game-mod-requires mod)) (every #'keywordp (game-mod-requires mod))
               (functionp (game-mod-install mod))
               (integerp (game-mod-api mod)) (<= 1 (game-mod-api mod) +mod-api-version+))
    (error "Invalid mod metadata or unsupported API version (supported: 1-~D)." +mod-api-version+))
  (validate-mod-credits mod))

(defun load-mod-sources (folder files &optional manifest)
  (let* ((package (mod-package folder))
         ;; READ ALL sources before evaluating any, even if the last is broken.
         (forms (loop for file in files append (read-mod-file file package)))
         (*package* package)
         (mods (remove-if-not #'game-mod-p (mapcar #'eval forms))))
    (unless mods (error "No DEFINE-MOD form produced a mod."))
    (when manifest
      (unless (and (= (length mods) 1)
                   (eq (getf manifest :id) (game-mod-name (first mods)))
                   (= (getf manifest :api 1) (game-mod-api (first mods))))
        (error "Manifest :id and :api must match the single DEFINE-MOD declaration.")))
    (dolist (mod mods)
      (check-mod-metadata mod)
      (setf (gethash mod *mod-origins*) (namestring folder)))
    mods))

(defun load-mod-file (path)
  "The backwards-compatible single-file loader; a fresh package per file."
  (let ((folder (make-pathname :name nil :type nil :defaults path)))
    (load-mod-sources folder (list path))))

(defun load-mod-folder (folder)
  (let ((manifest (read-mod-manifest folder)))
    (if manifest
        (let* ((names (getf manifest :files))
               (files (mapcar (lambda (name) (safe-mod-source folder name)) names)))
          (unless (= (length files) (length (remove-duplicates files :test #'equal)))
            (error "Manifest repeats a source file."))
          (load-mod-sources folder files manifest))
        (load-mod-file (merge-pathnames "mod.lisp" folder)))))

(defun mod-origin (mod) (or (gethash mod *mod-origins*) (symbol-name (game-mod-name mod))))

(defun validate-mod-batch (mods &optional (base (base-mod-registry)))
  "Select a stable dependency-ordered subset, skipping only bad/cyclic/missing
mods and their dependents. Validate each installer against the immutable
registry before admitting it."
  (let ((registry base) (accepted nil) (pending nil) (problems nil)
        (seen (make-hash-table :test #'eq)))
    (dolist (name (registry-mods base)) (setf (gethash name seen) t))
    (labels ((problem (mod text) (push (cons (mod-origin mod) text) problems)))
      (dolist (mod mods)
        (let ((name (game-mod-name mod)))
          (if (gethash name seen)
              (problem mod (format nil "Duplicate mod ID ~A; IDs must be unique." name))
              (progn (setf (gethash name seen) t) (push mod pending)))))
      (setf pending (nreverse pending))
      (loop while pending do
        (let ((ready (find-if (lambda (mod) (every (lambda (req) (member req (registry-mods registry))) (game-mod-requires mod))) pending)))
          (if ready
              (progn
                (setf pending (remove ready pending :count 1))
                (handler-case
                    (let ((next (registry-install registry ready)))
                      (unless (registry-p next) (error "Installer did not return a registry."))
                      (setf registry next)
                      (push ready accepted))
                  (error (c) (problem ready (format nil "Installer failed: ~A" c)))))
              (progn
                (dolist (mod pending)
                  (problem mod (format nil "Unresolved dependencies (missing, failed, or cyclic): ~{~A~^, ~}."
                                       (remove-if (lambda (req) (member req (registry-mods registry))) (game-mod-requires mod)))))
                (setf pending nil))))))
    (values (nreverse accepted) (nreverse problems) registry)))

(defun load-mods (directory)
  "Load legacy and manifest folders, returning valid mods and per-folder problems."
  (unless (uiop:directory-exists-p directory) (return-from load-mods (values nil nil)))
  (let ((mods '()) (problems '()))
    (dolist (folder (sort (uiop:subdirectories (uiop:ensure-directory-pathname directory)) #'string< :key #'namestring))
      (when (or (probe-file (merge-pathnames "mod.lisp" folder)) (probe-file (mod-manifest-path folder)))
        (handler-case (setf mods (append mods (load-mod-folder folder)))
          (error (c) (push (cons (namestring folder) (remove #\Newline (princ-to-string c))) problems)))))
    (multiple-value-bind (valid rejected registry) (validate-mod-batch mods)
      (declare (ignore registry))
      (values valid (append (nreverse problems) rejected)))))
