;;;; Tests for the primer: Cho's ladder of help at the shrines, the guide that draws the answer, and the four lessons that prepare for the
;;;; puzzles. Same style as tanuki-tests.lisp, whose helpers (and those of world-tests and hud-tests) it uses.

(in-package :tanuki-tests)

;;; --- Helpers -----------------------------------------------------------------------------------------------------------------------

(defun shrine-of (id) (tk-call "REGISTRY-SHRINE" (registry) id))
(defun all-shrine-ids () (mapcar (tk "SHRINE-ID") (tk-call "REGISTRY-ALL-SHRINES" (registry))))
(defun answer-of (id) (tk-call "SHRINE-ANSWER" (shrine-of id)))
(defun play-spell (play) (getf play :spell))
(defun play-spot (id play) (let ((at (getf play :at))) (shrine-spot id (first at) (second at))))

(defun needs-of (id)
  "Every shrine that has to be restored before SHRINE, and those before them."
  (remove-duplicates (loop for need in (tk-call "SHRINE-REQUIRES" (shrine-of id)) append (cons need (needs-of need)))))

(defun at-shrine (id &key solved)
  "A quiet game with the tanuki at the middle of shrine ID, and the shrines in SOLVED restored."
  (let ((pos (tk-call "SHRINE-POS" (shrine-of id))))
    (tk-call "GAME-WITH" (tk-call "TELEPORT" (fresh-game) (tk-call "V3-X" pos) (tk-call "V3-Z" pos)) :solved solved)))

