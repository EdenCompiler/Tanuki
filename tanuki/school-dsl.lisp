;;;; The two public spell languages. Covenant is a small clause Lisp.
;;;; Margin is a flat, typed loom program; its compiler never evaluates host Lisp.
(in-package :tanuki)

(defparameter +scribe-heads+
  '(:inspect :read :rewrite :seq :if :when :let :each :+ :- :* :/ := :< :> :and :or :not :say))
(defparameter +scribe-subjects+
  '(:self :nearest-lantern :nearest-sprout :nearest-foe :nearest-object :nearest-wisp
    :all-foes :all-objects :all-lanterns :all-sprouts :air))
(defparameter +loom-dsl-ops+
  '((:warp 3 "Anchor a volume: distance, radius, height.")
    (:thread 1 "Energy source: wind or ink.")
    (:form 1 "Choose disc, ring or beam.")
    (:flow 2 "Force direction and power: attract, repel, orbit, jet or updraft.")
    (:hold 1 "Lifetime in seconds.")
    (:slide 1 "Moving field speed, zero holds it in place.")
    (:bind 0 "Commit your woven volume to the world.")
    (:dye 2 "Add material to nearest field: wind or ink, then element.")
    (:shift 2 "Move nearest field: distance and angle.")
    (:turn 1 "Turn nearest field by angle.")
    (:cast-off 2 "Launch nearest field: speed and angle.")
    (:cut 0 "Release nearest field.")
    (:seal 3 "Cross-mastery: after binding a field, edit a typed subject, field and value.")))
