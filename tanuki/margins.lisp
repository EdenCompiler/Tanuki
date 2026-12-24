;;;; margins.lisp — chapter two: the Margins, as a mod made only of data and small functions.
;;;;
;;;; THE STORY (original). When the sentence was whole, the Moon Scribe looked at the page and saw how much white
;;;; was left around the edges. The margins are where an author keeps what does not fit: asides, doubts, notes to self.
;;;; Out there lie five far regions: the Comma Marsh (where the sentence pauses), the Ellipsis Dunes (where it trails
;;;; off), the Footnote Peaks (where it refers to something else), the Quotation Wood (where it repeats what others said)
;;;; and, behind the serpent's old den, the Asterisk Barrens, where a star the Scribe once drew beside his best line
;;;; has been growing for ages, because nobody ever wrote the note it pointed to.
;;;;
;;;; Four old courts must be restored (Reed Court, Mirage Garden, Quiet Bell, Quote Grove); each teaches something
;;;; new. Then the Great Asterisk must be closed. Everything here is ordinary mod data, so it doubles as a second
;;;; worked example: how to add a whole region with its own shrine, people, rings and lore.

(in-package :tanuki)

;;; --- Where things are ---------------------------------------------------------------------------------------------------

(defparameter +margin-regions+
  '((:id :comma-marsh :title "The Comma Marsh" :x -150.0 :z -40.0 :radius 58.0
     :blurb "The sentence pauses here, and the mud remembers every breath."
     :lift -3.3 :hills 0.9 :ridge 0.1 :ground (0.0 1.0) :fog (0.40 0.58 0.50) :haze 1.8
     :plants ((:willow 70) (:reed 520) (:fen-grass 1100) (:mushroom 60) (:rock 25))
     :motes (:kind :firefly :a (0.55 1.0 0.75 1.0) :b (0.9 1.0 0.5 1.0) :count 44 :radius 16.0 :size 0.11 :speed 0.5 :height 1.4 :seed 7.0))
    (:id :ellipsis-dunes :title "The Ellipsis Dunes" :x 155.0 :z 45.0 :radius 58.0
     :blurb "...and the sentence trails off into long gold hills."
     :lift 2.4 :hills 0.5 :ridge 0.3 :swell 3.2 :ground (1.0 0.0) :fog (0.95 0.72 0.50) :haze 1.3
     :plants ((:cactus 70) (:sandstone 70) (:dry-grass 600) (:rock 15))
     :motes (:kind :leaf :a (0.95 0.80 0.50 1.0) :b (0.85 0.60 0.40 1.0) :count 40 :radius 18.0 :size 0.09 :speed 1.4 :gravity -0.1 :height 1.0 :seed 11.0))
    (:id :footnote-peaks :title "The Footnote Peaks" :x -20.0 :z 160.0 :radius 56.0
     :blurb "Everything up here is a note on something else. The air is thin and the snow is quiet."
     :lift 11.0 :hills 1.6 :ridge 3.2 :ground (1.0 1.0) :fog (0.75 0.85 0.98) :haze 1.5
     :plants ((:snow-pine 220) (:spire 90) (:ice-rock 60) (:frost-grass 500))
     :motes (:kind :leaf :a (1.0 1.0 1.0 1.0) :b (0.80 0.90 1.0 1.0) :count 60 :radius 20.0 :size 0.07 :speed 0.8 :gravity -1.0 :height 8.0 :seed 13.0))
    (:id :quotation-wood :title "The Quotation Wood" :x -110.0 :z 112.0 :radius 52.0
     :blurb "Every tree here says what another tree said, only a little later."
     :lift 1.0 :hills 1.0 :ridge 0.6 :ground (0.0 0.2) :fog (0.50 0.58 0.30) :haze 1.4
     :plants ((:quote 260) (:round 50) (:mushroom 50) (:grass 700) (:rock 30))
     :motes (:kind :firefly :a (1.0 0.90 0.40 1.0) :b (0.70 1.0 0.50 1.0) :count 40 :radius 16.0 :size 0.12 :speed 0.4 :height 2.0 :seed 17.0))
    (:id :asterisk-barrens :title "The Asterisk Barrens" :x 110.0 :z -112.0 :radius 56.0
     :blurb "A star was drawn here beside a line, and nobody ever wrote the note it pointed to."
     :lift 1.5 :hills 0.4 :ridge 2.2 :ground (0.75 0.55) :fog (0.55 0.38 0.50) :haze 1.6
     :plants ((:rock 120) (:ice-rock 20) (:dry-grass 150) (:spire 30))
     :motes (:kind :curse :a (0.50 0.30 0.60 1.0) :b (0.15 0.10 0.25 0.0) :count 30 :radius 14.0 :size 0.3 :speed 0.5 :height 1.2 :seed 19.0)))
  "The five far regions, as the keyword arguments of ADD-REGION.")

(defparameter +far-region-ids+ (mapcar (lambda (spec) (getf spec :id)) +margin-regions+))

(defparameter +margin-rings+ '(:comma-ring :reed-ring :dust-ring :mirage-ring :footnote-ring :icicle-ring :quote-ring :barren-ring)
  "The eight ink rings of the far regions (the den of the Great Asterisk is the ninth).")

