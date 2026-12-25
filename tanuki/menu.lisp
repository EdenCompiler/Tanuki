;;;; menu.lisp — the title screen, the pause menu and the options, as pure functions.
;;;;
;;;; The title and the pause menu are short lists of things to do (Continue, New Game, Load Game ... Quit) and three doors to
;;;; groups of the rest: PRACTICE (the Training Grove and the Moon Dojo), EXTRAS (the wardrobe, photo mode, the Workshop, the mods)
;;;; and SETTINGS (difficulty, display, help, the keys). The same three doors stand in the pause menus of the grove and the dojo.
;;;;
;;;; A menu is a list of MENU-ROWs computed from the game (MENU-ROWS); choosing a row calls its ACTION,
;;;; a function game -> game, so every screen is just data holding functions. Screens stack: ENTER opens one on
;;;; top of the last (PUSH-SCREEN) and ESC comes back to the same row (MENU-BACK). Nothing here touches the disk:
;;;; Save and Load put requests in the game's outbox (GAME-REQUEST) and the program around the game does the rest.

(in-package :tanuki)

;; Public builds expose only the current playable campaign. Developers can
;; bind this to NIL in a Lisp REPL to exercise the unfinished modes.
(defparameter *public-demo-only* t) ; retained for the older demo profile


(define-record menu-row (:export t)
  "One line of a menu. ACTION and ADJUST are functions: ENTER calls (ACTION game), LEFT and RIGHT call
(ADJUST game direction) with -1 or 1. VALUE is shown on the right, HINT under the list when the row is selected.
SECTION, when there is one, is a caption printed above the row: it starts a group (GAME, DISPLAY, HELP) that runs to the next caption."
  (label "") (action nil) (adjust nil) (value nil) (enabled t) (hint "") (section nil) (release-locked nil))

(defun menu-screen (g) (getf (game-scene g) :screen))
(defun menu-pause-p (g) (eq (getf (game-scene g) :base) :pause))

;;; --- Moving between screens ----------------------------------------------------------------------------------------------

(defun push-screen (g screen &rest props)
  "Open SCREEN on top of the current one. The current row is remembered for the way back."
  (let ((scene (game-scene g)))
    (game-with g :menu 0
                 :scene (list* :screen screen :base (getf scene :base)
                               :stack (cons (list* :cursor (game-menu g) (remove-key scene :stack)) (getf scene :stack))
                               props))))

(defun pop-screen (g)
  (let ((stack (getf (game-scene g) :stack)))
    (if stack
        (let ((previous (first stack)))
          (game-with g :menu (getf previous :cursor 0) :scene (list* :stack (rest stack) (remove-key previous :cursor))))
        g)))

