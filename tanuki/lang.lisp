;;;; lang.lisp — the rest of the language: numbers, lists, questions about things, and a few nouns.
;;;;
;;;; The forms that need the VM's own help (FN, CALL, COND, AND, OR, WHILE, EACH, FILTER, FIND, ANY, ALL, FOLD, SORT-BY,
;;;; IS, HAS, a multi-name LET) are in glyph.lisp. What is here are ordinary words, the way core.lisp's are: a word gets its
;;;; arguments already evaluated and returns (values result effects). Nothing here changes the world; the one word with an
;;;; effect, SAY, only asks for a note on the screen.
;;;;
;;;; Truth is 1 and 0 (and NOTHING counts as false), as it always was. Numbers may be whole or have a point; none may grow past a
;;;; billion, so that a spell cannot make the moon count forever.

(in-package :tanuki)

(defparameter +biggest-number+ 1000000000)

(defun check-numbers (name args)
  (dolist (a args)
    (unless (realp a) (glyph-fail :type "~A does arithmetic on numbers, not ~A." name (value-text a)))))

(defun tidy-number (name r)
  "R as the moon keeps numbers: whole when it can be, a short float otherwise, and never enormous."
  (when (> (abs r) +biggest-number+) (glyph-fail :too-big "~A made a number too big for the moon to hold." name))
  (if (integerp r) r (float r 1.0)))

(defun truth (x) (if x 1 0))

(defun ref-entity (ctx value what)
  "The entity VALUE refers to, or a blot saying WHAT wanted one."
  (let ((e (and (ref-p value) (world-entity (spell-ctx-world ctx) (ref-id value)))))
    (or e (glyph-fail :type "~A needs a thing from the world, not ~A." what (value-text value)))))

(defun ref-place (ctx value what)
  "Where VALUE (a thing from the world, or yourself) stands."
  (if (and (ref-p value) (zerop (ref-id value)))
      (spell-ctx-caster-pos ctx)
      (entity-pos (ref-entity ctx value what))))

(defun thing-health (ctx value what)
  (if (and (ref-p value) (zerop (ref-id value)))
      (hero-hp (world-hero (spell-ctx-world ctx)))
      (entity-prop (ref-entity ctx value what) :hp 0)))

(defun same-value-p (a b)
  (cond ((and (realp a) (realp b)) (= a b))
        ((and (ref-p a) (ref-p b)) (= (ref-id a) (ref-id b)))
        ((and (world-field-p a) (world-field-p b)) (eq (world-field-name a) (world-field-name b)))
        (t (equal a b))))