(defparameter +margin-shrines+ '(:reed-court :mirage-garden :quiet-bell :quote-grove))

;;; --- Words --------------------------------------------------------------------------------------------------------------

(defun beckon-destination (foe caster-pos)
  "Where BECKON puts FOE: six paces nearer the caster, but never closer than two and a half."
  (multiple-value-bind (ux uz dist) (direction-to (entity-pos foe) caster-pos)
    (let ((step (max 0.0 (min 6.0 (- dist 2.5)))))
      (v3 (+ (v3-x (entity-pos foe)) (* ux step)) 0.0 (+ (v3-z (entity-pos foe)) (* uz step))))))

(defparameter +beckon-word+
  (add-word :beckon 1 "(BECKON foe) draws a foe six paces toward you. Heavy foes (those that never flinch) will not budge. 1 ink."
            (word-lambda (ctx target)
              (let* ((foes (resolve-targets ctx "BECKON" :foe target)) (cp (spell-ctx-caster-pos ctx)))
                (ink-cost ctx "BECKON" (length foes))
                (values target
                        (cons (list :spend-ink (length foes))
                              (loop for e in foes
                                    unless (entity-prop e :poise)
                                      collect (list :move (entity-id e) (beckon-destination e cp)))))))))

;;; --- People -------------------------------------------------------------------------------------------------------------

(defun first-meeting (world flag)
  "Effects for a first conversation: remember it, and pay a point of praise (once)."
  (unless (world-flag world flag) (list (list :flag flag t) (list :praise-once flag 1))))

(defun margins-progress (solved)
  (count-if (lambda (id) (member id solved)) +margin-shrines+))

(defun gama-talk (world solved)
  (values
   (cond ((not (world-flag world :met-gama))
          '(("Gama" "Ribbit. Mind the mud, young tanuki. I am Gama, scribe of the Comma Marsh. I write down everything that happens here. Mostly it is mud.")
            ("Gama" "You came over the lip with a drum on your belly and a ring on your mind. Good. The Reed Court is just here, sunk in the reeds. Its four stones have wandered off in four directions.")
            ("Gama" "SHOVE only knows east. But the Stone Garden taught you WEST, NORTH and SOUTH as well. Say where a stone goes and it goes. Politely, two paces at a time.")))
         ((shrine-done-p solved :reed-court)
          '(("Gama" "The court is quiet again. I can hear my own pen. Thank you.")
            ("Gama" "East, over the pass, lie the Ellipsis Dunes. Kon the fox keeps a stall there. Tell him the toad sent you. He will pretend not to know me.")))
         (t
          '(("Gama" "Four stones, four plinths, four directions. Stand beside a stone: NEAREST-STONE answers to whoever is closest.")
            ("Gama" "And watch the commas. They hop. Slash where they WILL be, not where they were."))))
   (first-meeting world :met-gama) nil))

(defun kon-talk (world solved)
  (values
   (cond ((not (world-flag world :met-kon))
          '(("Kon" "Welcome, welcome! Kon, merchant of the Ellipsis Dunes, finest goods this side of a mirage.")
            ("Kon" "Everything I sell is real. Mostly. The rice is real. The ink is real. The mirage, well. You get what you see.")
            ("Kon" "Mon for supplies, praise for strength: the old teapot's prices, delivered to the end of the world. The Mirage Garden is just past my stall. Three oases, shimmering. Do not trust the one that moves.")))
         ((shrine-done-p solved :mirage-garden)
          '(("Kon" "The garden is green! Terrible for business. Nobody needs a mirage when there is a real oasis. Worth it.")
            ("Kon" "A parting gift of knowledge, free: BECKON draws a foe six paces toward you. Pull a dagger close and it forgets it was ever far.")))
         (t
          '(("Kon" "Three oases. One spell, cast three times. Teach the moon a word with DEFWORD, or keep the spell in your spellbook, and you only have to write it once.")
            ("Kon" "I charge nothing for advice. I charge a great deal for everything else."))))
   (first-meeting world :met-kon) :shop))

(defun daruma-talk (world solved)
  (values
   (cond ((not (world-flag world :met-daruma))
          '(("Daruma" "...")
            ("Daruma" "Oh. A visitor. I am Daruma. I have been sitting here with one eye since the first snowfall.")
            ("Daruma" "A wish is half painted when it is made. The other eye waits until it comes true. Mine is that the Quiet Bell rings again.")
            ("Daruma" "Everything on the Peaks is a note on something else. The bell is the loudest thing here, and for ages it has said nothing. Stones, lanterns, sprouts and wisps: the whole terrace. Do not hurry. Cold is patient.")))
         ((shrine-done-p solved :quiet-bell)
          '(("Daruma" "...There. Do you hear it? Not the bell. The quiet afterwards.")
            ("Daruma" "My other eye? I am sure it is painted now. It feels painted.")
            ("Daruma" "Go west, down into the Wood. Fukuro will talk until the moon sets. Let him; he is right more often than he is short.")))
         (t
          '(("Daruma" "The terrace is small. Daggers do not like small terraces. One charges in a straight line and cannot turn: step aside, and let it meet a spire.")
            ("Daruma" "The north wind brings snow. The south wind brings the sound of someone not saying something."))))
   (first-meeting world :met-daruma) nil))

