;;;; state.lisp — the records the game is made of: a spell in flight, the player's settings, the tutorial's coach,
;;;; and the GAME itself, one immutable value that every step turns into the next one.
;;;;
;;;; They live in a file of their own, before the content mods, so that a mod written as data (the tutorial's lessons,
;;;; for one) can read a game without the game's step functions having to exist yet.

(in-package :tanuki)

;;; Public release identity is deliberately independent of save, mod and native
;;; module revisions. These labels never select gameplay or serialization.
(defparameter +public-game-title+ "Tanuki and the Quoted Moon")
(defparameter +public-game-version+ "1.0.1")
(defun public-game-label ()
  (format nil "~A ~A" +public-game-title+ +public-game-version+))

(defparameter *chapter-release* t "The public game begins at Chapter I, with saves and free exploration.")
(defparameter *living-sandbox-release* t "Public New Game opens the unscripted living world.")

(defparameter +margin-verbs+
  '(:borrow-field :manifest-field :send-field :feed-field :ink-field :turn-field
    :move-field :launch-field :release-field :field-state :nearest-field))

(defun margin-spell-p (tokens &optional world)
  "Recognize field operations in source and recursively in the player's saved words.
A visited set makes mutually recursive definitions finite."
  (let ((seen nil))
    (labels ((walk (source)
               (some (lambda (token)
                       (or (member token +margin-verbs+)
                           (and world (symbolp token) (not (member token seen))
                                (let ((entry (assoc token (library world))))
                                  (when entry (push token seen) (walk (second entry))))))) source)))
      (or (and (fboundp 'loom-source-p) (loom-source-p tokens)) (walk tokens)))))


(define-record cast
  "One spell in flight: its VM, where it is cast from (the tanuki, or a Moon Pool for echoes)."
  (vm nil) (form nil) (permit nil) (discipline nil) (release-at 0.0 :type single-float) (yaw 0.0 :type single-float) (pos (v3 0 0 0) :type v3) (kind :you) (tokens '()) (fuel 300 :type integer))

(define-record settings (:export t)
  "What the player prefers, apart from the story: screen shake, the mini-map, the on-screen help and the weather.
TUTORIAL is true once the player has played (or waved away) the training grove, so it is only offered once.
DIFFICULTY is the one a new game starts on (the New Game screen puts its cursor there); the Settings screen changes it from the title.
DUELS holds the record against each rival: an alist (rival-kind . (:won n :lost n :best seconds :flawless boolean))."
  (shake t) (reduced-flashes nil) (minimap t) (minimap-range :close) (hints t) (full-hud nil) (hud-layout :auto) (language :en) (weather t) (graphics :performance) (dialogue-speed :normal) (master-volume 85) (music-volume 70) (ambience-volume 65) (effects-volume 85) (performance-meter nil) (tutorial nil) (difficulty :normal) (duels '()) (trials '()))

(define-record coach (:export t)
  "The tutorial in progress. LESSON and STEP say where we are (STEP counts past the last step once a lesson is done);
MARK is the game as it was when the step began (with no coach of its own), so a step's test can compare then with now;
SINCE is when the step began, DONE-AT when the last one was completed and CHEER what was said about it; ALL says whether
to go on to the next lesson when this one ends; BACK is the game to return to when the tutorial is left: the
title screen or the paused adventure, exactly as they were."
  (lesson 0 :type fixnum) (step 0 :type fixnum) (mark nil) (since 0.0 :type single-float)
  (done-at -10.0 :type single-float) (cheer "") (all t) (back nil))

(define-record duel (:export t)
  "A duel in progress (see duel.lisp). RIVAL is the kind of foe across the ring. ROUND counts from 1; WINS and LOSSES are the
rounds taken by the tanuki and by the rival. PHASE is :INTRO (the count-in), :FIGHT, :KO (a round has just ended, WINNER says
who took it: :you or :rival) or :OVER (the match is decided). SINCE is when the phase began, by the world's clock; STARTED is
when the first round began. TAKEN counts the hearts lost over the whole match. BACK is the game to return to afterwards: the
title screen, or the paused adventure, exactly as they were."
  (rival :rival-gama) (round 1 :type fixnum) (wins 0 :type fixnum) (losses 0 :type fixnum) (phase :intro)
  (since 0.0 :type single-float) (winner nil) (taken 0 :type fixnum) (started 0.0 :type single-float) (back nil))

(define-record arena-run (:export t)
  "A standalone trial: isolated combat world, deterministic waves, time and score."
  (kind :gauntlet) (loadout :storm) (difficulty :normal)
  (wave 1 :type fixnum) (cleared 0 :type fixnum) (phase :ready)
  (since 0.0 :type single-float) (elapsed 0.0 :type single-float)
  (score 0 :type fixnum) (outcome nil) (medal :none) (back nil))

(define-record game (:export t)
  (registry nil) (terrain nil) (scenery nil) (colliders nil) (meshes (pmap-empty)) (surfaces (pmap-empty))
  (world (make-world)) (player (make-player)) (rig (make-rig)) (editor (make-editor))
  (mode :explore) (casts '()) (snapshot nil)       ; snapshot: (world . solved) from before the last cast
  (solved '()) (time 0.0 :type single-float) (beat 0.0 :type single-float) (pace :normal)
  (toast "") (toast-until -1.0 :type single-float) (toast-at -10.0 :type single-float) (note-at -10.0 :type single-float) (won nil) (cast-count 0 :type fixnum)
  (scene '())              ; what a :story, :talk, :shop or :defeat screen is showing: a plist
  (queue '())              ; story ids waiting their turn
  (menu 0 :type fixnum)    ; selection in the shop and the journal
  (tab 0 :type fixnum)     ; journal tab
  (shake 0.0 :type single-float) (hurt-at -10.0 :type single-float)
  (freeze-until 0.0 :type single-float)   ; hit-stop: the world holds still until this time (see FROZEN-P)
  (settings (make-settings)) (selected-race :tanuki)
  (outbox '())             ; requests for the program around the game, newest first: (:save slot) (:load slot) (:settings) (:scan)
  (slots '())              ; what is on disk, filled in by the program: ((slot . header) ...)
  (quit nil)               ; true once the player has chosen Quit
  (chart nil)              ; the map's tile classes (see chart.lisp)
  (coach nil)              ; the tutorial's coach while a lesson is under way (see coach.lisp), otherwise NIL
  (duel nil)               ; the duel while one is being fought (see duel.lisp), otherwise NIL
  (trial nil)              ; standalone arena mode (arena-run), otherwise NIL
  (creative-back nil)      ; suspended adventure when Creative was entered from Extras
  (photo nil)              ; the camera settings while in photo mode (see photo.lisp), otherwise NIL
  (workshop nil))          ; what the Model Workshop's stage shows while that screen is open (see workshop.lisp), otherwise NIL

(defun game-hero (g) (world-hero (game-world g)))
(defun coaching-p (g) (and (game-coach g) t))
(defun dueling-p (g) (and (game-duel g) t))
(defun trial-p (g) (and (game-trial g) t))
(defun creative-p (g) (creative-world-p (game-world g)))
(defun side-trip-p (g) "Training, duel, trial or Creative: not the adventure." (or (coaching-p g) (dueling-p g) (trial-p g) (creative-p g)))
(defun main-cast (g) (first (game-casts g)))
(defun main-blotted-p (g) (eq (vm-status (cast-vm (main-cast g))) :blot))

(defparameter +map-tab+ 4 "The journal tab that shows the map.")

(defun margin-apparatus-p (g)
  (case (game-mode g)
    (:draw (let ((tokens (editor-tokens (game-editor g))))
             (if tokens (margin-spell-p tokens (game-world g)) (and (fboundp 'main-discipline) (eq (main-discipline (game-world g)) :margin)))))
    (:cast (let ((cast (main-cast g)))
             (and cast (margin-spell-p (cast-tokens cast) (game-world g)))))))


;;;; R58: traveler identity is separate from race, quest IDs and spell source.
(defconstant +traveler-name-limit+ 24)
(defparameter +traveler-name-letters+
  "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyzÁÀÂÃÉÊÍÓÔÕÚÜÇáàâãéêíóôõúüç")
(defun traveler-name-letter-p (c) (find c +traveler-name-letters+ :test #'char=))
(defun traveler-name-char-p (c)
  (or (traveler-name-letter-p c) (find c "0123456789 -'" :test #'char=)))
(defun validated-traveler-name (value)
  "Return a new normalized, supported display name, or NIL. No control characters,
  unsupported font glyphs, markup or blank names are allowed. Saves stay data."
  (when (and (stringp value) (<= (length value) +traveler-name-limit+)
             (every #'traveler-name-char-p value)
             (some #'traveler-name-letter-p value))
    (let ((trimmed (string-trim " " value)))
      (with-output-to-string (out)
        (loop with space = nil for c across trimmed
              unless (and space (char= c #\Space)) do (write-char c out)
              do (setf space (char= c #\Space)))))))
(defun traveler-name (world)
  "The active avatar name. Serpent challenges never inherit the campaign name."
  (if (serpent-p world) "Serpent"
      (or (validated-traveler-name (world-flag world :hero-display-name)) "Poko")))
(defun game-traveler-name (g) (traveler-name (game-world g)))
(defun traveler-personalized-text (g text)
  "Personalize only authored presentation of the active named tanuki. English
  source, quest IDs, saves and arbitrary user spell names remain untouched.
  Call after localization so that translated prose still resolves canonically."
  (let ((name (game-traveler-name g)))
    (if (or (not (stringp text)) (not (world-flag (game-world g) :hero-display-name))
            (string= name "Poko") (serpent-p (game-world g)))
        text
        (labels ((boundary-p (i) (or (< i 0) (>= i (length text))
                                    (not (alphanumericp (char text i))))))
          (if (not (search "Poko" text :test #'char-equal)) text
              (with-output-to-string (out)
                (loop with i = 0 while (< i (length text)) do
                  (if (and (<= (+ i 4) (length text)) (boundary-p (1- i))
                           (boundary-p (+ i 4))
                           (string-equal "Poko" text :start2 i :end2 (+ i 4)))
                      (progn (write-string name out) (incf i 4))
                      (progn (write-char (char text i) out) (incf i))))))))))