(defun waiting-at (id) "A game at shrine ID with everything it needs restored." (at-shrine id :solved (needs-of id)))
(defun toast-of (g) (tk-call "GAME-TOAST" g))
(defun asked (g id) (tk-call "WORLD-FLAG" (world-of g) (list :cho id) 0))
(defun ask-times (g n) (dotimes (i n g) (setf g (press g #\h))))
(defun rung-count (id) (length (tk-call "LADDER-RUNGS" (shrine-of id))))
(defun guided (g id) (tk-call "WORLD-FLAG" (world-of g) (list :guided id) 0))

(defun ready-for-guide (id)
  "A game at shrine ID that has been asked for every rung, so the guide is on."
  (ask-times (waiting-at id) (rung-count id)))

(defun cast-guided (g)
  "Do what the guide shows: stand where it says, empty the page, open the mandala, draw the spell and cast it."
  (let* ((state (tk-call "GUIDE-STATE" g)) (shrine (getf state :shrine)) (id (tk-call "SHRINE-ID" shrine))
         (spot (play-spot id (getf state :play))) (g (tk-call "TELEPORT" g (tk-call "V3-X" spot) (tk-call "V3-Z" spot)))
         (g (tk-call "GAME-WITH" g :editor (tk-call "EDITOR-CLEAR" (tk-call "GAME-EDITOR" g))))
         (g (if (eq (mode-of g) :explore) (press g #\e) g)))
    (tk-call "CAST-AND-WAIT" (tk-call "TYPE-SPELL" g (keymap) (play-spell (getf state :play))) (keymap))))

;;; --- The shrines carry their help as data --------------------------------------------------------------------------------------------

(deftest every-shrine-has-clues-and-an-answer
  (dolist (id (all-shrine-ids))
    (let ((shrine (shrine-of id)))
      (check (>= (length (tk-call "SHRINE-CLUES" shrine)) 2) (format nil "~A has two clues" id))
      (check (every #'stringp (tk-call "SHRINE-CLUES" shrine)))
      (check (plusp (length (answer-of id))) (format nil "~A has an answer" id))
      (dolist (play (answer-of id))
        (check (plusp (length (getf play :note))))
        (check (and (= 2 (length (getf play :at))) (every #'numberp (getf play :at))))
        (check (and (eq :open (first (play-spell play))) (eq :close (car (last (play-spell play))))))))))

(deftest every-answer-solves-its-shrine
  ;; the plays are cast one after another, each from where it says, in a fresh valley
  (dolist (id (all-shrine-ids))
    (let ((world (tk-call "BUILD-WORLD" (registry))) (fuel (tk-call "SHRINE-FUEL" (shrine-of id))) (before '()))
      (check (not (solved-p id world)) (format nil "~A starts unsolved" id))
      (dolist (play (answer-of id))
        (multiple-value-bind (form blot) (tk-call "PARSE-TOKENS" (play-spell play))
          (check (null blot) (format nil "~A: a play parses" id))
          (push (solved-p id world) before)
          (setf world (cast-at world (play-spot id play) form fuel))))
      (check (solved-p id world) (format nil "~A is solved by its answer" id))
      ;; every play matters: none of the plays before the last already finished the job
      (check (notany #'identity before) (format nil "~A: no play is surplus" id)))))

(deftest every-answer-uses-only-words-the-player-has-by-then
  ;; the words a shrine's own prerequisites have taught, and no others: a shrine that asked for a word it grants itself could not be solved
  (dolist (id (all-shrine-ids))
    (let ((usable (tk-call "UNLOCKED-NAMES" (registry) (needs-of id))))
      (dolist (play (answer-of id))
        (let ((diags (tk-call "ANALYZE-SPELL" (play-spell play) (registry) usable '())))
          (check (notany (lambda (d) (eq :error (tk-call "DIAG-SEVERITY" d))) diags)
                 (format nil "~A: ~S" id (mapcar (tk "DIAG-MESSAGE") diags))))))))

(deftest the-directions-are-taught-before-the-reed-court-needs-them
  ;; (the Reed Court once granted WEST, NORTH and SOUTH itself, which made it impossible to restore)
  (let ((usable (tk-call "UNLOCKED-NAMES" (registry) (needs-of :reed-court))))
    (dolist (word '(:west :north :south :shove :nearest-stone)) (check (funcall usable word) word))))

;;; --- The shape of a spell -----------------------------------------------------------------------------------------------------------

(deftest a-skeleton-keeps-the-verbs-and-blanks-the-rest
  (check= "(repeat _ (shove _))" (tk-call "SPELL-SKELETON" '(:open :repeat 3 :open :shove :all-stones :close :close)))
  (check= "(light _)" (tk-call "SPELL-SKELETON" '(:open :light :nearest-lantern :close)))
  (check= "(echo (leaf (seq (map _ _) (map _ _))))"
          (tk-call "SPELL-SKELETON" (tk-call "FORM-TOKENS" '(:echo (:leaf (:seq (:map :light :all-lanterns) (:map :bloom :all-sprouts)))))))
  ;; a word of one's own keeps its call, loses its name
  (check= "(seq (defword _ () (map _ _)) (tend))"
          (tk-call "SPELL-SKELETON" (tk-call "FORM-TOKENS" '(:seq (:defword :tend () (:map :light :all-lanterns)) (:tend))))))

(deftest the-ladder-runs-from-the-idea-to-the-answer
  (check= '(:clue :clue :shape :answer) (mapcar #'first (tk-call "LADDER-RUNGS" (shrine-of :stone-garden))))
  (check= "(repeat _ (shove _))" (second (third (tk-call "LADDER-RUNGS" (shrine-of :stone-garden)))))
  ;; a shrine with several plays shows each shape once
  (check= "(repeat _ (south _))   (repeat _ (north _))   (repeat _ (west _))   (repeat _ (shove _))"
          (second (third (tk-call "LADDER-RUNGS" (shrine-of :reed-court)))))
  (check= "(seq (map _ _) (map _ _) (map _ _))" (second (third (tk-call "LADDER-RUNGS" (shrine-of :mirage-garden)))))
  ;; a shrine that has nothing but a hint offers the hint
  (check= '((:clue "Look under the stone.")) (tk-call "LADDER-RUNGS" (tk-call "MAKE-SHRINE" :id :bare :hint "Look under the stone."))))

;;; --- Asking Cho -----------------------------------------------------------------------------------------------------------------------

(deftest each-ask-climbs-one-rung
  (let ((g (waiting-at :stone-garden)) (n (rung-count :stone-garden)))
    (check= 4 n)
    (setf g (press g #\h))
    (check= 0 (search "Cho (1/4): Every stone" (toast-of g)))
    (check= 1 (asked g :stone-garden))
    (setf g (press g #\h))
    (check= 0 (search "Cho (2/4): REPEAT" (toast-of g)))
    (setf g (press g #\h))
    (check (search "The shape of it is (repeat _ (shove _))" (toast-of g)))
    (check (search "Ask me once more" (toast-of g)))
    (setf g (press g #\h))
    (check= 0 (search "Cho (4/4): Press E" (toast-of g)))
    (check= 4 (asked g :stone-garden))
    ;; and no higher than the answer, however often she is asked
    (setf g (ask-times g 3))
    (check= 4 (asked g :stone-garden))
    (check= 0 (search "Cho (4/4)" (toast-of g)))))

(deftest cho-points-to-the-lessons-that-prepare-for-a-shrine
  (let ((g (press (waiting-at :stone-garden) #\h)))
    (check (search "lesson 7, Many at Once" (toast-of g))))
  (let ((g (press (waiting-at :moon-pool) #\h)))
    (check (search "lesson 8, Holding a Spell" (toast-of g))))
  ;; the pointer is on the first rung only
  (check (not (search "lesson" (toast-of (ask-times (waiting-at :moon-pool) 2)))))
  (check= '((7 . :many)) (mapcar (lambda (e) (cons (car e) (tk-call "LESSON-ID" (cdr e)))) (tk-call "LESSONS-FOR" (registry) :lantern-court)))
  (check= '(:holding) (mapcar (lambda (e) (tk-call "LESSON-ID" (cdr e))) (tk-call "LESSONS-FOR" (registry) :quote-grove))))

(deftest away-from-a-shrine-cho-reads-the-objective
  (let ((g (press (tk-call "TELEPORT" (fresh-game) 0.0 0.0) #\h)))
    (check= 0 (search "Cho: " (toast-of g)))
    (check (not (search "Cho (" (toast-of g))))
    (check= 0 (asked g :lantern-court))))

(deftest a-shrine-that-is-sealed-or-restored-is-not-asked-about
  ;; the Stone Garden before the Lantern Court is restored: sealed
  (let ((g (press (at-shrine :stone-garden) #\h)))
    (check (not (search "Cho (" (toast-of g))))
    (check= 0 (asked g :stone-garden)))
  ;; the Lantern Court once it is restored
  (let ((g (press (at-shrine :lantern-court :solved '(:lantern-court)) #\h)))
    (check (not (search "Cho (" (toast-of g))))))

(deftest the-training-grove-has-no-ladder
  ;; the grove is a fresh valley with the real shrines in it, but it is not the adventure
  (let ((g (grove :lesson 3)))
    (check (not (tk-call "HELP-SHRINE" g)))
    (check (not (search "Cho (" (toast-of (press g #\h)))))))

(deftest the-place-on-the-ladder-is-kept-in-the-world
  (let ((g (ask-times (waiting-at :moon-pool) 2)))
    (check= 2 (asked g :moon-pool))
    (check= 0 (asked g :stone-garden))
    ;; so it goes into a save with the rest of the flags, and the ladder carries on from there
    (let ((later (press (with-world (waiting-at :moon-pool) (world-of g)) #\h)))
      (check= 3 (asked later :moon-pool)))))

;;; --- The guide ---------------------------------------------------------------------------------------------------------------------------

(deftest the-guide-comes-on-with-the-last-rung
  (let ((g (ask-times (waiting-at :lantern-court) 3)))
    (check= nil (tk-call "GUIDE-STATE" g))
    (check= nil (tk-call "GUIDE-SPELL" g))
    (setf g (press g #\h))
    (let ((state (tk-call "GUIDE-STATE" g)))
      (check state)
      (check= 0 (getf state :index))
      (check= 1 (getf state :total)))
    (check= (play-spell (first (answer-of :lantern-court))) (tk-call "GUIDE-SPELL" g))))

(deftest the-guide-shows-the-spell-and-lights-the-next-word
  (let ((g (press (ready-for-guide :lantern-court) #\e)))
    (check= :draw (mode-of g))
    (check= :seq (tk-call "COACH-PALETTE-TARGET" g))
    (check (has-text-p (ui-of g) "CHO'S GUIDE"))
    (check (has-text-p (ui-of g) "LANTERN COURT"))
    (check (has-text-p (ui-of g) "NEXT"))
    ;; the page fills in, and the glow moves on
    (setf g (tk-call "TYPE-SPELL" g (keymap) '(:open :seq :open :light)))
    (check= :nearest-lantern (tk-call "COACH-PALETTE-TARGET" g))
    ;; written whole, it only wants casting
    (setf g (tk-call "TYPE-SPELL" (tk-call "GAME-WITH" g :editor (tk-call "EDITOR-CLEAR" (tk-call "GAME-EDITOR" g))) (keymap) (tk-call "GUIDE-SPELL" g)))
    (check= nil (tk-call "COACH-PALETTE-TARGET" g))
    (check (has-text-p (ui-of g) "The spell is whole. Press SPACE to cast it."))))

(deftest the-guide-also-speaks-while-exploring
  (let ((g (ready-for-guide :stone-garden)))
    (check= :explore (mode-of g))
    (check (has-text-p (ui-of g) "CHO'S GUIDE"))
    (check (has-text-p (ui-of g) "Press E to open the mandala."))
    ;; the page remembered from earlier is whole: casting is all that is left
    (let ((whole (press (tk-call "TYPE-SPELL" (press g #\e) (keymap) (tk-call "GUIDE-SPELL" g)) 256)))
      (check= :explore (mode-of whole))
      (check (has-text-p (ui-of whole) "The page is ready: press E, then SPACE.")))))

(deftest the-guide-takes-the-first-shrine-from-ladder-to-restored
  (let ((g (ready-for-guide :lantern-court)))
    (setf g (cast-guided g))
    (check= 1 (guided g :lantern-court))
    (setf g (skip-cards (idle g 0.2)))
    (check= '(:lantern-court) (tk-call "GAME-SOLVED" g))
    ;; restored: the guide is gone, and so is the ladder
    (check= nil (tk-call "GUIDE-STATE" g))
    (check (not (has-text-p (ui-of g) "CHO'S GUIDE")))))

(deftest the-guide-takes-the-reed-court-play-by-play
  (let ((g (ready-for-guide :reed-court)) (plays (answer-of :reed-court)))
    (check= 4 (length plays))
    (loop for play in plays for i from 0
          do (let ((state (tk-call "GUIDE-STATE" g)))
               (check= i (getf state :index))
               (check= (play-spell play) (tk-call "GUIDE-SPELL" g))
               ;; a marker stands where the play is cast from, until the tanuki is there
               (let ((spot (play-spot :reed-court play)))
                 (check= (list (tk-call "V3-X" spot) (tk-call "V3-Z" spot)) (tk-call "GUIDE-MARKER" g))
                 (check (has-text-p (ui-of g) (format nil "~D/4" (1+ i)))))
               (setf g (skip-cards (idle (cast-guided g) 0.2)))
               (check= (1+ i) (if (< i 3) (guided g :reed-court) (1+ i)))))
    (check (member :reed-court (tk-call "GAME-SOLVED" g)))
    (check= nil (tk-call "GUIDE-STATE" g))))

(deftest the-marker-is-gone-once-the-tanuki-stands-on-it
  (let* ((g (ready-for-guide :reed-court)) (spot (play-spot :reed-court (first (answer-of :reed-court)))))
    (check (tk-call "GUIDE-MARKER" g))
    (check= nil (tk-call "GUIDE-MARKER" (tk-call "TELEPORT" g (tk-call "V3-X" spot) (tk-call "V3-Z" spot))))))

(deftest rewinding-a-guided-cast-takes-the-count-back
  (let ((g (ready-for-guide :reed-court)))
    (setf g (cast-guided g))
    (check= 1 (guided g :reed-court))
    (check= 1 (getf (tk-call "GUIDE-STATE" g) :index))
    (setf g (press g 259))                                              ; BACKSPACE: the moon turns back
    (check= 0 (guided g :reed-court))
    (check= 0 (getf (tk-call "GUIDE-STATE" g) :index))))

(deftest only-the-guided-spell-counts-as-a-guided-play
  (let* ((g (ready-for-guide :stone-garden)) (g (tk-call "TYPE-SPELL" (press g #\e) (keymap) '(:open :shove :nearest-stone :close)))
         (g (tk-call "CAST-AND-WAIT" g (keymap))))
    (check= 0 (guided g :stone-garden))))

(deftest the-guide-needs-no-lesson-and-keeps-out-of-the-grove
  (let ((g (grove :lesson 2)))
    (check (not (has-text-p (ui-of g) "CHO'S GUIDE")))
    (check= nil (tk-call "GUIDE-STATE" g))
    (check= nil (tk-call "GUIDE-MARKER" g))))

;;; --- The screens ---------------------------------------------------------------------------------------------------------------------

(deftest the-shrine-hint-offers-cho
  (let ((g (waiting-at :stone-garden)))
    (check (has-text-p (ui-of g) "Stuck? H asks Cho"))
    (check (not (has-text-p (ui-of g) "Stuck? H asks Cho (")))
    (check (has-text-p (ui-of (ask-times g 2)) "Stuck? H asks Cho (2/4)")))
  ;; not offered at a shrine that is sealed or already restored
  (check (not (has-text-p (ui-of (at-shrine :stone-garden)) "Stuck?")))
  (check (not (has-text-p (ui-of (at-shrine :lantern-court :solved '(:lantern-court))) "Stuck?"))))

(deftest the-guide-never-runs-into-itself-or-the-shrine-panel
  ;; the longest spells of the valley, in the three places the guide is drawn
  (dolist (id '(:blight-heart :quiet-bell :quote-grove :reed-court :moon-pool))
    (let* ((g (ready-for-guide id)) (drawing (press g #\e)))
      (check (null (overlapping-texts (ui-of g))) (format nil "~A exploring" id))
      (check (null (overlapping-texts (ui-of drawing))) (format nil "~A drawing" id))
      (check (null (overlapping-texts (ui-of (tk-call "TYPE-SPELL" drawing (keymap) (subseq (play-spell (first (answer-of id))) 0 3))))) (format nil "~A part-way" id)))))

;;; --- The four lessons that prepare for the puzzles --------------------------------------------------------------------------------------

(defun draw-step (g)
  "Do the current step the way a player does: open the mandala if it is shut, draw the step's recipe, and cast it."
  (let* ((recipe (tk-call "LESSON-STEP-RECIPE" (tk-call "COACH-STEP-OF" g)))
         (g (if (eq (mode-of g) :explore) (press g #\e) g)))
    (settle (idle (press (tk-call "TYPE-SPELL" g (keymap) recipe) 32) 3.0 0.016))))

(defun primer-lesson (index)
  "Lesson INDEX (counting from 0), entered by itself, the way a player picks it from the list."
  (grove :lesson index :seen nil))

(defun stand-in-the-grove (g) (settle (tk-call "TELEPORT" g 0.0 3.0)))

(deftest the-core-lessons-end-where-the-primer-begins
  (let ((lessons (tk-call "REGISTRY-LESSONS" (registry))))
    (check= '(nil nil nil nil nil nil t t t t) (mapcar (tk "LESSON-PRIMER") lessons))
    (check= '(:lantern-court :stone-garden :reed-court :quiet-bell) (tk-call "LESSON-FOR" (nth 6 lessons)))
    (check= '(:moon-pool :quote-grove) (tk-call "LESSON-FOR" (nth 7 lessons)))
    (check= '(:blight-heart :mirage-garden) (tk-call "LESSON-FOR" (nth 9 lessons)))))

(deftest the-card-after-lesson-six-offers-the-primer
  (let ((g (grove :lesson 5 :seen nil)))
    ;; walk lesson six to its end the quick way: skip every step
    (loop repeat 20 while (eq (screen-of g) nil) do (setf g (settle (tk-call "SKIP-STEP" g))))
    (check= :lesson-done (screen-of g))
    (check= '("On to the Primer" "Repeat This Lesson" "Choose a Lesson" "Begin the Adventure") (menu-labels g))
    (check (tk-call "SETTINGS-TUTORIAL" (tk-call "GAME-SETTINGS" g)))
    ;; and choosing it goes on through the four, in order, ending with the way out
    (setf g (settle (choose g "On to the Primer")))
    (check= :many (tk-call "LESSON-ID" (tk-call "COACH-LESSON-OF" g)))
    (loop for id in '(:many :holding :numbers :own-word)
          do (check= id (tk-call "LESSON-ID" (tk-call "COACH-LESSON-OF" g)))
             (loop repeat 20 while (eq (screen-of g) nil) do (setf g (settle (tk-call "SKIP-STEP" g))))
             (check= :lesson-done (screen-of g))
             (if (eq id :own-word)
                 (check= '("Repeat This Lesson" "Choose a Lesson" "Begin the Adventure") (menu-labels g))
                 (progn (check= "Next Lesson" (first (menu-labels g)))
                        (setf g (next-lesson g)))))))

(deftest playing-all-lessons-stops-at-the-primer
  (let ((g (grove :all t :seen nil)) (seen '()))
    (loop
      (push (tk-call "LESSON-ID" (tk-call "COACH-LESSON-OF" g)) seen)
      (loop repeat 24 while (null (screen-of g)) do (setf g (settle (tk-call "SKIP-STEP" g))))
      (check= :lesson-done (screen-of g))
      (if (equal "Next Lesson" (first (menu-labels g))) (setf g (next-lesson g)) (return)))
    (check= '(:first-steps :claws :glyphcraft :satchel :spellbook :workbench) (reverse seen))
    (check= "On to the Primer" (first (menu-labels g)))))

(deftest lesson-seven-sends-every-lantern-and-every-stone
  (let ((g (expect (primer-lesson 6) :stand)))
    (check= 2 (length (things g :lantern)))
    (check= 2 (length (things g :stone)))
    (setf g (expect (stand-in-the-grove g) :map))
    (setf g (expect (draw-step g) :repeat))
    (check (tk-call "LANTERNS-ALL-LIT-P" g))
    (setf g (expect (draw-step g) :west))
    (check (not (tk-call "STONES-HOME-P" g)) "the stones are not home yet")
    ;; a third stone has rolled in from the east, and the other two are already home
    (check= 3 (length (things g :stone)))
    (setf g (draw-step g))
    (check (tk-call "STONES-HOME-P" g))
    (check= :lesson-done (screen-of g))))

(deftest lesson-seven-wants-a-whole-job-not-half-of-one
  (let ((g (expect (stand-in-the-grove (primer-lesson 6)) :map)))
    ;; one lantern lit by hand is not what the step wants
    (setf g (settle (tk-call "TYPE-SPELL" (press g #\e) (keymap) '(:open :light :nearest-lantern :close))))
    (setf g (settle (idle (press g 32) 3.0 0.016)))
    (check= :map (step-id g))))

(deftest lesson-eight-carries-a-spell-over-the-water
  (let ((g (expect (primer-lesson 7) :stand)))
    (check= 1 (length (things g :pool)))
    (check= 2 (length (things g :lantern)))
    (setf g (expect (stand-in-the-grove g) :reach))
    ;; the old spell cannot reach the far lanterns, and the moon says so
    (setf g (expect (draw-step g) :let-go))
    (check (not (tk-call "LANTERN-LIT-P" g)))
    (setf g (expect (settle (press g 256)) :leaf))
    ;; a leaf only holds the spell
    (setf g (expect (draw-step g) :echo))
    (check (not (tk-call "LANTERN-LIT-P" g)))
    ;; the echo lights the far lantern, over the water (the next step darkens them again)
    (setf g (expect (draw-step g) :both))
    (check (not (tk-call "LANTERN-LIT-P" g)) "the lanterns have gone dark again")
    (setf g (draw-step g))
    (check= :lesson-done (screen-of g))))

(deftest lesson-nine-counts-names-and-chooses
  (let ((g (primer-lesson 8)))
    (setf g (expect g :sum))
    (setf g (expect (draw-step g) :nest))
    (check (member "5" (tk-call "WORLD-NOTES" (world-of g)) :test #'equal))
    (setf g (expect (draw-step g) :let))
    (setf g (expect (draw-step g) :count))
    (check (member "36" (tk-call "WORLD-NOTES" (world-of g)) :test #'equal))
    (setf g (expect (draw-step g) :if))
    ;; two lanterns in reach, so IF takes its first road and lights them both
    (check (not (tk-call "LANTERNS-ALL-LIT-P" g)))
    (setf g (draw-step g))
    (check= :lesson-done (screen-of g))))

(deftest lesson-ten-names-the-whole-garden
  (let ((g (expect (primer-lesson 9) :stand)))
    (check= 4 (length (things g :lantern)))
    (setf g (expect (stand-in-the-grove g) :define))
    (setf g (settle (tk-call "TYPE-SPELL" (press g #\e) (keymap) (tk-call "LESSON-STEP-RECIPE" (tk-call "COACH-STEP-OF" g)))))
    (setf g (expect g :keep))
    (setf g (expect (settle (press g 341 #\s)) :here))
    (check (assoc :tend (tk-call "LIBRARY" (world-of g))))
    ;; used here it reaches the two near lanterns only
    (setf g (expect (draw-step g) :across))
    (check (tk-call "LANTERN-LIT-P" g))
    (check (not (tk-call "LANTERNS-ALL-LIT-P" g)))
    (setf g (expect (draw-step g) :whole))
    (check (not (tk-call "LANTERNS-ALL-LIT-P" g)) "the lanterns have gone dark again")
    (setf g (draw-step g))
    (check (tk-call "LANTERNS-ALL-LIT-P" g))
    (check= :lesson-done (screen-of g))
    (check= '("Repeat This Lesson" "Choose a Lesson" "Begin the Adventure") (menu-labels g))))
