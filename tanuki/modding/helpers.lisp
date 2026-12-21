;;;; helpers.lisp — author-facing constructors, with no dependency on a renderer.
(in-package :tanuki)

(defun mod-api-version () +mod-api-version+)

(defun mod-id (namespace local)
  "Create a collision-resistant keyword such as :MY-MOD/LAMP.
   Both parts must be names, not arbitrary Lisp forms."
  (flet ((part (value)
           (let ((s (etypecase value (symbol (symbol-name value)) (string (string-upcase value)))))
             (unless (and (<= 1 (length s) 48) (every (lambda (c) (or (alphanumericp c) (find c "-_"))) s))
               (error "Invalid mod ID component ~S (letters, digits, hyphens or underscores)." value))
             (string-upcase s))))
    (intern (format nil "~A/~A" (part namespace) (part local)) :keyword)))

(defun mod-state-key (namespace field) (list :mod-state (mod-id namespace field)))

(defmacro define-spell (name (ctx &rest args) doc &body body)
  "A typed-arity spell installer: NAME, evaluated argument names, help and
   a body returning (values result effects). This is a thin ADD-WORD wrapper."
  (unless (and (symbolp name) (every #'symbolp args))
    (error "DEFINE-SPELL expects a name and simple argument symbols."))
  `(add-word ,(keywordize name) ,(length args) ,doc (word-lambda (,ctx ,@args) ,@body)))

(defmacro define-noun (name (ctx) doc &body body)
  "A noun installer with explicit context and documentation."
  `(add-noun ,(keywordize name) ,doc (lambda (,ctx) (declare (ignorable ,ctx)) ,@body)))

(defun mod-entity-id (target)
  (cond ((ref-p target) (ref-id target))
        ((entity-p target) (entity-id target))
        ((and (integerp target) (<= 0 target)) target)
        (t (error "Expected an entity, reference, or numeric entity ID."))))

(defun effect-set (target key value) (list :set-prop (mod-entity-id target) key value))
(defun effect-move (target point) (list :move (mod-entity-id target) point))
(defun effect-note (text) (list :note text))
(defun effect-flag (key value) (list :flag key value))
(defun effect-gain (resource amount) (list :gain resource amount))
(defun effect-spend (amount) (list :spend-ink amount))
(defun effect-story (id) (list :story id))
(defun effect-spawn (kind x z &rest props) (list :spawn kind x z props))
(defun effect-remove (target) (list :remove (mod-entity-id target)))
(defun effect-ward (seconds) (list :ward seconds))
(defun effect-damage (target damage x z &key (pierce nil) (stun 0.0) (knock 0.0))
  (list :damage (mod-entity-id target) damage x z :pierce pierce :stun stun :knock knock))

(defun paid-reply (ctx verb cost result &rest effects)
  "Check affordability, then emit the standard spend effect. Progression,
   mastery, and the VM's paid-glyph budget still apply normally."
  (unless (and (realp cost) (not (minusp cost))) (glyph-fail :ink "Invalid ink price."))
  (ink-cost ctx verb cost)
  (values result (cons (effect-spend cost) effects)))

(defun mod-read-field (ctx target field)
  "Read via the same typed field grammar as the READ glyph."
  (script-read ctx target field))
(defun mod-draft-field (ctx target field value) (script-draft ctx target field value))
(defun mod-commit-field (ctx revision)
  "Return the existing typed revision's result/effects; no direct mutation."
  (script-commit ctx revision))

(defun add-translation (locale english translated)
  "An installer for a localized mod string. The registry owns this data:
   uninstall/reload does not leave global translations behind."
  (unless (and (eq locale :pt-br) (stringp english) (stringp translated)
               (<= 1 (length english) 4096) (<= 1 (length translated) 4096))
    (error "ADD-TRANSLATION expects :PT-BR and two nonempty strings (max 4096)."))
  (lambda (r) (registry-with r :mod-translations
                            (pmap-put (registry-mod-translations r) (list locale english) translated))))
