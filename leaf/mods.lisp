;;;; mods.lisp — LAYER 3: the engine half of the mod system.
;;;;
;;;; A mod is a text file of Lisp forms. Reading it safely is generic engine work:
;;;;   1. read with *READ-EVAL* off, into a package that only sees a whitelist of symbols;
;;;;   2. walk the result and reject any symbol from a package that is not allowed
;;;;      (so `sb-ext:run-program`, `cl:delete-file`, `uiop:...` never make it through).
;;;; Turning the forms into game content is the game's job (see tanuki's mod API).
;;;;
;;;; This is a guard rail for cooperative modders, not a security boundary against
;;;; hostile code: run untrusted mods in a separate process.

(in-package :leaf)

(export-api *safe-cl-symbols* make-mod-package read-mod-forms mod-form-violations
            sort-by-dependencies)

(defparameter *safe-cl-symbols*
  '(+ - * / = /= < > <= >= 1+ 1- abs min max floor ceiling round truncate mod rem sqrt exp expt log
    sin cos tan atan float zerop plusp minusp evenp oddp
    cons car cdr first second third fourth rest list list* append reverse length nth nthcdr last butlast
    member assoc find position remove remove-if remove-if-not mapcar mapc mapcan reduce some every
    subseq copy-list sort identity constantly complement
    funcall apply lambda function quote
    let let* flet labels if when unless cond case and or not progn setq setf incf decf push pop
    dolist dotimes loop values multiple-value-bind destructuring-bind declare ignore ignorable
    the eq eql equal null atom consp listp numberp symbolp stringp integerp floatp
    t nil string= string-upcase concatenate format)
  "The slice of COMMON-LISP a mod may use. No I/O, no EVAL, no INTERN, no package access.")

(defun make-mod-package (name &key (use '()) (allow *safe-cl-symbols*))
  "A fresh package NAME that can see only ALLOW (from CL) plus everything exported by USE."
  (let ((package (or (find-package name) (make-package name :use '()))))
    (dolist (sym allow) (import (list (find-symbol (symbol-name sym) :cl)) package))   ; a LIST: (import nil ...) would import nothing at all
    (dolist (p use) (use-package p package))
    package))

(defun mod-form-violations (form allowed-packages)
  "Check all reachable symbols, including vector contents. Reject circular
graphs and excessive structure so a malformed mod cannot hang the reader."
  (let ((bad nil) (active (make-hash-table :test #'eq)) (visited (make-hash-table :test #'eq))
        (count 0))
    (labels ((walk (x depth)
               (when (> depth 512) (error "Mod form nesting exceeds 512."))
               (when (> (incf count) 500000) (error "Mod form exceeds 500000 terms."))
               (cond ((or (consp x) (and (vectorp x) (not (stringp x))))
                      (when (gethash x active) (error "Circular mod form is not supported."))
                      (unless (gethash x visited)
                        (setf (gethash x active) t)
                        (if (consp x)
                            ;; List tails do not count as nested expressions.
                            (progn (walk (car x) (1+ depth)) (walk (cdr x) depth))
                            (loop for element across x do (walk element (1+ depth))))
                        (remhash x active)
                        (setf (gethash x visited) t)))
                     ((and (arrayp x) (not (stringp x)))
                      (error "Multidimensional arrays are not mod literals."))
                     ((and (symbolp x) x (symbol-package x)
                           (not (member (symbol-package x) allowed-packages))
                           (not (eq (symbol-package x) (find-package :keyword))))
                      (pushnew x bad)))))
      (walk form 0))
    (nreverse bad)))

(defun read-mod-forms (path package &key (allowed-packages (list package)) allowed-symbol-p)
  "Read all forms of the file at PATH into PACKAGE. Signals an error naming forbidden symbols.
ALLOWED-SYMBOL-P, when given, is a predicate that can approve individual symbols whose home
package is not allowed (e.g. an API package that re-exports a chosen few symbols)."
  (let ((*package* package) (*read-eval* nil) (forms '()))
    (with-open-file (in path :external-format :utf-8)
      (when (> (file-length in) (* 4 1024 1024)) (error "Mod source exceeds 4 MiB."))
      (loop for form = (read in nil in) for count from 0 until (eq form in)
            do (when (> count 10000) (error "Too many top-level mod forms.")) (push form forms)))
    (setf forms (nreverse forms))
    (let* ((common-lisp (find-package :common-lisp))
           (allowed (list* (find-package :keyword) allowed-packages))
           (bad (remove-if (lambda (sym)
                             ;; CL symbols are fine only if they are on the whitelist
                             (or (and (eq (symbol-package sym) common-lisp)
                                      (member sym *safe-cl-symbols*))
                                 (and allowed-symbol-p (funcall allowed-symbol-p sym))))
                           (mod-form-violations forms (remove common-lisp allowed)))))
      (when bad (error "Mod ~A uses forbidden symbols: ~{~S~^, ~}" path bad)))
    forms))

(defun sort-by-dependencies (items name-fn requires-fn)
  "Order ITEMS so everything comes after what it requires (Kahn's algorithm). Pure.
Signals an error on a missing dependency or a cycle."
  (let ((names (mapcar name-fn items)) (done '()) (remaining items))
    (unless (= (length names) (length (remove-duplicates names :test #'equal)))
      (error "Duplicate mod dependency identifiers."))
    (dolist (item items)
      (dolist (r (funcall requires-fn item))
        (unless (member r names) (error "~S requires ~S, which is not installed" (funcall name-fn item) r))))
    (loop while remaining
          do (let ((ready (find-if (lambda (item) (every (lambda (r) (member r done)) (funcall requires-fn item))) remaining)))
               (unless ready (error "Dependency cycle among: ~{~S~^, ~}" (mapcar name-fn remaining)))
               (push (funcall name-fn ready) done)
               (setf remaining (remove ready remaining))))
    (let ((order (reverse done)))
      (mapcar (lambda (n) (find n items :key name-fn)) order))))
