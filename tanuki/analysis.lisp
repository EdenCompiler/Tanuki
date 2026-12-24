;;;; analysis.lisp — reading a spell without casting it.
;;;;
;;;; Two pure functions that the workbench lives on. ANALYZE-SPELL walks the nodes of a spell and says what the moon would
;;;; complain about (a word nobody knows, a word that a shrine still guards, a ring with too many or too few things in it),
;;;; with the stretch of tokens each complaint is about. PRETTY-LINES lays the spell out as indented lines for the code pane,
;;;; remembering for every word which token it is, so the cursor and the complaints can be drawn on it.

(in-package :tanuki)

(define-record diag
  "One thing wrong, or worth knowing, about a spell. SEVERITY: :error (it will blot), :warn (it may not do what is meant) or :note.
START and END are the tokens it is about, [START, END)."
  (severity :error) (start 0 :type fixnum) (end 0 :type fixnum) (message ""))

(defparameter *form-arities*
  '((:seq 0 nil) (:if 2 3) (:when 1 nil) (:repeat 2 2) (:leaf 1 1) (:moon 1 1) (:map 2 2) (:defword 3 nil) (:fn 2 nil)
    (:call 1 nil) (:cond 0 nil) (:and 0 nil) (:or 0 nil) (:while 2 nil) (:each 3 nil)
    (:filter 2 2) (:find 2 2) (:any 2 2) (:all 2 2) (:sort-by 2 2) (:fold 3 3) (:is 2 2) (:has 2 2))
  "How many things each special form takes: (name least most), where NIL is no limit. LET is checked by its own rules.")

(defun things (n) (message-format "~D thing~:P" n))

(defun locking-shrine (registry name)
  "The shrine whose restoring hands out NAME, or NIL."
  (find-if (lambda (s) (member name (shrine-grants s))) (registry-all-shrines registry)))

