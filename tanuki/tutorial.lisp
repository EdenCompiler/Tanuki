;;;; tutorial.lisp — the training grove: a tutorial that watches what you do.
;;;;
;;;; The lessons below are plain data (ADD-LESSON, MAKE-LESSON-STEP), the same way a mod would write its own. A lesson is a
;;;; list of steps; each step says what to do (TEXT, the KEYS to press, perhaps a RECIPE spell to draw and a glowing
;;;; POINT to walk to) and carries one function, DONE, that is asked after every frame whether the player has really done it:
;;;;
;;;;     (done game mark) -> boolean       MARK is the game as it was when the step began
;;;;
;;;; Because a game is an immutable value, "did the claws swing?" is just "do the counters now exceed the counters in
;;;; MARK?" — no event hooks, no flags to forget to reset. The machinery that walks through the lessons is in coach.lisp;
;;;; this file only says what they are, and gives the grove its scarecrow.
;;;;
;;;; Practice things are put out on the grass around the stone circle when a lesson starts (PROPS: kind x z), tagged
;;;; :practice, and swept away when it ends.

(in-package :tanuki)

;;; --- Questions a step's test may ask ---------------------------------------------------------------------------------

(defun practice-things (g kind)
  "The practice things of KIND that the current lesson has put out."
  (remove-if-not (lambda (e) (and (eq (entity-kind e) kind) (entity-prop e :practice))) (world-entity-list (game-world g))))

(defun practice-thing (g kind) (first (practice-things g kind)))

(defun grove-distance (g x z) (xz-distance (player-pos (game-player g)) (v3 x 0.0 z)))
(defun tally (g key) (world-flag (game-world g) key 0))
(defun tally-grew-p (g mark key &optional (by 1)) (>= (tally g key) (+ by (tally mark key))))
(defun draft-tokens (g) (editor-tokens (game-editor g)))

(defun lantern-lit-p (g) (some (lambda (e) (entity-prop e :lit)) (practice-things g :lantern)))

(defun lanterns-all-lit-p (g)
  "Is every practice lantern alight?"
  (let ((lanterns (practice-things g :lantern))) (and lanterns (every (lambda (e) (entity-prop e :lit)) lanterns) t)))

(defun stones-home-p (g)
  "Does every practice stone rest on a plinth?"
  (let ((stones (practice-things g :stone)) (world (game-world g)))
    (and stones (every (lambda (s) (plinth-under-p world s)) stones) t)))