(defun menu-resume (g) (game-with g :mode :explore :scene '() :menu 0))

(defun menu-back (g)
  "ESC: one screen back; from the pause menu itself, back to the game; from the title, nowhere."
  (cond ((getf (game-scene g) :stack) (pop-screen g))
        ((and *public-demo-only* (not *chapter-release*) (eq (menu-screen g) :demo-complete)) (back-to-title g))
        ((eq (menu-screen g) :trial-results) (leave-trial g))
        ((or (menu-pause-p g) (member (menu-screen g) '(:chapter-complete :demo-complete :witness-complete :witness-choice))) (menu-resume g))
        (t g)))

(defun back-to-title (g)
  "Forget this adventure (the program still has the saves) and show the title screen again."
  (open-screen (game-reset (game-with g :selected-race :tanuki) :intro nil) :title))

(defun quit-game (g) (game-with g :quit t))

;;; --- What is on disk ------------------------------------------------------------------------------------------------------

(defun slot-header (g slot) (cdr (assoc slot (game-slots g))))

(defun newest-slot (g)
  "(slot . header) of the most recent save, or NIL."
  (first (sort (copy-list (game-slots g)) #'> :key (lambda (s) (getf (cdr s) :stamp 0)))))

(defun slot-label (slot) (if (eq slot :auto) "Autosave" (message-format "Slot ~D" slot)))

(defun format-stamp (stamp)
  "A universal time as 2026-11-16 17:40 (in the computer's own time zone)."
  (multiple-value-bind (s m h d mo y) (decode-universal-time stamp)
    (declare (ignore s))
    (format nil "~D-~2,'0D-~2,'0D ~2,'0D:~2,'0D" y mo d h m)))

(defun slot-short (header)
  (message-format "~D/~D shrines  ~A  ~A" (getf header :shrines 0) (getf header :shrine-total 0) (format-playtime (getf header :time 0.0)) (or (getf header :atlas-region-title) "The Quoted Valley")))

(defun slot-long (header)
  (message-format "Traveler: ~A. ~A"
          (or (validated-traveler-name (getf header :traveler-name)) "Poko")
          (message-format "~A.  ~D of ~D scraps of lore.  ~(~A~) difficulty.  Saved ~A."
            (getf header :chapter "") (getf header :lore 0) (getf header :lore-total 0)
            (getf header :difficulty :normal) (format-stamp (getf header :stamp 0)))))

;;; --- The screens ------------------------------------------------------------------------------------------------------------

(defun back-row () (make-menu-row :label "Back" :action #'menu-back))

(defun submenu-row (label hint screen)
  "A row that opens SCREEN. Its value is a > so that a door can be told from a row that does something."
  (make-menu-row :label label :hint hint :value ">" :action (lambda (g) (push-screen g screen))))

(defun under (caption row)
  "ROW, starting a group called CAPTION."
  (menu-row-with row :section caption))

(defun practice-row () (submenu-row "Training" "The Training Grove and the Moon Dojo." :practice))
(defun settings-row () (submenu-row "Settings" "Difficulty, display, help and every key." :settings))
(defun extras-row (g)
  (declare (ignore g))
  (submenu-row "Extras" "Arena Trials, Waves, Serpent Trials, Workshop and mods." :extras))
(defun chapter-title-rows (g)
  (let ((newest (newest-slot g)))
    (list (make-menu-row :label "Continue" :enabled (and newest t)
                         :hint (if newest (format nil "~A: ~A" (slot-label (car newest)) (slot-long (cdr newest))) "No saved game yet.")
                         :action (lambda (g) (game-request g (list :load (car (newest-slot g))))))
          (make-menu-row :label "New Game" :hint "Begin the authored open-world campaign." :action #'open-new-game)
          (make-menu-row :label "Load Game" :enabled (and (game-slots g) t) :hint "Choose one of your saved worlds."
                         :action (lambda (g) (push-screen g :load)))
          (practice-row) (extras-row g) (settings-row)
          (make-menu-row :label "Quit" :action #'quit-game))))
(defun title-rows (g)
  (when *chapter-release* (return-from title-rows (chapter-title-rows g)))
  (let ((newest (newest-slot g)))
    (list (make-menu-row :label "Continue" :enabled (and newest t)
                         :hint (if newest (format nil "~A: ~A" (slot-label (car newest)) (slot-long (cdr newest))) "No saved game yet.")
                         :action (lambda (g) (game-request g (list :load (car (newest-slot g))))))
          (make-menu-row :label "Play Story Demo" :hint "The Colors of the Covenant. Restore the valley in the playable story demo."
                         :action (lambda (g) (pilgrimage-start g (settings-difficulty (game-settings g)))))
          (make-menu-row :label "New Game" :hint "Begin the story, and choose how fierce the ink should be."
                         :action #'new-game-or-ask)
          (make-menu-row :label "Load Game" :enabled (and (game-slots g) t) :hint "Choose one of your saves."
                         :action (lambda (g) (push-screen g :load)))
          (practice-row) (extras-row g) (settings-row)
          (make-menu-row :label "Play Bell Demo" :hint "The Bell That Remembers: a standalone lore and action chapter."
                         :action #'witness-demo-start)
          (make-menu-row :label "Quit" :action #'quit-game))))

;;; The three doors

(defun practice-rows (g)
  "The two places to practise in. Both give the adventure back exactly as it was."
  (declare (ignore g))
  (list (make-menu-row :label "Training Grove" :hint "Lessons that wait until you really do each thing." :action (lambda (g) (push-screen g :lessons)))
        (make-menu-row :label "Moon Dojo" :hint "Duel a rival caster. Best of three, claws and spells." :action (lambda (g) (push-screen g :duels)))
        (back-row)))

(defun wardrobe-row ()
  (make-menu-row :label "Wardrobe" :value ">" :hint "Dress the tanuki in what the ledger's deeds have earned."
                 :action (lambda (g) (push-screen g :wardrobe))))

(defun photo-row ()
  (make-menu-row :label "Photo Mode" :hint "Frame a picture: orbit, zoom, filters, any sky. Saved to the photos folder."
                 :action (lambda (g) (enter-photo (menu-resume g)))))

(defun workshop-row ()
  (make-menu-row :label "Workshop" :value ">" :hint "Every model in the game on a lit stage. Edit a mod and watch it change."
                 :action #'open-workshop))

(defun mods-row ()
  (make-menu-row :label "Mods" :value ">" :hint "The content installed in this game." :action (lambda (g) (push-screen g :mods))))

(defun extras-rows (g)
  "Replayable challenges and side experiences, independent of story saves."
  (append (list (submenu-row "Arena Trials" "Four repeatable arena challenges." :trials)
                (make-menu-row :label "Spell Sandbox"
                               :hint "An empty arena with unlimited ink. Experiment with Mandala and Loom."
                               :action #'spell-sandbox-start)
                (make-menu-row :label "Waves" :value ">" :hint "Ten escalating waves, restocks and two guardian battles."
                               :action (lambda (g) (push-screen g :trial-loadout :trial-kind :waves)))
                (make-menu-row :label "Serpent Trials" :value ">" :hint "Play the Serpent in isolated arena challenges, outside Poko's campaign."
                               :action (lambda (g) (push-screen g :trials :extra-race :serpent))))
          (when (menu-pause-p g) (list (submenu-row "Scribe's Satchel" "Materials, equipment and recipes." :satchel) (wardrobe-row) (photo-row)))
          (unless (or *chapter-release* (menu-pause-p g)) (list (make-menu-row :label "Lantern Accord (short)" :hint "Replay the original shorter chapter." :action (lambda (g) (demo-start g)))))
          (list (workshop-row) (mods-row) (back-row))))
(defun tutorial-pause-rows (g)
  "The pause menu inside the training grove: no saving there, but a way to skip ahead, change lesson, or leave."
  (declare (ignore g))
  (list (make-menu-row :label "Resume" :action #'menu-resume)
        (make-menu-row :label "Skip This Step" :hint "Count the step as done and go on." :action (lambda (g) (menu-resume (skip-step g))))
        (make-menu-row :label "Skip This Lesson" :hint "Jump to the end of the lesson." :action #'skip-lesson)
        (make-menu-row :label "Lessons" :hint "Start another lesson." :action (lambda (g) (push-screen g :lessons)))
        (settings-row)
        (make-menu-row :label "Leave the Grove"
                       :hint "Go back to where you were. Nothing is lost."
                       :action (lambda (g) (push-screen g :confirm :ask "Leave the Training Grove?" :then #'leave-tutorial)))))

(defun duel-pause-rows (g)
  "The pause menu in the Moon Dojo: no saving there, but a rematch from the first round, another rival, or the way out."
  (declare (ignore g))
  (list (make-menu-row :label "Resume" :action #'menu-resume)
        (make-menu-row :label "Restart Match" :hint "Begin this match again from the first round."
                       :action (lambda (g) (start-duel g (duel-rival (game-duel g)))))
        (make-menu-row :label "Choose Rival" :hint "Face someone else." :action (lambda (g) (push-screen g :duels)))
        (settings-row)
        (make-menu-row :label "Leave the Dojo"
                       :hint "Go back to where you were. Nothing is lost, and nothing here is kept but your record."
                       :action (lambda (g) (push-screen g :confirm :ask "Leave the Moon Dojo? The match is given up." :then #'leave-duel)))))

(defun pause-rows (g)
  (cond ((spell-sandbox-p g) (spell-sandbox-pause-rows g))
        ((creative-p g) (creative-pause-rows g))
        ((coaching-p g) (tutorial-pause-rows g))
        ((dueling-p g) (duel-pause-rows g))
        ((trial-p g) (trial-pause-rows g))
        (t (adventure-pause-rows g))))

(defun adventure-pause-rows (g)
  (list (make-menu-row :label "Resume" :action #'menu-resume)
        (make-menu-row :label "Continental Atlas" :value (campaign-atlas-title (campaign-atlas-region-id (game-world g))) :hint "The authored 480 x 480 km continental atlas; road journeys load regional districts." :action (lambda (g) (push-screen g :campaign-atlas)))
        (make-menu-row :label "Save Game" :hint "Write the game to one of three slots." :action (lambda (g) (push-screen g :save)))
        (make-menu-row :label "Load Game" :hint "Go back to a saved game." :action (lambda (g) (push-screen g :load)))
        (make-menu-row :label "Civilizations" :hint "Live populations, borders, resources and growth." :action (lambda (g) (push-screen g :civilizations)))
        (make-menu-row :label "World Affairs" :hint "War fronts, patron gods and your own standing." :action (lambda (g) (push-screen g :world-affairs)))
        (practice-row) (extras-row g) (settings-row)
        (make-menu-row :label "Return to Title"
                       :action (lambda (g) (push-screen g :confirm :ask "Leave this adventure? Unsaved progress is lost." :then #'back-to-title)))
        (make-menu-row :label "Quit"
                       :action (lambda (g) (push-screen g :confirm :ask "Quit the game? Unsaved progress is lost." :then #'quit-game)))))

(defun choose-character-before (g launch &key name-character)
  "The tanuki is the only story and ordinary training avatar. The authored
campaign adds a name page; isolated Extras and ordinary training do not."
  (if *chapter-release* (push-screen g :character-room :character-launch launch
                                      :name-character name-character)
      (funcall launch (game-with g :selected-race :tanuki))))
(defun character-room-rows (g)
  (let ((launch (getf (game-scene g) :character-launch))
        (name-character (getf (game-scene g) :name-character)))
    (list (make-menu-row :label "Tanuki" :value (unless name-character "Poko")
                         :hint (if name-character "Four paws, claws and a belly drum. Choose your traveler's name next."
                                   "Poko, the hero of the Hollow. Four paws, claws, belly drum.")
                         :action (lambda (g) (when launch
                                   (if name-character
                                       (push-screen g :character-name :character-launch launch
                                                    :draft-name "Poko" :draft-all t :name-uppercase t)
                                       (funcall launch (game-with (pop-screen g) :selected-race :tanuki))))))
          (back-row))))

(defun character-draft-name (g) (getf (game-scene g) :draft-name "Poko"))
(defun character-name-edit (g value &key uppercase (select-all nil))
  (game-with g :scene (list* :draft-name value :draft-all select-all
                             :name-uppercase uppercase
                             (remove-key (remove-key (remove-key (game-scene g) :draft-name)
                                                     :draft-all) :name-uppercase))))
(defun character-name-add (g char)
  (let ((old (if (getf (game-scene g) :draft-all) "" (character-draft-name g))))
    (if (and (characterp char) (traveler-name-char-p char) (< (length old) +traveler-name-limit+))
        (character-name-edit g (concatenate 'string old (string char)))
        g)))
(defun character-name-erase (g)
  (let ((old (character-draft-name g)))
    (character-name-edit g (if (or (getf (game-scene g) :draft-all) (zerop (length old)))
                               "" (subseq old 0 (1- (length old)))))))
(defun character-name-confirm (g)
  (let ((name (validated-traveler-name (character-draft-name g)))
        (launch (getf (game-scene g) :character-launch)))
    (if (and name launch)
        (let ((next (funcall launch (game-with (pop-screen (pop-screen g)) :selected-race :tanuki))))
          ;; A fresh campaign's reset has already happened; never overwrite an
          ;; existing character or add a name to an independent Serpent trial.
          (if (and (campaign-p (game-world next)) (not (serpent-p (game-world next))))
              (game-with next :world (world-set-flag (game-world next) :hero-display-name name))
              next))
        g)))
(defun character-name-rows (g)
  (list (make-menu-row :label "Begin journey" :enabled (and (validated-traveler-name (character-draft-name g)) t)
                       :action #'character-name-confirm)
        (back-row)))
(defun step-character-name (g input)
  (cond ((input-pressed-p input :escape) (menu-back g))
        ((input-pressed-p input :confirm) (character-name-confirm g))
        ((and (input-held-p input :ctrl) (input-pressed-p input :letter-a))
         (character-name-edit g (character-draft-name g) :select-all t :uppercase t))
        ((input-pressed-p input :clear) (character-name-edit g "" :uppercase t))
        ((input-pressed-p input :backspace) (character-name-erase g))
        ((input-held-p input :ctrl) g)
        ((input-pressed-p input :jump) (character-name-add g #\Space))
        (t (let ((c (typed-char input)))
             (if c (character-name-add g (if (input-held-p input :shift) (char-upcase c) c)) g)))))
(defun character-name-key-boxes (g)
  "Shared logical-canvas geometry and payload for desktop pointer and Android touch.
  All keys are ≥ 55 logical px high; the PT-BR glyph row also uses the native font."
  (let ((uppercase (getf (game-scene g) :name-uppercase)))
    (append
     (loop for row in '("1234567890" "QWERTYUIOP" "ASDFGHJKL" "ZXCVBNM-'"
                        "ÁÀÂÃÉÊÍÓÔÕÚÜÇ") for r from 0
           append (let* ((pitch (if (= r 4) 73 85))
                         (width (- pitch 6)) (n (length row))
                         (left (/ (- 1280 (* pitch n)) 2)))
                    (loop for char across row for i from 0
                          for key = (if uppercase char (char-downcase char))
                          collect (list (+ left (* i pitch)) (+ 194 (* r 63)) width 57 key (string key)))))
     (list (list 165 518 160 61 :case "Aa")
           (list 332 518 440 61 #\Space "Space")
           (list 780 518 160 61 :erase "Erase")
           (list 948 518 160 61 :reset "Reset")
           (list 174 613 250 60 :back "Back")
           (list 686 613 420 60 :confirm "Begin journey")))))
(defun character-name-click (g x y)
  (loop for (bx by w h key nil) in (character-name-key-boxes g)
        when (and (<= bx x (+ bx w)) (<= by y (+ by h))) do
          (return (case key
                    (:case (character-name-edit g (character-draft-name g)
                            :uppercase (not (getf (game-scene g) :name-uppercase))
                            :select-all (getf (game-scene g) :draft-all)))
                    (:erase (character-name-erase g))
                    (:reset (character-name-edit g "Poko" :uppercase t :select-all t))
                    (:back (menu-back g)) (:confirm (character-name-confirm g))
                    (otherwise (character-name-add g key))))))

(defun new-game-rows (g)
  (declare (ignore g))
  (append (loop for (difficulty . plist) in +difficulties+
                collect (let ((difficulty difficulty))
                          (make-menu-row :label (string-capitalize (symbol-name difficulty)) :hint (getf plist :doc)
                                         :action (lambda (g)
                                                   (choose-character-before g
                                                     (lambda (g)
                                                       (cond ((and *chapter-release* *living-sandbox-release*) (campaign-start g difficulty))
                                                             (*chapter-release* (pilgrimage-start g difficulty))
                                                             (t (game-reset g :difficulty difficulty :intro t))))
                                                     :name-character (and *chapter-release* *living-sandbox-release*))))))
          (list (back-row))))

;;; Moon Arena — standalone challenge selection, loadouts and scores.
(defun trial-menu-rows (g)
  (let ((race (if (eq (getf (game-scene g) :extra-race) :serpent) :serpent :tanuki)))
    (append
     (loop for (kind . conf) in +trial-modes+
           when (or (eq race :serpent) (not (eq kind :waves)))
           collect (let ((id kind) (name (getf conf :name)) (description (getf conf :description)))
                     (make-menu-row :label name :hint description
                                    :value (trial-record-label (game-settings g) id (trial-menu-difficulty g))
                                    :action (lambda (g) (push-screen g :trial-loadout :trial-kind id :extra-race race)))))
     (list (back-row)))))
(defun trial-loadout-rows (g)
  (let ((kind (getf (game-scene g) :trial-kind :gauntlet))
        (race (if (eq (getf (game-scene g) :extra-race) :serpent) :serpent :tanuki)))
    (append
     (loop for (id label description spells) in +trial-presets+
           collect (let ((id id) (label label) (hint (format nil "~A ~{~(~A~)~^ / ~}" description (mapcar #'first spells))))
                     (make-menu-row :label label :hint hint
                                    :action (lambda (g)
                                              (if (eq race :serpent)
                                                  (start-trial g kind id :race :serpent)
                                                  (choose-character-before g (lambda (g) (start-trial g kind id :race :tanuki))))))))
     (list (back-row)))))
(defun choose-trial-again (g)
  (push-screen g :trials :extra-race (if (serpent-p (game-world g)) :serpent :tanuki)))
(defun trial-pause-rows (g)
  (list (make-menu-row :label "Resume" :action #'menu-resume)
        (make-menu-row :label "Restart Trial" :hint "Restart this challenge with the same build."
                       :action (lambda (g) (start-trial g (arena-run-kind (game-trial g)) (arena-run-loadout (game-trial g)))))
        (make-menu-row :label "Choose Trial" :action #'choose-trial-again)
        (settings-row)
        (make-menu-row :label "Leave Arena" :hint "Return to your untouched adventure."
                       :action (lambda (g) (push-screen g :confirm :ask "Give up this trial?" :then #'leave-trial)))))
(defun trial-results-rows (g)
  (list (make-menu-row :label "Rematch" :action (lambda (g) (start-trial g (arena-run-kind (game-trial g)) (arena-run-loadout (game-trial g)))))
        (make-menu-row :label "Choose Trial" :action #'choose-trial-again)
        (make-menu-row :label "Leave Arena" :action #'leave-trial :hint "Your score is recorded. The adventure is unchanged.")))

;;; The Moon Dojo's screens

(defun duel-hall-rows (g)
  "The rivals, in the order they were written. A rival whose door is still shut says whom to beat first; one that is open shows
its record against you."
  (let ((registry (game-registry g)) (settings (game-settings g)))
    (append (loop for rival in (registry-rivals registry)
                  collect (let* ((rival rival) (open (rival-unlocked-p g rival)))
                            (make-menu-row :label (rival-name rival) :value (if open (rival-epithet rival) "locked") :enabled open
                                           :hint (if open
                                                     (format nil "~A ~A" (rival-blurb rival) (format-record (duel-record settings (rival-kind rival))))
                                                     (message-format "Beat ~{~A~^, ~} first."
                                                             (mapcar (lambda (kind) (rival-name (registry-rival registry kind))) (rival-needs rival))))
                                           :action (lambda (g) (choose-character-before g (lambda (g) (start-duel g (rival-kind rival))))))))
            (list (back-row)))))

(defun duel-done-rows (g)
  (let ((from-title (eq (getf (game-scene (duel-back (game-duel g))) :base) :title)))
    (list (make-menu-row :label "Rematch" :hint "The same rival, a fresh match."
                         :action (lambda (g) (start-duel g (duel-rival (game-duel g)))))
          (make-menu-row :label "Choose Rival" :hint "Face someone else." :action (lambda (g) (push-screen g :duels)))
          (make-menu-row :label (if from-title "Back to the Title" "Back to the Adventure")
                         :hint "Your record is kept. The adventure is exactly as you left it." :action #'leave-duel))))

;;; The tutorial's screens

(defun note-tutorial-asked (g)
  "Remember (in the settings the program keeps) that the first-time question has been answered."
  (let ((s (game-settings g)))
    (if (settings-tutorial s) g (game-request (game-with g :settings (settings-with s :tutorial t)) '(:settings)))))

(defun open-new-game (g)
  "The choice of difficulty, with the cursor on the one this player usually starts on."
  (game-with (push-screen g :new) :menu (or (position (settings-difficulty (game-settings g)) +difficulties+ :key #'car) 1)))

(defun new-game-or-ask (g)
  "New Game: the very first time, with no saves and no lessons played, ask whether to visit the Training Grove first."
  (if (or (settings-tutorial (game-settings g)) (game-slots g))
      (open-new-game g)
      (push-screen g :first-time :ask "Is this your first time in the Hollow? The Training Grove teaches everything by doing it.")))

(defun first-time-rows (g)
  (declare (ignore g))
  (list (make-menu-row :label "Yes, show me" :hint "Six short lessons. Skip any step you like." :action (lambda (g) (choose-character-before g (lambda (g) (start-tutorial g :all t)))))
        (make-menu-row :label "No, begin the story" :hint "Practice, on the title screen, is always there."
                       :action (lambda (g) (open-new-game (note-tutorial-asked g))))
        (back-row)))

(defun lesson-caption (lesson previous)
  "The caption that starts a group of lessons: the core lessons, the Primer, and (after the Primer) lessons that mods add. NIL inside a group."
  (cond ((or (null previous) (not (eq (and (lesson-primer lesson) t) (and (lesson-primer previous) t))))
         (cond ((lesson-primer lesson) "THE PRIMER") (previous "MORE LESSONS") (t "CORE LESSONS")))))

(defun lesson-rows (g)
  "Play everything in order, or pick one lesson. The lessons stand in groups: the core, the Primer, any a mod has added."
  (let ((lessons (lesson-list g)))
    (append (list (make-menu-row :label "Play All Lessons" :hint "The core lessons in order. The Primer comes after, if you want it."
                                 :action (lambda (g) (choose-character-before g (lambda (g) (start-tutorial g :all t))))))
            (loop for lesson in lessons for previous in (cons nil lessons) for i from 0
                  collect (let ((i i))
                            (make-menu-row :label (format nil "~D. ~A" (1+ i) (lesson-title lesson)) :section (lesson-caption lesson previous)
                                           :hint (message-format "~A (~D steps)" (lesson-blurb lesson) (length (lesson-steps lesson)))
                                           :action (lambda (g) (choose-character-before g (lambda (g) (start-tutorial g :lesson i :all nil)))))))
            (list (back-row)))))

(defun lesson-done-next (g)
  "The index of the lesson that follows the one just finished, when the lessons are being played in order."
  (let ((coach (game-coach g)))
    (and (coach-all coach) (following-lesson g (coach-lesson coach)))))

(defun lesson-done-rows (g)
  (let* ((coach (game-coach g)) (next (lesson-done-next g)) (primer (primer-after g (coach-lesson coach)))
         (from-title (eq (getf (game-scene (coach-back coach)) :base) :title))
         (complete (null (following-lesson g (coach-lesson coach)))))
    (append (when next
              (list (make-menu-row :label "Next Lesson" :hint (lesson-title (nth next (lesson-list g)))
                                   :action (lambda (g) (enter-lesson g (lesson-done-next g))))))
            (when primer
              (list (make-menu-row :label "On to the Primer" :hint (message-format "Four more lessons, on the ideas behind the puzzles: ~A first." (lesson-title (nth primer (lesson-list g))))
                                   :action (lambda (g) (enter-lesson (game-with g :coach (coach-with (game-coach g) :all t)) primer)))))
            (list (make-menu-row :label "Repeat This Lesson" :action (lambda (g) (enter-lesson g (coach-lesson (game-coach g)))))
                  (make-menu-row :label "Choose a Lesson" :action (lambda (g) (push-screen g :lessons))))
            (list (if (and complete from-title)
                      (if (and *public-demo-only* (not *chapter-release*))
                          (make-menu-row :label "Play Story Demo" :hint "Begin the Colors of the Covenant."
                                         :action (lambda (g) (let ((back (leave-tutorial g)))
                                                               (pilgrimage-start back (settings-difficulty (game-settings back))))))
                          (make-menu-row :label "Begin the Adventure" :hint "Choose how fierce the ink should be."
                                         :action (lambda (g) (open-new-game (leave-tutorial g)))))
                      (make-menu-row :label (if from-title "Back to the Title" "Back to the Adventure")
                                     :hint "Nothing in the grove is kept; the adventure is exactly as you left it."
                                     :action #'leave-tutorial))))))

(defun save-here (g slot)
  "Close the menu and ask for the save; the program answers with a toast."
  (game-request (menu-resume g) (list :save slot)))

(defun slot-rows (g purpose)
  "The save slots, as rows. PURPOSE is :save (three slots, any can be written) or :load (the autosave too; empty slots are greyed)."
  (append (loop for slot in (if (eq purpose :save) '(1 2 3) '(:auto 1 2 3))
                collect (let ((slot slot) (header (slot-header g slot)))
                          (make-menu-row :label (slot-label slot) :value (if header (slot-short header) "empty")
                                         :hint (if header (slot-long header) "Nothing saved here yet.")
                                         :enabled (or (eq purpose :save) (and header t))
                                         :action (if (eq purpose :save)
                                                     (lambda (g) (save-here g slot))
                                                     (lambda (g) (game-request g (list :load slot)))))))
          (list (back-row))))

;;; Settings

(defun setting-value (settings key)
  (ecase key (:shake (settings-shake settings)) (:reduced-flashes (settings-reduced-flashes settings)) (:minimap (settings-minimap settings)) (:hints (settings-hints settings)) (:full-hud (settings-full-hud settings)) (:weather (settings-weather settings)) (:performance-meter (settings-performance-meter settings))))

(defun flip-setting (g key)
  "Toggle one setting and ask the program to remember it."
  (let ((s (game-settings g)))
    (game-request (game-with g :settings (settings-with s key (not (setting-value s key)))) '(:settings))))

(defun cycle-difficulty (g direction)
  (when (trial-p g) (return-from cycle-difficulty (game-say g "Difficulty is locked for this scored trial." 2.0)))
  (let* ((names (mapcar #'car +difficulties+)) (i (or (position (difficulty-of (game-world g)) names) 1)))
    (game-with g :world (world-set-flag (game-world g) :difficulty (nth (mod (+ i direction) (length names)) names)))))

(defun cycle-default-difficulty (g direction)
  "On the title screen: the difficulty a new game starts on. It is kept between runs, like the other settings."
  (let* ((s (game-settings g)) (names (mapcar #'car +difficulties+)) (i (or (position (settings-difficulty s) names) 1)))
    (game-request (game-with g :settings (settings-with s :difficulty (nth (mod (+ i direction) (length names)) names))) '(:settings))))

(defun difficulty-row (g)
  "In an adventure, how fierce its ink is now; on the title screen, how fierce a new game starts out."
  (let* ((pause (menu-pause-p g))
         (current (if pause (difficulty-of (game-world g)) (settings-difficulty (game-settings g)))))
    (make-menu-row :label "Difficulty" :value (string-capitalize (symbol-name current))
                   :hint (getf (cdr (assoc current +difficulties+)) :doc)
                   :action (lambda (g) (if (menu-pause-p g) (cycle-difficulty g 1) (cycle-default-difficulty g 1)))
                   :adjust (lambda (g d) (if (menu-pause-p g) (cycle-difficulty g d) (cycle-default-difficulty g d))))))

(defun hud-detail-name (s)
  (cond ((settings-full-hud s) "Full") ((settings-hints s) "Compact") (t "Minimal")))

(defun cycle-hud-detail (g direction)
  (let* ((s (game-settings g))
         (modes '("Compact" "Full" "Minimal"))
         (next (nth (mod (+ (position (hud-detail-name s) modes :test #'equal) direction) 3) modes)))
    (game-request (game-with g :settings (settings-with s :full-hud (equal next "Full")
                                                          :hints (not (equal next "Minimal")))) '(:settings))))

(defparameter +hud-layouts+ '(:auto :exploration :combat :programmer))
(defun hud-layout-name (layout)
  (case layout (:auto "Automatic") (:exploration "Exploration") (:combat "Combat") (:programmer "Programmer") (otherwise "Automatic")))
(defun cycle-hud-layout (g direction)
  (let* ((s (game-settings g)) (i (or (position (settings-hud-layout s) +hud-layouts+) 0))
         (next (nth (mod (+ i direction) (length +hud-layouts+)) +hud-layouts+)))
    (game-request (game-with g :settings (settings-with s :hud-layout next)) '(:settings))))
(defun cycle-language (g direction)
  (declare (ignore direction))
  (let* ((s (game-settings g)) (lang (if (eq (settings-language s) :pt-br) :en :pt-br)))
    (game-request (game-with g :settings (settings-with s :language lang)) '(:settings))))
(defun cycle-graphics (g direction)
  (let* ((s (game-settings g)) (profiles '(:low-end :performance :balanced :quality))
         (next (nth (mod (+ (or (position (settings-graphics s) profiles) 1) direction) (length profiles)) profiles)))
    (game-request (game-with g :settings (settings-with s :graphics next)) '(:settings))))

(defun cycle-dialogue-speed (g direction)
  (let* ((s (game-settings g)) (speeds +dialogue-speeds+)
         (next (nth (mod (+ (or (position (settings-dialogue-speed s) speeds) 1) direction)
                         (length speeds)) speeds)))
    (game-request (game-with g :settings (settings-with s :dialogue-speed next)) '(:settings))))

(defun settings-rows (g)
  "Three groups: the game (difficulty, shake), the display (mini-map, weather) and help (the hints, the keys)."
  (let ((s (game-settings g)))
    (flet ((toggle (label key hint)
             (make-menu-row :label label :value (if (setting-value s key) "On" "Off") :hint hint
                            :action (lambda (g) (flip-setting g key)) :adjust (lambda (g d) (declare (ignore d)) (flip-setting g key)))))
      (list (under "GAME" (difficulty-row g))
            (toggle "Screen shake" :shake "Camera shake when something hits you.")
            (make-menu-row :label "Dialogue speed" :value (string-capitalize (symbol-name (settings-dialogue-speed s)))
                           :hint "Slow, Normal, Fast or Instant."
                           :action (lambda (g) (cycle-dialogue-speed g 1)) :adjust #'cycle-dialogue-speed)
            (under "DISPLAY" (toggle "Mini-map" :minimap "Show the corner map."))
            (make-menu-row :label "Language" :value (if (eq (settings-language s) :pt-br) "Português (Brasil)" "English")
                           :hint "English or Brazilian Portuguese." :action (lambda (g) (cycle-language g 1)) :adjust #'cycle-language)
            (make-menu-row :label "HUD layout" :value (hud-layout-name (settings-hud-layout s))
                           :hint "Choose a HUD for every mode."
                           :action (lambda (g) (cycle-hud-layout g 1)) :adjust #'cycle-hud-layout)
            (submenu-row "Graphics" "Quality, frame-rate meter and weather." :graphics)
            (submenu-row "Audio" "Music, ambience and effects volume." :audio)
            (under "HELP" (make-menu-row :label "HUD detail" :value (hud-detail-name s)
                                          :hint "Compact, Full or Minimal hints."
                                          :action (lambda (g) (cycle-hud-detail g 1))
                                          :adjust #'cycle-hud-detail))
            (submenu-row "Controls" "Every key, grouped by what it does." :controls)
            (back-row)))))

(defun audio-setting (s key)
  (ecase key (:master-volume (settings-master-volume s)) (:music-volume (settings-music-volume s))
    (:ambience-volume (settings-ambience-volume s)) (:effects-volume (settings-effects-volume s))))
(defun adjust-audio (g key dir)
  (let* ((s (game-settings g)) (next (max 0 (min 100 (+ (audio-setting s key) (* 10 dir))))))
    (game-request (game-with g :settings (settings-with s key next)) '(:settings))))
(defun audio-rows (g)
  (append (loop for (label key hint) in '(("Master volume" :master-volume "All sound. Set to zero to mute.")
                          ("Music" :music-volume "Original biome themes and battle music.")
                          ("Ambience" :ambience-volume "Wind, water, birds and environmental sounds.")
                          ("Sound effects" :effects-volume "Spells, footsteps, combat and interface sounds."))
                collect (let ((key key))
                          (make-menu-row :label label :value (format nil "~D%" (audio-setting (game-settings g) key)) :hint hint
                                         :action (lambda (g) (adjust-audio g key 1))
                                         :adjust (lambda (g d) (adjust-audio g key d)))))
          (list (back-row))))

(defun graphics-rows (g)
  (let ((s (game-settings g)))
    (flet ((toggle (label key hint)
             (make-menu-row :label label :value (if (setting-value s key) "On" "Off") :hint hint
                            :action (lambda (g) (flip-setting g key))
                            :adjust (lambda (g d) (declare (ignore d)) (flip-setting g key)))))
      (list (make-menu-row :label "Graphics quality" :value (case (settings-graphics s) (:low-end "Low-end") (t (string-capitalize (symbol-name (settings-graphics s)))))
                           :hint "Low-end: smooth 75% scene. Performance: sharp 85%. Balanced: native up to 1440p. Quality: native 4x AA. Clear UI in all modes."
                           :action (lambda (g) (cycle-graphics g 1)) :adjust #'cycle-graphics)
            (toggle "Frame-rate meter" :performance-meter "Show measured frame rate and average frame time.")
            (toggle "Weather" :weather "Rain, snow, mist and petals; off is gentler on slow machines.")
            (toggle "Reduced flashes" :reduced-flashes "Reduce screen flashes, glow and distortion; attack warnings remain.")
            (back-row)))))

(defun wardrobe-rows (g)
  "One row for each place the tanuki can be dressed: LEFT and RIGHT (or ENTER) try the next thing it has earned."
  (let ((world (game-world g)) (registry (game-registry g)))
    (append (mapcar (lambda (slot)
                      (flet ((try (g direction) (game-with g :world (wear-next (game-world g) slot direction))))
                        (make-menu-row :label (wardrobe-title slot) :value (item-name (worn-item world slot)) :hint (wardrobe-hint registry world slot)
                                       :action (lambda (g) (try g 1)) :adjust #'try)))
                    (wardrobe-slots))
            (list (back-row)))))

(defun open-workshop (g)
  "The Model Workshop, on a stage that offers what the game has."
  (push-screen (game-with g :workshop (workshop-for g)) :workshop))

(defun workshop-rows (g)
  "The Workshop's controls. LEFT and RIGHT (or ENTER) change the value of a row."
  (let* ((w (game-workshop g)) (tanuki-p (eq (second (workshop-current w)) :tanuki)) (subjects (workshop-subjects w)))
    (labels ((with (g &rest props) (game-with g :workshop (apply #'workshop-with (game-workshop g) props)))
             (cycling (label value hint slot options &key enabled)
               (make-menu-row :label label :value value :hint hint :enabled enabled
                              :action (lambda (g) (with g slot (cycle-in (mapcar #'first options) (slot-of g slot) 1)))
                              :adjust (lambda (g direction) (with g slot (cycle-in (mapcar #'first options) (slot-of g slot) direction)))))
             (slot-of (g slot) (ecase slot (:light (workshop-light (game-workshop g))) (:outfit (workshop-outfit (game-workshop g)))
                                 (:overlay (workshop-overlay (game-workshop g))))))
      (list (make-menu-row :label "Group" :section "SUBJECT" :value (option-name +workshop-groups+ (workshop-group w))
                           :hint "Everything, only the models (they are drawn on an entity of their kind), or only the bare meshes."
                           :action (lambda (g) (game-with g :workshop (workshop-set-group (game-workshop g) (cycle-in (mapcar #'first +workshop-groups+) (workshop-group (game-workshop g)) 1))))
                           :adjust (lambda (g d) (game-with g :workshop (workshop-set-group (game-workshop g) (cycle-in (mapcar #'first +workshop-groups+) (workshop-group (game-workshop g)) d)))))
            (make-menu-row :label "Subject" :value (first (workshop-current w))
                           :hint (message-format "~D of ~D. Mods add their own models and meshes to this list." (1+ (mod (workshop-pick w) (max 1 (length subjects)))) (length subjects))
                           :action (lambda (g) (game-with g :workshop (workshop-step-pick (game-workshop g) 1)))
                           :adjust (lambda (g d) (game-with g :workshop (workshop-step-pick (game-workshop g) d))))
            (make-menu-row :label "Surface" :value (if (workshop-dress w) (key-label (workshop-dress w)) "its own")
                           :hint "Dress every part in one surface to judge the material on its own: grain, gloss, bump, fuzz."
                           :action (lambda (g) (with g :dress (cycle-in (workshop-surface-choices (game-workshop g)) (workshop-dress (game-workshop g)) 1)))
                           :adjust (lambda (g d) (with g :dress (cycle-in (workshop-surface-choices (game-workshop g)) (workshop-dress (game-workshop g)) d))))
            (make-menu-row :label "Pose" :value (if tanuki-p (key-label (nth (mod (workshop-pose w) (length +gallery-poses+)) +gallery-poses+)) "-") :enabled tanuki-p
                           :hint "For the tanuki: any pose of the animation sheet."
                           :action (lambda (g) (with g :pose (mod (1+ (workshop-pose (game-workshop g))) (length +gallery-poses+))))
                           :adjust (lambda (g d) (with g :pose (mod (+ d (workshop-pose (game-workshop g))) (length +gallery-poses+)))))
            (cycling "Outfit" (if tanuki-p (option-name +workshop-outfits+ (workshop-outfit w)) "-") "For the tanuki: what it wears on the stage." :outfit +workshop-outfits+ :enabled tanuki-p)
            (under "STAGE" (cycling "Light" (option-name +workshop-lights+ (workshop-light w)) "Studio, daylight, dusk or moonlight: the same shape reads differently in each." :light +workshop-lights+ :enabled t))
            (cycling "Measure" (option-name +workshop-overlays+ (workshop-overlay w)) "The numbers (parts, triangles, size) and, if you like, the box round the subject." :overlay +workshop-overlays+ :enabled t)
            (make-menu-row :label "Turn" :value (if (workshop-spin w) "turning" "still") :hint "Let the stage turn, or hold it still."
                           :action (lambda (g) (with g :spin (not (workshop-spin (game-workshop g)))))
                           :adjust (lambda (g d) (declare (ignore d)) (with g :spin (not (workshop-spin (game-workshop g))))))
            (make-menu-row :label "Auto reload" :section "MODS" :value (if (workshop-auto w) "on" "off")
                           :hint "Watch the mods folder, and bring in every change the moment a file is saved."
                           :action (lambda (g) (with g :auto (not (workshop-auto (game-workshop g)))))
                           :adjust (lambda (g d) (declare (ignore d)) (with g :auto (not (workshop-auto (game-workshop g))))))
            (make-menu-row :label "Reload mods" :hint "Read the mods folder again now. Changes show here; start a new game to play with them."
                           :action (lambda (g) (game-request g (list :reload-mods))))
            (back-row)))))

(defun confirm-rows (g)
  (declare (ignore g))
  (list (make-menu-row :label "No, go back" :action #'menu-back)
        (make-menu-row :label "Yes" :action (lambda (g) (funcall (getf (game-scene g) :then) g)))))

(defun unrestricted-menu-rows (g)
  "All developer menu rows, including unfinished modes."
  (ecase (menu-screen g)
    (:title (title-rows g)) (:world-generator (world-generator-rows g)) (:campaign-atlas (campaign-atlas-rows g)) (:pause (pause-rows g)) (:character-room (character-room-rows g)) (:character-name (character-name-rows g)) (:rail-travel (railway-menu-rows g)) (:ocean-travel (ocean-rows g)) (:religion (religion-menu-rows g)) (:war-front (war-front-menu-rows g)) (:world-affairs (world-affairs-rows g)) (:world-chronicle (world-chronicle-rows g)) (:history-index (history-index-rows g)) (:history-timeline (history-timeline-rows g)) (:history-town (history-town-rows g)) (:history-legends (history-legends-rows g))
    (:civilizations (civilization-rows g)) (:civilization-detail (civilization-detail-rows g)) (:city-districts (city-rows g)) (:life-census (life-roster-rows g)) (:ecosystem (eco-menu-rows g)) (:eco-habitat (eco-detail-rows g))
    (:creative-tools (creative-tools-rows g)) (:creative-spawn (creative-spawn-rows g)) (:creative-travel (creative-travel-rows g))
    (:witness-choice (witness-choice-rows g)) (:witness-complete (witness-demo-complete-rows g))
    (:chapter-complete (list (make-menu-row :label "Keep Exploring" :hint "Chapter I is complete. Continue exploring the valley." :action #'menu-resume)
                             (make-menu-row :label "Return to Title" :hint "Your chapter is autosaved." :action #'back-to-title)))
    (:demo-complete (list (make-menu-row :label "Keep Exploring" :hint "The valley stays open after the demo." :action #'menu-resume)
                          (make-menu-row :label "Return to Title" :hint (if *public-demo-only* "Thank you for playing the demo." "Your chapter is autosaved.") :action #'back-to-title))) (:new (new-game-rows g))
    (:practice (practice-rows g)) (:extras (extras-rows g)) (:settings (settings-rows g)) (:graphics (graphics-rows g)) (:audio (audio-rows g))
    (:load (slot-rows g :load)) (:save (slot-rows g :save)) (:wardrobe (wardrobe-rows g)) (:workshop (workshop-rows g))
    ((:satchel :gear-equip :gear-craft :gear-materials) (gear-rows g))
    ((:grimoire :inscribe :patterns :disciplines :skill-tree :character) (grimoire-rows g))
    (:lessons (lesson-rows g)) (:first-time (first-time-rows g)) (:lesson-done (lesson-done-rows g))
    (:duels (duel-hall-rows g)) (:duel-done (duel-done-rows g))
    (:trials (trial-menu-rows g)) (:trial-loadout (trial-loadout-rows g)) (:trial-results (trial-results-rows g))
    ((:controls :mods) (list (back-row))) (:confirm (confirm-rows g))))

(defun release-locked-row (row)
  "Keep the visible label but remove every activation path."
  (menu-row-with row :enabled nil :action nil :adjust nil :value nil
                     :release-locked t :hint "Not available in the public story demo."))

(defun public-menu-lock-labels (screen)
  (case screen
    (:title '("Continue" "New Game" "Load Game" "Play Bell Demo"))
    (:pause '("Save Game" "Load Game"))
    (:practice nil)
    (:extras '("Lantern Accord (short)" "Workshop"))
    (:demo-complete '("Keep Exploring"))))

(defun menu-rows (g)
  "Public release policy lives here; full game and mod code remain intact."
  (let ((screen (menu-screen g)))
    (cond ((or *chapter-release* (not *public-demo-only*)) (unrestricted-menu-rows g))
          ;; Also block inaccessible submenu actions if one is opened directly.
          ((member screen '(:new :load :save :first-time :workshop))
           (list (back-row)))
          (t (let ((locked (public-menu-lock-labels screen)))
               (mapcar (lambda (row)
                         (if (member (menu-row-label row) locked :test #'string=)
                             (release-locked-row row)
                             row))
                       (unrestricted-menu-rows g)))))))

;;; --- The step -----------------------------------------------------------------------------------------------------------------

(defun next-enabled (rows from direction)
  "The index of the first enabled row at or after FROM, walking in DIRECTION (wrapping); FROM if none is."
  (let ((n (length rows)))
    (or (loop for k below n for i = (mod (+ from (* k direction)) n) when (menu-row-enabled (nth i rows)) return i) from)))

(defun menu-ambience (g input dt)
  "Behind the title screen the valley turns slowly. Behind the pause menu everything stands still."
  (let ((g (idle-step g input dt)))
    (if (eq (getf (game-scene g) :base) :title)
        (game-with g :rig (rig-with (game-rig g) :yaw (+ (rig-yaw (game-rig g)) (* 0.11 dt)) :pitch 0.30))
        g)))

(defconstant +mods-visible-rows+ 9)
(defun mods-info (g)
  "Only installable mods belong in the player-facing browser. Core registration
modules remain in the registry for dependency resolution, not the Mods UI."
  (let ((internal (built-in-mod-names)))
    (remove-if (lambda (entry) (member (first entry) internal))
               (registry-mod-info (game-registry g)))))
(defun mods-selection (g)
  (max 0 (min (game-menu g) (1- (length (mods-info g))))))
(defun mods-window (g)
  (max 0 (min (- (mods-selection g) (floor +mods-visible-rows+ 2))
              (- (length (mods-info g)) +mods-visible-rows+))))
(defun step-mods-menu (g input)
  (let ((n (length (mods-info g))) (sel (mods-selection g)))
    (cond ((or (input-pressed-p input :escape) (advance-pressed-p input)) (menu-back g))
          ((zerop n) g)
          ((or (input-pressed-p input :up) (input-pressed-p input :forward)) (game-with g :menu (mod (1- sel) n)))
          ((or (input-pressed-p input :down) (input-pressed-p input :back)) (game-with g :menu (mod (1+ sel) n)))
          ((input-pressed-p input :left) (game-with g :menu (max 0 (- sel +mods-visible-rows+))))
          ((input-pressed-p input :right) (game-with g :menu (min (1- n) (+ sel +mods-visible-rows+))))
          (t g))))

(defun step-menu (g input dt)
  (when (eq (menu-screen g) :character-name) (return-from step-menu (step-character-name g input)))
  (let ((entered (world-generator-entry g input))) (when entered (return-from step-menu entered)))
  (when (eq (menu-screen g) :mods) (return-from step-menu (step-mods-menu (menu-ambience g input dt) input)))
  (when (grimoire-screen-p g) (return-from step-menu (step-grimoire (menu-ambience g input dt) input)))
  (when (and (input-pressed-p input :letter-k)
             (not (eq (getf (game-scene g) :base) :title)))
    (return-from step-menu (open-grimoire g)))
  (let* ((g (menu-ambience g input dt)) (g (if (workshop-open-p g) (workshop-tick g dt) g)) (rows (menu-rows g)) (n (max 1 (length rows)))
         (sel (next-enabled rows (mod (game-menu g) n) 1)) (row (nth sel rows)) (g (game-with g :menu sel)))
    (cond ((and (gear-screen-p g) (input-pressed-p input :letter-i)) (menu-resume g))
          ((and (gear-screen-p g) (input-pressed-p input :tab)) (gear-tab-next g))
          ((and (gear-screen-p g) (advance-pressed-p input)) (gear-do-selected g))
          ((input-pressed-p input :escape) (menu-back g))
          ((or (input-pressed-p input :up) (input-pressed-p input :forward))
           (game-with g :menu (next-enabled rows (mod (1- sel) n) -1)))
          ((or (input-pressed-p input :down) (input-pressed-p input :back))
           (game-with g :menu (next-enabled rows (mod (1+ sel) n) 1)))
          ((and row (menu-row-adjust row) (input-pressed-p input :left)) (funcall (menu-row-adjust row) g -1))
          ((and row (menu-row-adjust row) (input-pressed-p input :right)) (funcall (menu-row-adjust row) g 1))
          ((and row (menu-row-enabled row) (menu-row-action row) (advance-pressed-p input)) (funcall (menu-row-action row) g))
          (t g))))
