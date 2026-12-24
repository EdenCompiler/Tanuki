;;;; glyph.lisp — GLYPHCRAFT: the language the tanuki casts.
;;;;
;;;; A spell is a flat list of TOKENS drawn as nested rings:
;;;;     :open :map :light :all-lanterns :close      ==   (MAP LIGHT ALL-LANTERNS)
;;;; PARSE-TOKENS turns tokens into a form (or an "ink blot" explaining what is wrong), and
;;;; the VM runs the form ONE SMALL STEP AT A TIME. Every function here is pure:
;;;;     (vm-step vm ctx) => a new vm
;;;; so the "moon-time" debugger is just "call vm-step once per beat and draw the result",
;;;; rewinding a failed spell is "keep the old world", and tests need no setup at all.
;;;;
;;;; Errors never crash the caster. They become BLOTs: the vm stops and offers RESTARTS
;;;; (retry / skip / substitute), exactly like Lisp's condition system. RUN-SPELL also
;;;; signals real Lisp conditions with real restarts for callers that prefer handlers.

(in-package :tanuki)

;;; --- Values ------------------------------------------------------------------------------

(define-record ref (:export t) "A reference to a world entity (id 0 is the caster)." (id 0 :type integer))
(define-record leaf-value (:export t)
  "A spell wrapped in a leaf: inert data (plus the words in scope where it was drawn) until MOON calls it."
  (form nil) (env nil))

