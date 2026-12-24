;;;; lore.lisp — the story of the Hollow, as a mod made only of data and small functions.
;;;;
;;;; THE STORY (original; the shape of it owes something to Okami and to tanuki folklore).
;;;; Before the first morning the Moon Scribe wrote the Hollow as one sentence, and closed it with a
;;;; single closing parenthesis: ")". When the closing parenthesis went missing the opening parenthesis stayed unmatched, and out of the
;;;; open parenthesis crawled Yamata-no-Kakko, a serpent with eight mouths. Ink bled over the valley.
;;;;
;;;; You are Poko, a young tanuki with a belly drum and a scroll on your back. Cho, an ink-moth who
;;;; lives in the margins, thinks you are the one. The twist: the parenthesis was never stolen. The Scribe
;;;; handed the closing parenthesis to the cleverest creature in the Hollow, the teapot-tanuki Bunbuku, who swallowed it
;;;; and kept very still, since a teapot is the one shape no sentence ever notices. Only a belly drum
;;;; will shake it loose. Then the eight open mouths must each be CLOSED.
;;;;
;;;; Everything here is ordinary mod data (ADD-STORY, ADD-NPC, ADD-QUEST ...), so it doubles as the
;;;; worked example for writing your own content.

(in-package :tanuki)

(defun shrine-done-p (solved id) (member id solved))

(defun withered-trees (world) (world-of-kind world :withered))

(defun price-by-purchase (&rest prices)
  "A price rule for ADD-OFFER: the first purchase costs the first price, the next the second ..."
  (lambda (times-bought) (nth (min times-bought (1- (length prices))) prices)))

;;; --- Bunbuku, the teapot elder ------------------------------------------------------------------------------------

