;;;; Make the systems discoverable and invalidate only stale compiled modules.
;;;; File CONTENTS are checked, not timestamps: archives can preserve old dates.
(require :asdf)

(let ((here (directory-namestring (or *load-truename* *default-pathname-defaults*))))
  (pushnew (pathname here) asdf:*central-registry* :test #'equal))

(defun game-source-files (root)
  (sort (loop for pattern in '("*.asd" "leaf/**/*.lisp" "leaf-gl/**/*.lisp"
                              "leaf-audio/**/*.lisp" "tanuki/**/*.lisp" "tests/**/*.lisp")
              append (directory (merge-pathnames pattern root)))
        #'string< :key #'namestring))

(defun content-fingerprint (file)
  "Stable 64-bit FNV-1a over bytes, independent of file date or Lisp hash salts."
  (let ((hash #xcbf29ce484222325)
        (buffer (make-array 8192 :element-type '(unsigned-byte 8))))
    (declare (type (unsigned-byte 64) hash))
    (with-open-file (in file :element-type '(unsigned-byte 8))
      (loop for n = (read-sequence buffer in) while (plusp n)
            do (dotimes (i n)
                 (setf hash (ldb (byte 64 0) (* (logxor hash (aref buffer i)) #x100000001b3))))))
    hash))

(defun sources-fingerprint (root)
  (loop for file in (game-source-files root)
        collect (cons (enough-namestring file root) (content-fingerprint file))))

(defun source-system (name)
  (let* ((path (pathname name)) (parts (pathname-directory path)))
    (cond ((and parts (second parts)) (second parts))
          ((string-equal (pathname-type path) "asd") (pathname-name path))
          (t name))))
(defun safe-read-stamp (stamp)
  (ignore-errors
    (with-open-file (in stamp)
      (let ((*read-eval* nil)) (read in nil nil)))))

(defun stale-source-names (current old)
  (let ((known (make-hash-table :test #'equal))
        (now (make-hash-table :test #'equal)))
    (dolist (entry old) (setf (gethash (car entry) known) (cdr entry)))
    (dolist (entry current) (setf (gethash (car entry) now) (cdr entry)))
    (append (loop for (name . hash) in current
                  unless (eql hash (gethash name known)) collect name)
            (loop for (name . hash) in old
                  unless (gethash name now) collect name))))

(defun stale-fasl-path (root relative)
  (asdf:apply-output-translations (compile-file-pathname (merge-pathnames relative root))))

(defun forget-stale-compilation (root)
  "Content-indexed incremental invalidation. ASDF rebuilds changed files and
their serial dependents. Do not discard unrelated engine, renderer, audio or
test FASLs just because a gameplay module changed."
  (let* ((cache (make-pathname :name nil :type nil :defaults
                               (asdf:apply-output-translations (merge-pathnames "leaf.asd" root))))
         (stamp (merge-pathnames "sources-v2.stamp" cache))
         (current (sources-fingerprint root))
         (record (safe-read-stamp stamp))
         (old (and (consp record) (eq (first record) :v2) (second record)))
         (changed (if old (stale-source-names current old) (mapcar #'car current)))
         (whole-systems (loop for name in changed
                              when (string-equal (pathname-type (pathname name)) "asd")
                                collect (source-system name)))
         (removed 0))
    (when changed
      (dolist (name (remove-duplicates
                     (append changed (loop for (name . hash) in current
                                           when (member (source-system name) whole-systems :test #'equal)
                                             collect name))
                     :test #'equal))
        (when (string-equal (pathname-type (pathname name)) "lisp")
          (let ((fasl (stale-fasl-path root name)))
            (when (probe-file fasl) (delete-file fasl) (incf removed)))))
      (ensure-directories-exist stamp)
      ;; Atomic replacement, so an interrupted launch never leaves a partial stamp.
      (let ((temporary (make-pathname :name (format nil "sources-v2-~D-~D" (get-universal-time) (random 1000000000))
                                      :type "tmp" :defaults stamp)))
        (with-open-file (out temporary :direction :output :if-exists :supersede)
          (write (list :v2 current) :stream out :readably t))
        (uiop:rename-file-overwriting-target temporary stamp))
      (format *error-output* "~&Source cache: ~D changed files, ~D stale modules invalidated.~%" (length changed) removed))
    (values (length changed) removed)))

(forget-stale-compilation (pathname (directory-namestring (or *load-truename* *default-pathname-defaults*))))