(defun fukuro-talk (world solved)
  (values
   (cond ((not (world-flag world :met-fukuro))
          '(("Fukuro" "Hoo. A student! Sit. Not there, that is a stump. Also a student. Sit anyway.")
            ("Fukuro" "I am Fukuro, professor of Quotation. To quote is to hold a thing without doing it. You know the LEAF. Do you know the MOON that opens it?")
            ("Fukuro" "The Quote Grove has two pools and no patience. The far lanterns lie beyond the first pool's reach as well. A leaf may carry a leaf: ECHO it from the shore, and the water hands it on to the next pool.")
            ("Fukuro" "Mind the parentheses. Every quote that is opened must be closed. That is the whole of the Wood's teaching, and also of the Hollow's.")))
         ((shrine-done-p solved :quote-grove)
          '(("Fukuro" "Marvellous. Top marks. I have no marks to give. Have a gold star.")
            ("Fukuro" "The last place in the Margins is the Asterisk Barrens, south-east of the Hollow, behind the serpent's old den. Something there has been growing. It was a footnote. Now it is a problem.")))
         (t
          '(("Fukuro" "Two leaves, two echoes: one inside the other, like a letter in an envelope in a bigger envelope.")
            ("Fukuro" "Count the quotes aloud as you draw them. I do. It is why nobody visits."))))
   (first-meeting world :met-fukuro) nil))

;;; --- Bunbuku, widened: he now remembers the Margins too ---------------------------------------------------------

(defparameter +leaf-gift+
  '(("Bunbuku" "One more thing before you go. Hold out your paws.")
    ("Bunbuku" "I found this stuck to the parenthesis: a leaf, a real one, from the Scribe's own tree. Jump, and while you are in the air hold SPACE. It will carry you a long way, and slowly down.")
    ("Cho" "A glider! Now the Hollow's lip is a gentle slope, and the far regions are only a stroll away.")))

(defparameter +margins-call-lines+
  '(("Bunbuku" "Now that the sentence is whole, you can read what is written around it. Look at the page: all that white. The Margins.")
    ("Bunbuku" "Five far regions, and four old courts that went quiet when the closing parenthesis vanished. Restore them, and then someone will have to see to the star.")
    ("Cho" "I will mark the way. Look at the strip across the top of the screen: it points to wherever you ought to go next.")))

(defun bunbuku-margins-talk (world solved)
  "BUNBUKU-TALK, plus the leaf he hands over once the Moon Pool is awake, and the call of the Margins once the Serpent is closed."
  (multiple-value-bind (lines effects open) (bunbuku-talk world solved)
    (let ((gift (and (shrine-done-p solved :moon-pool) (not (world-flag world :leaf-glide))))
          (call (and (world-flag world :won) (not (world-flag world :margins-open))))
          (done (world-flag world (list :cleared :asterisk-den))))
      (values (append lines
                      (when gift +leaf-gift+)
                      (when call +margins-call-lines+)
                      (when (and (world-flag world :margins-open) (not done))
                        (list (list "Bunbuku" (format nil "~D of the Margins' four courts are restored. ~:[The Barrens wait for the rest.~;The Great Asterisk is all that is left.~]"
                                                      (margins-progress solved) (= 4 (margins-progress solved))))))
                      (when done '(("Bunbuku" "The star is closed and the note is written. I think I shall keep it on the shelf, next to the teapot-shaped hole in my day."))))
              (append effects
                      (when gift (list (list :flag :leaf-glide t) (list :note "The leaf is yours: jump, then hold SPACE in the air to glide.")))
                      (when call (list (list :flag :margins-open t) (list :story :margins-call))))
              open))))

;;; --- Lists of data --------------------------------------------------------------------------------------------------------

(defparameter +margin-notes+
  '((:fen-note "A Wet Page" -132.0 -6.0 "The ink here never dries. I have written the same sentence nine times and it is still wet. - the Moon Scribe")
    (:comma-field "Comma: a Field Guide" -170.0 -72.0 "A comma is only a breath with a tail. It hops, because it cannot decide whether to stop. Do not let it decide for you.")
    (:reed-song "The Reed Song" -188.0 -30.0 "Reeds are the sentence's long vowels. Cut one, and the fen forgets how to hum.")
    (:dune-note "Ellipsis" 140.0 58.0 "...is what the Scribe wrote when he could not think how to end the paragraph. It went on for forty miles.")
    (:kon-ledger "Kon's Ledger" 174.0 34.0 "Sold: one mirage, slightly used. Refunded: one mirage, still shimmering. Net loss: nothing. Net gain: nothing. Net thirst: considerable.")
    (:tilde-note "On Tildes" 150.0 18.0 "A tilde means about. About a snake, about a wave, about a mood. It can never be pinned down, which is why it bites.")
    (:footnote-one "Footnote One" -8.0 174.0 "[1] See above. [2] See below. [3] See [1].")
    (:daruma-wish "A Wish, Half Painted" -36.0 148.0 "One eye is painted when the wish is made, the other when it comes true. Daruma has waited a long time with one eye.")
    (:dagger-note "A Warning" -10.0 190.0 "The dagger is the mark that means: this line has been corrected. Nobody asked it to do the correcting.")
    (:quote-note "On Quotation" -98.0 96.0 "To quote is to say it again, but gently, from the outside. The moon has always known this. Learn from the moon.")
    (:fukuro-notes "Fukuro's Lecture Notes" -128.0 96.0 "A leaf is a spell with its coat on. ECHO takes the coat to the next pool. Pools talk to pools; I have not asked what they say.")
    (:open-quote "The Unclosed Quote" -124.0 132.0 "He said, and then he did not say what he said. We have been waiting in the wood ever since for the closing mark.")
    (:asterisk-note "The Great Asterisk" 96.0 -124.0 "The Scribe put a star beside his best sentence, meaning: see the note. Nobody ever wrote the note. The star grew to fill the page.")
    (:last-footnote "The Last Footnote" 134.0 -98.0 "Here the note was meant to go. If you are reading this, you are standing in it."))
  "(id title x z text) of every scrap of lore in the far regions.")

(defparameter +margin-trees+
  '((-184.0 -60.0) (-166.0 -74.0) (-112.0 -22.0)
    (178.0 62.0) (140.0 24.0) (176.0 20.0)
    (-4.0 158.0) (-48.0 176.0)
    (-140.0 118.0) (-90.0 134.0)
    (88.0 -132.0) (140.0 -112.0))
  "Where the far regions' twelve withered trees stand.")

