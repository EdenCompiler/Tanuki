;;;; demo.lisp — The Lantern Accord, a self-contained opening chapter.
;;;; All progression is explicit world data, checked by real quests/actions.
(in-package :tanuki)

(defun demo-p (world) (world-flag world :demo-campaign))
(defun demo-cleared-p (world) (world-flag world '(:cleared :demo-loose-bracket)))
(defun demo-road-point () (village-world-point (village-by-id :sunreed) 0.0 -76.0))
(defun demo-npc-target (id)
  (lambda (w)
    (let ((e (find id (world-entity-list w) :key (lambda (e) (entity-prop e :npc)))))
      (when e (list (v3-x (entity-pos e)) (v3-z (entity-pos e)))))))
(defun demo-tale-target (w)
  (let ((e (find :petalbrook-tale (world-of-kind w :fragment) :key (lambda (e) (entity-prop e :frag)))))
    (if e (list (v3-x (entity-pos e)) (v3-z (entity-pos e))) '(-310.0 -100.0))))
(defun demo-flag-goal (flag)
  (lambda (w solved) (declare (ignore solved)) (world-flag w flag)))

(defparameter +demo-quests+
  (list
   (make-quest :id :demo-meet :title "1/7   Meet Bunbuku"
     :done (demo-flag-goal :demo-met) :at '(5.0 3.0)
     :text "Approach the teapot in the stone circle and press ENTER. WASD moves; SHIFT runs.")
   (make-quest :id :demo-light :title "2/7   Relight the Lantern Court"
     :done (lambda (w s) (declare (ignore w)) (member :lantern-court s))
     :at '(-30.0 18.0)
     :text "Follow the gold marker to the Lantern Court. Press F1 to inspect the three-light recipe, SPACE to cast; or use quick cast 1. All three lanterns must light.")
   (make-quest :id :demo-tale :title "3/7   Find Petalbrook's lost tale"
     :done (lambda (w s) (declare (ignore s)) (member :petalbrook-tale (world-found w)))
     :at #'demo-tale-target
     :text "M opens the map. Choose Petalbrook's invited waystone and press ENTER. Walk over the glowing paper near its square. The gold marker shows the paper.")
   (make-quest :id :demo-animals :title "4/7   Hear the lanternmakers"
     :done (demo-flag-goal :demo-petal) :at (demo-npc-target :petalbrook-keeper)
     :text "Find Momo, the fox keeper of Petalbrook. Return the tale and hear what happened to the trade lantern.")
   (make-quest :id :demo-humans :title "5/7   Speak with Sunreed's keeper"
     :done (demo-flag-goal :demo-sun) :at (demo-npc-target :sunreed-keeper)
     :text "Use M to travel to Sunreed's invited waystone. Follow the moving gold marker to Azri, the human keeper. Talk before using magic in the streets.")
   (make-quest :id :demo-road-fight :title "6/7   Defeat the Loose Parenthesis"
     :done (lambda (w s) (declare (ignore s)) (demo-cleared-p w))
     :at (let ((p (demo-road-point))) (list (v3-x p) (v3-z p)))
     :text "Follow the southbound trade road beyond the gate. Fight the ink raiders with F, C, V or 2 (STRIKE). When the parenthesis head gapes, cast 3 (SEAL). Q heals, Z refills ink.")
   (make-quest :id :demo-peace :title "7/7   Return the trade lantern"
     :done (demo-flag-goal :demo-complete) :at (demo-npc-target :sunreed-keeper)
     :text "Return to Sunreed's keeper. Recovering the stolen lantern is proof that both peoples were deceived.")))

(defun demo-waystone-p (world id)
  ;; Invitations grant travel without pretending the village has been visited.
  (and (demo-p world)
       (case id (:petalbrook (world-flag world :demo-lantern))
                (:sunreed (world-flag world :demo-petal)))))
(defun demo-arena-id-p (id) (eq id :demo-loose-bracket))
(defun demo-quest-progress (world solved)
  (count-if (lambda (q) (funcall (quest-done q) world solved)) +demo-quests+))

(defun demo-supplies (world fx)
  (declare (ignore fx))
  (world-hero-update world
    (lambda (h) (hero-with h :rice (max 2 (hero-rice h)) :pots (max 5 (hero-pots h))
                           :hp (hero-max-hp h) :ink (float (hero-max-ink h) 1f0)))))

(defun demo-talk (world solved nid)
  "A handled conversation returns four values: handled, lines, effects and shop.
   All other villagers retain their generated dialogue and schedules."
  (unless (demo-p world) (return-from demo-talk nil))
  (let ((name (if (eq nid :bunbuku) "Bunbuku" (resident-name (resident-of nid)))))
    (cond
      ((eq nid :bunbuku)
       (if (world-flag world :demo-met)
           (values t (list (list name "The Court will guide you. Follow the gold mark, young one.")
                           (list name "If you need supplies, I can spare some tea and rice.")) nil t)
           (values t
             (list (list name "Poko! There was a light on the trade road last night. This morning it has vanished, and the valley's lanterns have forgotten how to burn.")
                   (list "Cho" "The humans blame animal magic. Petalbrook blames the humans. Someone is writing that quarrel into the world.")
                   (list name "First, bring back the light. I drew a recipe in your spellbook: press F1 to read it, or 1 to cast it. You need all three lanterns alight.")
                   (list "Poko" "I'll find the truth. A sentence is better with both sides in it."))
             '((:flag :demo-met t) (:demo-supplies) (:note "The Lantern Accord begins.")) nil)))
      ((and (eq nid :petalbrook-keeper) (world-flag world :demo-met) (member :lantern-court solved)
            (not (world-flag world :demo-petal)))
       (if (member :petalbrook-tale (world-found world))
           (values t
             (list (list name "You found our lost tale! Blossoms guide the travelers; each year we lend Sunreed a lantern so their caravans find the pass.")
                   (list name "Our courier saw something with a mouth like an unfinished ring. But Sunreed thinks we stole the light. Take this tale to Azri.")
                   (list name "The tale also teaches RIME. DRENCH a foe, then RIME freezes it. SHATTER breaks the ice. Look in your Glyphs journal.")
                   (list "Cho" "The old story says humans and animals once kept the road together. Sunreed has offered a waystone; open your map with M."))
             (list '(:flag :demo-petal t) (list :flag (list :known-resident nid) t)
                   '(:reputation :petalbrook 16) '(:gain :praise 2) '(:gain :mon 12)) nil)
           (values t (list (list name "Our courier lost a tale in the square. Find the glowing page; it explains why the lantern matters.")) nil nil)))
      ((and (eq nid :sunreed-keeper) (world-flag world :demo-petal)
            (not (world-flag world :demo-sun)))
       (values t
         (list (list name "An animal with a spellbook. My grandmother lost a granary to magic. Please, don't open your brush in the streets.")
               (list "Poko" "The lanternmakers lent you their light. Their courier saw an unfinished ring take it.")
               (list name "Then prove it. Something prowls the trade road past the southern gate. Defend the road, away from our houses.")
               (list "Cho" "I found a closing glyph on the old page. Wear the creature down until it gapes, then cast SEAL with 3. STRIKE is on 2. Keep some ink for the last word.")
               (list name "Use MONSOON on the raiders, then SURGE to conduct through them. I marked two empty pages of your book."))
         (list '(:flag :demo-sun t) (list :flag (list :known-resident nid) t)
               '(:reputation :sunreed 8) '(:demo-supplies) '(:note "The Loose Parenthesis waits beyond Sunreed's gate.")) nil))
      ((and (eq nid :sunreed-keeper) (world-flag world :demo-sun)
            (not (world-flag world :demo-complete)))
       (if (demo-cleared-p world)
           (values t
             (list (list name "Our lantern! And the soot on it is ink, not the smoke of a fire. Petalbrook was telling the truth.")
                   (list "Poko" "Please light the road together again. I don't think either village should walk in the dark.")
                   (list name "Agreed. I'll send a caravan of grain and a letter of apology. You have a home at our hearth, little magician.")
                   (list "Cho" "One small line healed. But what wrote the creature into the road? The Moon is still missing its closing parenthesis."))
             '((:flag :demo-complete t) (:reputation :sunreed 28) (:reputation :petalbrook 12)
               (:gain :praise 3) (:gain :mon 30) (:demo-accord)) nil)
           (values t (list (list name "The gate leads to the trade road. Bring back the light when the ring is silent.")) nil nil)))
      (t nil))))

(define-model accord-lantern (clock)
  (part stone :mesh :sculptor-stone-base :surface :stone :scale (1.5 1.1 1.5) :color (rgb 1 1 1))
  (part post :mesh :cylinder :surface :timber :at (0 .24 0) :scale (.17 2.65 .17) :color (rgb .40 .25 .14))
  (part lamp :mesh :egg :surface :paper :at (0 3.20 0) :scale (.52 .56 .52) :color (rgb 1 .82 .40) :emissive 1.6)
  (part cage :mesh :foundry-lantern-cage :surface :timber :at (0 3.20 0) :scale (1.5 1.5 1.5) :color (rgb .66 .42 .18))
  (part blossom :mesh :foundry-lotus :surface :glaze :at (0 2.53 0) :scale (1.6 1.6 1.6) :color (rgb .91 .51 .57))
  (part sun :mesh :sculptor-lantern-cap :surface :glaze :at (0 3.75 0) :scale (1.5 1.5 1.5) :color (rgb 1 .80 .35))
  (part light-ring :mesh :ring :material :glow :at (0 .10 0) :scale (2.2 1 2.2) :color (rgb 1 .78 .36) :emissive (+ .8 (* .2 (sin clock)))))

(defun demo-accord-effect (world fx)
  (declare (ignore fx))
  (let* ((p (demo-road-point)) (v (village-by-id :sunreed))
         (w (world-add-zone (world-add-zone world (v3-x p) (v3-z p) 24.0) (third v) (fourth v) 62.0))
         (w (world-add w :accord-lantern (village-world-point v 4.5 1.0) :yaw (village-yaw v))))
    (world-flourish (world-flourish w :pillar (third v) (fourth v) :size 3.5 :life 3.0 :hue :gold)
                    :shock (third v) (fourth v) :lift .4 :size 22.0 :life 2.5 :hue :gold)))

(defparameter +demo-mod+
  (define-mod lantern-accord (:author "Dev" :version "1.0" :requires (frontier combat lore)
                              :doc "A guided demo chapter: recover the trade lantern and reconcile two villages.")
    (add-story :demo-intro "The Lantern Accord"
      "Every spring, the animal lanternmakers of Petalbrook lend a single moon lantern to the human caravan village of Sunreed. Its light keeps the trade road safe."
      "Tonight the lantern is gone. The humans fear animal spells, and the animals remember human axes and traps. Ink stains the empty lantern hook."
      "Poko wakes beneath the Moon Scribe's tree. Cho flutters in his ear: 'Somebody has left a sentence open. Let's find out who.'")
    (add-story :demo-court "A road of light"
      "The three lanterns wake. A golden thread briefly runs between them, pointing west towards Petalbrook."
      "Cho reads the thread: 'The old trade lantern can be found if we listen to both villages.' Petalbrook's waystone answers your brush. Press M to travel.")
    (add-story :demo-boss "The Loose Parenthesis"
      "The stolen lantern hangs in a knot of black ink. A creature falls from the blot, then the road closes around you."
      "Cho: 'A fragment of Yamata-no-Kakko! First silence the raiders. When its mouth gapes, use SEAL. Don't let it finish its question.'")
    (add-story :demo-boss-win "The recovered light"
      "The mouth closes with a gentle click. Black ink drips upwards, becoming sparks. A small lantern drops into Poko's paws."
      "It bears two signatures: a blossom and a sun. Take it back to Sunreed. Neither village wrote this monster.")
    (add-story :demo-ending "The Lantern Accord"
      "At dusk, Sunreed's caravans hang Petalbrook's lantern at the gate. For the first time in years, both peoples share its light."
      "The road opens. Poko looks back and sees the ink turn into a tiny closing parenthesis. Cho whispers: 'One chapter has an ending. The whole valley is still waiting.'"
      "Far above the clouds, eight voices answer the missing Moon Scribe. The next page is unwritten. Thank you for playing Tanuki and the Quoted Moon.")
    (add-model :accord-lantern (lambda (e root time since) (declare (ignore e since)) (accord-lantern root time)))
    (add-effect :demo-supplies #'demo-supplies)
    (add-effect :demo-accord #'demo-accord-effect)
    (add-encounter :id :demo-loose-bracket :title "The Loose Parenthesis" :pos (demo-road-point) :radius 12.0
                   :waves '(((:imp . 2)) ((:head . 1))) :requires-flags '(:demo-sun)
                   :mon 20 :praise 2 :heal 8 :intro :demo-boss :clear :demo-boss-win)))

(defun demo-start (g &optional (difficulty :normal))
  "A fresh demo has its own flags and spellbook; the full adventure is intact."
  (let* ((g (game-reset g :difficulty difficulty :intro nil))
         (w (world-set-flag (game-world g) :demo-campaign t))
         (enc (registry-encounter (game-registry g) :demo-loose-bracket))
         (w (world-add w :arena (encounter-pos enc) :encounter (encounter-id enc) :state :idle :wave 0 :radius (encounter-radius enc)))
         (w (book-put (book-put w 1 (form-tokens '(:seq (:light :nearest-lantern) (:light :nearest-lantern) (:light :nearest-lantern))))
                      2 (form-tokens '(:strike :nearest-foe)))))
    (open-story (game-with g :world w) :demo-intro)))

(defun demo-tick (g)
  "The tiny state machine observes completed play; no quest is awarded for travel alone."
  (let ((w (game-world g)))
    (cond ((not (demo-p w)) g)
          ((and (world-flag w :demo-met) (member :lantern-court (game-solved g)) (not (world-flag w :demo-lantern)))
           (game-with g :world (world-set-flag w :demo-lantern t)))
          ((and (world-flag w :demo-sun) (not (world-flag w :demo-close-taught)))
           (let ((learned (book-put (world-set-flag w :demo-close-taught t) 3 (form-tokens '(:seal :nearest-gaping)))))
             (unless (book-slot learned 4) (setf learned (book-put learned 4 (form-tokens '(:monsoon :nearest-foe)))))
             (unless (book-slot learned 5) (setf learned (book-put learned 5 (form-tokens '(:surge :nearest-foe)))))
             (game-with g :world learned)))
          ((and (world-flag w :demo-complete) (not (world-flag w :demo-ending-seen)) (eq (game-mode g) :explore))
           (game-request (open-story (game-with g :world (world-set-flag w :demo-ending-seen t)) :demo-ending) '(:save :auto)))
          (t g))))

(defun demo-respawn-position (g)
  (when (and (demo-p (game-world g)) (world-flag (game-world g) :demo-sun))
    (let* ((p (village-world-point (village-by-id :sunreed) 0.0 -57.0))
           (x (v3-x p)) (z (v3-z p)))
      (v3 x (terrain-height (game-terrain g) x z) z))))
