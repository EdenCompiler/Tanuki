;;;; shrines.lisp — the four puzzles of the valley, also written as a mod.
;;;;
;;;; A shrine says WHERE it is, WHAT stands around it, and what GOAL the world must reach.
;;;; Goals are built from tiny predicates with AND-GOALS, e.g.
;;;;     (and-goals (all-have :lantern :lit) (all-have :sprout :bloom))
;;;; A goal is a function (world shrine-id) -> boolean.

(in-package :tanuki)

(defun make-play (note form &key (at '(0.0 0.0)))
  "One play of a shrine's ANSWER: stand AT (dx dz) paces from the shrine's centre and draw FORM (a spell written as a form, which
becomes the tokens the mandala is drawn with). NOTE says in a sentence what this play is for."
  (list :at at :note note :spell (form-tokens form)))

(defun shrine-things (world shrine-id kind)
  (remove-if-not (lambda (e) (and (eq (entity-kind e) kind) (eql (entity-prop e :shrine) shrine-id)))
                 (world-entity-list world)))

(defun all-have (kind prop)
  "Goal: this shrine has at least one KIND, and every one has PROP set."
  (lambda (world id)
    (let ((things (shrine-things world id kind)))
      (and things (every (lambda (e) (entity-prop e prop)) things)))))

(defun all-stones-home ()
  "Goal: every stone of this shrine rests on a plinth."
  (lambda (world id)
    (let ((stones (shrine-things world id :stone)))
      (and stones (every (lambda (s) (plinth-under-p world s)) stones)))))

(defun and-goals (&rest goals)
  (lambda (world id) (every (lambda (g) (funcall g world id)) goals)))

(defparameter +shrines-mod+
  (define-mod shrines (:author "Dev" :version "1.0" :requires (core) :doc "The four shrines of the Hollow.")

    (add-shrine :id :lantern-court :title "Lantern Court" :pos (v3 -30.0 0.0 18.0) :fuel 120
                :hint "Three lanterns sleep here. Open the mandala (E), draw a spell, and cast it."
                :lore "The Moon Scribe wrote: light the way. A ring was left open, and the way went dark."
                :entities '((:lantern -5.0 -3.0) (:lantern 4.0 -5.0) (:lantern 6.0 3.0))
                :goal (all-have :lantern :lit)
                :clues '("Three lanterns, and one spell lights one lantern. What if the spell said it three times?"
                         "LIGHT lights a lantern, NEAREST-LANTERN picks the closest one that is dark, and SEQ casts its rings one after another.")
                :answer (list (make-play "Stand in the court and write three lights, one after another."
                                         '(:seq (:light :nearest-lantern) (:light :nearest-lantern) (:light :nearest-lantern))))
                :grants '(:repeat :map :all-lanterns :shove :all-stones :nearest-stone :snare))

    (add-shrine :id :stone-garden :title "Stone Garden" :pos (v3 30.0 0.0 20.0) :fuel 160
                :requires '(:lantern-court)
                :hint "Each stone must rest on a plinth. SHOVE pushes one step east, and stops at a plinth."
                :lore "Stones that were once a sentence, scattered. Each wants its place."
                :entities '((:stone -6.0 -4.0) (:plinth -4.0 -4.0)
                            (:stone -6.0 0.0)  (:plinth -2.0 0.0)
                            (:stone -6.0 4.0)  (:plinth 0.0 4.0))
                :goal (all-stones-home)
                :clues '("Every stone is some steps west of its plinth, and SHOVE is one step. Say it as often as it takes."
                         "REPEAT n ring casts a ring n times. ALL-STONES is every stone within reach, and a stone that is already home stays put.")
                :answer (list (make-play "Three pushes east: each stone stops when it reaches its plinth."
                                         '(:repeat 3 (:shove :all-stones))))
                :grants '(:bloom :all-sprouts :nearest-sprout :leaf :moon :echo :mend :ward :west :north :south))

    (add-shrine :id :moon-pool :title "Moon Pool" :pos (v3 -8.0 0.0 -38.0) :fuel 220
                :requires '(:stone-garden)
                :hint "The far shore is out of reach. A LEAF holds a spell without casting it; ECHO lets the pool cast it from the water."
                :lore "The moon drinks here. What you quote, it answers."
                :entities '((:pool 0.0 -13.0 :at-water t)
                            (:lantern -5.0 -23.0) (:lantern 0.0 -25.0) (:lantern 5.0 -23.0)
                            (:sprout -3.0 -21.0) (:sprout 3.0 -20.0))
                :goal (and-goals (all-have :lantern :lit) (all-have :sprout :bloom))
                :clues '("The far shore is out of reach, but the pool is not. Something has to carry a spell over the water."
                         "LEAF holds a spell without casting it. ECHO gives a leaf to the pool, which casts it from the water. MAP does a verb to every thing in a list.")
                :answer (list (make-play "Stand at the court's heart: the pool carries the whole spell across."
                                         '(:echo (:leaf (:seq (:map :light :all-lanterns) (:map :bloom :all-sprouts))))))
                :grants '(:defword :let :if :when :calm :all-wisps :nearest-wisp
                          :+ :- :* :> :< := :not :count :first :rest :nth :gust :close :seal :nearest-gaping))

    (add-shrine :id :blight-heart :title "The Open Parenthesis" :pos (v3 36.0 0.0 -40.0) :fuel 520
                :requires '(:moon-pool)
                :hint "Two clusters, one across the water. Teach the moon a word with DEFWORD, then cast it twice: once here, once through a leaf."
                :lore "Here the Moon Scribe's sentence lost its closing parenthesis. Close it, and the valley wakes."
                :entities '((:pool -13.0 0.0 :at-water t)
                            (:lantern -4.0 -4.0) (:lantern 4.0 -3.0) (:sprout 0.0 5.0) (:sprout -5.0 3.0)
                            (:wisp 5.0 4.0) (:wisp -2.0 -6.0)
                            (:lantern -25.0 -4.0) (:lantern -24.0 4.0) (:sprout -26.0 0.0) (:sprout -22.0 -2.0)
                            (:wisp -23.0 5.0) (:wisp -26.0 -5.0))
                :goal (and-goals (all-have :lantern :lit) (all-have :sprout :bloom) (all-have :wisp :calm))
                :clues '("Two clusters, one across the water, and the same three chores in both: light, bloom, calm. Write the chores once."
                         "DEFWORD names a spell: (defword tend () ...) has an empty ring of names, since it needs nothing. Then (tend) does it here, and (echo (leaf (tend))) does it over the water.")
                :answer (list (make-play "One spell: name the chores, do them here, then echo them across the water."
                                         '(:seq (:defword :tend ()
                                                 (:seq (:map :light :all-lanterns) (:map :bloom :all-sprouts) (:map :calm :all-wisps)))
                                           (:tend)
                                           (:echo (:leaf (:tend))))))
                :grants '() :reach 120.0)

    ;; finishing a shrine restores the land around it; the last one restores the whole valley
    (add-hook :shrine-solved
              (lambda (world shrine)
                (declare (ignore world))
                (let ((p (shrine-pos shrine)))
                  (list (list :restore (v3-x p) (v3-z p) (shrine-reach shrine))
                        (list :flag (list :solved (shrine-id shrine)) t)
                        (list :note (message-format "~A is restored." (shrine-title shrine)))))))))