(defun bunbuku-talk (world solved)
  "(values lines effects open-shop). What he says depends on how far the story has got."
  (cond
    ((not (world-flag world :met-bunbuku))
     (values '(("Bunbuku" "Well, well. A young traveler with a scroll and a brush. Hold still. Let me look at you.")
               ("Bunbuku" "Hm. Good drum. Dreadful handwriting. You will do.")
               ("Cho" "He talks to everyone like that. I am Cho, a footnote. Press H whenever you are lost and I will tell you what is next.")
               ("Bunbuku" "Trade with me any time. Mon buys rice and ink for your bag: Q eats a rice ball, Z tips a pot of ink. PRAISE buys the better things: hearts, inkwells, claws. Wake the withered trees and the valley will thank you in praise.")
               ("Bunbuku" "East and a little south, an ink ring has opened. Imps. Go and practise on them. F attacks, C dodges, V releases your guard-breaking pulse."))
             (list (list :flag :met-bunbuku t) (list :note "Bunbuku trades mon and praise for strength."))
             nil))
    ((world-flag world :won)
     (values '(("Bunbuku" "Do you hear that? A sentence that ends. I had forgotten how restful it sounds.")
               ("Bunbuku" "I am only a teapot again. A well-travelled one. Come, have some tea.")) '() :shop))
    ((world-flag world :ring-freed)
     (values '(("Bunbuku" "Lighter by one parenthesis and heavier by one worry. The Open Parenthesis lies far to the south-east, past the shell field.")
               ("Bunbuku" "Eight mouths. Wear each one down until it gapes, then SEAL it. The moon will do the rest."))
             '() :shop))
    ((shrine-done-p solved :moon-pool)
     (values '(("Bunbuku" "...The Moon Pool is awake. Then it is time I confessed something.")
               ("Bunbuku" "The Scribe did not lose the closing parenthesis. The Scribe gave it to me. I swallowed it, and I have been a very quiet teapot ever since.")
               ("Poko" "You WHAT?")
               ("Bunbuku" "It is stuck. Nothing has ever shaken it loose. But you have a drum, young one. Stand close and drum my belly (V). Do not be gentle."))
             '() :shop))
    ((shrine-done-p solved :stone-garden)
     (values '(("Bunbuku" "The stones are home. Soon the moon will answer when you quote it. The Moon Pool lies far south, past the ink.")) '() :shop))
    ((shrine-done-p solved :lantern-court)
     (values '(("Bunbuku" "Lanterns lit! Then the Stone Garden is next, to the east. Some stones are simply shy.")) '() :shop))
    (t
     (values '(("Bunbuku" "The Lantern Court is north-west. Open the mandala with E, draw a spell, cast it. Remember: a sentence wants an ending.")) '() :shop))))

;;; --- Ume, the plum spirit ----------------------------------------------------------------------------------------------

(defun ume-talk (world solved)
  (declare (ignore solved))
  (let* ((trees (withered-trees world)) (awake (count-if (lambda (e) (entity-prop e :bloom)) trees))
         (praise (hero-praise (world-hero world))))
    (values
     (cond ((zerop (length trees))
            '(("Ume" "A quiet day.")))
           ((= awake (length trees))
            '(("Ume" "Every tree in the Hollow is in bloom. I have not been this proud since the first spring.")
              ("Ume" "Spend your praise. It is only warm feeling until someone cashes it in.")))
           (t
            (list (list "Ume" "I am the plum who remembers. Those grey trees are not dead; they only stopped believing in spring.")
                  (list "Ume" "Cast BLOOM on one, from close by. The Hollow gives you its thanks: PRAISE. Bunbuku sells strength for it.")
                  (list "Ume" (message-format "~D of ~D trees are awake. You are holding ~D praise." awake (length trees) praise)))))
     '() nil)))

;;; --- The mod ------------------------------------------------------------------------------------------------------------------------

(defparameter +lore-mod+
  (define-mod lore (:author "Dev" :version "2.0" :requires (core combat shrines)
                    :doc "The story of the Hollow: cards, characters, scraps of lore, objectives, the shop and the ink rings.")

    ;; ---- the land: the Hollow is the first region of the map (the far ones come with the Margins) ------------------------
    (add-region :id :hollow :title "The Hollow" :x 0.0 :z 0.0 :radius 104.0
                :blurb "The valley where the sentence began."
                :plants '((:pine 520) (:round 300) (:rock 200) (:grass 3000)))

    ;; ---- story cards ---------------------------------------------------------------------------------------------
    (add-story :intro "The Quoted Moon"
               "Before the first morning, the Moon Scribe wrote the Hollow as a single sentence: every hill, every stream, every sleeping thing."
               "A sentence needs an ending. The Scribe enclosed it in parentheses. The closing parenthesis ) sealed the whole valley together."
               "Then the closing parenthesis vanished. Its opening partner was left unmatched, and from the gap crawled Yamata-no-Kakko, the serpent with eight mouths."
               "Ink bled across the Hollow. Lanterns went dark. Trees forgot how to bloom. Even the stones lost their places."
               "You are Poko, a young traveler with a sake gourd and a scroll you can barely read. Cho, a moth who lives in the margins, believes you are the one."
               "Find the old teapot sitting in the stone circle. WASD to walk, E to open the mandala, H for Cho's advice.")
    (add-story :ring-intro "Ink Ring"
               "An ink ring! Blots crawl out of unfinished sentences and the circle seals behind you until every one is beaten."
               "F attacks (three in a row make a tail sweep). C rolls out of the way. Wait for the crouch, then dodge: a foe's strike comes right after it."
               "Shellbacks wear a closed bracket as armour. Drum it open with V, or strike it with moonlight: open the mandala and cast (strike (nearest-shell))."
               "Spells cost ink, shown as pips on the left. Claws are free. Fallen enemies drop coins, ink and hearts.")
    (add-story :dash-intro "The Long Stroke"
               "Not every mark is a letter. Some are only a line: a dash, a pause that forgot to end."
               "Dash lives for the run-up. It paws the ground first, and that is your warning. Roll aside at the last moment and let it find a tree."
               "A dazed Dash stands still for a breath. Claws are free. Use them.")
    (add-story :ampersand-intro "The Ampersand"
               "And, and, and. The Ampersand cannot bear to finish a sentence, so it keeps adding to it."
               "Its imps are only the margins talking. Silence the & and everything it joined comes apart."
               "It likes to keep its distance. Gust it closer, or reach it with moonlight from afar.")
    (add-story :court-done "The Lantern Court"
               "The lanterns catch, one by one, and for the first time in an age the Court is warm."
               "Cho settles on your ear. \"The Scribe's first line was light the way. That is what you just did.\""
               "Something new answers when you hum: SNARE roots a foe in place. And past the fields to the west, an ink ring stirs.")
    (add-story :garden-done "The Stone Garden"
               "The stones rock themselves onto their plinths, and the moss forgives them."
               "\"A garden is a sentence you can walk through,\" says Cho. \"This one has its order back.\""
               "You can now MEND yourself, and WARD off harm. The leaf and the moon will carry a spell far away.")
    (add-story :pool-done "The Moon Pool"
               "The pool drinks the moon, and the moon answers: whatever you quote, it will say again."
               "Cho is very quiet. Then: \"The Scribe never lost the closing parenthesis. Bunbuku knows. Ask him. And bring your drum.\""
               "GUST and SEAL are yours now. SEAL seals anything that gapes open.")
    (add-story :ring-freed "The Closing Parenthesis"
               "BONG. The teapot hiccups. His lid pops up, and out floats a curved mark of pale light, a closing parenthesis no bigger than a coin."
               "It hums the sound of a closed sentence. For a heartbeat every lantern in the Hollow leans toward it."
               "\"There,\" says Bunbuku, quite relieved. \"I knew a belly would do it.\" Poko holds the closing parenthesis: )")
    (add-story :bracket-done "The Open Parenthesis"
               "The last cluster is restored. Far to the south-east, something vast turns over in its ink."
               "The Serpent knows you hold the closing parenthesis. Its den is open, past the shell field. Eight mouths. One closing parenthesis.")
    (add-story :kakko-intro "Yamata-no-Kakko"
               "The ground opens, and the Serpent rises: eight necks, eight mouths, every one a question it never finishes."
               "\"Wear them down until they gape,\" says Cho. \"Then SEAL them. Do not stop to be frightened. Dodge the bite, slash the blots from the air.\"")
    (add-story :ending "The Sentence Is Whole"
               "The eighth mouth shuts with a small, polite click. The Serpent comes apart into letters, and the letters drift home to the hills."
               "Poko lifts the closing parenthesis toward the sky, and the Moon Scribe, at last, closes the sentence: )"
               "The Hollow wakes. Lanterns hum. Trees bloom without being asked. Bunbuku announces that he is a teapot again and demands tea."
               "Cho folds into a footnote at the foot of the sky. \"The end,\" she writes. Then, because she is a moth: \"For now.\"")

    ;; ---- characters ----------------------------------------------------------------------------------------------
    (add-npc :id :bunbuku :name "Bunbuku" :kind :bunbuku :pos (v3 5.0 0.0 3.0) :dialogue #'bunbuku-talk :shop t)
    (add-npc :id :ume :name "Ume" :kind :ume :pos (v3 -8.0 0.0 7.5) :dialogue #'ume-talk)

    ;; ---- the shop: praise for strength, mon for supplies --------------------------------------------------------------
    (add-offer :id :heart :label "Heart of the Hollow" :doc "+2 maximum hearts, and heals them." :currency :praise
               :price (price-by-purchase 3 4 6) :limit 3
               :effect (lambda (h) (hero-with h :max-hp (+ (hero-max-hp h) 2) :hp (+ (hero-hp h) 2))))
    (add-offer :id :inkwell :label "Deep Inkwell" :doc "+2 maximum ink, and fills it." :currency :praise
               :price (price-by-purchase 3 4 6) :limit 3
               :effect (lambda (h) (hero-with h :max-ink (+ (hero-max-ink h) 2) :ink (float (+ (hero-max-ink h) 2) 1.0))))
    (add-offer :id :claws :label "Sharpened Claws" :doc "+1 damage with claws and spells." :currency :praise
               :price (price-by-purchase 5 8) :limit 2
               :effect (lambda (h) (hero-with h :might (1+ (hero-might h)))))
    (add-offer :id :rice :label "Rice Ball" :doc "Goes in your bag (up to 9). Press Q to eat one: every heart is restored." :currency :mon :price 15 :limit 99
               :held #'hero-rice :cap 9 :effect (lambda (h) (hero-with h :rice (1+ (hero-rice h)))))
    (add-offer :id :ink-pot :label "Pot of Ink" :doc "Goes in your bag (up to 9). Press Z to tip one over the brush: it is full again." :currency :mon :price 8 :limit 99
               :held #'hero-pots :cap 9 :effect (lambda (h) (hero-with h :pots (1+ (hero-pots h)))))

    ;; ---- scraps of lore lying in the valley (each is worth a point of praise) ----------------------------------------------
    ;; Distributed, actual collectible historical pages. They enter the
    ;; journal only on discovery, exactly like the other fragments.
    (compose-installers
     (loop for (id title body) in +animal-history+
           for pos in (list (v3 6.0 0 10.2) (v3 -304.0 0 -91.0)
                            (v3 181.0 0 -306.0) (v3 316.0 0 96.0))
           collect (add-fragment :id id :title title :text body :pos pos)))
    (add-fragment :id :margin-note :title "Margin Note" :pos (v3 12.0 0.0 10.0)
                  :text "Day one: the hills. They came out too round, so I made them rounder and called it a style. - the Moon Scribe")
    (add-fragment :id :burnt-page :title "A Burnt Page" :pos (v3 -18.0 0.0 8.0)
                  :text "Parentheses come in pairs, like tanuki and mischief. Never leave one of them alone.")
    (add-fragment :id :receipt :title "Bunbuku's Receipt" :pos (v3 -14.0 0.0 22.0)
                  :text "RECEIVED: one closing parenthesis, for safekeeping. I shall hide it where nobody checks: inside a teapot. Signed, B.")
    (add-fragment :id :grammar :title "The Serpent's Grammar" :pos (v3 48.0 0.0 -18.0)
                  :text "Yamata-no-Kakko has no verbs, only openings. Each head asks a question it can never finish.")
    (add-fragment :id :drawing :title "A Child's Drawing" :pos (v3 22.0 0.0 38.0)
                  :text "A tanuki with an enormous belly and an enormous smile. On the back, in crayon: when in doubt, drum.")
    (add-fragment :id :imps :title "Imps: a Field Guide" :pos (v3 28.0 0.0 -8.0)
                  :text "They lunge where you WERE, not where you are. Be somewhere else. Ink pools where they fall.")
    (add-fragment :id :shells :title "Shellback Notes" :pos (v3 68.0 0.0 -20.0)
                  :text "A closed bracket is armour. A belly drum rattles it open, and moonlight goes straight through.")
    (add-fragment :id :dash-note :title "A Field Note on Dashes" :pos (v3 -30.0 0.0 46.0)
                  :text "It runs at where you were standing when it began. Stand somewhere else, ideally behind a tree. They are much softer afterwards.")
    (add-fragment :id :ampersand-note :title "The Ampersand's Complaint" :pos (v3 20.0 0.0 52.0)
                  :text "I only wanted to add one more thing. - the Ampersand, on being asked to stop")
    (add-fragment :id :last-line :title "The Last Line" :pos (v3 -38.0 0.0 -34.0)
                  :text "...and the Hollow slept, and the moon kept the quote open until someone came to answer it.")

    ;; ---- withered trees: BLOOM them for praise ------------------------------------------------------------------------------
    (compose-installers
     (loop for (x z) in '((-16.0 -14.0) (2.0 -24.0) (26.0 -26.0) (44.0 6.0) (-44.0 34.0)
                          (-52.0 -30.0) (8.0 40.0) (-10.0 48.0) (74.0 14.0) (62.0 -34.0))
           collect (add-placement :withered x z)))

    ;; ---- ink rings --------------------------------------------------------------------------------------------------------------------
    (add-encounter :id :ink-ring-1 :title "The Imp Ring" :pos (v3 16.0 0.0 -20.0) :radius 9.0
                   :waves '(((:imp . 2)) ((:imp . 3))) :requires-flags '(:met-bunbuku)
                   :mon 14 :praise 1 :heal 3 :intro :ring-intro)
    (add-encounter :id :ink-ring-2 :title "The Lantern Ring" :pos (v3 -40.0 0.0 -8.0) :radius 10.0
                   :waves '(((:imp . 2) (:spitter . 1)) ((:imp . 3) (:spitter . 1))) :requires '(:lantern-court)
                   :mon 20 :praise 1 :heal 3)
    (add-encounter :id :ink-ring-3 :title "The Shell Field" :pos (v3 58.0 0.0 -6.0) :radius 10.0
                   :waves '(((:shell . 1) (:imp . 2)) ((:shell . 2) (:spitter . 1))) :requires '(:stone-garden)
                   :mon 26 :praise 2 :heal 4)
    (add-encounter :id :ink-ring-4 :title "The Moon Ring" :pos (v3 -34.0 0.0 -56.0) :radius 11.0
                   :waves '(((:imp . 3) (:spitter . 1)) ((:shell . 1) (:spitter . 2)) ((:shell . 2) (:imp . 3)))
                   :requires '(:moon-pool) :mon 34 :praise 2 :heal 5)
    (add-encounter :id :ink-ring-5 :title "The Long Stroke" :pos (v3 -52.0 0.0 44.0) :radius 10.0
                   :waves '(((:dash . 1) (:imp . 2)) ((:dash . 2)))
                   :requires '(:stone-garden) :mon 30 :praise 2 :heal 4 :intro :dash-intro)
    (add-encounter :id :ink-ring-6 :title "The Margin Ring" :pos (v3 38.0 0.0 56.0) :radius 11.0
                   :waves '(((:ampersand . 1)) ((:ampersand . 1) (:dash . 1)) ((:ampersand . 2) (:shell . 1)))
                   :requires '(:moon-pool) :mon 40 :praise 2 :heal 5 :intro :ampersand-intro)
    (add-encounter :id :kakko-den :title "Yamata-no-Kakko" :pos (v3 64.0 0.0 -60.0) :radius 15.0
                   :waves '(((:head . 3)) ((:head . 3)) ((:head . 2)))
                   :requires '(:blight-heart) :requires-flags '(:ring-freed)
                   :mon 100 :praise 3 :heal 8 :intro :kakko-intro :clear :ending :finale t)

    ;; ---- objectives (Cho reads out the first unfinished main one when you press H) ----------------------------------------
    (add-quest :id :meet-bunbuku :title "Meet the teapot elder"
               :done (lambda (w s) (declare (ignore s)) (world-flag w :met-bunbuku))
               :at '(5.0 3.0)
               :text "The old teapot sits in the stone circle, right where you started. Walk up to him and press ENTER.")
    (add-quest :id :first-cast :title "Cast your first spell"
               :done (lambda (w s) (declare (ignore s)) (plusp (world-flag w :casts 0)))
               :text "Press E to open the mandala. Pick LIGHT, then ALL-LANTERNS, then SPACE to cast.")
    (add-quest :id :ink-ring-1 :title "Clear the Imp Ring"
               :done (lambda (w s) (declare (ignore s)) (world-flag w (list :cleared :ink-ring-1)))
               :at '(16.0 -20.0)
               :text "An ink ring lies east and a little south of the circle. Step inside. F claws, C rolls, V drums.")
    (add-quest :id :lantern-court :title "Restore the Lantern Court"
               :done (lambda (w s) (declare (ignore w)) (shrine-done-p s :lantern-court))
               :at '(-30.0 18.0)
               :text "The Lantern Court is north-west. Light every lantern with (light (all-lanterns)).")
    (add-quest :id :stone-garden :title "Restore the Stone Garden"
               :done (lambda (w s) (declare (ignore w)) (shrine-done-p s :stone-garden))
               :at '(30.0 20.0)
               :text "East of the circle. SHOVE pushes a stone one step east and stops at a plinth: (repeat 3 (shove (all-stones))).")
    (add-quest :id :ink-ring-3 :title "Clear the Shell Field"
               :done (lambda (w s) (declare (ignore s)) (world-flag w (list :cleared :ink-ring-3)))
               :at '(58.0 -6.0)
               :text "Shellbacks hide behind their guard. Drum (V) to crack it, or cast (strike (nearest-shell)).")
    (add-quest :id :moon-pool :title "Restore the Moon Pool"
               :done (lambda (w s) (declare (ignore w)) (shrine-done-p s :moon-pool))
               :at '(-8.0 -38.0)
               :text "South, past the ink. The far shore is out of reach: wrap a spell in LEAF and ECHO it from the pool.")
    (add-quest :id :free-ring :title "Free the closing parenthesis"
               :done (lambda (w s) (declare (ignore s)) (world-flag w :ring-freed))
               :at '(5.0 3.0)
               :text "Go back to Bunbuku and drum his belly (V) while standing close. He said not to be gentle.")
    (add-quest :id :blight-heart :title "Restore the Open Parenthesis"
               :done (lambda (w s) (declare (ignore w)) (shrine-done-p s :blight-heart))
               :at '(36.0 -40.0)
               :text "South-east. Two clusters, one across the water. DEFWORD teaches the moon your own verb.")
    (add-quest :id :kakko :title "Close the Serpent's eight mouths"
               :done (lambda (w s) (declare (ignore s)) (world-flag w :won))
               :at '(64.0 -60.0)
               :text "The den is beyond the Shell Field. Wear each head down until it gapes, then (seal nearest-gaping).")
    (add-quest :id :bloom-trees :title "Wake every withered tree" :side t
               :done (lambda (w s) (declare (ignore s)) (let ((trees (withered-trees w))) (and trees (every (lambda (e) (entity-prop e :bloom)) trees))))
               :text "Grey trees stand around the valley. (bloom (nearest-tree)) from nearby. Each one pays praise.")
    (add-quest :id :fragments :title "Find ten scraps of the Scribe's writing" :side t
               :done (lambda (w s) (declare (ignore s)) (>= (length (world-found w)) 10))
               :text "Little glowing scrolls lie in the grass. Walk over one and press ENTER. The journal (J) keeps them.")
    (add-quest :id :ink-ring-2 :title "Clear the Lantern Ring" :side t
               :done (lambda (w s) (declare (ignore s)) (world-flag w (list :cleared :ink-ring-2)))
               :at '(-40.0 -8.0)
               :text "West of the circle, an ink ring waits: imps and a spitter. Slash blots out of the air.")
    (add-quest :id :ink-ring-4 :title "Clear the Moon Ring" :side t
               :done (lambda (w s) (declare (ignore s)) (world-flag w (list :cleared :ink-ring-4)))
               :at '(-34.0 -56.0)
               :text "South-west, past the Moon Pool. Three waves. Bring rice balls and a full inkwell.")

    (add-quest :id :ink-ring-5 :title "Clear the Long Stroke" :side t
               :done (lambda (w s) (declare (ignore s)) (world-flag w (list :cleared :ink-ring-5)))
               :at '(-52.0 44.0)
               :text "North-west, beyond the Lantern Court. A Dash paws the ground before it runs: roll aside, and let it meet a tree.")
    (add-quest :id :ink-ring-6 :title "Clear the Margin Ring" :side t
               :done (lambda (w s) (declare (ignore s)) (world-flag w (list :cleared :ink-ring-6)))
               :at '(38.0 56.0)
               :text "North-east, past the Stone Garden. Strike the Ampersand first: the imps it called dissolve when it falls.")

    ;; ---- hooks ----------------------------------------------------------------------------------------------------------------------
    (add-hook :shrine-solved
              (lambda (world shrine)
                (declare (ignore world))
                (let ((story (getf '(:lantern-court :court-done :stone-garden :garden-done :moon-pool :pool-done :blight-heart :bracket-done)
                                   (shrine-id shrine))))
                  (append (list (list :praise-once (list :shrine (shrine-id shrine)) 2))
                          (when story (list (list :story story)))))))
    ;; the belly drum frees the parenthesis when struck beside Bunbuku, once the Moon Pool is awake
    (add-hook :drum
              (lambda (world x z)
                (let ((b (first (world-of-kind world :bunbuku))))
                  (when (and b (world-flag world (list :solved :moon-pool)) (not (world-flag world :ring-freed))
                             (< (xz-distance (entity-pos b) (v3 x 0.0 z)) 6.5))
                    (list (list :flag :ring-freed t) (list :set-prop (entity-id b) :open t) (list :story :ring-freed)
                          (list :praise-once :ring-freed 3) (list :shake 0.9)
                          (list :note "BONG! The closing parenthesis is free."))))))))