(defun analyze-spell (tokens registry usable library)
  "PURE: the DIAGs of the spell in TOKENS. USABLE is (name) -> boolean (what the shrines have granted); LIBRARY is a list of
(name . number-of-parameters) for the words the player has kept. Sorted by where they are."
  (let ((diags '()))
    (labels
        ((report (severity node control &rest args)
           (push (make-diag :severity severity :start (tnode-start node) :end (tnode-end node) :message (apply #'message-format control args)) diags))
         (name-of (token) (string-downcase (symbol-name token)))
         (locked-p (node token)
           (unless (funcall usable token)
             (let ((shrine (locking-shrine registry token)))
               (report :error node "~A is locked~@[: restore ~A to earn it~]." (name-of token) (and shrine (shrine-title shrine))))
             t))
         ;; a word in the place of a value or of a function
         (check-atom (node scope words slot)
           (let ((token (tnode-token node)))
             (cond ((numberp token))
                   ((not (keywordp token)) (report :error node "The moon cannot read ~A." token))
                   ((member token scope))
                   ((registry-noun registry token) (locked-p node token))
                   ((or (registry-word registry token) (assoc token words) (member token *special-forms*))
                    (unless (locked-p node token)
                      (unless slot (report :warn node "~A is a verb: it needs a ring of its own, (~A ...)." (name-of token) (name-of token)))))
                   (t (report :error node "The moon does not know the word ~A." (name-of token))))))
         (check-node (node scope words &optional slot)
           (if (ring-node-p node) (check-ring node scope words) (check-atom node scope words slot)))
         ;; things that follow one another: a defword is known to those after it
         (check-body (nodes scope words)
           (let ((words words))
             (dolist (node nodes)
               (check-node node scope words)
               (let ((name (defined-word node)))
                 (when name (push (cons name (length (params-of (rest (tnode-kids node))))) words))))))
         (check-count (node form args)
           (destructuring-bind (least most) (cdr (assoc form *form-arities*))
             (let ((n (length args)))
               (cond ((< n least) (report :error node "~A needs at least ~A, and has ~D." (name-of form) (things least) n) nil)
                     ((and most (> n most)) (report :error node "~A takes at most ~A, and has ~D." (name-of form) (things most) n) nil)
                     (t t)))))
         (names-of-ring (ring) (loop for k in (tnode-kids ring) when (and (eq (tnode-kind k) :atom) (keywordp (tnode-token k))) collect (tnode-token k)))
         (check-binder (node)
           (cond ((not (and (eq (tnode-kind node) :atom) (keywordp (tnode-token node)))) (report :error node "A name was wanted here.") nil)
                 ((member (tnode-token node) *special-forms*) (report :error node "~A is a word the moon already uses; pick another name." (name-of (tnode-token node))) nil)
                 (t t)))
         (check-params (ring)
           (if (ring-node-p ring)
               (progn (dolist (k (tnode-kids ring)) (check-binder k)) (names-of-ring ring))
               (progn (report :error ring "A ring of names was wanted here, like (x y).") '())))
         (check-ring (node scope words)
           (let* ((kids (tnode-kids node)) (head-node (first kids)) (args (rest kids)))
             (cond ((null kids) (report :warn node "An empty ring does nothing."))
                   ((ring-node-p head-node) (report :error head-node "A ring must start with a verb, not with another ring.") (check-body args scope words))
                   (t (let ((head (tnode-token head-node)))
                        (cond ((not (keywordp head)) (report :error head-node "A ring must start with a verb, not with ~A." head) (check-body args scope words))
                              ((member head *special-forms*) (unless (locked-p head-node head) (check-form head node args scope words)))
                              ((member head scope) (check-body args scope words))
                              ((assoc head words) (check-call node head-node args (cdr (assoc head words)) scope words))
                              ((registry-word registry head)
                               (unless (locked-p head-node head)
                                 (check-call node head-node args (word-arity (registry-word registry head)) scope words)))
                              ((registry-noun registry head)
                               (report :error head-node "~A is a noun, not a verb: write it without a ring of its own." (name-of head))
                               (check-body args scope words))
                              (t (report :error head-node "The moon does not know the word ~A." (name-of head)) (check-body args scope words))))))))
         (check-call (node head-node args arity scope words)
           (declare (ignorable head-node))
           (unless (or (eq arity :any) (= arity (length args)))
             (report :error node "~A takes ~A, but this ring gives it ~D." (name-of (tnode-token head-node)) (things arity) (length args)))
           (check-body args scope words))
         (function-then-values (args scope words)
           (when args (check-node (first args) scope words :function))
           (check-body (rest args) scope words))
         (check-form (head node args scope words)
           (when (or (not (assoc head *form-arities*))
                     (check-count node head (if (eq head :fn) (if (and args (eq (tnode-kind (first args)) :atom)) (rest args) args) args)))
             (case head
               ((:%value :%apply) nil)
               ((:seq :when :and :or :repeat :if :leaf :moon :while) (check-body args scope words))
               (:let (check-let node args scope words))
               (:fn (let* ((named (and args (eq (tnode-kind (first args)) :atom))) (name (and named (first args)))
                           (args (if named (rest args) args))
                           (names (append (and (first args) (check-params (first args)))
                                          (and name (check-binder name) (list (tnode-token name))))))
                      (check-body (rest args) (append names scope) words)))
               (:call (function-then-values args scope words))
               (:cond (dolist (clause args)
                        (if (and (ring-node-p clause) (rest (tnode-kids clause)))
                            (let ((test (first (tnode-kids clause))))
                              (unless (and (eq (tnode-kind test) :atom) (eq (tnode-token test) :else)) (check-node test scope words))
                              (check-body (rest (tnode-kids clause)) scope words))
                            (report :error clause "A branch is a ring of a test and what to do: ((< x 3) ...)."))))
               (:each (when (check-binder (first args))
                        (check-node (second args) scope words)
                        (check-body (cddr args) (cons (tnode-token (first args)) scope) words)))
               ((:map :filter :find :any :all :sort-by :fold) (function-then-values args scope words))
               ((:is :has) (when (and (first args) (not (and (eq (tnode-kind (first args)) :atom) (keywordp (tnode-token (first args))))))
                             (report :error (first args) "A name was wanted here."))
                (when (second args) (check-node (second args) scope words)))
               (:defword (let* ((name (first args)) (params (check-params (second args))))
                           (when (check-binder name)
                             (check-body (cddr args) (append params scope)
                                         (cons (cons (tnode-token name) (length params)) words))))))))
         (check-let (node args scope words)
           (cond ((null args) (report :error node "let needs a name and a value, then a body."))
                 ((ring-node-p (first args))
                  (if (null (rest args))
                      (report :error node "let needs a body after its names.")
                      (let ((scope scope))
                        (dolist (pair (tnode-kids (first args)))
                          (let ((parts (and (ring-node-p pair) (tnode-kids pair))))
                            (if (and (= (length parts) 2) (check-binder (first parts)))
                                (progn (check-node (second parts) scope words) (push (tnode-token (first parts)) scope))
                                (unless (and parts (= (length parts) 2)) (report :error pair "A let pair is a ring of a name and a value: (x 1).")))))
                        (check-body (rest args) scope words))))
                 ((/= (length args) 3) (report :error node "let wants a name, a value and a body, and has ~A." (things (length args))))
                 ((check-binder (first args))
                  (check-node (second args) scope words)
                  (check-body (cddr args) (cons (tnode-token (first args)) scope) words)))))
      (let ((nodes (token-nodes tokens)))
        (when (cdr nodes) (push (make-diag :severity :note :start (tnode-start (second nodes)) :end (length tokens)
                                           :message "Several rings on the page: they will be cast one after another, as a seq.")
                                diags))
        (check-body nodes '() (loop for (name . n) in library collect (cons name n)))))
    (sort (nreverse diags) #'< :key #'diag-start)))

(defun diag-at (diags index)
  "The most serious DIAG that covers token INDEX, or NIL."
  (let ((here (remove-if-not (lambda (d) (and (<= (diag-start d) index) (< index (diag-end d)))) diags)))
    (or (find :error here :key #'diag-severity) (find :warn here :key #'diag-severity) (first here))))

(defun diag-summary (diags)
  "(values errors warnings) counted."
  (values (count :error diags :key #'diag-severity) (count :warn diags :key #'diag-severity)))

;;; --- The code pane ---------------------------------------------------------------------------------------------------------------------------

(defun token-display (token)
  (case token (:open "(") (:close ")") (t (if (keywordp token) (string-downcase (symbol-name token)) (format nil "~A" token)))))

(defun node-segments (node tokens depth)
  "The words and brackets of NODE as segments (text index token depth), in order."
  (if (ring-node-p node)
      (append (list (list "(" (tnode-start node) :open depth))
              (loop for k in (tnode-kids node) append (node-segments k tokens (1+ depth)))
              (and (eq (nth (1- (tnode-end node)) tokens) :close) (list (list ")" (1- (tnode-end node)) :close depth))))
      (list (list (token-display (tnode-token node)) (tnode-start node) (tnode-token node) depth))))

(defun segments-width (segments)
  "Columns taken by SEGMENTS written in a row: a space between words, none just inside a bracket."
  (let ((width 0) (previous nil))
    (dolist (seg segments width)
      (when (and previous (not (equal (first previous) "(")) (not (equal (first seg) ")"))) (incf width))
      (incf width (length (first seg)))
      (setf previous seg))))

(defun place-segments (segments indent)
  "SEGMENTS as (text index token depth column), columns counted from INDENT."
  (let ((column indent) (previous nil) (placed '()))
    (dolist (seg segments (nreverse placed))
      (when (and previous (not (equal (first previous) "(")) (not (equal (first seg) ")"))) (incf column))
      (push (append seg (list column)) placed)
      (incf column (length (first seg)))
      (setf previous seg))))

(defun pretty-node (node tokens indent width depth)
  "NODE as a list of lines; a line is a list of segments (text index token depth column)."
  (let ((flat (node-segments node tokens depth)))
    (if (or (not (ring-node-p node)) (<= (+ indent (segments-width flat)) width) (< (length (tnode-kids node)) 2))
        (list (place-segments flat indent))
        (let* ((kids (tnode-kids node)) (lead (loop for k in (rest kids) for n below 3 while (not (ring-node-p k)) collect k))
               (head (list* (first kids) lead)) (rest-kids (nthcdr (1+ (length lead)) kids))
               (first-line (place-segments (cons (list "(" (tnode-start node) :open depth)
                                                 (loop for k in head append (node-segments k tokens (1+ depth))))
                                           indent))
               (body (loop for k in rest-kids append (pretty-node k tokens (+ indent 2) width (1+ depth))))
               (lines (cons first-line body))
               (close (and (eq (nth (1- (tnode-end node)) tokens) :close) (list ")" (1- (tnode-end node)) :close depth))))
          (if close
              (let* ((last-line (car (last lines))) (tail (car (last last-line))) (end (+ (fifth tail) (length (first tail)))))
                (append (butlast lines) (list (append last-line (list (append close (list end)))))))
              lines)))))

(defun pretty-lines (tokens &optional (width 44))
  "PURE: the spell in TOKENS as lines for the code pane, each a list of segments (text index token depth column). Rings that fit
in WIDTH columns stay on one line; the others put one thing to a line, indented two columns deeper."
  (loop for node in (token-nodes tokens) append (pretty-node node tokens 0 width 0)))

(defun cursor-spot (lines cursor)
  "(values line column) of the cursor in LINES (of PRETTY-LINES): in front of the token it stands before, or after the last one."
  (let ((found (loop for line in lines for n from 0
                     for seg = (find cursor line :key #'second)
                     when seg return (cons n (fifth seg)))))
    (cond (found (values (car found) (cdr found)))
          (lines (let* ((line (car (last lines))) (seg (car (last line)))) (values (1- (length lines)) (if seg (+ (fifth seg) (length (first seg))) 0))))
          (t (values 0 0)))))
