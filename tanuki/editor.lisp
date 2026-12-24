;;;; editor.lisp — the workbench's editor: a structure editor over a flat list of tokens.
;;;;
;;;; A spell is still just a flat list of tokens (:open, :close, words, numbers), so that saving it, keeping it in the
;;;; spellbook and parsing it are as simple as they ever were. What changed is how it is edited. The editor holds a
;;;; CURSOR, a place between two tokens, and every edit works on whole rings, not on loose brackets:
;;;;
;;;;   * the rings are always balanced: opening one makes the pair at once, with the cursor in the middle;
;;;;   * the *node after the cursor* (a word, or a whole ring) is what delete, copy, cut, wrap, swap and duplicate act on;
;;;;   * the cursor walks the rings (in, out, along); every edit can be undone and redone;
;;;;   * the palette is a search box: what you type is matched against every word, number and name there is, and what
;;;;     matches nothing can still be a name of your own.
;;;;
;;;; Everything is pure: each operation takes an editor and returns a new one (the old one is the undo history), and
;;;; the layout of the mandala is a function from a form to a list.

(in-package :tanuki)

(define-record editor
  "TOKENS: the spell on the page, always balanced. CURSOR: the place between two tokens where the next edit happens.
QUERY: what has been typed into the search box. SELECTED: the entry of the palette that ENTER would take. CATEGORY: which
tab of the palette is open. PAST and FUTURE: undo and redo, as (tokens . cursor). CLIPBOARD: the tokens last copied. GHOST: what
a trial cast of the page came to (see GHOST-CAST), kept only until the page changes."
  (tokens '()) (cursor 0 :type fixnum) (query "") (selected 0 :type fixnum) (category :all)
  (past '()) (future '()) (clipboard '()) (ghost nil))

(defparameter +palette-categories+ '(:all :form :verb :noun :mine) "The tabs of the palette, in order.")
(defparameter +history-limit+ 120 "How many edits can be taken back.")
(defparameter +query-limit+ 24 "The longest word the search box takes.")

;;; --- Rings and tokens ----------------------------------------------------------------------------------------------

(defun open-depth (tokens) (- (count :open tokens) (count :close tokens)))

(defun token-depths (tokens)
  "Nesting depth of each token (a bracket takes the depth it opens or closes)."
  (let ((depth 0))
    (mapcar (lambda (tok) (case tok (:open (prog1 depth (incf depth))) (:close (decf depth) (max depth 0)) (t depth))) tokens)))

(defun balanced-tokens (tokens)
  "PURE: TOKENS with the brackets that have no partner mended: a stray :close is dropped, a ring left open is closed at the end."
  (let ((depth 0) (kept '()))
    (dolist (token tokens)
      (case token
        (:open (incf depth) (push token kept))
        (:close (when (plusp depth) (decf depth) (push token kept)))
        (t (push token kept))))
    (append (nreverse kept) (make-list depth :initial-element :close))))

(defun matching-close (tokens open-index)
  "Where the ring opened at OPEN-INDEX is closed (the end of the tokens when it never is)."
  (let ((depth 0))
    (loop for i from open-index below (length tokens) for token in (nthcdr open-index tokens)
          do (case token (:open (incf depth)) (:close (decf depth) (when (zerop depth) (return-from matching-close i)))))
    (length tokens)))

(defun matching-open (tokens close-index)
  "Where the ring closed at CLOSE-INDEX was opened (0 when it never was)."
  (let ((depth 0) (items (coerce tokens 'vector)))
    (loop for i from close-index downto 0
          do (case (aref items i) (:close (incf depth)) (:open (decf depth) (when (zerop depth) (return-from matching-open i)))))
    0))

(defun node-end (tokens i)
  "Where the node that starts at I ends: the token after a word, the end of the whole ring for a ring."
  (cond ((>= i (length tokens)) i)
        ((eq (nth i tokens) :open) (min (length tokens) (1+ (matching-close tokens i))))
        ((eq (nth i tokens) :close) i)
        (t (1+ i))))

(defun node-before (tokens i)
  "Where the node that ends at I starts (I itself when there is none)."
  (cond ((<= i 0) 0)
        ((eq (nth (1- i) tokens) :close) (matching-open tokens (1- i)))
        ((eq (nth (1- i) tokens) :open) i)
        (t (1- i))))

(defun node-after-p (tokens i) (and (< i (length tokens)) (not (eq (nth i tokens) :close))))
(defun node-before-p (tokens i) (and (plusp i) (not (eq (nth (1- i) tokens) :open))))

(defun enclosing-open (tokens cursor)
  "The index of the :open of the innermost ring that holds CURSOR, or NIL at the top."
  (let ((stack '()))
    (loop for token in tokens for i below cursor
          do (case token (:open (push i stack)) (:close (pop stack))))
    (first stack)))

(defun splice (tokens start end new)
  "TOKENS with the stretch [START, END) replaced by NEW."
  (append (subseq tokens 0 start) new (subseq tokens end)))

;;; --- Nodes: the tokens as a tree that remembers where it came from -----------------------------------------------------------------

(define-record tnode
  "A word or a ring of a spell, with the stretch of tokens it covers: [START, END). KIDS are the nodes inside a ring."
  (kind :atom) (start 0 :type fixnum) (end 0 :type fixnum) (token nil) (kids '()))

(defun ring-node-p (node) (eq (tnode-kind node) :ring))
(defun node-head (node)
  "The word a ring starts with, or NIL."
  (let ((first (first (tnode-kids node)))) (and first (eq (tnode-kind first) :atom) (tnode-token first))))

(defun token-nodes (tokens)
  "PURE: TOKENS as the list of their top-level TNODEs. Brackets without a partner are forgiven: a stray :close is
skipped, a ring left open ends where the tokens do."
  (let ((stack '()) (top '()) (end (length tokens)))
    (flet ((place (node) (if stack (push node (cdr (first stack))) (push node top)))
           (finish (start kids at) (make-tnode :kind :ring :start start :end at :kids (reverse kids))))
      (loop for token in tokens for i from 0
            do (case token
                 (:open (push (cons i '()) stack))
                 (:close (when stack (destructuring-bind (start . kids) (pop stack) (place (finish start kids (1+ i))))))
                 (t (place (make-tnode :kind :atom :start i :end (1+ i) :token token)))))
      (loop while stack do (destructuring-bind (start . kids) (pop stack) (place (finish start kids end)))))
    (reverse top)))

(defun node-form (node)
  (if (ring-node-p node) (mapcar #'node-form (tnode-kids node)) (tnode-token node)))

(defun spell-form (tokens)
  "The form the page makes: its one top-level node, or (SEQ ...) round several."
  (let ((nodes (token-nodes tokens)))
    (cond ((null nodes) nil)
          ((null (cdr nodes)) (node-form (first nodes)))
          (t (cons :seq (mapcar #'node-form nodes))))))

(defun preview-form (editor)
  "The spell as it parses now; NIL when the page is empty."
  (let ((tokens (editor-tokens editor))) (and tokens (spell-form tokens))))

(defun innermost-ring (nodes cursor)
  "The ring of NODES (and of theirs) that holds CURSOR most tightly, or NIL."
  (let ((ring (find-if (lambda (n) (and (ring-node-p n) (< (tnode-start n) cursor (tnode-end n)))) nodes)))
    (and ring (or (innermost-ring (tnode-kids ring) cursor) ring))))

(defun cursor-chain (nodes cursor)
  "The rings that hold CURSOR, outermost first."
  (let ((ring (find-if (lambda (n) (and (ring-node-p n) (< (tnode-start n) cursor (tnode-end n)))) nodes)))
    (and ring (cons ring (cursor-chain (tnode-kids ring) cursor)))))

(defun nodes-before (nodes cursor) (remove-if-not (lambda (n) (<= (tnode-end n) cursor)) nodes))

;;; --- What may be written at the cursor: names in scope, binders, slots for functions --------------------------------------------------

(defparameter +function-slot-forms+ '(:map :filter :find :any :all :sort-by :fold :call)
  "Forms whose first argument is a function: a verb written there is the verb itself, not a call of it.")

(defun atom-names (nodes) (loop for n in nodes when (and (eq (tnode-kind n) :atom) (keywordp (tnode-token n))) collect (tnode-token n)))

(defun defined-word (node)
  "The name a (DEFWORD name ...) ring gives, or NIL."
  (and (ring-node-p node) (eq (node-head node) :defword)
       (let ((name (second (tnode-kids node)))) (and name (eq (tnode-kind name) :atom) (tnode-token name)))))

(defun params-of (kids)
  "The names in the first ring among KIDS (the parameters of a fn or defword)."
  (let ((ring (find-if #'ring-node-p kids))) (and ring (atom-names (tnode-kids ring)))))

(defun ring-binds (ring cursor)
  "The names that RING makes visible at CURSOR, a place inside it."
  (let* ((kids (tnode-kids ring)) (idx (or (position-if (lambda (n) (< cursor (tnode-end n))) kids) (length kids)))
         (head (node-head ring)))
    (flet ((name-at (i) (let ((n (nth i kids))) (and n (eq (tnode-kind n) :atom) (keywordp (tnode-token n)) (list (tnode-token n))))))
      (case head
        (:fn (let ((params (find-if #'ring-node-p kids)))
               (when (and params (> idx (position params kids)))
                 (append (atom-names (tnode-kids params)) (name-at 1)))))
        (:defword (let ((params (find-if #'ring-node-p kids)))
                    (when (and params (> idx (position params kids))) (append (atom-names (tnode-kids params)) (name-at 1)))))
        (:each (when (>= idx 3) (name-at 1)))
        (:let (cond ((and (second kids) (eq (tnode-kind (second kids)) :atom)) (when (>= idx 3) (name-at 1)))
                    ((and (second kids) (ring-node-p (second kids)))
                     (let ((pairs (tnode-kids (second kids))))
                       (if (>= idx 2)
                           (loop for p in pairs append (name-at-pair p))
                           (loop for p in pairs when (<= (tnode-end p) cursor) append (name-at-pair p)))))))))))

(defun name-at-pair (pair) (and (ring-node-p pair) (let ((n (first (tnode-kids pair)))) (and n (eq (tnode-kind n) :atom) (keywordp (tnode-token n)) (list (tnode-token n))))))

(defun scope-at (nodes cursor)
  "PURE: the names a spell has made up that may be used at CURSOR: parameters, lets, each's name, words defined earlier."
  (let* ((ring (find-if (lambda (n) (and (ring-node-p n) (< (tnode-start n) cursor (tnode-end n)))) nodes))
         (defined (loop for n in (nodes-before nodes cursor) for name = (defined-word n) when name collect name)))
    (remove-duplicates (append (and ring (append (scope-at (tnode-kids ring) cursor) (ring-binds ring cursor))) defined) :from-end t)))

(define-record cursor-context
  "What the cursor is in. RING: the ring that holds it (a TNODE, or NIL at the top). HEAD: the word that ring starts with.
INDEX: how many nodes of the ring come before the cursor. SCOPE: names made up by the spell and usable here. BINDER: true where
a new name is made (parameters, let, each). SLOT: :function where the first argument is a function."
  (ring nil) (head nil) (index 0) (scope '()) (binder nil) (slot nil))

(defun binder-place-p (chain index)
  "Is the cursor where a new name is introduced? CHAIN is the rings that hold it, outermost first."
  (let* ((ring (car (last chain))) (parent (car (last chain 2))) (grand (car (last chain 3)))
         (head (and ring (node-head ring))) (phead (and (cdr chain) (node-head parent))))
    (cond ((null ring) nil)
          ((and (member head '(:let :each :fn :defword)) (= index 1)) t)
          ;; inside the parameter ring of a fn or defword
          ((and (cdr chain) (member phead '(:fn :defword))
                (let ((at (position ring (tnode-kids parent)))) (and at (<= 1 at 2) (eq ring (find-if #'ring-node-p (tnode-kids parent)))))) t)
          ;; at the start of a pair in let's list of bindings: ((name value) ...)
          ((and (cddr chain) (eq (node-head grand) :let) (eq parent (second (tnode-kids grand))) (= index 0)) t))))

(defun cursor-context (tokens cursor)
  "PURE: the CURSOR-CONTEXT of a place in TOKENS."
  (let* ((nodes (token-nodes tokens)) (chain (cursor-chain nodes cursor)) (ring (car (last chain)))
         (index (if ring (length (nodes-before (tnode-kids ring) cursor)) 0)) (head (and ring (node-head ring))))
    (make-cursor-context :ring ring :head head :index index :scope (scope-at nodes cursor)
                         :binder (binder-place-p chain index)
                         :slot (and (eql index 1) (member head +function-slot-forms+) :function))))

(defun bare-place-p (context)
  "Where a verb is written without a ring of its own: the head of a ring, or the function slot of map, fold and the like."
  (and (cursor-context-ring context) (or (eql (cursor-context-index context) 0) (eq (cursor-context-slot context) :function))))

;;; --- Words and numbers typed by hand ----------------------------------------------------------------------------------------------

(defun parse-number-text (text)
  "The number TEXT spells (-12, 3.5, .5), or NIL. At most nine digits, so a number can never be absurd."
  (let* ((negative (and (plusp (length text)) (char= (char text 0) #\-))) (body (if negative (subseq text 1) text))
         (dot (position #\. body)) (whole (subseq body 0 dot)) (fraction (if dot (subseq body (1+ dot)) "")))
    (when (and (plusp (length body)) (<= (count-if #'digit-char-p body) 9)
               (<= (count #\. body) 1) (every #'digit-char-p whole) (every #'digit-char-p fraction)
               (or (plusp (length whole)) (plusp (length fraction))) (or (null dot) (plusp (length fraction))))
      (let* ((w (if (plusp (length whole)) (parse-integer whole) 0)) (f (if (plusp (length fraction)) (parse-integer fraction) 0))
             (scale (expt 10 (length fraction))) (value (/ (+ (* w scale) f) scale)))
        (let ((signed (if negative (- value) value)))
          (if dot (float signed 1.0) signed))))))

(defun valid-name-text-p (text)
  "May TEXT be the name of a word or of something a spell makes up?"
  (and (plusp (length text)) (<= (length text) +query-limit+) (not (parse-number-text text))
       (not (digit-char-p (char text 0))) (not (char= (char text 0) #\.))
       (every (lambda (c) (or (alphanumericp c) (find c "-+*/<>=!?%_"))) text)))

(defun name-token (text) (intern (string-upcase text) :keyword))
(defun name-text (token) (if (keywordp token) (string-downcase (symbol-name token)) (princ-to-string token)))

;;; --- The palette as a search ---------------------------------------------------------------------------------------------------------------

(defun category-has-p (category kind)
  (ecase category (:all t) (:form (eq kind :form)) (:verb (eq kind :verb)) (:noun (eq kind :noun)) (:mine (member kind '(:mine :name)))))

(defun name-parts (name)
  (let ((parts '()) (start 0))
    (loop for i from 0 to (length name)
          do (when (or (= i (length name)) (char= (char name i) #\-)) (push (subseq name start i) parts) (setf start (1+ i))))
    parts))

(defun prefix-p (prefix string) (and (<= (length prefix) (length string)) (string= prefix string :end2 (length prefix))))

(defun entry-score (query entry)
  "How well ENTRY (name kind doc) answers QUERY: 0 is exactly it; NIL is not at all."
  (let ((name (name-text (first entry))) (doc (string-downcase (or (third entry) ""))))
    (cond ((string= name query) 0)
          ((prefix-p query name) 1)
          ((some (lambda (part) (prefix-p query part)) (name-parts name)) 2)
          ((search query name) 3)
          ((and (>= (length query) 3) (search query doc)) 4))))

(defun rank-entries (query entries)
  "ENTRIES that answer QUERY, the best first (equally good ones keep their order)."
  (let ((scored (loop for entry in entries for i from 0 for score = (entry-score query entry) when score collect (list score i entry))))
    (mapcar #'third (sort scored (lambda (a b) (or (< (first a) (first b)) (and (= (first a) (first b)) (< (second a) (second b)))))))))

(defun palette-view (editor palette context)
  "PURE: what the palette shows now, as (name kind doc): the names of the spell in scope, then PALETTE (the words there are),
narrowed to the open tab; with something typed, only what matches, best first. A number typed is offered as a number, and
a word that is nowhere in the list is offered as a name of one's own (first where a name is being made, last elsewhere)."
  (let* ((query (string-downcase (editor-query editor)))
         (scope (mapcar (lambda (n) (list n :name "A name made up on this page, in reach here.")) (cursor-context-scope context)))
         (pool (remove-if-not (lambda (e) (category-has-p (editor-category editor) (second e)))
                              (remove-duplicates (append scope palette) :key #'first :from-end t))))
    (if (zerop (length query))
        pool
        (let* ((ranked (rank-entries query pool)) (number (parse-number-text query))
               (exact (find query ranked :key (lambda (e) (name-text (first e))) :test #'string=))
               (literal (and (not exact) (valid-name-text-p query)
                             (list (name-token query) :name "A name of your own: a parameter, a let, anything you like."))))
          (cond (number (cons (list number :number (format nil "The number ~A." number)) ranked))
                ((and literal (cursor-context-binder context)) (cons literal ranked))
                (literal (append ranked (list literal)))
                (t ranked))))))

;;; --- Editing: every operation takes an editor and gives a new one --------------------------------------------------------------------

(defun cursor-of (editor) (min (max 0 (editor-cursor editor)) (length (editor-tokens editor))))

(defun commit (editor tokens cursor)
  "EDITOR with TOKENS and CURSOR; what was there is remembered for undo, and the search box is emptied."
  (editor-with editor :tokens tokens :cursor cursor :query "" :selected 0 :ghost nil
                      :past (let ((past (cons (cons (editor-tokens editor) (cursor-of editor)) (editor-past editor))))
                              (if (> (length past) +history-limit+) (subseq past 0 +history-limit+) past))
                      :future '()))

(defun editor-load (editor tokens)
  "EDITOR with another spell on the page (brackets mended), the cursor at its end."
  (let ((tokens (balanced-tokens tokens))) (commit editor tokens (length tokens))))

(defun editor-insert-token (editor token)
  "Write TOKEN at the cursor. :open makes a ring (and puts the cursor inside it); :close steps out of the ring."
  (case token
    (:open (editor-insert-ring editor))
    (:close (editor-step-out editor))
    (t (let ((at (cursor-of editor))) (commit editor (splice (editor-tokens editor) at at (list token)) (1+ at))))))

(defun editor-insert (editor token) (editor-insert-token editor token))

(defun editor-insert-ring (editor &optional head)
  "A new ring at the cursor, with HEAD in it if there is one, and the cursor inside, ready for the rest."
  (let ((at (cursor-of editor)))
    (commit editor (splice (editor-tokens editor) at at (append (list :open) (and head (list head)) (list :close)))
            (+ at 1 (if head 1 0)))))

(defun editor-step-out (editor)
  "The cursor leaves the ring it is in, to just after it."
  (let* ((tokens (editor-tokens editor)) (open (enclosing-open tokens (cursor-of editor))))
    (if open (editor-with editor :cursor (1+ (matching-close tokens open)) :query "" :selected 0) editor)))

(defun editor-insert-tokens (editor new)
  "Write the tokens NEW (a whole number of nodes) at the cursor; the cursor ends up after them."
  (let ((at (cursor-of editor)) (new (balanced-tokens new)))
    (if new (commit editor (splice (editor-tokens editor) at at new) (+ at (length new))) editor)))

(defun editor-accept (editor entry context &key bare)
  "ENTER on a palette entry. A verb, a form or a word of one's own is written as a ring of its own, unless it is where a
ring's first word goes (or BARE says so); nouns, names and numbers are written as they are."
  (if (null entry)
      editor
      (destructuring-bind (name kind &rest more) entry
        (declare (ignore more))
        (if (and (member kind '(:form :verb :mine)) (not bare) (not (bare-place-p context)))
            (editor-insert-ring editor name)
            (editor-insert-token editor name)))))

;;; The cursor

(defun move-cursor (editor at) (editor-with editor :cursor (max 0 (min at (length (editor-tokens editor)))) :query "" :selected 0))
(defun editor-left (editor) (move-cursor editor (1- (cursor-of editor))))
(defun editor-right (editor) (move-cursor editor (1+ (cursor-of editor))))

(defun editor-along (editor direction)
  "The cursor jumps over a whole node: forwards (1) or backwards (-1)."
  (let ((tokens (editor-tokens editor)) (at (cursor-of editor)))
    (cond ((and (plusp direction) (node-after-p tokens at)) (move-cursor editor (node-end tokens at)))
          ((and (minusp direction) (node-before-p tokens at)) (move-cursor editor (node-before tokens at)))
          (t editor))))

(defun editor-home (editor)
  (let ((open (enclosing-open (editor-tokens editor) (cursor-of editor)))) (move-cursor editor (if open (1+ open) 0))))

(defun editor-end (editor)
  (let* ((tokens (editor-tokens editor)) (open (enclosing-open tokens (cursor-of editor))))
    (move-cursor editor (if open (matching-close tokens open) (length tokens)))))

(defun editor-out (editor)
  "The cursor goes to just before the ring it is in, so that ring is the node after the cursor."
  (let ((open (enclosing-open (editor-tokens editor) (cursor-of editor)))) (if open (move-cursor editor open) editor)))

(defun editor-in (editor)
  "The cursor goes inside the ring that comes next."
  (let ((tokens (editor-tokens editor)) (at (cursor-of editor)))
    (if (and (< at (length tokens)) (eq (nth at tokens) :open)) (move-cursor editor (1+ at)) editor)))

;;; Deleting, copying, moving

(defun editor-delete-node (editor start end &optional (cursor start))
  (commit editor (splice (editor-tokens editor) start end '()) cursor))

(defun editor-backspace (editor)
  "With something typed in the search box, take back a letter of it. Otherwise erase the word before the cursor, or the whole
ring before it; in an empty ring, the ring; at the start of a ring with things in it, only step out in front of it."
  (let* ((tokens (editor-tokens editor)) (at (cursor-of editor)) (query (editor-query editor)))
    (cond ((plusp (length query)) (editor-with editor :query (subseq query 0 (1- (length query))) :selected 0))
          ((zerop at) editor)
          ((eq (nth (1- at) tokens) :open)
           (if (and (< at (length tokens)) (eq (nth at tokens) :close))
               (editor-delete-node editor (1- at) (1+ at))
               (move-cursor editor (1- at))))
          (t (editor-delete-node editor (node-before tokens at) at)))))

(defun editor-delete (editor)
  "Erase the node after the cursor; or, when the ring is empty, the ring."
  (let* ((tokens (editor-tokens editor)) (at (cursor-of editor)))
    (cond ((node-after-p tokens at) (editor-delete-node editor at (node-end tokens at)))
          ((and (< at (length tokens)) (plusp at) (eq (nth (1- at) tokens) :open)) (editor-delete-node editor (1- at) (1+ at)))
          (t editor))))

(defun editor-clear (editor) (if (editor-tokens editor) (commit editor '() 0) editor))

(defun node-at-cursor (tokens at)
  "The stretch (start . end) of the node a command acts on: the one after the cursor, else the one before it, else NIL."
  (cond ((node-after-p tokens at) (cons at (node-end tokens at)))
        ((node-before-p tokens at) (cons (node-before tokens at) at))))

(defun editor-copy (editor)
  (let ((node (node-at-cursor (editor-tokens editor) (cursor-of editor))))
    (if node (editor-with editor :clipboard (subseq (editor-tokens editor) (car node) (cdr node))) editor)))

(defun editor-cut (editor)
  (let* ((tokens (editor-tokens editor)) (node (node-at-cursor tokens (cursor-of editor))))
    (if node
        (editor-with (editor-delete-node editor (car node) (cdr node)) :clipboard (subseq tokens (car node) (cdr node)))
        editor)))

(defun editor-paste (editor) (editor-insert-tokens editor (editor-clipboard editor)))

(defun editor-duplicate (editor)
  "A copy of the node after the cursor, right after it."
  (let* ((tokens (editor-tokens editor)) (at (cursor-of editor)))
    (if (node-after-p tokens at)
        (let* ((end (node-end tokens at)) (copy (subseq tokens at end)))
          (commit editor (splice tokens end end copy) (+ end (length copy))))
        editor)))

(defun editor-wrap (editor)
  "Put the node after the cursor into a ring of its own, and the cursor in front of it, where a verb goes."
  (let* ((tokens (editor-tokens editor)) (at (cursor-of editor)))
    (if (node-after-p tokens at)
        (let ((end (node-end tokens at)))
          (commit editor (append (subseq tokens 0 at) (list :open) (subseq tokens at end) (list :close) (subseq tokens end)) (1+ at)))
        (editor-insert-ring editor))))

(defun editor-unwrap (editor)
  "Take the brackets off the ring after the cursor, or, when the next thing is not a ring, off the ring the cursor is in."
  (let* ((tokens (editor-tokens editor)) (at (cursor-of editor))
         (open (if (and (< at (length tokens)) (eq (nth at tokens) :open)) at (enclosing-open tokens at))))
    (if open
        (let ((close (matching-close tokens open)))
          (commit editor (append (subseq tokens 0 open) (subseq tokens (1+ open) close) (and (< close (length tokens)) (subseq tokens (1+ close))))
                  (if (= open at) at (1- at))))
        editor)))

(defun editor-swap (editor direction)
  "Move the node after the cursor over its neighbour: later (1) or earlier (-1). The cursor stays in front of the same node."
  (let* ((tokens (editor-tokens editor)) (at (cursor-of editor)))
    (cond ((and (plusp direction) (node-after-p tokens at) (node-after-p tokens (node-end tokens at)))
           (let* ((mid (node-end tokens at)) (end (node-end tokens mid)))
             (commit editor (append (subseq tokens 0 at) (subseq tokens mid end) (subseq tokens at mid) (subseq tokens end)) (+ at (- end mid)))))
          ((and (minusp direction) (node-after-p tokens at) (node-before-p tokens at))
           (let* ((start (node-before tokens at)) (end (node-end tokens at)))
             (commit editor (append (subseq tokens 0 start) (subseq tokens at end) (subseq tokens start at) (subseq tokens end)) start)))
          (t editor))))

;;; History

(defun editor-undo (editor)
  (if (null (editor-past editor))
      editor
      (destructuring-bind (tokens . cursor) (first (editor-past editor))
        (editor-with editor :tokens tokens :cursor cursor :query "" :selected 0 :ghost nil :past (rest (editor-past editor))
                            :future (cons (cons (editor-tokens editor) (cursor-of editor)) (editor-future editor))))))

(defun editor-redo (editor)
  (if (null (editor-future editor))
      editor
      (destructuring-bind (tokens . cursor) (first (editor-future editor))
        (editor-with editor :tokens tokens :cursor cursor :query "" :selected 0 :ghost nil :future (rest (editor-future editor))
                            :past (cons (cons (editor-tokens editor) (cursor-of editor)) (editor-past editor))))))

;;; The search box and the palette's tabs

(defun editor-type (editor char)
  "A letter, digit or sign typed into the search box."
  (if (< (length (editor-query editor)) +query-limit+)
      (editor-with editor :query (concatenate 'string (editor-query editor) (string (char-downcase char))) :selected 0)
      editor))

(defun editor-reset-query (editor) (editor-with editor :query "" :selected 0))

(defun editor-move (editor count delta)
  "Move the palette selection by DELTA among COUNT entries (it wraps round)."
  (editor-with editor :selected (mod (+ (editor-selected editor) delta) (max 1 count))))

(defun editor-category-step (editor delta)
  (let* ((n (length +palette-categories+)) (at (position (editor-category editor) +palette-categories+)))
    (editor-with editor :category (nth (mod (+ at delta) n) +palette-categories+) :selected 0)))

(defun editor-selected-entry (editor view)
  "The entry of VIEW (see PALETTE-VIEW) that ENTER would take."
  (and view (nth (mod (editor-selected editor) (length view)) view)))

;;; --- Kinds of token --------------------------------------------------------------------------------------------------------------------------

(defun token-kind (registry token &optional mine)
  "What a token is: :number :form :verb :noun, :mine (a word of the player's own library, the names in MINE),
:name (any other word: a name the spell makes up) or :other (a bracket)."
  (cond ((numberp token) :number) ((member token '(:open :close)) :other) ((member token *special-forms*) :form)
        ((registry-word registry token) :verb) ((registry-noun registry token) :noun)
        ((member token mine) :mine) ((keywordp token) :name) (t :other)))

;;; --- The mandala layout -------------------------------------------------------------------------------------
;;; Unit disc: the root ring has radius 1 at (0,0). Items of a ring sit on a circle at 0.6 of its
;;; radius, starting at the top and going clockwise; sub-rings shrink to fit. Every item remembers its PATH: the
;;; numbers of the children to follow from the root to reach it (so the cursor can be shown on the right one).

(defun child-radius (n r)
  (* r (cond ((= n 1) 0.45) ((= n 2) 0.38)
             (t (min 0.38 (/ (* 0.62 (sin (/ +pi+ n))) (+ 1.0 (sin (/ +pi+ n)))))))))

(defun mandala-layout (form &optional (cx 0.0) (cy 0.0) (r 1.0) (depth 0) (path '()))
  "PURE: form -> list of (:ring cx cy r depth form path) and (:orb cx cy r token owner-form path)."
  (if (atom form)
      (list (list :orb cx cy r form nil path))
      (let* ((n (length form)) (cr (child-radius n r)) (rho (if (<= n 1) 0.0 (* 0.6 r))))
        (cons (list :ring cx cy r depth form path)
              (loop for item in form for i from 0
                    for a = (- (/ +pi+ 2) (* i (/ (* 2 +pi+) (max n 1))))
                    append (let ((x (+ cx (* rho (cos a)))) (y (+ cy (* rho (sin a)))) (below (append path (list i))))
                             (if (atom item)
                                 (list (list :orb x y (* 0.8 cr) item form below))
                                 (mandala-layout item x y cr (1+ depth) below))))))))

(defun cursor-path (tokens cursor)
  "PURE: where, in the mandala drawn from TOKENS, the thing the next command acts on is: the path of the node after the
cursor, else the node before it, else the ring the cursor is in. NIL for the root, :none when the page is empty."
  (let* ((nodes (token-nodes tokens)) (many (cdr nodes))
         (node (node-at-cursor tokens cursor))
         (target (cond (node (car node)) ((enclosing-open tokens cursor)))))
    (if (or (null nodes) (null target))
        (if nodes '() :none)
        (labels ((find-path (siblings)
                   (loop for sibling in siblings for i from 0
                         do (cond ((= (tnode-start sibling) target) (return (list i)))
                                  ((and (ring-node-p sibling) (< (tnode-start sibling) target (tnode-end sibling)))
                                   (let ((rest (find-path (tnode-kids sibling)))) (when rest (return (cons i rest)))))))))
          (let ((path (find-path nodes)))
            ;; one top-level node is the form itself; several are the arguments of an invisible SEQ
            (cond ((null path) '())
                  (many (cons (1+ (first path)) (rest path)))
                  (t (rest path))))))))