(defun math-word (name arity doc fn)
  "A word on numbers. FN takes the numbers and gives a number; a result that is true or false becomes 1 or 0."
  (add-word name arity doc
            (lambda (ctx args)
              (declare (ignore ctx))
              (check-numbers (symbol-name name) args)
              (let ((r (handler-case (apply fn args) (error () (glyph-fail :arity "~A is missing something to work on." name)))))
                (values (case r ((t) 1) ((nil) 0) (t (tidy-number (symbol-name name) r))) '())))))

(defun compare-word (name test doc)
  (add-word name 2 doc (word-lambda (ctx a b) (reply (truth (funcall test a b))))))

(defun list-arg (name x)
  (cond ((null x) '())
        ((ref-p x) (list x))
        ((listp x) x)
        (t (glyph-fail :type "~A wants a list of things, not ~A." name (value-text x)))))

(defun by-health (ctx name things pick)
  (let ((things (list-arg name things)))
    (when (null things) (glyph-fail :nothing "~A was given nothing to choose from." name))
    (let ((best (first things)))
      (dolist (x (rest things)) (when (funcall pick (thing-health ctx x name) (thing-health ctx best name)) (setf best x)))
      best)))

(defparameter +lang-mod+
  (define-mod lang (:author "Dev" :version "1.0" :requires (core combat arsenal shrines)
                    :doc "Numbers, lists and questions about things: the words that make Glyphcraft a language you can program in.")
    ;; arithmetic
    (math-word :+ :any "(+ a b ...) adds." #'+)
    (math-word :* :any "(* a b ...) multiplies." #'*)
    (math-word :- 2 "(- a b) subtracts." #'-)
    (add-word :/ 2 "(/ a b) divides. Dividing by zero is an ink blot."
              (word-lambda (ctx a b)
                (check-numbers "/" (list a b))
                (when (zerop b) (glyph-fail :divide "The moon cannot divide ~A by nothing." (value-text a)))
                (reply (tidy-number "/" (/ a b)))))
    (add-word :mod 2 "(MOD a b) the remainder of a divided by b."
              (word-lambda (ctx a b)
                (check-numbers "MOD" (list a b))
                (when (zerop b) (glyph-fail :divide "The moon cannot divide ~A by nothing." (value-text a)))
                (reply (tidy-number "MOD" (mod a b)))))
    (math-word :min :any "(MIN a b ...) the smallest." (lambda (a &rest more) (reduce #'min more :initial-value a)))
    (math-word :max :any "(MAX a b ...) the largest." (lambda (a &rest more) (reduce #'max more :initial-value a)))
    (math-word :abs 1 "(ABS a) a without its sign." #'abs)
    (math-word :floor 1 "(FLOOR a) a rounded down." #'floor)
    (math-word :round 1 "(ROUND a) a rounded to the nearest whole number." #'round)
    (add-word :sqrt 1 "(SQRT a) the square root of a."
              (word-lambda (ctx a)
                (check-numbers "SQRT" (list a))
                (when (minusp a) (glyph-fail :type "The moon cannot take the root of ~A." a))
                (reply (tidy-number "SQRT" (sqrt (float a 1.0))))))
    (math-word :even? 1 "(EVEN? n) is 1 if n is even." (lambda (n) (and (integerp n) (evenp n))))
    (math-word :odd? 1 "(ODD? n) is 1 if n is odd." (lambda (n) (and (integerp n) (oddp n))))
    (math-word :zero? 1 "(ZERO? n) is 1 if n is zero." #'zerop)
    ;; comparing
    (compare-word :> (lambda (a b) (check-numbers ">" (list a b)) (> a b)) "(> a b) is 1 if a is greater.")
    (compare-word :< (lambda (a b) (check-numbers "<" (list a b)) (< a b)) "(< a b) is 1 if a is smaller.")
    (compare-word :>= (lambda (a b) (check-numbers ">=" (list a b)) (>= a b)) "(>= a b) is 1 if a is greater or equal.")
    (compare-word :<= (lambda (a b) (check-numbers "<=" (list a b)) (<= a b)) "(<= a b) is 1 if a is smaller or equal.")
    (compare-word := #'same-value-p "(= a b) is 1 if they are the same number, or the same thing.")
    (compare-word :!= (lambda (a b) (not (same-value-p a b))) "(!= a b) is 1 if they are not the same.")
    ;; lists
    (add-word :list :any "(LIST a b ...) makes a list of the things."
              (lambda (ctx args) (declare (ignore ctx)) (reply args)))
    (add-word :cons 2 "(CONS x things) the things with x in front."
              (word-lambda (ctx x things) (reply (cons x (list-arg "CONS" things)))))
    (add-word :append 2 "(APPEND things more) the two lists, one after the other."
              (word-lambda (ctx a b)
                (let ((all (append (list-arg "APPEND" a) (list-arg "APPEND" b))))
                  (when (> (length all) *max-list*) (glyph-fail :too-many "That is too many things for one spell (~D)." (length all)))
                  (reply all))))
    (add-word :reverse 1 "(REVERSE things) the things the other way round."
              (word-lambda (ctx x) (reply (reverse (list-arg "REVERSE" x)))))
    (add-word :range :any "(RANGE n) the numbers 0 up to n-1; (RANGE a b) the numbers from a up to b-1."
              (word-lambda (ctx a &optional b)
                (check-numbers "RANGE" (if b (list a b) (list a)))
                (unless (and (integerp a) (or (null b) (integerp b))) (glyph-fail :type "RANGE counts in whole numbers."))
                (let ((from (if b a 0)) (to (or b a)))
                  (when (> (- to from) *max-list*) (glyph-fail :too-many "RANGE ~D is too many things for one spell (the moon allows ~D)." (- to from) *max-list*))
                  (reply (loop for i from from below to collect i)))))
    (add-word :length 1 "(LENGTH things) how many." (word-lambda (ctx x) (reply (length (list-arg "LENGTH" x)))))
    (add-word :last 1 "(LAST things) the last thing." (word-lambda (ctx x) (reply (car (last (list-arg "LAST" x))))))
    (add-word :take 2 "(TAKE n things) the first n things."
              (word-lambda (ctx n x)
                (unless (and (integerp n) (>= n 0)) (glyph-fail :type "TAKE wants a whole number of things to take."))
                (let ((x (list-arg "TAKE" x))) (reply (subseq x 0 (min n (length x)))))))
    (add-word :drop 2 "(DROP n things) all but the first n things."
              (word-lambda (ctx n x)
                (unless (and (integerp n) (>= n 0)) (glyph-fail :type "DROP wants a whole number of things to drop."))
                (reply (nthcdr n (list-arg "DROP" x)))))
    (add-word :empty? 1 "(EMPTY? things) is 1 if there are none." (word-lambda (ctx x) (reply (truth (null (list-arg "EMPTY?" x))))))
    (add-word :member? 2 "(MEMBER? x things) is 1 if x is one of the things."
              (word-lambda (ctx x things) (reply (truth (member x (list-arg "MEMBER?" things) :test #'same-value-p)))))
    (add-word :sum 1 "(SUM numbers) adds them up."
              (word-lambda (ctx x)
                (let ((x (list-arg "SUM" x))) (check-numbers "SUM" x) (reply (tidy-number "SUM" (reduce #'+ x))))))
    ;; questions about things
    (add-word :health 1 "(HEALTH thing) a thing's hit points, or yours for SELF."
              (word-lambda (ctx x) (reply (thing-health ctx x "HEALTH"))))
    (add-word :distance 2 "(DISTANCE a b) how many paces apart two things are."
              (word-lambda (ctx a b)
                (reply (tidy-number "DISTANCE" (/ (round (* 10.0 (xz-distance (ref-place ctx a "DISTANCE") (ref-place ctx b "DISTANCE")))) 10.0)))))
    (add-word :stunned? 1 "(STUNNED? foe) is 1 if the foe cannot move."
              (word-lambda (ctx x) (reply (truth (brittle-p (ref-entity ctx x "STUNNED?"))))))
    (add-word :burning? 1 "(BURNING? foe) is 1 if the foe is on fire."
              (word-lambda (ctx x) (reply (truth (burning-p (ref-entity ctx x "BURNING?") (world-clock (spell-ctx-world ctx)))))))
    (add-word :marked? 1 "(MARKED? foe) is 1 if the foe carries a glyph."
              (word-lambda (ctx x) (reply (truth (marked-p (ref-entity ctx x "MARKED?") (world-clock (spell-ctx-world ctx)))))))
    (add-word :nearest 1 "(NEAREST things) the thing closest to you."
              (word-lambda (ctx x)
                (let ((x (list-arg "NEAREST" x)))
                  (when (null x) (glyph-fail :nothing "NEAREST was given nothing to choose from."))
                  (reply (first (stable-sort (copy-list x) #'< :key (lambda (r) (xz-distance (ref-place ctx r "NEAREST") (spell-ctx-caster-pos ctx)))))))))
    (add-word :weakest 1 "(WEAKEST things) the thing with the fewest hit points."
              (word-lambda (ctx x) (reply (by-health ctx "WEAKEST" x #'<))))
    (add-word :strongest 1 "(STRONGEST things) the thing with the most hit points."
              (word-lambda (ctx x) (reply (by-health ctx "STRONGEST" x #'>))))
    ;; saying
    (add-word :say 1 "(SAY x) writes x on the screen, and gives it back. Free: use it to see what a spell is thinking."
              (word-lambda (ctx x) (reply x (list :note (format nil "~A" (value-text x))))))
    ;; nouns
    (add-noun :true "Truth: 1." (lambda (ctx) (declare (ignore ctx)) 1))
    (add-noun :false "Falsehood: 0." (lambda (ctx) (declare (ignore ctx)) 0))
    (add-noun :nothing "Nothing at all: false, and an empty list." (lambda (ctx) (declare (ignore ctx)) nil))
    (add-noun :my-ink "How much ink is in your brush." (lambda (ctx) (hero-ink (world-hero (spell-ctx-world ctx)))))
    (add-noun :my-hearts "How many hearts you have." (lambda (ctx) (hero-hp (world-hero (spell-ctx-world ctx)))))
    ;; what the shrines teach: the Moon Pool the first things that make a word of one's own, the Open Parenthesis the rest
    (grant-words :moon-pool '(:fn :call :cond :and :or :each :/ :mod :>= :<= :!= :min :max :abs :even? :odd? :zero?
                              :list :cons :append :reverse :range :length :last :take :drop :empty? :member? :sum))
    (grant-words :blight-heart '(:filter :find :any :all :fold :sort-by :while :is :has :sqrt :floor :round
                                 :health :distance :stunned? :burning? :marked? :nearest :weakest :strongest))))