(defun said-since-p (g mark text)
  "Has the moon written TEXT on the screen (SAY) since MARK?"
  (let ((now (member text (world-notes (game-world g)) :test #'equal)) (then (member text (world-notes (game-world mark)) :test #'equal)))
    (and now (not then) t)))

(defun roll-in (&rest things)
  "A BEGIN function: practice things appear, each given as (kind x z)."
  (lambda (g)
    (game-with g :world (fold (lambda (world thing) (destructuring-bind (kind x z) thing (values (world-add world kind (v3 x 0.0 z) :practice t))))
                              (game-world g) things))))

(defun scarecrow-hit-since-p (g mark)
  "Has the scarecrow been hurt since MARK? (A blocked blow does not count: only one that got through.)
Compared with the scarecrow in MARK, so it holds in every mode, whether or not the world's clock is running."
  (let ((now (practice-thing g :scarecrow)) (then (practice-thing mark :scarecrow)))
    (and now (/= (entity-prop now :hit-at -10.0) (if then (entity-prop then :hit-at -10.0) -10.0)))))

(defun fixed-point (x z) (lambda (g) (declare (ignore g)) (list x z)))

(defun point-of (kind &key practice)
  "A marker function that stands over the first thing of KIND (a practice thing, or anything in the world)."
  (lambda (g)
    (let ((e (if practice (practice-thing g kind) (first (world-of-kind (game-world g) kind)))))
      (when e (list (v3-x (entity-pos e)) (v3-z (entity-pos e)))))))

(defun fresh-page (g)
  "The mandala's page emptied (the player could take that back with CTRL+Z)."
  (game-with g :editor (editor-clear (game-editor g))))

(defun lantern-reset (g)
  "Both practice lanterns dark again, so a spell has something to light."
  (let ((ids (mapcar #'entity-id (practice-things g :lantern))))
    (game-with g :world (fold (lambda (w id) (world-update w id (lambda (e) (entity-with-prop e :lit nil)))) (game-world g) ids))))

(defun tutorial-refill (g)
  "Lessons supply ink for practicing the more costly sure-hit glyphs."
  (game-with g :world (world-hero-update (game-world g)
                         (lambda (h) (hero-with h :ink (float (hero-max-ink h) 1f0))))))
(defun lantern-reset-and-refill (g) (tutorial-refill (lantern-reset g)))

(defun raise-shield (g)
  "The scarecrow puts its guard up (claws will bounce off)."
  (let ((dummy (practice-thing g :scarecrow)))
    (if dummy
        (game-with g :world (world-update (game-world g) (entity-id dummy) (lambda (e) (entity-with-prop e :shield t))))
        g)))

(defun hurt-the-hero (g)
  (game-with g :world (world-hero-update (game-world g) (lambda (h) (hero-with h :hp 3 :rice (max 1 (hero-rice h)))))))

(defun drain-the-brush (g)
  (game-with g :world (world-hero-update (game-world g) (lambda (h) (hero-with h :ink 0.5 :pots (max 1 (hero-pots h)))))))

(defun toast-says-p (g prefix)
  (and (< (game-time g) (game-toast-until g)) (eql 0 (search prefix (game-toast g)))))

;;; --- The scarecrow -----------------------------------------------------------------------------------------------------

(defun scarecrow-brain (world e pp time dt terrain colliders)
  "A training dummy: it stands there. It wakes from the ink, shakes off a stun, and mends itself when left alone."
  (declare (ignore world pp dt terrain colliders))
  (let ((id (entity-id e)) (max-hp (entity-prop e :max-hp 60)))
    (append (case (foe-phase e)
              (:emerge (when (> (phase-age e time) 0.9) (list (list :phase id :idle time))))
              (:stunned (when (> time (entity-prop e :stun-until 0.0)) (list (list :phase id :idle time))))
              (t nil))
            ;; it mends when left alone, and never dies: a practice dummy must outlast its lesson
            (let ((hp (entity-prop e :hp 0)))
              (when (and (< hp max-hp) (or (< hp 20) (> (- time (entity-prop e :hit-at -10.0)) 2.5)))
                (list (fx-patch id :hp max-hp)))))))

(defparameter +wood+  (rgb 0.45 0.30 0.18))
(defparameter +straw+ (rgb 0.86 0.72 0.40))
(defparameter +patch+ (rgb 0.78 0.25 0.22))

(define-model scarecrow-model (time look shield)
  (:surface :cloth)
  (:let ((fl (* 1.2 (foe-look-flash look))) (st (foe-look-stun look))
         (lean (* -0.35 (foe-look-flash look))) (wobble (* 0.12 st (sin (* time 14.0))))
         (spin (* time 6.0)) (ward (* time 2.5))))
  (part post :at (0 0 0) :rot (lean 0 wobble) :scale (0.11 2.3 0.11) :mesh :cylinder :color +wood+ :corruptible 0.2)
  (part beam :parent post :at (0.95 1.55 0) :rot (0 0 1.5708) :scale (0.08 1.9 0.08) :mesh :cylinder :color +wood+ :corruptible 0.2)
  (part torso :parent post :mesh :egg :at (0 1.35 0) :scale (0.52 0.62 0.40) :color +straw+ :emissive fl :corruptible 0.5)
  (part patch :parent post :at (0.16 1.30 0.38) :scale (0.20 0.20 0.04) :mesh :box :color +patch+ :corruptible 0.4)
  (part head :parent post :at (0 2.25 0) :scale (0.36 0.38 0.36) :color (rgb 0.92 0.82 0.58) :emissive fl :corruptible 0.4)
  (part brim :parent post :at (0 2.50 0) :scale (0.66 1.0 0.66) :mesh :disc :color +wood+ :corruptible 0.3)
  (part hat :parent post :at (0 2.50 0) :scale (0.40 0.42 0.40) :mesh :frustum :color +wood+ :corruptible 0.3)
  (part hat-top :parent post :at (0 2.92 0) :mesh :dome :scale (0.20 0.07 0.20) :color +wood+ :corruptible 0.3)
  (part eye-l :parent post :at (0.12 2.30 0.31) :scale (0.05 0.05 0.04) :color +ink-black+ :corruptible 0.0)
  (part eye-r :parent post :at (-0.12 2.30 0.31) :scale (0.05 0.05 0.04) :color +ink-black+ :corruptible 0.0)
  ;; straw tufts hanging from the sleeves: two blades each, pointing down
  (part hand-l :parent post :at (1.00 1.50 0) :rot (3.1416 0 0) :scale (0.34 0.62 0.34) :mesh :blade :color +straw+ :corruptible 0.4 :sway 0.4 :mirror (hand-r))
  (part hand-l2 :parent post :at (1.10 1.52 0.02) :rot (3.1416 0 0) :scale (0.26 0.50 0.26) :mesh :blade :color +straw+ :corruptible 0.4 :sway 0.4 :mirror (hand-r2))
  ;; the guard: four gold lights circling its chest, only while it is up (seen the same from every side)
  (part ward-a :at ((* 0.85 (cos ward)) (+ 1.35 (* 0.06 (sin (* 3.0 time)))) (* 0.85 (sin ward))) :scale (0.12 0.12 0.12) :color +gold+ :emissive 2.2 :material :glow :corruptible 0.0 :when (> shield 0.5))
  (part ward-b :at ((* 0.85 (cos (+ ward 1.571))) (+ 1.35 (* 0.06 (sin (* 3.0 time)))) (* 0.85 (sin (+ ward 1.571)))) :scale (0.12 0.12 0.12) :color +gold+ :emissive 2.2 :material :glow :corruptible 0.0 :when (> shield 0.5))
  (part ward-c :at ((* 0.85 (cos (+ ward 3.142))) (+ 1.35 (* 0.06 (sin (* 3.0 time)))) (* 0.85 (sin (+ ward 3.142)))) :scale (0.12 0.12 0.12) :color +gold+ :emissive 2.2 :material :glow :corruptible 0.0 :when (> shield 0.5))
  (part ward-d :at ((* 0.85 (cos (+ ward 4.712))) (+ 1.35 (* 0.06 (sin (* 3.0 time)))) (* 0.85 (sin (+ ward 4.712)))) :scale (0.12 0.12 0.12) :color +gold+ :emissive 2.2 :material :glow :corruptible 0.0 :when (> shield 0.5))
  ;; stars circle its head when it is stunned
  (part star-a :at ((* 0.55 (cos spin)) 2.95 (* 0.55 (sin spin))) :scale (0.08 0.08 0.08) :color +gold+ :emissive 2.0 :material :glow :corruptible 0.0 :when (> st 0.5))
  (part star-b :at ((* 0.55 (cos (+ spin 2.09))) 2.95 (* 0.55 (sin (+ spin 2.09)))) :scale (0.08 0.08 0.08) :color +gold+ :emissive 2.0 :material :glow :corruptible 0.0 :when (> st 0.5))
  (part star-c :at ((* 0.55 (cos (+ spin 4.19))) 2.95 (* 0.55 (sin (+ spin 4.19)))) :scale (0.08 0.08 0.08) :color +gold+ :emissive 2.0 :material :glow :corruptible 0.0 :when (> st 0.5)))

;;; --- Spells the lessons ask for ---------------------------------------------------------------------------------------------

(defparameter +light-spell+   '(:open :light :nearest-lantern :close))
(defparameter +blot-spell+    '(:open :light :self :close))
(defparameter +strike-spell+  '(:open :strike :nearest-foe :close))
(defparameter +combined-spell+
  '(:open :seq :open :light :nearest-lantern :close :open :strike :nearest-foe :close :close))

(defparameter +double-word+ '(:open :defword :double :open :n :close :open :* :n 2 :close :close)
  "(defword double (n) (* n 2)): a word of one's own, its name and its parameter made up on the spot.")
(defparameter +say-double+ '(:open :say :open :double 4 :close :close))

(defparameter +grove-lanterns+ '((:lantern -5.0 1.0) (:lantern -5.0 5.0)))

;;; the primer's spells
(defparameter +light-all+  '(:open :map :light :all-lanterns :close))
(defparameter +shove-all+  '(:open :repeat 3 :open :shove :all-stones :close :close))
(defparameter +west-twice+ '(:open :repeat 2 :open :west :all-stones :close :close))
(defparameter +leaf-spell+ '(:open :leaf :open :light :nearest-lantern :close :close))
(defparameter +echo-spell+ '(:open :echo :open :leaf :open :light :nearest-lantern :close :close :close))
(defparameter +echo-all+   '(:open :echo :open :leaf :open :map :light :all-lanterns :close :close :close :close))
(defparameter +say-sum+    '(:open :say :open :+ 2 3 :close :close))
(defparameter +say-nested+ '(:open :say :open :* :open :+ 1 2 :close 4 :close :close))
(defparameter +say-square+ '(:open :let :x 6 :open :say :open :* :x :x :close :close :close))
(defparameter +say-count+  '(:open :say :open :count :all-lanterns :close :close))
(defparameter +if-many+    '(:open :if :open :> :open :count :all-lanterns :close 1 :close :open :map :light :all-lanterns :close :open :say 0 :close :close))
(defparameter +tend-word+  '(:open :defword :tend :open :close :open :map :light :all-lanterns :close :close))
(defparameter +tend-here+  '(:open :tend :close))
(defparameter +tend-across+ '(:open :echo :open :leaf :open :tend :close :close :close))
(defparameter +tend-both+  '(:open :seq :open :tend :close :open :echo :open :leaf :open :tend :close :close :close :close))

;; the pool is nine paces ahead of where the tanuki stands (0, 3) and the far lanterns lie beyond it: out of her reach (14 paces), within the pool's
;; (so are the two near lanterns of lesson 10, at (-5, 1) and (-5, 5))
(defparameter +primer-pool+ '((:pool 0.0 12.0)))
(defparameter +primer-lanterns-far+ '((:lantern 0.0 23.0) (:lantern 4.0 21.0)))

;;; --- The lessons -------------------------------------------------------------------------------------------------------------

(defparameter +tutorial-mod+
  (define-mod tutorial (:author "Dev" :version "1.0" :requires (core combat creatures lore)
                        :doc "The training grove: ten lessons that wait for you to really do each thing, and a scarecrow to practise on.")
    (add-foe :kind :scarecrow :title "Scarecrow" :hp 60 :speed 0.0 :radius 0.7 :aggro 0.0 :mon 0 :ink-chance 0.0 :heart-chance 0.0
             :poise t :hidden t :brain #'scarecrow-brain
             :lore "A straw dummy the village children hit with sticks. It forgives everything, and mends itself when nobody is looking.")
    (add-model :scarecrow (lambda (e root time since) (declare (ignore since))
                            (let ((look (foe-look e)))
                              (scarecrow-model (foe-root root look) time look (if (entity-prop e :shield) 1.0 0.0)))))

    ;; ---- 1. first steps --------------------------------------------------------------------------------------------------
    (add-lesson
     :id :first-steps :title "First Steps" :blurb "Look around, walk, run, jump, and say hello to Bunbuku."
     :steps (list
             (make-lesson-step :id :look :text "Turn the camera: hold the LEFT or RIGHT arrow key." :keys '("LEFT" "RIGHT")
                               :cheer "That is the view."
                               :done (lambda (g m) (> (abs (- (rig-yaw (game-rig g)) (rig-yaw (game-rig m)))) 0.8)))
             (make-lesson-step :id :walk :text "Walk to the glowing marker with W A S D. W goes where the camera looks." :keys '("W" "A" "S" "D")
                               :point (fixed-point -4.0 3.0) :cheer "You can walk."
                               :done (lambda (g m) (declare (ignore m)) (< (grove-distance g -4.0 3.0) 2.0)))
             (make-lesson-step :id :run :text "Hold SHIFT while you walk, and the tanuki runs." :keys '("SHIFT" "W")
                               :cheer "Quick paws."
                               :done (lambda (g m) (declare (ignore m)) (> (player-speed-ratio (game-player g)) 1.3)))
             (make-lesson-step :id :jump :text "Press SPACE to jump." :keys '("SPACE") :cheer "Up and over."
                               :done (lambda (g m) (declare (ignore m)) (not (player-grounded (game-player g)))))
             (make-lesson-step :id :talk :text "Walk up to Bunbuku, the teapot with a face, and press ENTER to talk. Keep pressing ENTER to read on."
                               :keys '("ENTER") :point (point-of :bunbuku) :cheer "A teapot of few words."
                               :done (lambda (g m) (declare (ignore m)) (and (eq (game-mode g) :explore) (world-flag (game-world g) :met-bunbuku))))))

    ;; ---- 2. claws and the belly drum ---------------------------------------------------------------------------------------
    (add-lesson
     :id :claws :title "Claws and Belly Drum" :blurb "Fight a scarecrow: claws, combos, rolling, and breaking a shield."
     :props '((:scarecrow -3.0 -2.0))
     :steps (list
             (make-lesson-step :id :approach :text "A scarecrow has risen from the ink. It cannot hurt you. Walk up to it."
                               :point (point-of :scarecrow :practice t) :cheer "Close enough."
                               :done (lambda (g m) (declare (ignore m)) (let ((d (practice-thing g :scarecrow))) (and d (< (grove-distance g (v3-x (entity-pos d)) (v3-z (entity-pos d))) 6.0)))))
             (make-lesson-step :id :claw :text "Swing your claws: press F. Watch its health bar." :keys '("F") :cheer "A scratch."
                               :done (lambda (g m) (tally-grew-p g m :slashes)))
             (make-lesson-step :id :combo :text "Press F three times in a row: claw, claw, then a spinning tail that hits all around." :keys '("F" "F" "F")
                               :cheer "That is a combo."
                               :done (lambda (g m) (declare (ignore m)) (and (eq (player-action (game-player g)) :slash) (= (player-combo (game-player g)) 3))))
             (make-lesson-step :id :roll :text "Roll out of the way with C. You cannot be hit while you roll. Foes crouch before they strike: that is your cue." :keys '("C")
                               :cheer "Smooth."
                               :done (lambda (g m) (declare (ignore m)) (eq (player-action (game-player g)) :roll)))
             (make-lesson-step :id :guard :text "The scarecrow raises a shield. Claws bounce off it (CLANG!). Drum your belly with V to break its guard." :keys '("V")
                               :point (point-of :scarecrow :practice t) :begin #'raise-shield :cheer "Open!"
                               :done (lambda (g m) (declare (ignore m)) (let ((d (practice-thing g :scarecrow))) (and d (eq (foe-phase d) :stunned)))))
             (make-lesson-step :id :open :text "Its guard is down and it is dazed. Quick: claws!" :keys '("F") :cheer "Well struck."
                               :done (lambda (g m) (scarecrow-hit-since-p g m)))))

    ;; ---- 3. glyphcraft ----------------------------------------------------------------------------------------------------------
    (add-lesson
     :id :glyphcraft :title "Glyphcraft" :blurb "Draw spells in the mandala: words, rings, casting, rewinding, ink blots."
     :props (append +grove-lanterns+ '((:scarecrow 4.0 -3.0)))
     :steps (list
             (make-lesson-step :id :stand :text "Spells reach about fourteen paces. Stand between the lanterns and the scarecrow."
                               :point (fixed-point 0.0 3.0) :cheer "Good spot."
                               :done (lambda (g m) (declare (ignore m)) (< (grove-distance g 0.0 3.0) 3.0)))
             (make-lesson-step :id :open :text "Press E to open the mandala. Time stands still while you draw." :keys '("E") :cheer "The world holds its breath."
                               :modes '(:explore :draw :cast)
                               :done (lambda (g m) (declare (ignore m)) (eq (game-mode g) :draw)))
             (make-lesson-step :id :first-spell :text "Draw your first spell. A spell is a ring: a VERB, then what it acts on. Type each glowing word (the search finds it as you type) and press ENTER."
                               :keys '("TYPE" "ENTER") :recipe +light-spell+ :modes '(:explore :draw :cast) :cheer "A sentence with an ending."
                               :done (lambda (g m) (declare (ignore m)) (equal (draft-tokens g) +light-spell+)))
             (make-lesson-step :id :cast :text "Press SPACE to cast it. Moonlight carries the words out, one ring at a time." :keys '("SPACE")
                               :modes '(:explore :draw :cast) :cheer "Let there be light."
                               :done (lambda (g m) (declare (ignore m)) (lantern-lit-p g)))
             (make-lesson-step :id :rewind :text "Changed your mind? BACKSPACE turns the moon back and undoes the spell." :keys '("BKSP")
                               :modes '(:explore :cast) :cheer "As if it never happened."
                               :done (lambda (g m) (tally-grew-p g m :rewinds)))
             (make-lesson-step :id :again :text "The mandala remembers your last spell. Press E, then SPACE, to cast it again." :keys '("E" "SPACE")
                               :modes '(:explore :draw :cast) :cheer "Again, and again."
                               :done (lambda (g m) (declare (ignore m)) (lantern-lit-p g)))
             (make-lesson-step :id :blot-draw :text "Now a mistake, on purpose. Draw (light self) and cast it. You cannot light yourself!"
                               :keys '("E" "SPACE") :recipe +blot-spell+ :modes '(:explore :draw :cast) :cheer "That went wrong, as planned."
                               :done (lambda (g m) (declare (ignore m)) (and (eq (game-mode g) :cast) (main-blotted-p g))))
             (make-lesson-step :id :blot-fix :text "That purple smear is an INK BLOT. The moon offers a way out: R tries again, S skips the broken ring. Press S."
                               :keys '("S") :modes '(:explore :cast) :cheer "Mistakes are only ink."
                               :done (lambda (g m) (declare (ignore m)) (eq (game-mode g) :explore)))
             (make-lesson-step :id :strike :text "Spells cut through armour. The scarecrow's shield stops claws, but not moonlight. Draw (strike nearest-foe) and cast it. It costs 5 ink because it cannot miss. LANCE self costs only 1 ink but follows your camera aim."
                               :keys '("E" "SPACE") :recipe +strike-spell+ :begin (lambda (g) (tutorial-refill (raise-shield g))) :modes '(:explore :draw :cast) :cheer "Straight through."
                               :done (lambda (g m) (scarecrow-hit-since-p g m)))
             (make-lesson-step :id :combine :text "SEQ casts rings one after another. Draw the whole spell: light a lantern, then strike."
                               :keys '("E" "SPACE") :recipe +combined-spell+ :begin #'lantern-reset-and-refill :modes '(:explore :draw :cast) :cheer "Two spells in one breath."
                               :done (lambda (g m) (and (lantern-lit-p g) (scarecrow-hit-since-p g m))))))

    ;; ---- 4. satchel, journal and map ----------------------------------------------------------------------------------------------
    (add-lesson
     :id :satchel :title "Satchel, Journal and Map" :blurb "Rice and ink, asking Cho for help, the journal and the map, the pause menu."
     :steps (list
             (make-lesson-step :id :rice :text "Ouch, you are hurt! Press Q to eat a rice ball from your bag: every heart comes back." :keys '("Q")
                               :begin #'hurt-the-hero :cheer "Much better."
                               :done (lambda (g m) (< (hero-rice (game-hero g)) (hero-rice (game-hero m)))))
             (make-lesson-step :id :ink :text "The brush is nearly dry. Press Z to tip a pot of ink over it." :keys '("Z")
                               :begin #'drain-the-brush :cheer "Full again."
                               :done (lambda (g m) (< (hero-pots (game-hero g)) (hero-pots (game-hero m)))))
             (make-lesson-step :id :hint :text "Lost? Press H and Cho the ink-moth will tell you what to do next." :keys '("H") :cheer "Cho knows."
                               :done (lambda (g m) (and (toast-says-p g "Cho:") (> (game-toast-until g) (game-toast-until m)))))
             (make-lesson-step :id :journal :text "Press J to open the journal: objectives, lore, foes and your ledger." :keys '("J") :modes '(:explore :journal)
                               :cheer "Everything is written down."
                               :done (lambda (g m) (declare (ignore m)) (eq (game-mode g) :journal)))
             (make-lesson-step :id :map :text "LEFT and RIGHT change the tab. Find the MAP: it charts where you have walked and lets you travel to waystones."
                               :keys '("RIGHT") :modes '(:journal) :cheer "The valley, drawn."
                               :done (lambda (g m) (declare (ignore m)) (and (eq (game-mode g) :journal) (= (game-tab g) +map-tab+))))
             (make-lesson-step :id :close :text "Press ESC to close the journal." :keys '("ESC") :modes '(:explore :journal)
                               :done (lambda (g m) (declare (ignore m)) (eq (game-mode g) :explore)))
             (make-lesson-step :id :pause :text "ESC in the valley opens the pause menu: saving, options, controls. Press ESC." :keys '("ESC")
                               :modes '(:explore :menu)
                               :done (lambda (g m) (declare (ignore m)) (eq (game-mode g) :menu)))
             (make-lesson-step :id :resume :text "Press ESC again to go back to the game." :keys '("ESC") :modes '(:explore :menu)
                               :done (lambda (g m) (declare (ignore m)) (eq (game-mode g) :explore)))))

    ;; ---- 5. the spellbook --------------------------------------------------------------------------------------------------------------
    (add-lesson
     :id :spellbook :title "The Spellbook" :blurb "Keep five favourite spells and cast them with a single key."
     :props +grove-lanterns+
     :steps (list
             (make-lesson-step :id :stand :text "Stand between the lanterns again." :point (fixed-point 0.0 3.0) :cheer "Good spot."
                               :done (lambda (g m) (declare (ignore m)) (< (grove-distance g 0.0 3.0) 3.0)))
             (make-lesson-step :id :draw :text "Open the mandala (E) and draw the lantern spell once more. We will keep it."
                               :keys '("E") :recipe +light-spell+ :modes '(:explore :draw) :cheer "Worth keeping."
                               :done (lambda (g m) (declare (ignore m)) (equal (draft-tokens g) +light-spell+)))
             (make-lesson-step :id :save :text "Hold SHIFT and press F1 to write the spell into slot 1 of your spellbook." :keys '("SHIFT" "F1")
                               :modes '(:explore :draw) :cheer "Written in the book."
                               :done (lambda (g m) (declare (ignore m)) (book-slot (game-world g) 1)))
             (make-lesson-step :id :leave :text "Press ESC to put the mandala away." :keys '("ESC") :modes '(:explore :draw)
                               :done (lambda (g m) (declare (ignore m)) (eq (game-mode g) :explore)))
             (make-lesson-step :id :quick :text "Now press 1. The spell in slot 1 casts at once, with no mandala." :keys '("1")
                               :begin #'lantern-reset :modes '(:explore :cast) :cheer "A favourite, one key away."
                               :done (lambda (g m) (declare (ignore m)) (lantern-lit-p g)))))

    ;; ---- 6. the workbench ------------------------------------------------------------------------------------------------------------
    (add-lesson
     :id :workbench :title "The Workbench" :blurb "Walk the cursor through a spell, undo, try it on a ghost world, and teach the moon a word of your own."
     :props +grove-lanterns+
     :steps (list
             (make-lesson-step :id :stand :text "Stand between the lanterns, and open the mandala with E." :point (fixed-point 0.0 3.0) :keys '("E")
                               :cheer "The page is open."
                               :modes '(:explore :draw)
                               :done (lambda (g m) (declare (ignore m)) (and (eq (game-mode g) :draw) (< (grove-distance g 0.0 3.0) 3.0))))
             (make-lesson-step :id :search :text "The palette is a search. Type light and press ENTER; then nearest-lantern and ENTER. Rings close themselves."
                               :keys '("TYPE" "ENTER") :recipe +light-spell+ :modes '(:draw) :cheer "Found by typing."
                               :done (lambda (g m) (declare (ignore m)) (equal (draft-tokens g) +light-spell+)))
             (make-lesson-step :id :cursor :text "The bar in the page is your cursor. Press HOME to send it to the start of the spell." :keys '("HOME")
                               :modes '(:draw) :cheer "Back at the beginning."
                               :done (lambda (g m) (declare (ignore m)) (and (eq (game-mode g) :draw) (zerop (cursor-of (game-editor g))))))
             (make-lesson-step :id :undo :text "Every edit can be taken back: press CTRL+Z." :keys '("CTRL" "Z")
                               :modes '(:draw) :cheer "As if it never happened."
                               :done (lambda (g m) (< (length (draft-tokens g)) (length (draft-tokens m)))))
             (make-lesson-step :id :redo :text "And CTRL+Y does it again." :keys '("CTRL" "Y") :modes '(:draw) :cheer "Redone."
                               :done (lambda (g m) (> (length (draft-tokens g)) (length (draft-tokens m)))))
             (make-lesson-step :id :trial :text "CTRL+T tries the spell on a copy of the world, without casting it. Read what the panel on the right says."
                               :keys '("CTRL" "T") :modes '(:draw) :cheer "A ghost of a spell."
                               :done (lambda (g m) (declare (ignore m)) (and (editor-ghost (game-editor g)) t)))
             (make-lesson-step :id :word :text "Now a word of your own. On a fresh page, draw this. double and n are names you make up: type them and press ENTER."
                               :keys '("TYPE" "ENTER") :recipe +double-word+ :begin #'fresh-page :modes '(:draw) :cheer "The moon is listening."
                               :done (lambda (g m) (declare (ignore m)) (equal (draft-tokens g) +double-word+)))
             (make-lesson-step :id :keep :text "Press CTRL+S to keep the word in your library. It joins every spell from now on, under the MINE tab."
                               :keys '("CTRL" "S") :modes '(:draw) :cheer "Kept."
                               :done (lambda (g m) (declare (ignore m)) (and (assoc :double (library (game-world g))) t)))
             (make-lesson-step :id :use :text "Use it. Draw this, then press SPACE: say writes the answer on the screen."
                               :keys '("TYPE" "SPACE") :recipe +say-double+ :begin #'fresh-page :modes '(:draw :cast) :cheer "Four doubled."
                               :done (lambda (g m) (declare (ignore m)) (and (member "8" (world-notes (game-world g)) :test #'equal) t)))))

    ;; ---- 7-10. the primer: the ideas the shrines ask for, one at a time -----------------------------------------------------
    ;; Lessons 7 to 10 prepare for the puzzles of the valley (FOR names the shrines): Cho points to them when asked for help there.
    ;; They are the PRIMER: lessons played in order stop after the sixth, and the card that ends it offers these.

    ;; ---- 7. many at once -----------------------------------------------------------------------------------------------------
    (add-lesson
     :id :many :primer t :title "Many at Once" :blurb "One word for every lantern, a ring that repeats, and stones that go every way."
     :for '(:lantern-court :stone-garden :reed-court :quiet-bell)
     :props (append +grove-lanterns+ '((:stone -5.0 -4.0) (:plinth -1.0 -4.0) (:stone -5.0 -7.0) (:plinth 1.0 -7.0)))
     :steps (list
             (make-lesson-step :id :stand :text "Stand where the lanterns and the stones are all within reach." :point (fixed-point 0.0 3.0)
                               :cheer "Good spot." :done (lambda (g m) (declare (ignore m)) (< (grove-distance g 0.0 3.0) 3.0)))
             (make-lesson-step :id :map :text "Two lanterns, and one spell for both. ALL-LANTERNS is every lantern in reach, and MAP does a verb to each of them. Draw it and cast it."
                               :keys '("E" "SPACE") :recipe +light-all+ :modes '(:explore :draw :cast) :cheer "Every one at once."
                               :done (lambda (g m) (declare (ignore m)) (lanterns-all-lit-p g)))
             (make-lesson-step :id :repeat :text "These stones want to go east to their plinths. SHOVE pushes one step, REPEAT says it again and again, and a stone stops once it rests on a plinth."
                               :keys '("E" "SPACE") :recipe +shove-all+ :modes '(:explore :draw :cast) :cheer "Home, every stone."
                               :done (lambda (g m) (declare (ignore m)) (stones-home-p g)))
             (make-lesson-step :id :west :text "A new stone has rolled in from the east. SHOVE only goes east: WEST, NORTH and SOUTH go the other ways. Send this one home, west. The stones already home will not move."
                               :keys '("E" "SPACE") :recipe +west-twice+ :begin (roll-in '(:stone 5.0 -3.0) '(:plinth 1.0 -3.0)) :modes '(:explore :draw :cast) :cheer "Four ways, one word each."
                               :done (lambda (g m) (declare (ignore m)) (and (stones-home-p g) (= 3 (length (practice-things g :stone))))))))

    ;; ---- 8. holding a spell --------------------------------------------------------------------------------------------------------
    (add-lesson
     :id :holding :primer t :title "Holding a Spell" :blurb "Leaf and echo: carrying a spell over the water to lanterns you cannot reach."
     :for '(:moon-pool :quote-grove)
     :props (append +primer-pool+ +primer-lanterns-far+)
     :steps (list
             (make-lesson-step :id :stand :text "A moon pool lies to the north, and two lanterns beyond it. Stand here: the pool is in reach, the lanterns are not."
                               :point (fixed-point 0.0 3.0) :cheer "Good spot." :done (lambda (g m) (declare (ignore m)) (< (grove-distance g 0.0 3.0) 3.0)))
             (make-lesson-step :id :reach :text "Try the old spell on the far lanterns: draw it and cast it. Spells reach fourteen paces and no more."
                               :keys '("E" "SPACE") :recipe +light-spell+ :modes '(:explore :draw :cast) :cheer "Too far, as planned."
                               :done (lambda (g m) (declare (ignore m)) (and (eq (game-mode g) :cast) (main-blotted-p g))))
             (make-lesson-step :id :let-go :text "No lantern lies in reach, says the smear, and skipping the ring would only blot again. Press ESC to let the spell go." :keys '("ESC") :modes '(:explore :cast)
                               :cheer "Only ink." :done (lambda (g m) (declare (ignore m)) (eq (game-mode g) :explore)))
             (make-lesson-step :id :leaf :text "A LEAF holds a spell without casting it. Draw this and cast it: nothing happens, and nothing is lost. The spell is only held."
                               :keys '("E" "SPACE") :recipe +leaf-spell+ :modes '(:explore :draw :cast) :cheer "Held in a leaf."
                               :done (lambda (g m) (and (tally-grew-p g m :casts) (equal (draft-tokens g) +leaf-spell+))))
             (make-lesson-step :id :echo :text "Now ECHO: the moon pool takes the leaf across the water and casts it from there, where the lanterns are in reach."
                               :keys '("E" "SPACE") :recipe +echo-spell+ :modes '(:explore :draw :cast) :cheer "Cast from the water."
                               :done (lambda (g m) (declare (ignore m)) (lantern-lit-p g)))
             (make-lesson-step :id :both :text "A leaf holds any spell, even a MAP. Light every lantern on the far shore with one echo."
                               :keys '("E" "SPACE") :recipe +echo-all+ :begin #'lantern-reset :modes '(:explore :draw :cast) :cheer "All of them, over the water."
                               :done (lambda (g m) (declare (ignore m)) (lanterns-all-lit-p g)))))

    ;; ---- 9. names and numbers ----------------------------------------------------------------------------------------------------------
    (add-lesson
     :id :numbers :primer t :title "Names and Numbers" :blurb "Sums, a name for a value, counting things, and a spell that chooses."
     :for '()
     :props +grove-lanterns+
     :steps (list
             (make-lesson-step :id :sum :text "Spells can count. SAY writes an answer on the screen, and (+ 2 3) is a ring like any other: a verb, then its things. Draw it and cast it."
                               :keys '("E" "SPACE") :recipe +say-sum+ :modes '(:explore :draw :cast) :cheer "Five."
                               :done (lambda (g m) (said-since-p g m "5")))
             (make-lesson-step :id :nest :text "Rings go inside rings, and the inner one is worked out first. Draw this one."
                               :keys '("E" "SPACE") :recipe +say-nested+ :modes '(:explore :draw :cast) :cheer "Twelve."
                               :done (lambda (g m) (said-since-p g m "12")))
             (make-lesson-step :id :let :text "LET gives a value a name for the length of a ring: here x is 6, and (* x x) is 6 times 6. The name is yours to make up."
                               :keys '("E" "SPACE") :recipe +say-square+ :modes '(:explore :draw :cast) :cheer "Thirty-six."
                               :done (lambda (g m) (said-since-p g m "36")))
             (make-lesson-step :id :count :text "COUNT says how many things a list holds. How many lanterns are in reach?"
                               :keys '("E" "SPACE") :recipe +say-count+ :modes '(:explore :draw :cast) :cheer "Two."
                               :done (lambda (g m) (said-since-p g m "2")))
             (make-lesson-step :id :if :text "IF asks a question and takes the first road for yes, the second for no. More than one lantern? Then light them all; otherwise say 0."
                               :keys '("E" "SPACE") :recipe +if-many+ :begin #'lantern-reset :modes '(:explore :draw :cast) :cheer "The spell chose."
                               :done (lambda (g m) (declare (ignore m)) (lanterns-all-lit-p g)))))

    ;; ---- 10. a word of your own -------------------------------------------------------------------------------------------------------
    (add-lesson
     :id :own-word :primer t :title "A Word of Your Own" :blurb "Name a spell with DEFWORD, then use it here and across the water, as the Open Parenthesis asks."
     :for '(:blight-heart :mirage-garden)
     :props (append +grove-lanterns+ +primer-pool+ +primer-lanterns-far+)
     :steps (list
             (make-lesson-step :id :stand :text "Lanterns here, a pool to the north, and more lanterns beyond it: the Open Parenthesis in miniature. Stand here."
                               :point (fixed-point 0.0 3.0) :cheer "Good spot." :done (lambda (g m) (declare (ignore m)) (< (grove-distance g 0.0 3.0) 3.0)))
             (make-lesson-step :id :define :text "Teach the moon a word. TEND needs nothing handed to it, so its ring of names is empty: press [ then ] for ()."
                               :keys '("E" "TYPE" "ENTER") :recipe +tend-word+ :modes '(:explore :draw) :cheer "The moon is listening."
                               :done (lambda (g m) (declare (ignore m)) (equal (draft-tokens g) +tend-word+)))
             (make-lesson-step :id :keep :text "Press CTRL+S to keep TEND in your library."
                               :keys '("CTRL" "S") :modes '(:draw) :cheer "Kept."
                               :done (lambda (g m) (declare (ignore m)) (and (assoc :tend (library (game-world g))) t)))
             (make-lesson-step :id :here :text "Use it: (tend) is a word like any other. It lights the lanterns that are in reach of you."
                               :keys '("E" "SPACE") :recipe +tend-here+ :begin #'fresh-page :modes '(:explore :draw :cast) :cheer "Done here."
                               :done (lambda (g m) (declare (ignore m)) (lantern-lit-p g)))
             (make-lesson-step :id :across :text "And over the water: a leaf can hold (tend) too. Echo it."
                               :keys '("E" "SPACE") :recipe +tend-across+ :modes '(:explore :draw :cast) :cheer "Done over there."
                               :done (lambda (g m) (declare (ignore m)) (lanterns-all-lit-p g)))
             (make-lesson-step :id :whole :text "The Open Parenthesis in one spell: tend here, then tend across the water. The lanterns have gone dark again."
                               :keys '("E" "SPACE") :recipe +tend-both+ :begin #'lantern-reset :modes '(:explore :draw :cast) :cheer "A word for the whole garden."
                               :done (lambda (g m) (declare (ignore m)) (lanterns-all-lit-p g)))))))