(define-record closure (:export t)
  "A function value made by FN: the names it takes, the ring it runs, the names in scope where it was made and (if it was
given one) its own NAME, so that it can call itself."
  (params '()) (body nil) (env nil) (name nil))

(define-record world-field (name nil))
(define-record world-revision (target nil) (field nil) (before 0) (after 0))
(define-record world-inscription (kind nil) (fields nil))

(defun value-text (value)
  (typecase value
    (null "nothing")
    (world-field (message-format "field ~A" (world-field-name value)))
    (world-inscription (format nil "~A: ~{~A~^, ~}" (world-inscription-kind value)
                                (loop for (key . val) in (world-inscription-fields value) collect (format nil "~A=~A" key val))))
    (world-revision (format nil "~A: ~A > ~A" (world-field-name (world-revision-field value))
                            (world-revision-before value) (world-revision-after value)))
    (closure (message-format "a function of ~D thing~:P" (length (closure-params value))))
    (ref (if (zerop (ref-id value)) "yourself" (message-format "thing #~D" (ref-id value))))
    (leaf-value (message-format "a leaf holding ~A" (form-text (leaf-value-form value))))
    (list (message-format "~D things" (length value)))
    (t (princ-to-string value))))

;;; --- Tokens ---------------------------------------------------------------------------------

(defun token-text (token)
  (case token (:open "(") (:close ")") (t (if (keywordp token) (symbol-name token) (princ-to-string token)))))

(defun forms->tokens (forms)
  "Convenience for writing spells as Lisp data: (light (nearest-lantern)) => tokens. Symbols
become keywords, lists become rings."
  (cond ((null forms) '())
        ((listp forms) (mapcan (lambda (f) (if (listp f)
                                               (append (list :open) (forms->tokens f) (list :close))
                                               (list (forms->tokens f))))
                               forms))
        ((symbolp forms) (intern (symbol-name forms) :keyword))
        (t forms)))

(defun spell-tokens (form)
  "One spell form (a list) -> tokens."
  (append (list :open) (forms->tokens form) (list :close)))

(defun form-tokens (form)
  (cond ((null form) (list :open :close))
        ((consp form) (append (list :open) (mapcan #'form-tokens (copy-list form)) (list :close)))
        (t (list form))))

(defun form-text (form) (format nil "~{~A~^ ~}" (mapcar #'token-text (form-tokens form))))

(defun find-token-range (tokens form)
  "Where in TOKENS does FORM's text first occur? Returns (start . end) or NIL. Used to
highlight the form being evaluated."
  (let* ((needle (form-tokens form)) (n (length needle)) (hay (coerce tokens 'vector)))
    (loop for start from 0 to (- (length hay) n)
          when (loop for i below n always (eql (aref hay (+ start i)) (nth i needle)))
            do (return (cons start (+ start n))))))

;;; --- Blots ---------------------------------------------------------------------------------------

(define-record blot (:export t)
  "An error that is a conversation: what went wrong and how it can continue."
  (kind :error) (message "") (form nil)
  (restarts '(:retry :skip :substitute))
  (substitute-value nil)                 ; what :substitute would supply
  (resume nil))                          ; plist of vm state needed by the restarts

(define-condition glyph-error (error)
  ((kind :initarg :kind :initform :error :reader glyph-error-kind)
   (message :initarg :message :initform "" :reader glyph-error-message))
  (:report (lambda (c s) (format s "~A" (glyph-error-message c)))))

(defun glyph-fail (kind control &rest args)
  "Word authors call this to report a problem; the VM turns it into a BLOT."
  (error 'glyph-error :kind kind :message (apply #'message-format control args)))

(define-condition glyph-blot (error)
  ((blot :initarg :blot :reader glyph-blot-blot))
  (:report (lambda (c s) (format s "Ink blot: ~A" (blot-message (glyph-blot-blot c))))))

;;; --- Parsing ---------------------------------------------------------------------------------------

(defun parse-tokens (tokens)
  "Returns (values form nil) or (values nil blot)."
  (let ((stack '()) (top '()))
    (dolist (token tokens)
      (case token
        (:open (push '() stack))
        (:close (if (null stack)
                    (return-from parse-tokens
                      (values nil (make-blot :kind :stray-close :message "A ring is closed that was never opened."
                                             :restarts '(:drop-stray))))
                    (let ((form (nreverse (pop stack))))
                      (if stack (push form (first stack)) (push form top)))))
        (t (if stack (push token (first stack)) (push token top)))))
    (cond (stack (values nil (make-blot :kind :unclosed-ring :restarts '(:close-rings)
                                        :message (message-format "~D ring~:P left open — the Open Parenthesis curse has been here."
                                                         (length stack))
                                        :substitute-value (length stack))))
          ((null top) (values nil (make-blot :kind :empty :message "The mandala is empty." :restarts '())))
          ((cdr top) (values (cons :seq (nreverse top)) nil))      ; several rings on the page are cast one after another
          (t (values (first top) nil)))))

(defun repair-tokens (tokens blot restart)
  "PURE: the token list after applying a parse-level RESTART."
  (ecase restart
    (:close-rings (append tokens (make-list (blot-substitute-value blot) :initial-element :close)))
    (:drop-stray (let ((depth 0))
                   (remove-if (lambda (tok) (case tok (:open (incf depth) nil)
                                              (:close (if (zerop depth) t (progn (decf depth) nil)))))
                              tokens)))))

;;; --- The context a spell runs in -----------------------------------------------------------------------

(define-record spell-ctx (:export t)
  "Everything a word or noun may look at. Immutable; the game builds a fresh one every step."
  (registry nil) (world nil) (discipline nil) (permit nil) (caster-yaw 0.0 :type single-float) (caster-pos (v3 0 0 0) :type v3) (range 14.0 :type single-float))

;;; --- The VM -------------------------------------------------------------------------------------------------

(define-record vm (:export t)
  "A spell mid-flight. STATUS: :running :done :blot :exhausted.
MODE is :eval (CONTROL is a form to evaluate) or :return (CONTROL is a value going to KONT).
KONT is the continuation: a list of frames, innermost first."
  (status :running) (mode :eval) (control nil) (env (pmap-empty)) (kont '())
  (effects '()) (last-effects '()) (fuel 600 :type integer) (steps 0 :type integer)
  (value nil) (blot nil) (focus nil))

(defparameter *special-forms*
  '(:seq :if :when :repeat :let :leaf :moon :map :defword :%value :%apply
    :fn :call :cond :and :or :while :each :filter :find :any :all :fold :sort-by :is :has)
  "The forms the VM itself understands. :%VALUE and :%APPLY are internal: the VM makes them to hand a value it already has to a function.")

(defparameter *max-loops* 30 "How many times WHILE may go round before the moon says that is enough.")
(defparameter *max-list* 200 "The longest list a spell may build.")

(defparameter *max-repeat* 20)

(defun make-spell-vm (form &key (fuel 600) (env (pmap-empty)))
  "A VM ready to run FORM. ENV may already hold words (the player's library, see library.lisp)."
  (make-vm :control form :focus form :fuel fuel :env env))

(defun return-value (vm value &key (kont (vm-kont vm)) (env (vm-env vm)))
  (vm-with vm :mode :return :control value :kont kont :env env))

(defun eval-form (vm form &key (kont (vm-kont vm)) (env (vm-env vm)))
  (vm-with vm :mode :eval :control form :focus form :kont kont :env env))

(defun truthy-p (v) (not (or (null v) (eql v 0))))
(defun listify (v) (cond ((null v) '()) ((and (listp v) (not (ref-p v))) v) (t (list v))))

(defun param-name-p (x) (and (keywordp x) (not (member x *special-forms*))))

(defun body-form (forms)
  "One ring out of the rings of a body: a single one as it is, several as a SEQ."
  (if (cdr forms) (cons :seq forms) (first forms)))

(defun bind-names (env names values)
  (fold (lambda (e nv) (pmap-put e (car nv) (cdr nv))) env (mapcar #'cons names values)))

(defun call-value (vm form fn args kont)
  "Apply FN (a function made by FN, or the name of a verb) to ARGS, which are values already."
  (typecase fn
    (closure (check-arity "That function" (length (closure-params fn)) args form)
             (let ((env (bind-names (closure-env fn) (closure-params fn) args)))
               (eval-form vm (closure-body fn) :kont (cons (list :restore (vm-env vm)) kont)
                                               :env (if (closure-name fn) (pmap-put env (closure-name fn) fn) env))))
    (keyword (eval-form vm (cons fn (mapcar (lambda (a) (list :%value a)) args)) :kont kont))
    (t (glyph-fail :type "~A cannot be called: it is not a function." (value-text fn)))))

(defun begin-call (vm form fn todo kont)
  "Evaluate the argument rings TODO one by one, then call FN with their values."
  (if todo
      (eval-form vm (first todo) :kont (cons (list :cargs form fn '() (rest todo)) kont))
      (call-value vm form fn '() kont)))

(defun verb-name-p (ctx env name)
  "Is NAME (a keyword given as a function) a verb the moon knows, or a word the spell defined, rather than a name to look up?"
  (or (registry-word (spell-ctx-registry ctx) name) (pmap-has env (list :word name)) (not (pmap-has env name))))

(defun start-function-form (vm kind f rest-forms ctx kont)
  "MAP, FILTER, FIND, ANY, ALL, FOLD and SORT-BY take a function first: a verb's name, or any ring that gives a function."
  (let ((env (vm-env vm)))
    (if (and (keywordp f) (verb-name-p ctx env f))
        (continue-function-form vm kind f rest-forms kont)
        (eval-form vm f :kont (cons (list :hof-fn kind rest-forms) kont)))))

(defun continue-function-form (vm kind fn rest-forms kont)
  (if rest-forms
      (eval-form vm (first rest-forms) :kont (cons (list :hof-args kind fn '() (rest rest-forms)) kont))
      (glyph-fail :arity "~A wants a function and things to go through." kind)))

(defun walk-next (vm kind fn items acc kont)
  "One step of FILTER, FIND, ANY, ALL, FOLD and SORT-BY: call the function on the next thing, or finish."
  (if (null items)
      (return-value vm (ecase kind
                         (:filter (reverse acc)) (:find nil) (:any 0) (:all 1) (:fold acc)
                         (:sort-by (mapcar #'cdr (stable-sort (reverse acc) #'< :key #'car))))
                    :kont kont)
      (call-value vm nil fn (if (eq kind :fold) (list acc (first items)) (list (first items)))
                  (cons (list :walk-got kind fn (first items) (rest items) acc) kont))))

(defun check-arity (name arity args form)
  (unless (or (eq arity :any) (= arity (length args)))
    (glyph-fail :arity "~A wants ~D thing~:P but was given ~D in ~A" name arity (length args) (form-text form))))

(defun require-glyph (ctx name)
  (let ((permit (spell-ctx-permit ctx)))
    (when (or (and permit (not (funcall permit name)))
              (not (magic-rank-allows-p (spell-ctx-world ctx) name)))
      (glyph-fail :locked "~A has not been learned at this rank." name))))
(defun step-eval (vm ctx)
  (let ((form (vm-control vm)) (registry (spell-ctx-registry ctx)))
    (cond
      ((or (null form) (numberp form)) (return-value vm form))
      ((keywordp form)
       (multiple-value-bind (bound found) (pmap-get (vm-env vm) form)
         (cond (found (return-value vm bound))
               ((registry-noun registry form) (require-glyph ctx form) (return-value vm (funcall (noun-fn (registry-noun registry form)) ctx)))
               ((or (registry-word registry form) (member form *special-forms*) (pmap-has (vm-env vm) (list :word form)))
                (glyph-fail :verb-alone "~A is a verb: it needs its own ring, like (~A ...)." form form))
               (t (glyph-fail :unknown "The moon does not know the word ~A." form)))))
      ((consp form) (step-eval-list vm form ctx))
      (t (glyph-fail :bad-form "The moon cannot read ~S." form)))))

(defun desugar-let (bindings body)
  "(LET ((x 1) (y 2)) body) as one-name LETs, one inside the other."
  (if (null bindings)
      body
      (let ((b (first bindings)))
        (unless (and (consp b) (param-name-p (first b)) (cdr b) (null (cddr b)))
          (glyph-fail :bad-name "LET names go in rings of two: (LET ((X 1) (Y 2)) ...)."))
        (list :let (first b) (second b) (desugar-let (rest bindings) body)))))

(defun desugar-cond (clauses)
  "(COND (a x) (b y) (else z)) as IFs, one inside the other."
  (if (null clauses)
      nil
      (let ((c (first clauses)))
        (unless (and (consp c) (cdr c)) (glyph-fail :arity "COND wants rings of a test and a body: (COND ((< X 3) ...) (ELSE ...))."))
        (if (eq (first c) :else)
            (body-form (rest c))
            (list :if (first c) (body-form (rest c)) (desugar-cond (rest clauses)))))))

(defun map-call (fn item)
  "The ring that calls FN (a verb's name, or a function) on one thing a MAP has reached."
  (if (closure-p fn) (list :%apply fn (list :%value item)) (list fn (list :%value item))))

(defun step-eval-list (vm form ctx)
  (destructuring-bind (head &rest args) form
    (unless (keywordp head) (glyph-fail :bad-head "A ring must start with a verb, not ~A." (form-text head)))
    (let ((registry (spell-ctx-registry ctx)) (kont (vm-kont vm)) (env (vm-env vm)))
      (when (and (member head *special-forms*) (not (member head '(:%value :%apply)))) (require-glyph ctx head))
      (case head
        (:%value (return-value vm (first args)))
        (:leaf (check-arity "LEAF" 1 args form) (return-value vm (make-leaf-value :form (first args) :env env)))
        (:seq (if args
                  (eval-form vm (first args) :kont (cons (list :seq (rest args)) kont))
                  (return-value vm nil)))
        (:if (unless (<= 2 (length args) 3) (glyph-fail :arity "IF wants a test and one or two branches."))
         (eval-form vm (first args) :kont (cons (list :if (second args) (third args)) kont)))
        (:when (when (null args) (glyph-fail :arity "WHEN wants a test."))
         (eval-form vm (first args) :kont (cons (list :when (rest args)) kont)))
        (:repeat (check-arity "REPEAT" 2 args form)
         (eval-form vm (first args) :kont (cons (list :repeat (second args)) kont)))
        (:let (if (and args (listp (first args)))
                  ;; (LET ((x 1) (y 2)) body...): each name sees the ones before it
                  (progn (when (null (rest args)) (glyph-fail :arity "LET wants names and then a body: (LET ((X 1)) ...)."))
                         (eval-form vm (desugar-let (first args) (body-form (rest args)))))
                  (progn (check-arity "LET" 3 args form)
                         (unless (param-name-p (first args)) (glyph-fail :bad-name "LET needs a plain name, like X."))
                         (eval-form vm (second args) :kont (cons (list :let-init (first args) (third args)) kont)))))
        (:fn (let* ((named (and args (param-name-p (first args)))) (name (and named (first args))) (args (if named (rest args) args)))
               (unless (and (cdr args) (listp (first args)) (every #'param-name-p (first args)))
                 (glyph-fail :bad-name "FN wants a ring of names and a body: (FN (X) (+ X 1))."))
               (return-value vm (make-closure :params (first args) :body (body-form (rest args)) :env env :name name))))
        (:call (when (null args) (glyph-fail :arity "CALL wants a function: (CALL F 1 2)."))
         (eval-form vm (first args) :kont (cons (list :call-fn form (rest args)) kont)))
        (:cond (eval-form vm (desugar-cond args)))
        (:and (eval-form vm (cond ((null args) 1) ((null (rest args)) (first args))
                                  (t (list :if (first args) (cons :and (rest args)) 0)))))
        (:or (eval-form vm (cond ((null args) 0) ((null (rest args)) (first args))
                                 (t (list :let :%or (first args) (list :if :%or :%or (cons :or (rest args))))))))
        (:while (when (null (rest args)) (glyph-fail :arity "WHILE wants a test and a body: (WHILE test ring ...)."))
         (eval-form vm (first args) :kont (cons (list :while-test (first args) (body-form (rest args)) 0) kont)))
        (:each (unless (and (cddr args) (param-name-p (first args))) (glyph-fail :arity "EACH wants a name, things, and a body: (EACH X things ring)."))
         ;; EACH is a rank-2 loop, not permission to author an arbitrary
         ;; rank-3 FN. Build its internal closure directly.
         (eval-form vm (second args)
                    :kont (cons (list :map-list (make-closure :params (list (first args))
                                           :body (body-form (cddr args)) :env env)) kont)))
        ((:filter :find :any :all :sort-by)
         (check-arity (symbol-name head) 2 args form)
         (start-function-form vm head (first args) (rest args) ctx kont))
        (:fold (check-arity "FOLD" 3 args form)
         (start-function-form vm :fold (first args) (rest args) ctx kont))
        (:is (check-arity "IS" 2 args form)
         (unless (keywordp (first args)) (glyph-fail :bad-name "IS wants a kind first: (IS IMP thing)."))
         (eval-form vm (second args) :kont (cons (list :is-test (first args)) kont)))
        (:has (check-arity "HAS" 2 args form)
         (unless (keywordp (first args)) (glyph-fail :bad-name "HAS wants a property first: (HAS LIT thing)."))
         (eval-form vm (second args) :kont (cons (list :has-test (first args)) kont)))
        (:%apply (return-from step-eval-list
                   (let ((fn (first args)) (todo (rest args))) (begin-call vm form fn todo kont))))
        (:moon (check-arity "MOON" 1 args form)
         (eval-form vm (first args) :kont (cons (list :moon) kont)))
        (:map (check-arity "MAP" 2 args form)
         (if (and (keywordp (first args)) (verb-name-p ctx env (first args)))
             (eval-form vm (second args) :kont (cons (list :map-list (first args)) kont))
             (eval-form vm (first args) :kont (cons (list :map-fn (second args)) kont))))
        (:defword (unless (>= (length args) 3) (glyph-fail :arity "DEFWORD wants a name, a ring of names, and a body: ~A" (form-text form)))
         (destructuring-bind (name params &rest body) args
           (unless (and (param-name-p name) (listp params) (every #'param-name-p params))
             (glyph-fail :bad-name "DEFWORD wants a name, a ring of parameters, and a body."))
           (return-value vm nil :env (pmap-put env (list :word name) (list params (body-form body))))))
        (t
         (let ((user (pmap-get env (list :word head))) (word (registry-word registry head)) (local (pmap-get env head)))
           (cond
             ((closure-p local) (begin-call vm form local args kont))
             (user (destructuring-bind (params body) user
                     (check-arity (symbol-name head) (length params) args form)
                     (if args
                         (eval-form vm (first args) :kont (cons (list :uargs form head params body '() (rest args) env) kont))
                         (eval-form vm body :kont (cons (list :restore env) kont)))))
             (word (require-glyph ctx head) (check-arity (symbol-name head) (word-arity word) args form)
                   (if args
                       (eval-form vm (first args) :kont (cons (list :args form word '() (rest args)) kont))
                       (apply-word vm form word '() ctx kont)))
             (t (glyph-fail :unknown "The moon does not know the word ~A." head)))))))))

(defun apply-word (vm form word args ctx kont)
  (declare (ignorable form))
  (multiple-value-bind (result effects canonical delta) (funcall (word-fn word) ctx args)
    (when (spell-ctx-discipline ctx) (setf effects (mastery-adjust-effects ctx effects)))
    (setf effects (magic-balanced-effects ctx (or canonical (word-name word)) (vm-effects vm) effects))
    (when delta (setf effects (script-limit-delta effects delta)))
    (vm-with (return-value vm result :kont kont)
             :effects (append (reverse effects) (vm-effects vm)) :last-effects effects)))

(defun step-return (vm ctx)
  (let ((value (vm-control vm)) (kont (vm-kont vm)))
    (if (null kont)
        (vm-with vm :status :done :value value)
        (let ((frame (first kont)) (rest (rest kont)))
          (ecase (first frame)
            (:seq (destructuring-bind (remaining) (rest frame)
                    (if remaining
                        (eval-form vm (first remaining) :kont (cons (list :seq (rest remaining)) rest))
                        (return-value vm value :kont rest))))
            (:if (destructuring-bind (then else) (rest frame)
                   (if (truthy-p value)
                       (eval-form vm then :kont rest)
                       (if else (eval-form vm else :kont rest) (return-value vm nil :kont rest)))))
            (:when (destructuring-bind (body) (rest frame)
                     (if (truthy-p value)
                         (eval-form vm (list* :seq body) :kont rest)
                         (return-value vm nil :kont rest))))
            (:repeat (destructuring-bind (body) (rest frame)
                       (unless (integerp value) (glyph-fail :type "REPEAT wants a number, not ~A." (value-text value)))
                       (when (> value *max-repeat*) (glyph-fail :too-many "REPEAT ~D is too many; the moon allows ~D." value *max-repeat*))
                       (if (<= value 0)
                           (return-value vm nil :kont rest)
                           (eval-form vm body :kont (cons (list :loop (1- value) body) rest)))))
            (:loop (destructuring-bind (left body) (rest frame)
                     (if (> left 0)
                         (eval-form vm body :kont (cons (list :loop (1- left) body) rest))
                         (return-value vm value :kont rest))))
            (:let-init (destructuring-bind (name body) (rest frame)
                         (eval-form vm body :kont (cons (list :restore (vm-env vm)) rest)
                                            :env (pmap-put (vm-env vm) name value))))
            (:restore (destructuring-bind (env) (rest frame) (return-value vm value :kont rest :env env)))
            (:moon (unless (leaf-value-p value)
                     (glyph-fail :type "MOON calls a leaf, but got ~A. Wrap the spell with LEAF first." (value-text value)))
             (eval-form vm (leaf-value-form value) :kont (cons (list :restore (vm-env vm)) rest)
                                                  :env (or (leaf-value-env value) (vm-env vm))))
            (:map-fn (destructuring-bind (list-form) (rest frame)
                       (unless (closure-p value) (glyph-fail :type "MAP wants a verb or a function first, not ~A." (value-text value)))
                       (eval-form vm list-form :kont (cons (list :map-list value) rest))))
            (:map-list (destructuring-bind (fn) (rest frame)
                         (let ((items (listify value)))
                           (when (> (length items) *max-list*) (glyph-fail :too-many "That is too many things for one spell (~D)." (length items)))
                           (if items
                               (eval-form vm (map-call fn (first items)) :kont (cons (list :map-next fn (rest items) '()) rest))
                               (return-value vm nil :kont rest)))))
            (:map-next (destructuring-bind (fn remaining results) (rest frame)
                         (let ((results (cons value results)))
                           (if remaining
                               (eval-form vm (map-call fn (first remaining)) :kont (cons (list :map-next fn (rest remaining) results) rest))
                               (return-value vm (reverse results) :kont rest)))))
            (:call-fn (destructuring-bind (form todo) (rest frame) (begin-call vm form value todo rest)))
            (:cargs (destructuring-bind (form fn done todo) (rest frame)
                      (let ((done (cons value done)))
                        (if todo
                            (eval-form vm (first todo) :kont (cons (list :cargs form fn done (rest todo)) rest))
                            (call-value vm form fn (reverse done) rest)))))
            (:hof-fn (destructuring-bind (kind rest-forms) (rest frame)
                       (unless (closure-p value) (glyph-fail :type "~A wants a verb or a function first, not ~A." kind (value-text value)))
                       (continue-function-form vm kind value rest-forms rest)))
            (:hof-args (destructuring-bind (kind fn done todo) (rest frame)
                         (let ((done (cons value done)))
                           (if todo
                               (eval-form vm (first todo) :kont (cons (list :hof-args kind fn done (rest todo)) rest))
                               (let* ((args (reverse done)) (items (listify (car (last args)))))
                                 (when (> (length items) *max-list*) (glyph-fail :too-many "That is too many things for one spell (~D)." (length items)))
                                 (walk-next vm kind fn items (if (eq kind :fold) (first args) '()) rest))))))
            (:walk-got (destructuring-bind (kind fn item remaining acc) (rest frame)
                         (ecase kind
                           (:filter (walk-next vm kind fn remaining (if (truthy-p value) (cons item acc) acc) rest))
                           (:find (if (truthy-p value) (return-value vm item :kont rest) (walk-next vm kind fn remaining acc rest)))
                           (:any (if (truthy-p value) (return-value vm 1 :kont rest) (walk-next vm kind fn remaining acc rest)))
                           (:all (if (truthy-p value) (walk-next vm kind fn remaining acc rest) (return-value vm 0 :kont rest)))
                           (:fold (walk-next vm kind fn remaining value rest))
                           (:sort-by (unless (realp value) (glyph-fail :type "SORT-BY wants a number for each thing, not ~A." (value-text value)))
                            (walk-next vm kind fn remaining (cons (cons value item) acc) rest)))))
            (:while-test (destructuring-bind (test body n) (rest frame)
                           (cond ((not (truthy-p value)) (return-value vm nil :kont rest))
                                 ((>= n *max-loops*) (glyph-fail :too-many "WHILE went round ~D times: the moon calls that enough." n))
                                 (t (eval-form vm body :kont (cons (list :while-body test body (1+ n)) rest))))))
            (:while-body (destructuring-bind (test body n) (rest frame)
                           (eval-form vm test :kont (cons (list :while-test test body n) rest))))
            (:is-test (destructuring-bind (kind) (rest frame)
                        (let ((e (and (ref-p value) (world-entity (spell-ctx-world ctx) (ref-id value)))))
                          (return-value vm (if (and e (funcall (kind-matcher (spell-ctx-registry ctx) kind) e)) 1 0) :kont rest))))
            (:has-test (destructuring-bind (prop) (rest frame)
                         (let ((e (and (ref-p value) (world-entity (spell-ctx-world ctx) (ref-id value)))))
                           (return-value vm (if (and e (truthy-p (entity-prop e prop))) 1 0) :kont rest))))
            (:args (destructuring-bind (form word done todo) (rest frame)
                     (let ((done (cons value done)))
                       (if todo
                           (eval-form vm (first todo) :kont (cons (list :args form word done (rest todo)) rest))
                           (apply-word vm form word (reverse done) ctx rest)))))
            (:uargs (destructuring-bind (form name params body done todo old-env) (rest frame)
                      (let ((done (cons value done)))
                        (if todo
                            (eval-form vm (first todo)
                                       :kont (cons (list :uargs form name params body done (rest todo) old-env) rest))
                            (eval-form vm body :kont (cons (list :restore old-env) rest)
                                               :env (fold (lambda (e pv) (pmap-put e (car pv) (cdr pv)))
                                                          (vm-env vm) (mapcar #'cons params (reverse done)))))))))))))

(defun raise-blot (vm condition)
  "Turn a GLYPH-ERROR raised while stepping VM (the state *before* the step) into a blotted vm."
  (let* ((mode (vm-mode vm)) (kont (vm-kont vm))
         (substitute (if (zerop (length (princ-to-string (vm-control vm)))) nil (make-ref :id 0))))
    (vm-with vm :status :blot :focus (if (eq mode :eval) (vm-control vm) (second (first kont)))
                :blot (make-blot :kind (glyph-error-kind condition) :message (glyph-error-message condition)
                                 :form (if (eq mode :eval) (vm-control vm) (second (first kont)))
                                 :substitute-value substitute
                                 :resume (list :before vm :skip-kont (if (eq mode :eval) kont (rest kont)))))))

(defun vm-step (vm ctx)
  "PURE: advance the spell by one small step."
  (cond ((not (eq (vm-status vm) :running)) vm)
        ((<= (vm-fuel vm) 0) (vm-with vm :status :exhausted))
        (t (let ((ticked (vm-with vm :fuel (1- (vm-fuel vm)) :steps (1+ (vm-steps vm)) :last-effects '())))
             (handler-case (if (eq (vm-mode ticked) :eval) (step-eval ticked ctx) (step-return ticked ctx))
               (glyph-error (c) (raise-blot ticked c)))))))

(defun vm-restart (vm restart &optional value)
  "PURE: continue a blotted vm. RESTART is :retry (try the same form again), :skip (pretend it
returned nothing) or :substitute (pretend it returned VALUE, default the blot's suggestion)."
  (let* ((blot (vm-blot vm)) (resume (blot-resume blot)) (before (getf resume :before)))
    (ecase restart
      (:retry (vm-with before :status :running :blot nil))
      (:skip (return-value (vm-with before :status :running :blot nil) nil :kont (getf resume :skip-kont)))
      (:substitute (return-value (vm-with before :status :running :blot nil)
                                 (or value (blot-substitute-value blot)) :kont (getf resume :skip-kont))))))

;;; --- Convenience drivers ----------------------------------------------------------------------------------------

(defun run-spell (vm ctx-fn &key (max-steps 1000))
  "Run VM to completion. CTX-FN: (vm) -> spell-ctx (so callers can feed back an updated world).
On a blot a real GLYPH-BLOT condition is SIGNALled with RETRY / SKIP / SUBSTITUTE restarts
available; with no handler the blotted vm is returned.  Returns the final vm."
  (loop repeat max-steps
        do (setf vm (vm-step vm (funcall ctx-fn vm)))
           (case (vm-status vm)
             ((:done :exhausted) (return))
             (:blot (restart-case (progn (signal 'glyph-blot :blot (vm-blot vm)) (return))
                      (retry () :report "Try the same form again." (setf vm (vm-restart vm :retry)))
                      (skip () :report "Skip the form that failed." (setf vm (vm-restart vm :skip)))
                      (substitute (value) :report "Use another value." :interactive (lambda () (list nil))
                        (setf vm (vm-restart vm :substitute value)))))))
  vm)
