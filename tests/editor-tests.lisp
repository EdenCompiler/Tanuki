;;;; Tests for the workbench: the structure editor (cursor, rings, undo), the searching palette, the checker, the code pane's
;;;; layout, trial casts, the library of kept words, and a play-through that does it all with the keys a player presses.

(in-package :tanuki-tests)

;;; --- Helpers ---------------------------------------------------------------------------------------------------------------------

(defun ed-from (tokens &optional cursor)
  "An editor with TOKENS on the page (the cursor at the end, or at CURSOR)."
  (let ((e (tk-call "EDITOR-LOAD" (tk-call "MAKE-EDITOR") tokens)))
    (if cursor (tk-call "EDITOR-WITH" e :cursor cursor) e)))

(defun toks (e) (tk-call "EDITOR-TOKENS" e))
(defun cur (e) (tk-call "CURSOR-OF" e))

(defun after-op (op tokens cursor &rest args)
  "(values tokens cursor) after applying OP to an editor holding TOKENS with the cursor at CURSOR."
  (let ((e (apply (tk op) (ed-from tokens cursor) args))) (values (toks e) (cur e))))

(defun check-op (op tokens cursor expected-tokens expected-cursor &rest args)
  (multiple-value-bind (new-tokens new-cursor) (apply #'after-op op tokens cursor args)
    (check= expected-tokens new-tokens)
    (check= expected-cursor new-cursor)))

(defparameter +nest+ '(:open :a :open :b :c :close :d :close) "( a ( b c ) d )")

;;; --- Rings stay balanced -------------------------------------------------------------------------------------------------------------

(deftest balanced-tokens-mends-brackets
  (check= '(:open :a :close) (tk-call "BALANCED-TOKENS" '(:open :a)))
  (check= '(:a) (tk-call "BALANCED-TOKENS" '(:close :a :close)))
  (check= '(:open :open :close :close) (tk-call "BALANCED-TOKENS" '(:open :open)))
  (check= +nest+ (tk-call "BALANCED-TOKENS" +nest+)))

(deftest opening-a-ring-closes-it-at-once
  (check-op "EDITOR-INSERT-RING" '() 0 '(:open :close) 1)
  (check-op "EDITOR-INSERT-RING" '(:a) 1 '(:a :open :close) 2)
  (check-op "EDITOR-INSERT-RING" '(:a :b) 1 '(:a :open :close :b) 2)
  (check-op "EDITOR-INSERT-RING" '() 0 '(:open :light :close) 2 :light))

(deftest words-are-written-at-the-cursor
  (check-op "EDITOR-INSERT-TOKEN" '(:a :c) 1 '(:a :b :c) 2 :b)
  (check-op "EDITOR-INSERT-TOKEN" '() 0 '(7) 1 7)
  ;; :open and :close are the keys [ and ]
  (check-op "EDITOR-INSERT-TOKEN" '() 0 '(:open :close) 1 :open)
  (check-op "EDITOR-INSERT-TOKEN" '(:open :a :close) 2 '(:open :a :close) 3 :close))

(deftest stepping-out-leaves-the-ring-it-is-in
  (check-op "EDITOR-STEP-OUT" +nest+ 4 +nest+ 6)
  (check-op "EDITOR-STEP-OUT" +nest+ 6 +nest+ 8)
  (check-op "EDITOR-STEP-OUT" +nest+ 8 +nest+ 8))

;;; --- The cursor walks the rings ------------------------------------------------------------------------------------------------------

(deftest the-cursor-moves-one-token-at-a-time
  (check-op "EDITOR-RIGHT" +nest+ 1 +nest+ 2)
  (check-op "EDITOR-LEFT" +nest+ 2 +nest+ 1)
  (check-op "EDITOR-LEFT" +nest+ 0 +nest+ 0)
  (check-op "EDITOR-RIGHT" +nest+ 8 +nest+ 8))

(deftest the-cursor-jumps-over-whole-rings
  (check-op "EDITOR-ALONG" +nest+ 1 +nest+ 2 1)
  (check-op "EDITOR-ALONG" +nest+ 2 +nest+ 6 1)
  (check-op "EDITOR-ALONG" +nest+ 6 +nest+ 2 -1)
  (check-op "EDITOR-ALONG" +nest+ 1 +nest+ 1 -1)
  (check-op "EDITOR-ALONG" +nest+ 7 +nest+ 7 1))

(deftest the-cursor-goes-in-out-home-and-end
  (check-op "EDITOR-IN" +nest+ 2 +nest+ 3)
  (check-op "EDITOR-IN" +nest+ 1 +nest+ 1)
  (check-op "EDITOR-OUT" +nest+ 4 +nest+ 2)
  (check-op "EDITOR-OUT" +nest+ 0 +nest+ 0)
  (check-op "EDITOR-HOME" +nest+ 4 +nest+ 3)
  (check-op "EDITOR-END" +nest+ 3 +nest+ 5)
  (check-op "EDITOR-HOME" +nest+ 8 +nest+ 0)
  (check-op "EDITOR-END" +nest+ 0 +nest+ 8))

;;; --- Erasing, wrapping, copying ----------------------------------------------------------------------------------------------------