(defun margin-notes-found-p (world)
  (every (lambda (note) (member (first note) (world-found world))) +margin-notes+))

(defun next-far-region (world)
  "(x z) of the nearest far region (to the stone circle) the tanuki has not visited yet, or NIL."
  (let ((spec (find-if-not (lambda (spec) (world-flag world (list :visited (getf spec :id)))) +margin-regions+)))
    (when spec (list (getf spec :x) (getf spec :z)))))

(defun rings-all-cleared-p (world ids)
  (every (lambda (id) (world-flag world (list :cleared id))) ids))

;;; --- The mod ------------------------------------------------------------------------------------------------------------------

(defparameter +tend-spell+
  '(:seq (:map :light :all-lanterns) (:map :bloom :all-sprouts) (:map :calm :all-wisps))
  "The three chores of a court, as a form: light the lanterns, bloom the sprouts, calm the wisps.")

(defparameter +margins-mod+
  (define-mod margins (:author "Dev" :version "1.0" :requires (core combat shrines lore margin-creatures)
                       :doc "Chapter two: five far regions, four new shrines, four people, four marks, eight rings and the Great Asterisk.")

    ;; ---- the land ---------------------------------------------------------------------------------------------------------
    (compose-installers (mapcar (lambda (spec) (apply #'add-region spec)) +margin-regions+))

    ;; ---- new verbs: the other three directions (taught by the Stone Garden, put to use in the Reed Court), the Mirage Garden a way to pull, the Quiet Bell the moon's phase
    (stone-mover :west -1.0 0.0 "(WEST stone) pushes a stone one step west, unless it already rests on a plinth.")
    (stone-mover :north 0.0 1.0 "(NORTH stone) pushes a stone one step north, unless it already rests on a plinth.")
    (stone-mover :south 0.0 -1.0 "(SOUTH stone) pushes a stone one step south, unless it already rests on a plinth.")
    +beckon-word+
    (add-noun :phase "The moon's phase tonight: 0 is the full moon, 4 the new."
              (lambda (ctx) (moon-phase (world-clock (spell-ctx-world ctx)))))

    ;; ---- the four marks of the margins --------------------------------------------------------------------------------------
    (add-foe :kind :comma :title "Comma" :hp 3 :speed 5.4 :radius 0.5 :reach 2.2 :windup 0.35 :strike 0.28 :recover 0.8 :damage 1 :lunge 12.0
             :mon 2 :ink-chance 0.35
             :lore "A pause that learned to bite. It hops, because it cannot decide whether to stop. Quick and brittle, and it travels in packs.")
    (add-foe :kind :tilde :title "Tilde" :hp 5 :speed 3.6 :radius 0.7 :style :weaver :reach 2.4 :windup 0.5 :strike 0.3 :recover 0.9 :damage 1 :lunge 10.0
             :aggro 18.0 :mon 6 :ink-chance 0.3
             :lore "A wave that means 'about'. It never walks straight at you, so a claw swung where it is meets thin air. Wait for its lunge, or snare it.")
    (add-foe :kind :dagger :title "Dagger" :hp 4 :speed 3.6 :radius 0.55 :style :charger :aggro 24.0 :keep 13.0 :windup 0.8 :strike 1.0 :recover 1.5
             :damage 2 :lunge 21.0 :mon 8 :heart-chance 0.15
             :lore "A dagger mark that flies point first, in a straight line, faster than a Dash. Step aside and let it spear a tree. BECKON will pull it close.")
    (add-foe :kind :asterisk :title "Great Asterisk" :hp 28 :speed 2.4 :radius 1.4 :style :summoner :aggro 30.0 :keep 11.0 :windup 1.2 :recover 1.8
             :damage 2 :mon 40 :poise t :ink-chance 1.0 :heart-chance 0.6 :minion :comma :brood 4
             :lore "A footnote that grew to fill the page. It keeps its distance and calls commas out of its own margins. Silence the star and the brood falls apart.")
    (compose-installers (foe-nouns :comma "COMMAS" "COMMA"))
    (compose-installers (foe-nouns :tilde "TILDES" "TILDE"))
    (compose-installers (foe-nouns :dagger "DAGGERS" "DAGGER"))
    (compose-installers (foe-nouns :asterisk "ASTERISKS" "ASTERISK"))

    ;; ---- the four courts --------------------------------------------------------------------------------------------------------
    (add-shrine :id :reed-court :title "Reed Court" :pos (v3 -152.0 0.0 -38.0) :fuel 160 :reach 62.0
                :requires '(:stone-garden)
                :hint "Four stones, four plinths, four directions. Stand beside a stone and aim at NEAREST-STONE: SHOVE goes east, WEST, NORTH and SOUTH go the other ways."
                :lore "The court where the sentence takes a breath. The stones are in their places again, and the reeds hum."
                :entities '((:stone -8.0 2.0) (:plinth -8.0 -2.0)
                            (:stone 8.0 -2.0) (:plinth 8.0 2.0)
                            (:stone 0.0 8.0) (:plinth -4.0 8.0)
                            (:stone 0.0 -8.0) (:plinth 4.0 -8.0))
                :goal (all-stones-home)
                :clues '("Four stones, and each plinth lies in a different direction from its stone. Stand beside a stone to push that one."
                         "SHOVE goes east; WEST, NORTH and SOUTH go the other three ways. NEAREST-STONE is whichever stone you stand beside.")
                :answer (list (make-play "The west stone's plinth lies south of it: two pushes." '(:repeat 2 (:south :nearest-stone)) :at '(-8.0 2.0))
                              (make-play "The east stone's plinth lies north of it." '(:repeat 2 (:north :nearest-stone)) :at '(8.0 -2.0))
                              (make-play "The north stone's plinth lies west of it." '(:repeat 2 (:west :nearest-stone)) :at '(0.0 8.0))
                              (make-play "The south stone's plinth lies east of it: SHOVE." '(:repeat 2 (:shove :nearest-stone)) :at '(0.0 -8.0)))
                :grants '())

    (add-shrine :id :mirage-garden :title "Mirage Garden" :pos (v3 156.0 0.0 40.0) :fuel 220 :reach 62.0
                :requires '(:moon-pool)
                :hint "Three oases, each too far from the others to reach at once. Teach the moon a word, or keep a spell in your spellbook, then walk to each oasis and cast it."
                :lore "A garden that shimmered because it was not there. Now it is, and it shimmers anyway out of habit."
                :entities '((:lantern -26.0 4.0) (:sprout -28.0 8.0) (:wisp -23.0 8.0)
                            (:lantern 12.0 26.0) (:sprout 16.0 28.0) (:wisp 14.0 22.0)
                            (:lantern 12.0 -28.0) (:sprout 16.0 -26.0) (:wisp 9.0 -26.0))
                :goal (and-goals (all-have :lantern :lit) (all-have :sprout :bloom) (all-have :wisp :calm))
                :clues '("Three oases, each too far from the next to reach at once. The spell is the same at every one."
                         "Write the spell once: the mandala remembers your last page, so at each oasis it is only E and SPACE. A word of your own (DEFWORD) or a spellbook slot keeps it for good.")
                :answer (list (make-play "The west oasis: lanterns, sprouts and wisps in one spell." +tend-spell+ :at '(-26.0 6.0))
                              (make-play "The north oasis: the mandala remembers the page, so E and SPACE." +tend-spell+ :at '(14.0 26.0))
                              (make-play "The south oasis: once more." +tend-spell+ :at '(13.0 -27.0)))
                :grants '(:beckon))

    (add-shrine :id :quiet-bell :title "Quiet Bell" :pos (v3 -22.0 0.0 164.0) :fuel 300 :reach 62.0
                :requires '(:reed-court :moon-pool)
                :hint "The whole terrace at once: stones to their plinths, lanterns lit, sprouts in bloom, wisps calmed. Take your time. The cold is patient."
                :lore "The bell rings once, and what follows is the quietest thing in the Margins."
                :entities '((:stone 6.0 4.0) (:plinth -2.0 4.0)
                            (:stone 6.0 -4.0) (:plinth -2.0 -4.0)
                            (:stone -8.0 0.0) (:plinth 0.0 0.0)
                            (:lantern -5.0 -10.0) (:lantern 5.0 -10.0) (:lantern 0.0 10.0)
                            (:sprout -9.0 7.0) (:sprout 9.0 -7.0)
                            (:wisp 8.0 9.0) (:wisp -9.0 -8.0))
                :goal (and-goals (all-stones-home) (all-have :lantern :lit) (all-have :sprout :bloom) (all-have :wisp :calm))
                :clues '("The terrace asks for everything at once: stones home, lanterns lit, sprouts in bloom, wisps calm."
                         "Do the stones first, one at a time, standing beside each (four pushes west, or four east), and tend the terrace from its middle.")
                :answer (list (make-play "The north-east stone: four pushes west." '(:repeat 4 (:west :nearest-stone)) :at '(6.0 4.0))
                              (make-play "The south-east stone: four pushes west." '(:repeat 4 (:west :nearest-stone)) :at '(6.0 -4.0))
                              (make-play "The west stone: four pushes east." '(:repeat 4 (:shove :nearest-stone)) :at '(-8.0 0.0))
                              (make-play "Now the middle of the terrace: lanterns, sprouts and wisps." +tend-spell+))
                :grants '(:phase))

    (add-shrine :id :quote-grove :title "Quote Grove" :pos (v3 -112.0 0.0 108.0) :fuel 260 :reach 70.0
                :requires '(:mirage-garden :quiet-bell)
                :hint "Two pools, and the far lanterns lie beyond both. A leaf may carry a leaf: ECHO it from the shore, and again from the first pool."
                :lore "A quote opened and, at last, closed. The wood says it back to itself, softly."
                :entities '((:pool 0.0 -12.0 :at-water t) (:pool 9.0 -21.0 :at-water t)
                            (:lantern 14.0 -30.0) (:lantern 6.0 -32.0) (:lantern 16.0 -22.0)
                            (:sprout 4.0 -28.0) (:sprout 13.0 -27.0))
                :goal (and-goals (all-have :lantern :lit) (all-have :sprout :bloom))
                :clues '("The far lanterns lie beyond two pools, and one echo only reaches as far as the first pool's own shore."
                         "A leaf may carry a leaf: ECHO a LEAF that holds another ECHO of a LEAF. The first pool hands the spell on to the second.")
                :answer (list (make-play "From the shore: an echo of an echo, carrying the whole spell."
                                         '(:echo (:leaf (:echo (:leaf (:seq (:map :light :all-lanterns) (:map :bloom :all-sprouts))))))))
                :grants '())

    ;; ---- people ----------------------------------------------------------------------------------------------------------------
    (add-npc :id :bunbuku :name "Bunbuku" :kind :bunbuku :pos (v3 5.0 0.0 3.0) :dialogue #'bunbuku-margins-talk :shop t)
    (add-npc :id :gama :name "Gama" :kind :gama :pos (v3 -142.0 0.0 -30.0) :dialogue #'gama-talk)
    (add-npc :id :kon :name "Kon" :kind :kon :pos (v3 146.0 0.0 28.0) :dialogue #'kon-talk :shop t)
    (add-npc :id :daruma :name "Daruma" :kind :daruma :pos (v3 -30.0 0.0 150.0) :dialogue #'daruma-talk)
    (add-npc :id :fukuro :name "Fukuro" :kind :fukuro :pos (v3 -100.0 0.0 100.0) :dialogue #'fukuro-talk)

    ;; ---- scraps of lore and withered trees -----------------------------------------------------------------------------------
    (compose-installers (loop for (id title x z text) in +margin-notes+
                              collect (add-fragment :id id :title title :pos (v3 x 0.0 z) :text text)))
    (compose-installers (loop for (x z) in +margin-trees+ collect (add-placement :withered x z)))

    ;; ---- ink rings ---------------------------------------------------------------------------------------------------------------
    (add-encounter :id :comma-ring :title "The Comma Ring" :pos (v3 -128.0 0.0 -62.0) :radius 10.0
                   :waves '(((:comma . 3)) ((:comma . 4)) ((:comma . 3) (:spitter . 1))) :requires '(:stone-garden)
                   :mon 24 :praise 1 :heal 3 :intro :comma-intro)
    (add-encounter :id :reed-ring :title "The Reed Ring" :pos (v3 -176.0 0.0 -14.0) :radius 10.0
                   :waves '(((:tilde . 1) (:comma . 2)) ((:tilde . 2) (:comma . 2))) :requires '(:reed-court)
                   :mon 34 :praise 2 :heal 4 :intro :tilde-intro)
    (add-encounter :id :dust-ring :title "The Dust Ring" :pos (v3 130.0 0.0 60.0) :radius 10.0
                   :waves '(((:tilde . 2)) ((:tilde . 2) (:imp . 2)) ((:tilde . 3))) :requires '(:moon-pool)
                   :mon 32 :praise 2 :heal 4 :intro :tilde-intro)
    (add-encounter :id :mirage-ring :title "The Mirage Ring" :pos (v3 182.0 0.0 20.0) :radius 11.0
                   :waves '(((:tilde . 2) (:dash . 1)) ((:tilde . 2) (:ampersand . 1))) :requires '(:mirage-garden)
                   :mon 40 :praise 2 :heal 5)
    (add-encounter :id :footnote-ring :title "The Footnote Ring" :pos (v3 -6.0 0.0 144.0) :radius 10.0
                   :waves '(((:dagger . 2)) ((:dagger . 2) (:shell . 1))) :requires '(:reed-court)
                   :mon 36 :praise 2 :heal 4 :intro :dagger-intro)
    (add-encounter :id :icicle-ring :title "The Sharp Ring" :pos (v3 -44.0 0.0 184.0) :radius 10.0
                   :waves '(((:dagger . 2) (:spitter . 1)) ((:dagger . 3)) ((:dagger . 2) (:shell . 2))) :requires '(:quiet-bell)
                   :mon 46 :praise 2 :heal 5)
    (add-encounter :id :quote-ring :title "The Quotation Ring" :pos (v3 -90.0 0.0 130.0) :radius 11.0
                   :waves '(((:ampersand . 1) (:comma . 2)) ((:ampersand . 1) (:tilde . 2)) ((:ampersand . 2) (:dagger . 1))) :requires '(:mirage-garden)
                   :mon 50 :praise 2 :heal 6)
    (add-encounter :id :barren-ring :title "The Star Ring" :pos (v3 92.0 0.0 -96.0) :radius 11.0
                   :waves '(((:comma . 3) (:dagger . 2)) ((:tilde . 2) (:shell . 2)) ((:dagger . 2) (:ampersand . 1) (:tilde . 1))) :requires '(:blight-heart)
                   :mon 56 :praise 3 :heal 6)
    (add-encounter :id :asterisk-den :title "The Great Asterisk" :pos (v3 124.0 0.0 -128.0) :radius 15.0
                   :waves '(((:comma . 4) (:tilde . 2)) ((:dagger . 3) (:tilde . 2)) ((:asterisk . 1)))
                   :requires '(:reed-court :mirage-garden :quiet-bell :quote-grove) :requires-flags '(:won)
                   :mon 160 :praise 5 :heal 10 :intro :asterisk-intro :clear :margins-ending)

    ;; ---- story cards -------------------------------------------------------------------------------------------------------------
    (add-story :margins-call "The Margins Call"
               "The sentence is whole, and around it lies the page: all that white. Cho unfolds her wings and shows you the edges."
               "\"A writer keeps everything that does not fit out here,\" she says. \"Asides. Doubts. Notes to self. They have been quiet since the closing parenthesis vanished.\""
               "Five far regions wait: a marsh where the sentence pauses, dunes where it trails off, peaks where it refers elsewhere, a wood that repeats others, and a barren place with one growing star."
               "A strip across the top of the screen points where to go. Hold SPACE in the air, with the leaf, to glide.")
    (add-story :comma-intro "Comma"
               "A comma is only a breath with a tail. It hops, because it cannot decide whether to stop."
               "They come in packs, and they are fragile: one claw each. Do not let them surround you.")
    (add-story :tilde-intro "Tilde"
               "A tilde means about. It is about a wave and about a snake, and it never walks straight at you."
               "Claws aimed where it is meet thin air. Wait for the lunge, then strike, or snare it where it stands.")
    (add-story :dagger-intro "Dagger"
               "Where a sentence has been corrected, a dagger stands in the margin. Nobody asked it to do the correcting."
               "It flies point first, in a straight line, faster than a Dash. Step aside and let it spear a tree. BECKON draws it close.")
    (add-story :reed-done "The Reed Court"
               "The four stones slide home, and the reeds lean in. For one breath the whole marsh holds still."
               "\"A pause,\" says Gama, \"is only a sentence taking its time.\" WEST, NORTH and SOUTH are yours: a stone goes where you say."
               "The land around the court drinks the light, and the ink-black water clears to green.")
    (add-story :mirage-done "The Mirage Garden"
               "The third oasis blooms, and the shimmer settles into something solid: grass, water, a lantern that is really there."
               "Kon pulls his hat over his eyes. \"I do not know whether to laugh or invoice.\" BECKON is yours: it draws a foe six paces closer."
               "The dunes seem, for a moment, to be thinking about something else.")
    (add-story :bell-done "The Quiet Bell"
               "The last wisp stills, and the bell rings once: a sound with all the sound taken out, like snow on snow."
               "Daruma, very slowly, closes the eye that was never painted, and then opens it. \"There.\""
               "PHASE tells you the moon, from full to new. Under a bright moon, ink flows freely; under a dark one it comes slowly.")
    (add-story :grove-done "The Quote Grove"
               "Two leaves, two echoes: the water hands the light across the wood, from the shore to the pool, from the pool to the pool beyond."
               "\"Closed quotes,\" says Fukuro, \"are the whole of civilisation. Everything else is footnotes.\""
               "Far to the south-east, behind the old den, the Great Asterisk turns over in its sleep.")
    (add-story :asterisk-intro "The Great Asterisk"
               "The ground is cracked in the shape of a star. In its middle, a footnote the size of a house opens its single eye."
               "\"It was only meant to say: see the note,\" whispers Cho. \"Nobody wrote the note.\""
               "It keeps its distance and calls commas out of its own margins. Silence the star, and they fall apart.")
    (add-story :margins-ending "The Note Is Written"
               "The Great Asterisk shudders, and the star comes apart into a single line of small, careful handwriting."
               "Poko reads it aloud: \"See the note. The note says: thank you for reading to the end. - the Moon Scribe\""
               "The Margins hum. In the Marsh a comma sits down and stays. In the Dunes the ellipsis finally finishes. On the Peaks the Quiet Bell rings, and Daruma paints his other eye."
               "Cho folds into a footnote at the bottom of the sky. \"The end,\" she writes. Then, because she is a moth: \"Of the notes.\"")

    ;; ---- objectives ----------------------------------------------------------------------------------------------------------------
    (add-quest :id :margins-call :title "Hear what Bunbuku has found"
               :done (lambda (w s) (declare (ignore s)) (world-flag w :margins-open))
               :at '(5.0 3.0)
               :text "The Serpent is closed. Walk up to Bunbuku and press ENTER: he has something to say about the white around the page.")
    (add-quest :id :reed-court :title "Restore the Reed Court"
               :done (lambda (w s) (declare (ignore w)) (shrine-done-p s :reed-court))
               :at '(-152.0 -38.0)
               :text "West, in the Comma Marsh. Four stones, four directions: SHOVE goes east, WEST, NORTH and SOUTH go the rest. Use NEAREST-STONE beside each stone.")
    (add-quest :id :mirage-garden :title "Restore the Mirage Garden"
               :done (lambda (w s) (declare (ignore w)) (shrine-done-p s :mirage-garden))
               :at '(156.0 40.0)
               :text "East, in the Ellipsis Dunes. Three oases: light, bloom and calm each one. DEFWORD saves you writing the spell three times.")
    (add-quest :id :quiet-bell :title "Restore the Quiet Bell"
               :done (lambda (w s) (declare (ignore w)) (shrine-done-p s :quiet-bell))
               :at '(-22.0 164.0)
               :text "North, high in the Footnote Peaks. Stones, lanterns, sprouts and wisps on one terrace. Daggers charge in straight lines: step aside.")
    (add-quest :id :quote-grove :title "Restore the Quote Grove"
               :done (lambda (w s) (declare (ignore w)) (shrine-done-p s :quote-grove))
               :at '(-112.0 108.0)
               :text "North-west, in the Quotation Wood. The far lanterns are beyond both pools: (echo (leaf (echo (leaf ...)))). Close every quote you open.")
    (add-quest :id :asterisk :title "Close the Great Asterisk"
               :done (lambda (w s) (declare (ignore s)) (world-flag w (list :cleared :asterisk-den)))
               :at '(124.0 -128.0)
               :text "South-east, behind the serpent's old den. Four courts must be restored first. It calls commas: silence the star and they fall apart.")
    (add-quest :id :far-regions :title "Walk every far region" :side t
               :done (lambda (w s) (declare (ignore s)) (every (lambda (id) (world-flag w (list :visited id))) +far-region-ids+))
               :at #'next-far-region
               :text "Five far regions lie beyond the Hollow's lip: marsh, dunes, peaks, wood and barrens. Walk into each. Hold SPACE in the air to glide.")
    (add-quest :id :margin-rings :title "Clear the eight margin rings" :side t
               :done (lambda (w s) (declare (ignore s)) (rings-all-cleared-p w +margin-rings+))
               :text "Each far region keeps an ink ring or two: commas in the marsh, tildes in the dunes, daggers on the peaks, ampersands in the wood.")
    (add-quest :id :margin-notes :title "Find the Margins' fourteen notes" :side t
               :done (lambda (w s) (declare (ignore s)) (margin-notes-found-p w))
               :text "Little glowing scrolls lie in the far regions too. The journal (J) keeps them.")

    ;; ---- deeds -----------------------------------------------------------------------------------------------------------------
    (add-achievement :id :far-traveller :title "Far Traveller" :doc "Walk into every region of the map." :praise 1
                     :test (lambda (r w s) (declare (ignore s)) (let ((n (length (valley-regions r)))) (and (> n 1) (>= (regions-visited r w) n)))))
    (add-achievement :id :leaf-glider :title "Leaf-glider" :doc "Glide for thirty seconds in all."
                     :test (lambda (r w s) (declare (ignore r s)) (>= (world-flag w :glide-time 0.0) 30.0)))
    (add-achievement :id :court-keeper :title "Margin-keeper" :doc "Restore the four courts of the Margins." :praise 2
                     :test (lambda (r w s) (declare (ignore r w)) (every (lambda (id) (member id s)) +margin-shrines+)))
    (add-achievement :id :margin-walker :title "Margin Walker" :doc "Clear every ink ring in the far regions." :praise 1
                     :test (lambda (r w s) (declare (ignore r s)) (rings-all-cleared-p w +margin-rings+)))
    (add-achievement :id :note-collector :title "Footnote Collector" :doc "Find every note in the far regions." :praise 1
                     :test (lambda (r w s) (declare (ignore r s)) (margin-notes-found-p w)))
    (add-achievement :id :star-closed :title "A Footnote Closed" :doc "Close the Great Asterisk." :praise 3
                     :test (lambda (r w s) (declare (ignore r s)) (world-flag w (list :cleared :asterisk-den))))

    ;; ---- hooks -----------------------------------------------------------------------------------------------------------------
    (add-hook :shrine-solved
              (lambda (world shrine)
                (declare (ignore world))
                (let ((story (getf '(:reed-court :reed-done :mirage-garden :mirage-done :quiet-bell :bell-done :quote-grove :grove-done)
                                   (shrine-id shrine))))
                  (when story (list (list :story story))))))))