(defparameter +loom-dsl-values+
  '(:wind :ink :disc :ring :beam :attract :repel :orbit :jet :updraft :fire :water :cold :charge))

(defun loom-source-p (tokens)
  (and tokens (assoc (first tokens) +loom-dsl-ops+)
       (not (member :open tokens)) (not (member :close tokens))))

(defun loom-surface-error (message)
  (values nil (make-blot :kind :syntax :message message :restarts nil)))

(defun compile-loom-source (tokens &key partial)
  "Track a declarative thread volume. BIND commits one volume; follow it with
other operations on the nearest field. PARTIAL returns a preview specification
even while the draft is incomplete. The VM enforces all costs and ranks."
  (let ((stream tokens) (remaining (length tokens)) (form nil) (spec nil) (last-spec nil))
    (labels ((fail (message) (return-from compile-loom-source (if partial (values nil nil (or spec last-spec)) (loom-surface-error message))))
             (enum (value choices)
               (unless (member value choices) (fail (message-format "Choose ~{~(~A~)~^, ~}." choices))) value)
             (integer-in (value lo hi)
               (unless (and (integerp value) (<= lo value hi))
                 (fail (message-format "Expected a whole number from ~D to ~D." lo hi))) value)
             (need-warp () (unless spec (fail "Begin a volume with WARP.")))
             (emit (f) (push f form)))
      (when (> remaining 128) (fail "A loom page admits at most 128 words."))
      (loop while stream
            for op = (pop stream) for entry = (assoc op +loom-dsl-ops+)
            do (decf remaining)
               (unless entry (fail "Unknown loom instruction. Use the loom palette."))
               (let ((arity (second entry)))
                 (when (< remaining arity) (fail (message-format "~(~A~) needs ~D operand~:P." op arity)))
                 (let ((args (subseq stream 0 arity)))
                   (setf stream (nthcdr arity stream)) (decf remaining arity)
                   (case op
                     (:warp (when spec (fail "Bind the current warp before opening another."))
                      (destructuring-bind (distance radius height) args
                        (setf spec (list :distance (integer-in distance 0 8) :size (integer-in radius 1 6)
                                         :height (integer-in height 1 6) :source :natural :shape :disc
                                         :mode :repel :power 1 :seconds 1 :speed 0))))
                     (:thread (need-warp) (setf (getf spec :source) (if (eq (enum (first args) '(:wind :ink)) :ink) :pure-ink :natural)))
                     (:form (need-warp) (setf (getf spec :shape) (enum (first args) '(:disc :ring :beam))))
                     (:flow (need-warp) (setf (getf spec :mode) (enum (first args) '(:attract :repel :orbit :jet :updraft))
                                             (getf spec :power) (integer-in (second args) 1 8)))
                     (:hold (need-warp) (setf (getf spec :seconds) (integer-in (first args) 1 5)))
                     (:slide (need-warp) (setf (getf spec :speed) (integer-in (first args) 0 16)))
                     (:bind (need-warp)
                      (emit (list :weave-grid (getf spec :source) (getf spec :mode) (getf spec :shape)
                                  (getf spec :distance) (getf spec :size) (getf spec :height)
                                  (getf spec :power) (getf spec :seconds) (getf spec :speed)))
                      (setf last-spec spec spec nil))
                     (:dye (when spec (fail "Bind the warp before dyeing it."))
                      (emit (list (if (eq (enum (first args) '(:wind :ink)) :ink) :ink-field :feed-field)
                                  :nearest-field (enum (second args) '(:fire :water :cold :charge)))))
                     (:shift (when spec (fail "Bind before moving."))
                      (emit (list :move-field :nearest-field (integer-in (first args) 0 8) (integer-in (second args) -180 180))))
                     (:turn (when spec (fail "Bind before turning."))
                      (emit (list :turn-field :nearest-field (integer-in (first args) -180 180))))
                     (:cast-off (when spec (fail "Bind before launching."))
                      (emit (list :launch-field :nearest-field (integer-in (first args) 0 16) (integer-in (second args) -180 180))))
                     (:cut (when spec (fail "Bind before cutting.")) (emit '(:release-field :nearest-field)))
                     (:seal (when (or spec (not last-spec)) (fail "Bind a warp before sealing a clause."))
                      (emit (list :seal-clause (enum (first args) +scribe-subjects+)
                                  (enum (second args) (mapcar #'first +world-fields+))
                                  (integer-in (third args) -180 180))))))))
      (when (and spec (not partial)) (fail "Finish the warp with BIND."))
      (when (and (null form) (not partial)) (fail "Write a loom instruction first."))
      (values (if (cdr form) (cons :seq (nreverse form)) (first form)) nil (or spec last-spec)))))

(defun compile-spell-source (tokens)
  (if (loom-source-p tokens) (compile-loom-source tokens) (parse-tokens tokens)))

(defun scribe-surface-error (form)
  "The old effect library remains internal; the Scribe only edits existing
clauses. Binding declarations are not spell calls."
  (labels ((walk (node)
             (when (consp node)
               (let ((head (first node)))
                 (cond ((not (member head +scribe-heads+))
                        (message-format "~(~A~) is not a Scribe instruction. Use the clause language." head))
                       ((member head '(:let :each)) (some #'walk (cddr node)))
                       (t (some #'walk (rest node))))))))
    (walk form)))

(defun loom-program-tokens (source mode shape distance size height power seconds speed)
  (append (list :warp distance size height :thread (if (eq source :pure-ink) :ink :wind)
                :form shape :flow mode power :hold seconds)
          (when (plusp speed) (list :slide speed))
          (list :bind)))

(defun legacy-loom-tokens (tokens)
  "Canonicalize simple existing forms into the flat surface dialect."
  (when (not (loom-source-p tokens))
    (let ((f (nth-value 0 (parse-tokens tokens))))
      (when (consp f)
        (case (first f)
          ((:borrow-field :manifest-field)
           (when (= (length f) 7)
             (destructuring-bind (verb mode shape distance size power seconds) f
               (when (every #'integerp (list distance size power seconds))
                 (loom-program-tokens (if (eq verb :manifest-field) :pure-ink :natural)
                                      mode shape distance size 2 power seconds 0)))))
          (:send-field
           (when (= (length f) 8)
             (destructuring-bind (verb source mode shape size power seconds speed) f
               (declare (ignore verb))
               (when (every #'integerp (list size power seconds speed))
                 (loom-program-tokens source mode shape (min 2 size) size 2 power seconds speed))))))))))

(defun canonical-player-tokens (tokens)
  (if *chapter-release* (or (legacy-loom-tokens tokens) tokens) tokens))

(defun loom-operand-palette (tokens cursor)
  (let ((op nil) (remaining 0) (given 0))
    (loop for tok in tokens for i below cursor
          do (cond ((plusp remaining) (decf remaining) (incf given))
                   (t (let ((entry (assoc tok +loom-dsl-ops+)))
                        (setf op tok remaining (if entry (second entry) 0) given 0)))))
    (if (plusp remaining)
        (let ((values (case op (:thread '(:wind :ink)) (:form '(:disc :ring :beam))
                       (:flow (if (zerop given) '(:attract :repel :orbit :jet :updraft) '(1 2 3 4)))
                       (:dye (if (zerop given) '(:wind :ink) '(:fire :water :cold :charge)))
                       (:seal (case given (0 +scribe-subjects+) (1 (mapcar #'first +world-fields+)) (otherwise '(0 1 2 3 4 6 8 100))))
                       (otherwise '(0 1 2 3 4 6 8)))))
          (loop for v in values collect (list v (if (numberp v) :number :noun) "Typed operand.")))
        (loop for (op arity description) in +loom-dsl-ops+ collect (list op :verb description)))))
(defun school-editor-palette (g entries)
  (let* ((editor (game-editor g)) (ctx (cursor-context (editor-tokens editor) (cursor-of editor)))
         (head (cursor-context-head ctx)) (index (cursor-context-index ctx))
         (typing (plusp (length (editor-query editor)))))
    (if (margin-apparatus-p g)
        (if typing
            (append (loop for (op arity description) in +loom-dsl-ops+ collect (list op :verb description))
                    (loop for v in (if (progression-cross-master-p (game-world g))
                                        (remove-duplicates (append +loom-dsl-values+ +scribe-subjects+ (mapcar #'first +world-fields+)))
                                        +loom-dsl-values+) collect (list v :noun "Typed operand.")))
            (loom-operand-palette (editor-tokens editor) (cursor-of editor)))
        (remove-if-not (lambda (e)
                         (let ((name (first e)))
                           (or (member name +scribe-heads+)
                               (and (or typing (and (member head '(:inspect :read :rewrite :each)) (= index 1)))
                                    (member name +scribe-subjects+))
                               (and (or typing (and (member head '(:read :rewrite)) (= index 2)))
                                    (assoc name +world-fields+))))) entries))))
(defun school-dsl-active-p (g)
  (and *chapter-release* (not (coaching-p g))))

(defun school-source-legacy-slot-p (g tokens)
  ;; Historical arena loadouts remain playable; new authored pages must
  ;; use the constrained public language. Existing saved slots aren't deleted.
  (member tokens (spellbook (game-world g)) :test #'equal))

(defun loom-rank-problem (g tokens)
  (let* ((w (game-world g)) (rank (if (magic-balanced-p w) (progression-school-rank w :margin) 5))
         (spec (nth-value 2 (compile-loom-source tokens :partial t))))
    (when spec
      (let ((arcane (eq (getf spec :source) :pure-ink)))
        (cond ((and arcane (< rank 3)) "Pure ink thread unlocks at rank 3.")
              ((and (< rank 3) (member (getf spec :shape) '(:ring :beam))) "Ring and beam unlock at rank 3.")
              ((> (getf spec :distance) (if arcane (min 8 (+ rank 3)) (min 6 (+ rank 1))))
               "Warp distance exceeds current rank.")
              ((> (getf spec :size) (if arcane (min 6 (+ rank 1)) (min 5 (+ rank 1))))
               "Warp radius exceeds current rank.")
              ((> (getf spec :height) (min 6 (+ rank 1))) "Warp height exceeds current rank.")
              ((> (getf spec :power) (if arcane (case rank (3 3) (4 5) (otherwise 8)) (min 4 rank))) "Force exceeds current rank.")
              ((> (getf spec :seconds) (if arcane (min 5 rank) (min 4 rank))) "Lifetime exceeds current rank.")
              ((> (getf spec :speed) (if arcane 16 (min 12 (+ 7 rank)))) "Speed exceeds current rank.")
              ((> (+ (getf spec :distance) (getf spec :size)) (if (magic-balanced-p w) (magic-reach w) 14)) "The complete warp is beyond brush reach."))))))
(defun school-source-problem (g tokens form)
  (when (school-dsl-active-p g)
    (cond ((loom-source-p tokens) (or (when (and (member :seal tokens) (not (progression-cross-master-p (game-world g)))) "SEAL requires rank 3 in both schools and lost geometry from a reliquary.") (loom-rank-problem g tokens)))
          ;; The three authored traversal shortcuts are public SELF-only
          ;; forms, not permission to use arbitrary legacy spell instructions.
          ;; The VM still checks target, rank, sealed arenas and ink cost.
          ((member form '((:seekpath :self) (:tidewalk :self) (:windstep :self)) :test #'equal) nil)
          ((not (school-source-legacy-slot-p g tokens))
           (if (margin-spell-p tokens (game-world g))
               "Field spells use the flat loom language; switch to Margin and begin with WARP."
               (scribe-surface-error form))))))

(defun compiled-source-tokens (tokens)
  (if (loom-source-p tokens)
      (multiple-value-bind (form blot) (compile-loom-source tokens)
        (if blot tokens (form-tokens form)))
      tokens))

(defun pattern-page-tokens (form)
  (if (loom-source-p form) form (form-tokens form)))


(defun loom-pretty-lines (tokens)
  "Source lines preserve token indices for editor selection, undo and cursor.
Each instruction and its operands share a line, not one word per line."
  (let ((out nil) (i 0) (n (length tokens)))
    (loop while (< i n)
          do (let* ((op (nth i tokens)) (entry (assoc op +loom-dsl-ops+))
                    (end (min n (+ i 1 (if entry (second entry) 0))))
                    (column 0) (line nil))
               (loop for k from i below end for token = (nth k tokens)
                     for text = (string-downcase (token-text token))
                     do (push (list text k token 0 column) line) (incf column (1+ (length text))))
               (push (nreverse line) out) (setf i end)))
    (nreverse out)))

(defun loom-focus-spec (g)
  (let ((tokens (case (game-mode g) (:draw (editor-tokens (game-editor g)))
                       (:cast (and (main-cast g) (cast-tokens (main-cast g)))))))
    (and (loom-source-p tokens) (nth-value 2 (compile-loom-source tokens :partial t)))))