(deftest backspace-erases-a-word-or-a-whole-ring
  (check-op "EDITOR-BACKSPACE" +nest+ 2 '(:open :open :b :c :close :d :close) 1)        ; the word a
  (check-op "EDITOR-BACKSPACE" +nest+ 6 '(:open :a :d :close) 2)                          ; the ring (b c)
  (check-op "EDITOR-BACKSPACE" +nest+ 3 +nest+ 2)                                         ; a full ring: only step out of it
  (check-op "EDITOR-BACKSPACE" '(:open :close) 1 '() 0)                                  ; an empty ring goes
  (check-op "EDITOR-BACKSPACE" +nest+ 0 +nest+ 0))

(deftest delete-erases-what-comes-next
  (check-op "EDITOR-DELETE" +nest+ 2 '(:open :a :d :close) 2)                             ; the whole ring (b c)
  (check-op "EDITOR-DELETE" +nest+ 1 '(:open :open :b :c :close :d :close) 1)             ; the word a
  (check-op "EDITOR-DELETE" '(:open :close) 1 '() 0)
  (check-op "EDITOR-DELETE" +nest+ 7 +nest+ 7))

(deftest clear-empties-the-page
  (check-op "EDITOR-CLEAR" +nest+ 3 '() 0))

(deftest wrap-puts-the-next-node-in-a-ring-and-unwrap-takes-it-out
  (check-op "EDITOR-WRAP" '(:a :b) 0 '(:open :a :close :b) 1)
  (check-op "EDITOR-WRAP" +nest+ 2 '(:open :a :open :open :b :c :close :close :d :close) 3)
  (check-op "EDITOR-WRAP" '(:a) 1 '(:a :open :close) 2)                                   ; nothing to wrap: just a ring
  (check-op "EDITOR-UNWRAP" '(:open :a :b :close) 0 '(:a :b) 0)                          ; the ring after the cursor
  (check-op "EDITOR-UNWRAP" '(:open :a :b :close) 2 '(:a :b) 1)                          ; the ring the cursor is in
  (check-op "EDITOR-UNWRAP" '(:a :b) 1 '(:a :b) 1))

(deftest copy-cut-paste-and-duplicate
  (let ((e (tk-call "EDITOR-COPY" (ed-from '(:open :a :b :close :c) 0))))
    (check= '(:open :a :b :close) (tk-call "EDITOR-CLIPBOARD" e))
    (check= '(:open :a :b :close :c :open :a :b :close) (toks (tk-call "EDITOR-PASTE" (tk-call "EDITOR-WITH" e :cursor 5)))))
  (let ((e (tk-call "EDITOR-CUT" (ed-from '(:a :b :c) 1))))
    (check= '(:a :c) (toks e))
    (check= '(:b) (tk-call "EDITOR-CLIPBOARD" e))
    (check= '(:a :b :c) (toks (tk-call "EDITOR-PASTE" e))))
  (check-op "EDITOR-DUPLICATE" '(:a :b) 0 '(:a :a :b) 2)
  (check-op "EDITOR-DUPLICATE" '(:open :a :close) 0 '(:open :a :close :open :a :close) 6)
  (check= '() (tk-call "EDITOR-CLIPBOARD" (tk-call "EDITOR-PASTE" (ed-from '(:a) 0)))))

(deftest swap-carries-a-node-past-its-neighbour
  (check-op "EDITOR-SWAP" '(:a :b :c) 0 '(:b :a :c) 1 1)
  (check-op "EDITOR-SWAP" '(:a :b :c) 1 '(:b :a :c) 0 -1)
  (check-op "EDITOR-SWAP" '(:open :a :close :b) 0 '(:b :open :a :close) 1 1)
  (check-op "EDITOR-SWAP" '(:a :b) 1 '(:a :b) 1 1)
  (check-op "EDITOR-SWAP" '(:a :b) 0 '(:a :b) 0 -1))

;;; --- Undo and redo -------------------------------------------------------------------------------------------------------------------------

(deftest every-edit-can-be-taken-back-and-done-again
  (let* ((e1 (tk-call "EDITOR-INSERT-TOKEN" (ed-from '(:a)) :b))
         (e2 (tk-call "EDITOR-UNDO" e1)) (e3 (tk-call "EDITOR-REDO" e2)))
    (check= '(:a :b) (toks e1))
    (check= '(:a) (toks e2))
    (check= 1 (cur e2))
    (check= '(:a :b) (toks e3))
    (check= 2 (cur e3))
    ;; a new edit after an undo ends the future
    (check= '(:a :c) (toks (tk-call "EDITOR-REDO" (tk-call "EDITOR-INSERT-TOKEN" e2 :c))))
    (check= '() (toks (tk-call "EDITOR-UNDO" (tk-call "EDITOR-UNDO" e2))))
    (check= '() (toks (tk-call "EDITOR-UNDO" (tk-call "MAKE-EDITOR"))))))

(deftest moving-the-cursor-is-not-an-edit
  (let* ((e (ed-from '(:a :b))) (moved (tk-call "EDITOR-LEFT" e)))
    (check= (length (tk-call "EDITOR-PAST" e)) (length (tk-call "EDITOR-PAST" moved)))))

;;; --- Numbers and names typed by hand -----------------------------------------------------------------------------------------------

(deftest numbers-are-read-from-what-was-typed
  (check= 12 (tk-call "PARSE-NUMBER-TEXT" "12"))
  (check= -3 (tk-call "PARSE-NUMBER-TEXT" "-3"))
  (check= 3.5 (tk-call "PARSE-NUMBER-TEXT" "3.5"))
  (check= 0.5 (tk-call "PARSE-NUMBER-TEXT" ".5"))
  (check= -0.25 (tk-call "PARSE-NUMBER-TEXT" "-0.25"))
  (dolist (bad '("" "-" "." "3." "abc" "1.2.3" "1234567890" "4x"))
    (check (null (tk-call "PARSE-NUMBER-TEXT" bad)))))

(deftest names-may-be-made-up-freely
  (dolist (ok '("x" "my-word?" "even?" "<=" "!=" "+" "-" "a1" "sort-by"))
    (check (tk-call "VALID-NAME-TEXT-P" ok)))
  (dolist (bad '("" "3x" "12" ".x" "a b" "a(b" "-5" "abcdefghijklmnopqrstuvwxyz"))
    (check (not (tk-call "VALID-NAME-TEXT-P" bad))))
  (check= :my-word (tk-call "NAME-TOKEN" "my-word"))
  (check= "my-word" (tk-call "NAME-TEXT" :my-word))
  (check= "7" (tk-call "NAME-TEXT" 7)))

;;; --- What the spell makes up: cursor context and scope --------------------------------------------------------------------------------

(defun context-at (tokens cursor) (tk-call "CURSOR-CONTEXT" tokens cursor))
(defun context-head (c) (tk-call "CURSOR-CONTEXT-HEAD" c))
(defun context-index (c) (tk-call "CURSOR-CONTEXT-INDEX" c))
(defun context-scope (c) (tk-call "CURSOR-CONTEXT-SCOPE" c))
(defun context-binder (c) (tk-call "CURSOR-CONTEXT-BINDER" c))
(defun context-slot (c) (tk-call "CURSOR-CONTEXT-SLOT" c))

(deftest the-cursor-knows-which-ring-it-is-in
  (let ((c (context-at '(:open :heal :self :close) 2)))
    (check= :heal (context-head c))
    (check= 1 (context-index c))
    (check (null (context-scope c)))
    (check (null (context-binder c)))
    (check (null (context-slot c))))
  (let ((c (context-at '(:open :heal :self :close) 1))) (check= 0 (context-index c)))
  (check (null (tk-call "CURSOR-CONTEXT-RING" (context-at '(:a) 0)))))

(deftest the-function-slot-of-map-and-fold-takes-a-bare-verb
  (check= :function (context-slot (context-at '(:open :map :open :close :close) 2)))
  (check= :function (context-slot (context-at '(:open :fold :close) 2)))
  (check (null (context-slot (context-at '(:open :map :a :close) 3)))))

(deftest names-are-made-in-binder-places
  (check (context-binder (context-at '(:open :fn :open :close :close) 3)))                  ; the parameter ring
  (check (context-binder (context-at '(:open :let :close) 2)))                              ; (let |
  (check (context-binder (context-at '(:open :each :close) 2)))
  (check (context-binder (context-at '(:open :defword :close) 2)))
  (check (context-binder (context-at '(:open :let :open :open :close :close :a :close) 4))) ; ((| ...))
  (check (not (context-binder (context-at '(:open :heal :close) 2)))))

(deftest scope-lists-the-names-the-spell-has-made
  ;; let
  (check= '(:x) (context-scope (context-at '(:open :let :x 5 :open :close :close) 5)))
  (check (null (context-scope (context-at '(:open :let :x 5 :close) 3))))
  (check= '(:x) (context-scope (context-at '(:open :let :x 5 :close) 4)))
  ;; fn: its parameters, and its own name when it has one
  (check= '(:x) (context-scope (context-at '(:open :fn :open :x :close :open :close :close) 6)))
  (check (null (context-scope (context-at '(:open :fn :open :x :close :open :close :close) 3))))
  (check= '(:fact :x) (sort (copy-list (context-scope (context-at '(:open :fn :fact :open :x :close :open :close :close) 7))) #'string< ))
  ;; each
  (check= '(:i) (context-scope (context-at '(:open :each :i :open :close :open :close :close) 6)))
  (check (null (context-scope (context-at '(:open :each :i :open :close :open :close :close) 4))))
  ;; a list of lets, one after another
  (check= '(:x) (context-scope (context-at '(:open :let :open :open :x 1 :close :open :y :open :close :close :close :a :close) 9)))
  ;; defword: its parameters in its body; its name afterwards, for the rings after it
  (check= '(:x :f) (context-scope (context-at '(:open :defword :f :open :x :close :open :close :close) 7)))
  (let ((later (context-scope (context-at '(:open :seq :open :defword :f :open :x :close :x :close :open :close :close) 11))))
    (check (member :f later))
    (check (not (member :x later)))))

;;; --- The palette is a search -------------------------------------------------------------------------------------------------------

(defparameter +entries+
  '((:heal :verb "Mends a thing.") (:light :verb "Lights a lantern.") (:self :noun "You.") (:let :form "Names a value.")
    (:lantern :noun "A lantern.") (:twice :mine "Your word."))
  "A small palette to search.")

(defun typed (text &optional (category :all))
  (tk-call "EDITOR-WITH" (tk-call "MAKE-EDITOR") :query text :category category))

(defun view-of (text &key (tokens '()) (cursor 0) (category :all))
  (mapcar #'first (tk-call "PALETTE-VIEW" (typed text category) +entries+ (context-at tokens cursor))))

(deftest an-empty-search-shows-everything
  (check= '(:heal :light :self :let :lantern :twice) (view-of "")))

(deftest the-search-ranks-the-best-match-first
  (check= :heal (first (view-of "he")))
  (check= :light (first (view-of "li")))
  (check= '(:light) (view-of "light"))                                   ; an exact word needs no name of its own
  (check= :lantern (first (view-of "lan")))
  (check= :light (first (view-of "ligh")))
  (check= :let (first (view-of "let")))
  ;; what a word's help says can find it too
  (check (member :heal (view-of "mends"))))

(deftest a-word-nobody-knows-may-be-a-name-of-your-own
  (check= '(:zork) (view-of "zork"))
  (let ((view (tk-call "PALETTE-VIEW" (typed "ant") +entries+ (context-at '() 0))))
    (check= :name (second (car (last view))))                                ; offered last where no name is being made
    (check= :ant (first (car (last view)))))
  ;; where a name is being made, it is offered first
  (let ((view (tk-call "PALETTE-VIEW" (typed "li") +entries+ (context-at '(:open :fn :open :close :close) 3))))
    (check= :li (first (first view)))
    (check= :name (second (first view)))
    (check= :light (first (second view)))))

(deftest a-number-typed-is-offered-as-a-number
  (let ((view (tk-call "PALETTE-VIEW" (typed "12") +entries+ (context-at '() 0))))
    (check= '(12 :number) (subseq (first view) 0 2)))
  (check= 2.5 (first (first (tk-call "PALETTE-VIEW" (typed "2.5") +entries+ (context-at '() 0)))))
  (check= -4 (first (first (tk-call "PALETTE-VIEW" (typed "-4") +entries+ (context-at '() 0))))))

(deftest the-tabs-narrow-the-palette
  (check= '(:heal :light) (view-of "" :category :verb))
  (check= '(:self :lantern) (view-of "" :category :noun))
  (check= '(:let) (view-of "" :category :form))
  (check= '(:twice) (view-of "" :category :mine))
  (check= :lantern (first (view-of "l" :category :noun))))

(deftest names-in-scope-come-first-and-live-under-mine
  (let ((tokens '(:open :let :x 5 :open :close :close)))
    (check= :x (first (view-of "" :tokens tokens :cursor 5)))
    (check= '(:x :twice) (view-of "" :tokens tokens :cursor 5 :category :mine))
    (check (not (member :x (view-of "" :tokens tokens :cursor 0))))))

(deftest enter-writes-the-chosen-entry-the-way-it-belongs
  (flet ((accept (tokens cursor entry &rest keys)
           (let ((e (apply (tk "EDITOR-ACCEPT") (ed-from tokens cursor) entry (context-at tokens cursor) keys))) (values (toks e) (cur e)))))
    ;; a verb makes a ring of its own ...
    (check= '(:open :light :close) (accept '() 0 '(:light :verb "")))
    (check= '(:open :seq :open :light :close :close) (accept '(:open :seq :close) 2 '(:light :verb "")))
    ;; ... except at the head of a ring, or where a function goes, or when SHIFT says bare
    (check= '(:open :light :close) (accept '(:open :close) 1 '(:light :verb "")))
    (check= '(:open :map :light :close) (accept '(:open :map :close) 2 '(:light :verb "")))
    (check= '(:open :seq :light :close) (accept '(:open :seq :close) 2 '(:light :verb "") :bare t))
    ;; nouns, names and numbers are written as they are
    (check= '(:open :light :self :close) (accept '(:open :light :close) 2 '(:self :noun "")))
    (check= '(:open :light 42 :close) (accept '(:open :light :close) 2 '(42 :number "")))
    (check= '(:open :light :x :close) (accept '(:open :light :close) 2 '(:x :name "")))
    (check= '(:open :light :close :open :twice :close) (accept '(:open :light :close) 4 '(:twice :mine "")))
    (check= '(:open :close) (accept '(:open :close) 1 nil))))

(deftest the-search-box-types-and-takes-back
  (let* ((e (tk-call "MAKE-EDITOR")) (e (tk-call "EDITOR-TYPE" e #\L)) (e (tk-call "EDITOR-TYPE" e #\i)))
    (check= "li" (tk-call "EDITOR-QUERY" e))
    (check= "l" (tk-call "EDITOR-QUERY" (tk-call "EDITOR-BACKSPACE" e)))
    ;; with something typed, BACKSPACE erases the typing, not the spell
    (check= '(:a) (toks (tk-call "EDITOR-BACKSPACE" (tk-call "EDITOR-WITH" (ed-from '(:a)) :query "x"))))
    (check= "" (tk-call "EDITOR-QUERY" (tk-call "EDITOR-RESET-QUERY" e)))
    (check= 24 (length (tk-call "EDITOR-QUERY" (reduce (lambda (e c) (tk-call "EDITOR-TYPE" e c)) (make-list 40 :initial-element #\a) :initial-value (tk-call "MAKE-EDITOR")))))))

(deftest the-selection-wraps-round-the-palette
  (let ((e (tk-call "MAKE-EDITOR")))
    (check= 1 (tk-call "EDITOR-SELECTED" (tk-call "EDITOR-MOVE" e 5 1)))
    (check= 4 (tk-call "EDITOR-SELECTED" (tk-call "EDITOR-MOVE" e 5 -1)))
    (check= 0 (tk-call "EDITOR-SELECTED" (tk-call "EDITOR-MOVE" (tk-call "EDITOR-MOVE" e 5 4) 5 1)))
    (check= :verb (tk-call "EDITOR-CATEGORY" (tk-call "EDITOR-CATEGORY-STEP" (tk-call "EDITOR-CATEGORY-STEP" e 1) 1)))
    (check= :mine (tk-call "EDITOR-CATEGORY" (tk-call "EDITOR-CATEGORY-STEP" e -1)))))

;;; --- The page as a form --------------------------------------------------------------------------------------------------------------

(deftest several-rings-on-the-page-are-cast-in-turn
  (check= '(:light :self) (tk-call "SPELL-FORM" '(:open :light :self :close)) :test #'equal)
  (check= '(:seq (:light) (:heal)) (tk-call "SPELL-FORM" '(:open :light :close :open :heal :close)))
  (check= :self (tk-call "SPELL-FORM" '(:self)))
  (check (null (tk-call "SPELL-FORM" '()))))

(deftest tokens-of-every-kind-have-a-kind
  (let ((r (registry)))
    (check= :number (tk-call "TOKEN-KIND" r 3))
    (check= :form (tk-call "TOKEN-KIND" r :seq))
    (check= :verb (tk-call "TOKEN-KIND" r :light))
    (check= :noun (tk-call "TOKEN-KIND" r :self))
    (check= :name (tk-call "TOKEN-KIND" r :zork))
    (check= :mine (tk-call "TOKEN-KIND" r :zork '(:zork)))
    (check= :other (tk-call "TOKEN-KIND" r :open))))

;;; --- The mandala and the cursor --------------------------------------------------------------------------------------------------

(deftest every-item-of-the-mandala-knows-its-path
  (let ((items (tk-call "MANDALA-LAYOUT" '(:a (:b) :c))))
    (check= '(() (0) (1) (1 0) (2)) (mapcar #'seventh items))
    (check= '(:ring :orb :ring :orb :orb) (mapcar #'first items))))

(deftest the-cursor-points-at-the-node-it-acts-on
  (let ((tokens '(:open :a :open :b :close :c :close)))
    (check= '(1 0) (tk-call "CURSOR-PATH" tokens 3))                         ; in front of b
    (check= '(1) (tk-call "CURSOR-PATH" tokens 2))                           ; in front of the ring (b)
    (check= '(2) (tk-call "CURSOR-PATH" tokens 5))                           ; in front of c
    (check= '(2) (tk-call "CURSOR-PATH" tokens 6))                           ; at the end of the ring: the last thing in it, c
    (check= '() (tk-call "CURSOR-PATH" tokens 0))                            ; in front of the whole spell
    (check= '(0) (tk-call "CURSOR-PATH" tokens 1))
    (check= '(1 0) (tk-call "CURSOR-PATH" tokens 4)))                        ; after b, before the ring's end: b
  (check= :none (tk-call "CURSOR-PATH" '() 0))
  ;; several rings are the arguments of an invisible seq
  (check= '(2) (tk-call "CURSOR-PATH" '(:a :b) 1)))

;;; --- The checker -------------------------------------------------------------------------------------------------------------------------------

(defun check-spell (tokens &key (usable (constantly t)) (library '()))
  "(severity start end) of everything the checker says about TOKENS."
  (mapcar (lambda (d) (list (tk-call "DIAG-SEVERITY" d) (tk-call "DIAG-START" d) (tk-call "DIAG-END" d)))
          (tk-call "ANALYZE-SPELL" tokens (registry) usable library)))

(defun check-messages (tokens &key (usable (constantly t)) (library '()))
  (mapcar #'(lambda (d) (tk-call "DIAG-MESSAGE" d)) (tk-call "ANALYZE-SPELL" tokens (registry) usable library)))

(deftest a-sound-spell-has-nothing-said-about-it
  (check (null (check-spell '(:open :light :nearest-lantern :close))))
  (check (null (check-spell '(:open :seq :open :light :nearest-lantern :close :open :light :nearest-lantern :close :close))))
  (check (null (check-spell '(:open :repeat 3 :open :light :nearest-lantern :close :close))))
  (check (null (check-spell '(:open :+ 1 2 3 :close)))))

(deftest the-checker-finds-words-the-moon-does-not-know
  (check= '((:error 1 2)) (check-spell '(:open :frobnicate :self :close)))
  (check= '((:error 2 3)) (check-spell '(:open :light :zork :close)))
  (check (search "frobnicate" (first (check-messages '(:open :frobnicate :self :close))))))

(deftest the-checker-knows-which-shrine-guards-a-word
  (let ((messages (check-messages '(:open :repeat 2 :open :light :nearest-lantern :close :close)
                                  :usable (lambda (n) (not (eq n :repeat))))))
    (check= 1 (length messages))
    (check (search "locked" (first messages)))
    (check (search "Lantern Court" (first messages)))))

(deftest the-checker-counts-the-things-in-a-ring
  (check= '((:error 0 5)) (check-spell '(:open :light :self :self :close)))
  (check= '((:error 0 3)) (check-spell '(:open :light :close)))
  (check (search "takes 1 thing" (first (check-messages '(:open :light :self :self :close)))))
  (check (null (check-spell '(:open :if 1 2 3 :close))))
  (check (check-spell '(:open :if 1 2 3 4 :close)))
  (check (check-spell '(:open :if 1 :close)))
  (check (check-spell '(:open :repeat 3 :close))))

(deftest nouns-are-not-called-and-verbs-do-not-stand-alone
  (check= '((:error 1 2)) (check-spell '(:open :self :close)))
  (check (search "noun" (first (check-messages '(:open :self :close)))))
  (check= '((:warn 0 1)) (check-spell '(:light)))
  (check= '((:warn 2 3)) (check-spell '(:open :seq :light :close))))

(deftest a-verb-may-stand-alone-where-a-function-goes
  (check (null (check-spell '(:open :map :light :open :range 3 :close :close))))
  (check (null (check-spell '(:open :fold :+ 0 :open :range 5 :close :close))))
  (check (null (check-spell '(:open :filter :even? :open :range 5 :close :close)))))

(deftest let-fn-each-and-defword-make-names-the-checker-understands
  (check (null (check-spell '(:open :let :x 5 :open :+ :x 1 :close :close))))
  (check (null (check-spell '(:open :let :open :open :x 1 :close :open :y :open :+ :x 1 :close :close :close :open :* :x :y :close :close))))
  (check (null (check-spell '(:open :call :open :fn :open :x :close :open :* :x 2 :close :close 4 :close))))
  (check (null (check-spell '(:open :each :i :open :range 3 :close :open :* :i :i :close :close))))
  (check (null (check-spell '(:open :seq :open :defword :twice :open :x :close :open :* :x 2 :close :close :open :twice 4 :close :close))))
  ;; a name used outside what makes it
  (check (check-spell '(:open :fn :open :x :close :y :close)))
  (check (check-spell '(:open :let :x 5 :close)))                                         ; no body
  (check (check-spell '(:open :let 5 6 7 :close)))                                        ; 5 is not a name
  (check (check-spell '(:open :fn :open :seq :close :x :close)))                          ; seq is not a name
  (check (check-spell '(:open :each :i :close))))

(deftest a-word-defined-on-the-page-has-the-arity-it-was-given
  (check (check-spell '(:open :seq :open :defword :twice :open :x :close :open :* :x 2 :close :close :open :twice 4 5 :close :close)))
  (check (null (check-spell '(:open :seq :open :defword :twice :open :x :close :open :* :x 2 :close :close :open :twice 4 :close :close))))
  ;; ... and a word that is used before it is made is unknown
  (check (check-spell '(:open :seq :open :twice 4 :close :open :defword :twice :open :x :close :x :close :close))))

(deftest a-word-defined-in-its-own-body-may-call-itself
  (check (null (check-spell '(:open :defword :fact :open :n :close :open :if :open :< :n 2 :close 1 :open :* :n :open :fact :open :- :n 1 :close :close :close :close :close)))))

(deftest library-words-are-known-to-the-checker
  (check (null (check-spell '(:open :twice 4 :close) :library '((:twice . 1)))))
  (check (check-spell '(:open :twice 4 5 :close) :library '((:twice . 1))))
  (check (check-spell '(:open :twice 4 :close))))

(deftest cond-and-else
  (check (null (check-spell '(:open :cond :open :open :> 1 2 :close 10 :close :open :else 20 :close :close))))
  (check (check-spell '(:open :cond 5 :close)))
  (check (check-spell '(:open :cond :open 1 :close :close))))

(deftest odd-things-get-a-word-of-warning
  (check= '((:warn 0 2)) (check-spell '(:open :close)))
  (check= :note (first (first (check-spell '(:open :light :nearest-lantern :close :open :light :nearest-lantern :close)))))
  (check (check-spell '(:open :open :light :close :close))))

(deftest a-diagnosis-is-found-by-token
  (let ((diags (tk-call "ANALYZE-SPELL" '(:open :light :zork :close) (registry) (constantly t) '())))
    (check (tk-call "DIAG-AT" diags 2))
    (check (null (tk-call "DIAG-AT" diags 1)))
    (check= 1 (tk-call "DIAG-SUMMARY" diags))))

;;; --- The code pane's layout --------------------------------------------------------------------------------------------------------------

(defun pane-texts (lines) (mapcar (lambda (line) (mapcar #'first line)) lines))

(deftest a-short-spell-is-one-line
  (let ((lines (tk-call "PRETTY-LINES" '(:open :light :nearest-lantern :close))))
    (check= '(("(" "light" "nearest-lantern" ")")) (pane-texts lines))
    (check= '(0 1 7 22) (mapcar #'fifth (first lines)))
    (check= '(0 1 2 3) (mapcar #'second (first lines)))))

(deftest a-long-spell-is-laid-out-one-thing-to-a-line
  (let* ((tokens '(:open :seq :open :light :nearest-lantern :close :open :light :nearest-lantern :close :open :repeat 3 :open :strike :nearest-foe :close :close :close))
         (lines (tk-call "PRETTY-LINES" tokens 30)))
    (check (> (length lines) 2))
    ;; every token is on the page exactly once, in order
    (check= (loop for i below (length tokens) collect i) (mapcar #'second (apply #'append lines)))
    (check (every (lambda (line) (plusp (length line))) lines))
    ;; the deeper things are indented
    (check (> (fifth (first (second lines))) (fifth (first (first lines)))))
    ;; nothing runs past the width, besides a word that is longer than it
    (check (every (lambda (line) (let ((seg (car (last line)))) (<= (+ (fifth seg) (length (first seg))) 30))) lines))))

(deftest the-cursor-has-a-place-on-the-page
  (let ((lines (tk-call "PRETTY-LINES" '(:open :light :nearest-lantern :close))))
    (check= '(0 0) (multiple-value-list (tk-call "CURSOR-SPOT" lines 0)))
    (check= '(0 7) (multiple-value-list (tk-call "CURSOR-SPOT" lines 2)))
    (check= '(0 23) (multiple-value-list (tk-call "CURSOR-SPOT" lines 4)))
    (check= '(0 0) (multiple-value-list (tk-call "CURSOR-SPOT" '() 0)))))

;;; --- Trying a spell, and keeping words ------------------------------------------------------------------------------------------------

(defun page (g tokens) (tk-call "GAME-WITH" g :editor (tk-call "EDITOR-LOAD" (tk-call "GAME-EDITOR" g) tokens)))
(defun ghost (g tokens) (tk-call "GHOST-CAST" (page g tokens)))
(defun lantern-court () (tk-call "TELEPORT" (fresh-game) -30.0 18.0))

(deftest a-trial-cast-says-what-would-happen-and-changes-nothing
  (let* ((g (lantern-court)) (ghost (ghost g '(:open :light :nearest-lantern :close))))
    (check= :done (getf ghost :status))
    (check (plusp (getf ghost :effects)))
    (check (plusp (getf ghost :steps)))
    (check (<= (getf ghost :steps) (getf ghost :fuel)))
    (check (and (realp (getf ghost :ink)) (>= (getf ghost :ink) 0.0)))
    ;; the world is as it was
    (check (not (solved-p :lantern-court (world-of (page g '(:open :light :nearest-lantern :close))))))
    (check= (tk-call "HERO-INK" (hero-of g)) (tk-call "HERO-INK" (hero-of (page g '(:open :light :nearest-lantern :close)))))
    ;; and the same trial gives the same answer
    (check= ghost (ghost g '(:open :light :nearest-lantern :close)) :test #'equalp)))

(deftest a-trial-cast-reports-values-notes-and-blots
  (let ((g (lantern-court)))
    (check= 8 (getf (ghost g '(:open :* 2 4 :close)) :value))
    (check= '("5") (getf (ghost g '(:open :say 5 :close)) :notes))
    (check= :nothing (getf (ghost g '()) :status))
    (let ((ghost (ghost g '(:open :/ 1 0 :close))))
      (check= :blot (getf ghost :status))
      (check (plusp (length (getf ghost :message)))))
    (check= :exhausted (getf (ghost g '(:open :call :open :fn :forever :open :n :close :open :forever :open :+ :n 1 :close :close :close 0 :close)) :status))))

(deftest a-trial-is-forgotten-when-the-page-changes
  (let* ((g (lantern-court)) (g (page g '(:open :* 2 4 :close)))
         (g (tk-call "TRY-PAGE" g)))
    (check (tk-call "EDITOR-GHOST" (tk-call "GAME-EDITOR" g)))
    (check (null (tk-call "EDITOR-GHOST" (tk-call "EDITOR-INSERT-TOKEN" (tk-call "GAME-EDITOR" g) 7))))))

(defun library-game ()
  "A game whose library holds (defword twice (x) (* x 2))."
  (let ((g (lantern-court)))
    (with-world g (tk-call "LIBRARY-PUT" (world-of g) '(:open :defword :twice :open :x :close :open :* :x 2 :close :close)))))

(deftest a-defword-can-be-kept-in-the-library
  (let ((tokens '(:open :defword :twice :open :x :close :open :* :x 2 :close :close)))
    (check= :twice (tk-call "LIBRARY-WORD-NAME" tokens))
    (check (null (tk-call "LIBRARY-WORD-NAME" '(:open :light :self :close))))
    (check (null (tk-call "LIBRARY-WORD-NAME" '(:open :defword :twice :open :x :close :close))))          ; no body
    (check (null (tk-call "LIBRARY-WORD-NAME" '(:open :defword 3 :open :close :a :close))))              ; 3 is no name
    (check (null (tk-call "LIBRARY-WORD-NAME" '(:open :defword :f :open :close :a :close :open :light :close))))
    (let* ((world (world-of (fresh-game))) (w1 (tk-call "LIBRARY-PUT" world tokens)))
      (check= '() (tk-call "LIBRARY" world))
      (check= '(:twice) (mapcar #'first (tk-call "LIBRARY" w1)))
      (check= '((:twice . 1)) (tk-call "LIBRARY-ARITIES" (tk-call "LIBRARY" w1)))
      ;; the same name replaces the word
      (let ((w2 (tk-call "LIBRARY-PUT" w1 '(:open :defword :twice :open :x :y :close :open :+ :x :y :close :close))))
        (check= 1 (length (tk-call "LIBRARY" w2)))
        (check= '((:twice . 2)) (tk-call "LIBRARY-ARITIES" (tk-call "LIBRARY" w2))))
      (check= '() (tk-call "LIBRARY" (tk-call "LIBRARY-REMOVE" w1 :twice)))
      ;; what is not a word changes nothing
      (check (eq world (tk-call "LIBRARY-PUT" world '(:open :light :close)))))))

(deftest the-library-is-full-at-thirty-words
  (let ((world (world-of (fresh-game))))
    (dotimes (i 32)
      (setf world (tk-call "LIBRARY-PUT" world (list :open :defword (intern (format nil "W~D" i) :keyword) :open :close :a :close))))
    (check= 30 (length (tk-call "LIBRARY" world)))))

(deftest the-library-is-saved-with-the-game
  (let ((library (tk-call "LIBRARY" (world-of (library-game)))))
    (check= library (tk-call "DECODE-VALUE" (tk-call "READ-TEXT" (tk-call "WRITE-TEXT" (tk-call "ENCODE-VALUE" library)))))))

(deftest library-words-can-be-cast-without-defining-them
  (let* ((g (library-game)) (ghost (ghost g '(:open :say :open :twice 4 :close :close))))
    (check= :done (getf ghost :status))
    (check= 8 (getf ghost :value))
    (check= '("8") (getf ghost :notes))
    ;; and they call each other
    (let* ((world (tk-call "LIBRARY-PUT" (world-of g) '(:open :defword :quad :open :x :close :open :twice :open :twice :x :close :close :close)))
           (g (with-world g world)))
      (check= 12 (getf (ghost g '(:open :quad 3 :close)) :value)))
    ;; without the library the word is unknown
    (check= :blot (getf (ghost (lantern-court) '(:open :twice 4 :close)) :status))))

(deftest the-palette-offers-the-library-under-mine
  (let* ((g (library-game)) (entries (tk-call "GAME-PALETTE" g)))
    (check= :mine (second (find :twice entries :key #'first)))
    (check (search "twice" (third (find :twice entries :key #'first))))))

;;; --- The shrines teach the new words in turn -----------------------------------------------------------------------------------------

(deftest the-new-words-are-earned-at-the-shrines
  (let* ((registry (tk-call "MAKE-REGISTRY-WITH" '()))
         (none (tk-call "UNLOCKED-NAMES" registry '()))
         (pool (tk-call "UNLOCKED-NAMES" registry '(:lantern-court :stone-garden :moon-pool)))
         (heart (tk-call "UNLOCKED-NAMES" registry '(:lantern-court :stone-garden :moon-pool :blight-heart))))
    (flet ((has (names word) (funcall names word)))
      (check (not (has none :fn)))
      (check (has pool :fn))
      (check (has pool :cond))
      (check (has pool :range))
      (check (not (has pool :fold)))
      (check (has heart :fold))
      (check (has heart :sort-by))
      (check (has none :say))                                                  ; free to everyone
      (check (has none :true)))))

;;; --- A play-through with the keys a player presses --------------------------------------------------------------------------------

(defun workbench (&optional (solved '(:lantern-court :stone-garden :moon-pool)))
  "A game with the mandala open, the Moon Pool's words earned, and the tanuki at the Lantern Court."
  (press (tk-call "GAME-WITH" (lantern-court) :solved solved) #\e))

(defun editor-of (g) (tk-call "GAME-EDITOR" g))
(defun query-of (g) (tk-call "EDITOR-QUERY" (editor-of g)))
(defun page-of (g) (toks (editor-of g)))
(defun type-keys (g text) (tk-call "TYPE-TEXT" g (keymap) text))

(deftest the-keys-type-into-the-search-box
  (let ((g (workbench)))
    (check= "sort-by" (query-of (type-keys g "sort-by")))
    (check= "even?" (query-of (type-keys g "even?")))
    (check= "<=" (query-of (type-keys g "<=")))
    (check= "!=" (query-of (type-keys g "!=")))
    (check= "+*/-=" (query-of (type-keys g "+*/-=")))
    (check= "12.5" (query-of (type-keys g "12.5")))
    (check= "a_b%" (query-of (type-keys g "a_b%")))
    ;; digits are typed, not quick-casts of the spellbook
    (check= "5" (query-of (press g #\5)))
    (check= :draw (mode-of (press g #\5)))))

(deftest enter-writes-and-the-search-box-empties
  (let* ((g (type-keys (workbench) "light")) (g (press g 257)))
    (check= '(:open :light :close) (page-of g))
    (check= "" (query-of g))
    (check= 2 (tk-call "CURSOR-OF" (editor-of g)))))

(deftest numbers-of-any-size-are-typed-and-written
  (let* ((g (workbench)) (g (press g 91)) (g (type-keys g "say")) (g (press g 257))
         (g (type-keys g "-12.5")) (g (press g 257)))
    (check= '(:open :say -12.5 :close) (page-of g))
    (let* ((g (type-keys g "1234")) (g (press g 257)))
      (check= '(:open :say -12.5 1234 :close) (page-of g)))))

(deftest ctrl-enter-writes-what-was-typed-as-it-was-typed
  (let* ((g (workbench)) (g (type-keys g "li")) (g (press g 341 257)))
    (check= '(:li) (page-of g))))

(deftest shift-enter-writes-a-verb-without-a-ring
  (let* ((g (workbench)) (g (type-keys g "light")) (g (press g 340 257)))
    (check= '(:light) (page-of g))))

(deftest escape-first-clears-the-search-then-closes-the-mandala
  (let* ((g (type-keys (workbench) "li")) (g (press g 256)))
    (check= :draw (mode-of g))
    (check= "" (query-of g))
    (check= :explore (mode-of (press g 256)))))

(deftest the-arrows-walk-the-spell-and-the-palette
  (let* ((g (workbench)) (g (tk-call "TYPE-SPELL" g (keymap) '(:open :light :nearest-lantern :close)))
         (at (lambda (g) (tk-call "CURSOR-OF" (editor-of g)))))
    (check= 4 (funcall at g))
    (check= 3 (funcall at (press g 263)))                                                  ; left
    (check= 4 (funcall at (press (press g 263) 262)))                                      ; left, right
    (check= 0 (funcall at (press g 268)))                                                  ; home
    (check= 4 (funcall at (press (press g 268) 269)))                                      ; end
    (check= 0 (funcall at (press (press g 263) 341 265)))                                  ; ctrl+up from inside: in front of the ring
    (check= 1 (funcall at (press (press (press g 263) 341 265) 341 264)))                  ; ctrl+down: back in
    ;; up and down choose in the palette
    (check= 1 (tk-call "EDITOR-SELECTED" (editor-of (press g 264))))
    ;; tab opens the next tab
    (check= :form (tk-call "EDITOR-CATEGORY" (editor-of (press g 258))))
    (check= :all (tk-call "EDITOR-CATEGORY" (editor-of (press (press g 258) 340 258))))))

(deftest ctrl-chords-edit-the-page
  (let* ((g (workbench)) (g (tk-call "TYPE-SPELL" g (keymap) '(:open :light :nearest-lantern :close))) (whole (page-of g)))
    (check= '() (page-of (press g 340 261)))                                                ; shift+delete clears
    (check= '(:open :light :close) (page-of (press g 341 #\z)))                              ; undo
    (check= whole (page-of (press (press g 341 #\z) 341 #\y)))                               ; redo
    (let* ((g (press g 268)) (g (press g 341 #\c)) (g (press g 269)) (g (press g 341 #\v)))  ; copy the ring, paste it after
      (check= (append whole whole) (page-of g)))
    (let ((g (press (press g 268) 341 #\d)))                                                 ; duplicate
      (check= (append whole whole) (page-of g)))
    (let ((g (press (press g 268) 341 #\u)))                                                 ; unwrap
      (check= '(:light :nearest-lantern) (page-of g)))
    (let ((g (press (press g 268) 341 #\w)))                                                 ; wrap
      (check= (append '(:open) whole '(:close)) (page-of g)))
    (let ((g (press (press g 268) 341 #\x)))                                                 ; cut
      (check= '() (page-of g)))))

(deftest backspace-and-delete-work-on-the-page-through-the-keys
  (let* ((g (workbench)) (g (tk-call "TYPE-SPELL" g (keymap) '(:open :light :nearest-lantern :close))))
    (check= '() (page-of (press g 259)))                                                    ; after the ring: all of it
    (check= '(:open :light :close) (page-of (press (press g 263) 259)))                     ; inside: the last word
    (check= '() (page-of (press (press g 268) 261)))))                                      ; delete in front of it

(deftest a-ring-is-opened-with-the-bracket-keys-and-the-words-keep-to-it
  (let* ((g (workbench)) (g (press g 91)) (g (press g 91)) (g (press g 91)))
    (check= '(:open :open :open :close :close :close) (page-of g))
    (check= 3 (tk-call "CURSOR-OF" (editor-of g)))
    (check= 4 (tk-call "CURSOR-OF" (editor-of (press g 93))))))

(deftest a-trial-cast-through-the-keys-and-then-the-real-one
  (let* ((g (workbench)) (g (tk-call "TYPE-SPELL" g (keymap) '(:open :light :nearest-lantern :close)))
         (tried (press g 341 #\t)))
    (check= :done (getf (tk-call "EDITOR-GHOST" (editor-of tried)) :status))
    (check (not (solved-p :lantern-court (world-of tried))))
    (check= :draw (mode-of tried))
    (check= :cast (mode-of (press tried 32)))))

(deftest the-spellbook-takes-and-gives-whole-pages-with-the-editor
  (let* ((g (workbench)) (g (tk-call "TYPE-SPELL" g (keymap) '(:open :light :nearest-lantern :close)))
         (written (press g 340 291))                                                         ; shift+F2
         (cleared (press written 340 261)))
    (check= '() (page-of cleared))
    (check= '(:open :light :nearest-lantern :close) (page-of (press cleared 291)))           ; F2 calls it back
    (check= 4 (tk-call "CURSOR-OF" (editor-of (press cleared 291))))
    ;; and calling it back can be undone
    (check= '() (page-of (press (press cleared 291) 341 #\z)))))

(deftest a-word-of-your-own-is-written-kept-and-used
  (let* ((word '(:open :defword :double :open :n :close :open :* :n 2 :close :close))
         (g (tk-call "TYPE-SPELL" (workbench) (keymap) word)))
    ;; free names, written through the keys: the page is the word exactly
    (check= word (page-of g))
    (check (null (tk-call "GAME-DIAGNOSTICS" g)))
    ;; CTRL+S keeps it
    (let ((kept (press g 341 #\s)))
      (check= '(:double) (mapcar #'first (tk-call "LIBRARY" (world-of kept))))
      ;; a fresh page that uses it
      (let* ((g (press kept 340 261))
             (g (tk-call "TYPE-SPELL" g (keymap) '(:open :say :open :double 4 :close :close))))
        (check= '(:open :say :open :double 4 :close :close) (page-of g))
        (check (null (tk-call "GAME-DIAGNOSTICS" g)))
        (let ((tried (press g 341 #\t)))
          (check= 8 (getf (tk-call "EDITOR-GHOST" (editor-of tried)) :value)))
        ;; cast for real: SAY writes the answer on the screen
        (let ((cast (settle (press g 32))))
          (check (member "8" (tk-call "WORLD-NOTES" (world-of cast)) :test #'equal))))
      ;; CTRL+DELETE on the word in the palette removes it
      (let* ((g (press kept 340 261)) (g (type-keys g "double")) (g (press g 341 261)))
        (check= '() (tk-call "LIBRARY" (world-of g)))))))

(deftest a-page-can-be-kept-as-a-word-by-naming-it
  (let* ((g (tk-call "TYPE-SPELL" (workbench) (keymap) '(:open :light :nearest-lantern :close)))
         (g (type-keys g "glow")) (kept (press g 341 #\s)))
    (check= '(:glow) (mapcar #'first (tk-call "LIBRARY" (world-of kept))))
    (check= '((:glow . 0)) (tk-call "LIBRARY-ARITIES" (tk-call "LIBRARY" (world-of kept))))
    ;; calling it casts the page it holds
    (check= :done (getf (ghost (with-world g (world-of kept)) '(:open :glow :close)) :status))
    ;; with nothing to keep, nothing is kept
    (check= '() (tk-call "LIBRARY" (world-of (press (workbench) 341 #\s))))))

(deftest locked-words-cannot-be-typed-into-a-page
  (let ((g (workbench '())))
    (check-error (tk-call "TYPE-SPELL" g (keymap) '(:open :fold)))
    ;; but names of your own always can
    (check= '(:open :zork :close) (page-of (tk-call "TYPE-SPELL" g (keymap) '(:open :zork))))))

(deftest the-training-grove-offers-every-word
  (let ((g (tk-call "GAME-WITH" (fresh-game) :coach (tk-call "MAKE-COACH"))))
    (check (member :fold (mapcar #'first (tk-call "GAME-PALETTE" g))))
    (check (member :fn (mapcar #'first (tk-call "GAME-PALETTE" g))))))

;;; --- The tutorial's sixth lesson, and its coach reading the page ---------------------------------------------------------------

(deftest the-coach-reads-a-page-whose-rings-are-already-closed
  (let* ((recipe '(:open :light :nearest-lantern :close)) (g (workbench))
         (progress (lambda (g) (multiple-value-list (tk-call "PAGE-PROGRESS" recipe (editor-of g))))))
    (check= '(0 :open nil) (funcall progress g))
    ;; [ and light: the ring stands closed, and that is not a mistake
    (let ((g (tk-call "TYPE-SPELL" g (keymap) '(:open :light))))
      (check= '(:open :light :close) (page-of g))
      (check= '(2 :nearest-lantern nil) (funcall progress g)))
    (let ((g (tk-call "TYPE-SPELL" g (keymap) '(:open :light :nearest-lantern))))
      (check= '(4 nil nil) (funcall progress g))                                         ; the page already is the recipe
      (check= '(4 nil nil) (funcall progress (press g 93))))                                  ; ] steps out: whole
    ;; a wrong word is an extra
    (check (third (funcall progress (tk-call "TYPE-SPELL" g (keymap) '(:open :light :self)))))
    ;; and a page that is the recipe is whole wherever the cursor is
    (check= '(4 nil nil) (funcall progress (press (tk-call "TYPE-SPELL" g (keymap) recipe) 268)))))

(deftest lesson-six-teaches-the-workbench
  (let ((g (grove :lesson 5 :all t :seen nil)))
    (setf g (expect g :stand))
    (setf g (settle (tk-call "TELEPORT" g 0.0 3.0)))
    (check= :stand (step-id g))
    (setf g (expect (settle (press g #\e)) :search))
    (setf g (expect (settle (tk-call "TYPE-SPELL" g (keymap) (tk-call "LESSON-STEP-RECIPE" (tk-call "COACH-STEP-OF" g)))) :cursor))
    (setf g (expect (settle (press g 268)) :undo))                                          ; HOME
    (setf g (expect (settle (press g 341 #\z)) :redo))
    (setf g (expect (settle (press g 341 #\y)) :trial))
    (setf g (expect (settle (press g 341 #\t)) :word))
    ;; the word is drawn on a fresh page, with names made up on the way
    (check= '() (page-of g))
    (setf g (expect (settle (tk-call "TYPE-SPELL" g (keymap) (tk-call "LESSON-STEP-RECIPE" (tk-call "COACH-STEP-OF" g)))) :keep))
    (setf g (expect (settle (press g 341 #\s)) :use))
    (check= '() (page-of g))
    (setf g (settle (tk-call "TYPE-SPELL" g (keymap) (tk-call "LESSON-STEP-RECIPE" (tk-call "COACH-STEP-OF" g)))))
    (setf g (settle (idle (press g 32) 3.0 0.016)))
    (check (assoc :double (tk-call "LIBRARY" (world-of g))))
    ;; this was the last core lesson: it is remembered, and the way on is the adventure (or the primer)
    (check= :lesson-done (screen-of g))
    (check (tk-call "SETTINGS-TUTORIAL" (tk-call "GAME-SETTINGS" g)))
    (check (member '(:settings) (outbox-of g) :test #'equal))
    (check= '("On to the Primer" "Repeat This Lesson" "Choose a Lesson" "Begin the Adventure") (menu-labels g))
    (check= :new (screen-of (choose g "Begin the Adventure")))))

;;; --- Mods and the workbench ------------------------------------------------------------------------------------------------------------

(deftest a-mod-lesson-may-look-at-the-players-library
  (check= :external (nth-value 1 (find-symbol "LIBRARY" :tanuki-api)))
  (check (tk-call "API-SYMBOL-P" (tk "LIBRARY"))))
