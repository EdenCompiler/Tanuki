;;;; Tests for the spell creation rework: the language (numbers, lists, functions, the new forms) and the editor (a cursor that
;;;; moves through the rings, search, undo, the checker). Same style as tanuki-tests.lisp, whose helpers it uses.

(in-package :tanuki-tests)

;;; --- Helpers ---------------------------------------------------------------------------------------------------------------------

(defun value-of (form &rest keys)
  "What FORM comes to, cast in the quiet game's valley (a blot gives NIL)."
  (tk-call "VM-VALUE" (apply #'run-form form keys)))

(defun blot-kind-of (form &rest keys)
  (let ((blot (tk-call "VM-BLOT" (apply #'run-form form keys))))
    (and blot (tk-call "BLOT-KIND" blot))))

(defun notes-of (form)
  "The notes a cast of FORM asked for, in order."
  (loop for fx in (reverse (tk-call "VM-EFFECTS" (run-form form))) when (eq :note (first fx)) collect (second fx)))

;;; --- Numbers -----------------------------------------------------------------------------------------------------------------------

(deftest arithmetic-takes-as-many-numbers-as-you-give-it
  (check= 6 (value-of '(:+ 1 2 3)))
  (check= 24 (value-of '(:* 2 3 4)))
  (check= 3 (value-of '(:- 5 2)))
  (check= 0 (value-of '(:+)))
  (check= 7 (value-of '(:+ 7)))
  (check= 3.5 (value-of '(:/ 7 2)))
  (check= 2 (value-of '(:/ 6 3)))
  (check= 1 (value-of '(:mod 7 3)))
  (check= 1 (value-of '(:min 3 1 2)))
  (check= 3 (value-of '(:max 3 1 2)))
  (check= 3 (value-of '(:abs -3)))
  (check= 2 (value-of '(:floor 2.7)))
  (check= 3 (value-of '(:round 2.7)))
  (check= 4.0 (value-of '(:sqrt 16)))
  (check= 2.5 (value-of '(:+ 1 1.5)))
  (check= 3 (value-of '(:sum (:list 1 2))))
  (check= 1 (value-of '(:even? 4)))
  (check= 1 (value-of '(:odd? 3)))
  (check= 1 (value-of '(:zero? 0))))

(deftest comparing-works-on-numbers-and-things
  (check= 1 (value-of '(:>= 3 3)))
  (check= 0 (value-of '(:<= 4 3)))
  (check= 1 (value-of '(:!= 1 2)))
  (check= 1 (value-of '(:= :self :self)))
  (check= 0 (value-of '(:!= :self :self)))
  (check= 1 (value-of '(:= 2 2.0))))

(deftest numbers-that-cannot-be-have-blots
  (check= :divide (blot-kind-of '(:/ 1 0)))
  (check= :divide (blot-kind-of '(:mod 1 0)))
  (check= :too-big (blot-kind-of '(:* 100000 100000)))
  (check= :type (blot-kind-of '(:+ 1 :self)))
  (check= :type (blot-kind-of '(:sqrt -4)))
  (check= :arity (blot-kind-of '(:min))))

;;; --- Lists -------------------------------------------------------------------------------------------------------------------------

(deftest lists-can-be-built-and-taken-apart
  (check= '(1 2 3) (value-of '(:list 1 2 3)))
  (check= '(0 1 2 3) (value-of '(:range 4)))
  (check= '(2 3) (value-of '(:range 2 4)))
  (check= '(0 1 2) (value-of '(:cons 0 (:list 1 2))))
  (check= '(1 2 3 4) (value-of '(:append (:list 1 2) (:list 3 4))))
  (check= '(3 2 1) (value-of '(:reverse (:list 1 2 3))))
  (check= '(0 1) (value-of '(:take 2 (:range 5))))
  (check= '(3 4) (value-of '(:drop 3 (:range 5))))
  (check= 4 (value-of '(:last (:range 5))))
  (check= 5 (value-of '(:length (:range 5))))
  (check= 1 (value-of '(:empty? (:list))))
  (check= 0 (value-of '(:empty? (:list 1))))
  (check= 1 (value-of '(:member? 2 (:list 1 2 3))))
  (check= 0 (value-of '(:member? 9 (:list 1 2 3))))
  (check= :too-many (blot-kind-of '(:range 500))))

;;; --- Functions ---------------------------------------------------------------------------------------------------------------------

(deftest a-function_is_made_with-fn-and-called_with-call
  (check= 5 (value-of '(:call (:fn (:x) (:+ :x 1)) 4)))
  (check= 7 (value-of '(:let :n 3 (:call (:fn (:x) (:+ :x :n)) 4))))
  (check= 11 (value-of '(:call (:fn (:x :y) (:+ :x :y)) 4 7)))
  (check= 8 (value-of '(:call (:fn (:x) (:seq (:say :x) (:* :x 2))) 4))))

(deftest a-function-remembers-the-names-around-where-it-was-made
  (check= 12 (value-of '(:let :n 3 (:let :f (:fn (:x) (:* :x :n)) (:let :n 100 (:call :f 4)))))))

(deftest a-name-bound-to-a-function-can-lead-a-ring
  (check= 8 (value-of '(:let :double (:fn (:x) (:* :x 2)) (:double 4))))
  (check= '(2 4) (value-of '(:let :double (:fn (:x) (:* :x 2)) (:map :double (:list 1 2))))))

(deftest a-named-function-can-call-itself
  (check= 120 (value-of '(:call (:fn :fact (:n) (:if (:< :n 2) 1 (:* :n (:fact (:- :n 1))))) 5)))
  (check= 15 (value-of '(:call (:fn :go (:i :acc) (:if (:> :i 5) :acc (:go (:+ :i 1) (:+ :acc :i)))) 0 0))))

(deftest a-word-made-with-defword-may-have-several-rings-and-call-itself
  (check= 8 (value-of '(:seq (:defword :twice (:x) (:say :x) (:* :x 2)) (:twice 4))))
  (check= 120 (value-of '(:seq (:defword :fact (:n) (:if (:< :n 2) 1 (:* :n (:fact (:- :n 1))))) (:fact 5)))))

(deftest functions-have-their-own-blots
  (check= :type (blot-kind-of '(:call 5)))
  (check= :arity (blot-kind-of '(:call (:fn (:x) :x))))
  (check= :arity (blot-kind-of '(:call (:fn (:x) :x) 1 2)))
  (check= :bad-name (blot-kind-of '(:fn :x)))
  (check= :bad-name (blot-kind-of '(:fn (1) 2))))

;;; --- Control ------------------------------------------------------------------------------------------------------------------------

(deftest let-may-name-several-values-one-after-another
  (check= 6 (value-of '(:let ((:x 2) (:y (:+ :x 1))) (:* :x :y))))
  (check= 4 (value-of '(:let :x 3 (:+ :x 1))))
  (check= 9 (value-of '(:let () 9)))
  (check= :bad-name (blot-kind-of '(:let ((:x)) 1)))
  (check= :arity (blot-kind-of '(:let ((:x 1))))))

(deftest cond-takes-the-first-branch-that-holds
  (check= 20 (value-of '(:cond ((:> 1 2) 10) ((:> 2 1) 20) (:else 30))))
  (check= 30 (value-of '(:cond ((:> 1 2) 10) (:else 30))))
  (check (null (value-of '(:cond ((:> 1 2) 10)))))
  (check= 3 (value-of '(:cond (1 (:say 1) 3))))
  (check= :arity (blot-kind-of '(:cond (1)))))

(deftest and-and-or-stop-at-the-answer
  (check= 3 (value-of '(:and 1 2 3)))
  (check= 0 (value-of '(:and 1 0 (:frobnicate))))
  (check= 5 (value-of '(:or 0 5 (:frobnicate))))
  (check= 0 (value-of '(:or 0 0)))
  (check= 1 (value-of '(:and)))
  (check= 0 (value-of '(:or)))
  (check= 2 (value-of '(:or nil 2))))

(deftest while-goes-round-until-the-test-fails-or-the-moon-says-enough
  (check (null (value-of '(:while 0 (:say 1)))))
  (check= :too-many (blot-kind-of '(:while 1 (:say 1))))
  (check= 3 (length (notes-of '(:seq (:repeat 3 (:say 7)))))))

(deftest each-names-the-things-one-by-one
  (check= '(1 4 9) (value-of '(:each :x (:list 1 2 3) (:* :x :x))))
  (check= '(2 3) (value-of '(:each :x (:list 1 2) (:say :x) (:+ :x 1))))
  (check= :arity (blot-kind-of '(:each :x (:list 1)))))

;;; --- Higher-order words ------------------------------------------------------------------------------------------------------------

(deftest map-takes-a-function-as-well-as-a-verb
  (check= '(0 2 4 6) (value-of '(:map (:fn (:x) (:* 2 :x)) (:range 4))))
  (check= '(1 2) (value-of '(:let :f (:fn (:x) (:+ :x 1)) (:map :f (:list 0 1)))))
  (check= '(1 2) (value-of '(:map :+ (:list 1 2)))))

(deftest filter-find-any-all-fold-and-sort
  (check= '(3 4 5) (value-of '(:filter (:fn (:x) (:> :x 2)) (:range 6))))
  (check= 3 (value-of '(:find (:fn (:x) (:> :x 2)) (:range 6))))
  (check (null (value-of '(:find (:fn (:x) (:> :x 20)) (:range 6)))))
  (check= 1 (value-of '(:any (:fn (:x) (:= :x 4)) (:range 6))))
  (check= 0 (value-of '(:any (:fn (:x) (:= :x 9)) (:range 6))))
  (check= 1 (value-of '(:all (:fn (:x) (:< :x 9)) (:range 6))))
  (check= 0 (value-of '(:all (:fn (:x) (:< :x 3)) (:range 6))))
  (check= 10 (value-of '(:fold :+ 0 (:range 5))))
  (check= 120 (value-of '(:fold (:fn (:a :x) (:* :a (:+ :x 1))) 1 (:range 5))))
  (check= '(3 2 1) (value-of '(:sort-by (:fn (:x) (:- 0 :x)) (:list 1 3 2))))
  (check= :type (blot-kind-of '(:filter 5 (:list 1))))
  (check= :type (blot-kind-of '(:sort-by (:fn (:x) :self) (:list 1 2)))))

;;; --- Questions about things --------------------------------------------------------------------------------------------------------

(defun quiet-world-with (&rest foes)
  (values (apply #'fight-world foes)))

(deftest a-spell-can-ask-about-things-in-the-world
  (let ((world (quiet-world-with '(:imp 3.0 4.0) '(:imp 6.0 6.0))))
    (flet ((ask (form) (value-of form :world world :pos (v3 0.0 0.0 0.0))))
      (check= 2 (ask '(:length :all-foes)))
      (check= 1 (ask '(:is :imp :nearest-foe)))
      (check= 0 (ask '(:is :shell :nearest-foe)))
      (check (plusp (ask '(:health :nearest-foe))))
      (check= 5.0 (ask '(:distance :self :nearest-foe)))
      (check= 0 (ask '(:burning? :nearest-foe)))
      (check= 0 (ask '(:stunned? :nearest-foe)))
      (check= 2 (ask '(:length (:filter (:fn (:f) (:is :imp :f)) :all-foes))))
      (check= 1 (ask '(:count (:list (:nearest :all-foes))))))))

(deftest the-hero-is-a-thing-spells-can-ask-about
  (check (plusp (value-of :my-hearts)))
  (check (plusp (value-of :my-ink)))
  (check (plusp (value-of '(:health :self)))))

(deftest say-writes-a-note-and-gives-the-value-back
  (check= 5 (value-of '(:say 5)))
  (check= '("5") (notes-of '(:say 5)))
  (check= '("3 things") (notes-of '(:say (:list 1 2 3)))))

(deftest the-new-nouns
  (check= 1 (value-of :true))
  (check= 0 (value-of :false))
  (check (null (value-of :nothing))))

(deftest no-spell-can-make-the-moon-run-away
  ;; an endless function runs out of moonlight, not out of memory
  (let ((vm (run-form '(:call (:fn :forever (:n) (:forever (:+ :n 1))) 0))))
    (check= :exhausted (tk-call "VM-STATUS" vm))))

;;; --- The README's examples -------------------------------------------------------------------------------------------------------

(deftest the-examples-in-the-readme-come-out-as-written
  (check= '(0 1 4 9 16) (value-of '(:map (:fn (:x) (:* :x :x)) (:range 5))))
  (check= '(0 2 4 6 8) (value-of '(:seq (:defword :double (:n) (:* :n 2)) (:map :double (:range 5))))))
