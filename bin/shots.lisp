;;;; bin/shots.lisp — render scripted game states to PNG files, headlessly (no window needed).
;;;;     sbcl --script bin/shots.lisp [output-directory] [game | margins | duel | models | workbench | craft | feel | primer | menus | fx]
;;;; With a third argument only that group of shots is made: the game states, the far regions, the duel and spell effects, the spell workbench, the model
;;;; lineups, the craft group (materials, weather, photo mode, the wardrobe and the Model Workshop), the feel group (dust, landing, toast, hit hearts, a rewarded dodge), the primer group (Cho's ladder and guide at a shrine, and the primer lessons), or the menus group (the title and pause menus and the screens behind their
;;;; three doors: Practice, Extras and Settings), or the fx group (every kind of effect caught mid-flight, the warnings foes give on the ground, and the sheet of effect geometry).
;;;; Each shot is produced the way a player would: by pressing keys. Needs a GL driver (software is fine:
;;;;     LIBGL_ALWAYS_SOFTWARE=1 xvfb-run sbcl --script bin/shots.lisp shots/).

(require :asdf)
(load (merge-pathnames "../load.lisp" *load-truename*))
(handler-bind ((style-warning #'muffle-warning)) (asdf:load-system :tanuki/play))
(in-package :tanuki)

(defparameter *out* (or (second sb-ext:*posix-argv*) "shots/"))
(defparameter *only* (third sb-ext:*posix-argv*))
(defun wanted (group) (or (null *only*) (string= *only* group)))
(ensure-directories-exist (merge-pathnames "x" (uiop:ensure-directory-pathname *out*)))

(defun shot (name game)
  (let ((path (merge-pathnames (format nil "~A.png" name) (uiop:ensure-directory-pathname *out*))))
    (screenshot game path)
    (format t "wrote ~A~%" path)))

;;; --- helpers for combat shots: pure transformations of a game, like everything else --------------------------------

(defun hero-with-hp (game hp)
  (game-with game :world (world-with (game-world game) :hero (hero-with (game-hero game) :hp hp))))

(defun with-flags (game &rest keys)
  (game-with game :world (fold (lambda (w k) (world-set-flag w k t)) (game-world game) keys)))

(defun skip-cards (game km)
  "Press Enter until no story, talk or shop card is open."
  (loop repeat 32 while (member (game-mode game) '(:story :talk :shop))
        do (setf game (tap game km (if (eq (game-mode game) :shop) 256 257))))
  game)

(defun nearest-foe (game)
  (let ((p (player-pos (game-player game))))
    (first (sort (copy-list (living-foes (game-registry game) (game-world game))) #'<
                 :key (lambda (e) (xz-distance (entity-pos e) p))))))

(defun fight-step (game km)
  "One tick of a scripted fighter: walk up to the nearest foe and swing."
  (let ((foe (nearest-foe game)))
    (if (null foe)
        (idle game km 0.2 0.016)
        (let* ((p (player-pos (game-player game))) (d (xz-distance (entity-pos foe) p))
               (dx (- (v3-x (entity-pos foe)) (v3-x p))) (dz (- (v3-z (entity-pos foe)) (v3-z p))) (l (max 0.1 d))
               (near (if (> d 2.5) (teleport game (+ (v3-x p) (* 1.2 (/ dx l))) (+ (v3-z p) (* 1.2 (/ dz l)))) game)))
          (tap near km #\f)))))

(defun press (game km &rest keys) (reduce (lambda (g k) (tap g km k)) keys :initial-value game))

(defun choose-row (game km label &rest more)
  "Move the menu cursor down to LABEL (pressing Down until it is selected) and press Enter; then do the same for each of MORE, one screen deeper."
  (loop repeat 14 until (equal (menu-row-label (nth (game-menu game) (menu-rows game))) label)
        do (setf game (tap game km 264)))
  (let ((game (tap game km 257)))
    (if more (apply #'choose-row game km more) game)))

;;; --- helpers for the tutorial shots: the lessons are entered through the title screen, like a player does ---------------

(defun hold (game km keys seconds &optional (dt 0.016))
  "Keep KEYS pressed for SECONDS, frame after frame."
  (let ((prev (initial-input km)))
    (dotimes (i (ceiling seconds dt) game)
      (setf prev (input-step prev (make-raw-input :keys (mapcar #'key-code keys)) km))
      (setf game (game-step game prev dt)))))

(defun lesson-game (mods km lesson)
  "The Training Grove at lesson number LESSON (0 is the first), entered from the title screen."
  (let* ((title (idle (new-game :mods mods :title t) km 0.5)) (lessons (choose-row title km "Training" "Training Grove")))
    (idle (choose-row lessons km (format nil "~D. ~A" (1+ lesson) (lesson-title (nth lesson (lesson-list title))))) km 1.5)))

(when (wanted "game")
(let* ((km (default-keymap))
       (mods (load-mods *default-mods-directory*))
       (base (new-game :mods mods :intro nil))
       (hub (idle base km 1.0)))
  ;; ---- menus: the title screen, new game, load, options, pause ----------------------------------------------------
  (let* ((slots (list (cons 1 (list :stamp 3000000100 :time 3725.0 :shrines 2 :shrine-total 4 :lore 5 :lore-total 10
                                    :difficulty :normal :chapter "Restore the Moon Pool" :mods '()))
                      (cons :auto (list :stamp 3000000300 :time 4210.0 :shrines 2 :shrine-total 4 :lore 6 :lore-total 10
                                        :difficulty :fierce :chapter "Restore the Moon Pool" :mods '()))))
         (title (idle (new-game :mods mods :title t :slots slots) km 3.0)))
    (shot "30-title" title)
    (shot "31-new-game" (idle (choose-row title km "New Game") km 0.3))
    (shot "32-load-game" (idle (choose-row title km "Load Game") km 0.3))
    (shot "33-options" (idle (choose-row title km "Settings") km 0.3))
    (shot "34-mods" (idle (choose-row title km "Extras" "Mods") km 0.3))
    (let ((paused (idle (tap hub km 256) km 0.3)))
      (shot "35-pause" paused)
      (shot "36-quit-confirm" (idle (choose-row paused km "Quit") km 0.3))))
  ;; ---- the mini-map, the ledger and the world map ------------------------------------------------------------------
  (let* ((walked (idle (teleport (game-with base :solved '(:lantern-court)) 40.0 -20.0) km 1.0))
         (walked (fold (lambda (g p) (idle (teleport g (first p) (second p)) km 0.1))
                       walked '((20.0 -6.0) (-20.0 10.0) (-30.0 21.0) (-50.0 30.0) (0.0 0.0)))))
    (setf walked (idle walked km 2.5))
    (shot "37-minimap" walked)
    (shot "38-ledger" (idle (press walked km #\j 262 262 262) km 0.2))
    (shot "39-world-map" (idle (press walked km #\m) km 0.2)))
  ;; ---- the tutorial: the Training Grove ----------------------------------------------------------------------------
  (let* ((title (idle (new-game :mods mods :title t) km 3.0))
         (lessons (idle (choose-row title km "Training" "Training Grove") km 0.3))
         (all (idle (choose-row lessons km "Play All Lessons") km 2.0)))
    (shot "41-tutorial-title" (idle (tap title km 264) km 0.2))
    (shot "42-lessons" lessons)
    (shot "43-coach-look" all)
    (let ((walk (idle (hold all km '(263) 0.8) km 1.0)))
      (shot "44-coach-walk" walk)
      (let ((run (idle (idle (teleport walk -4.0 3.0) km 0.8) km 0.5)))
        (shot "45-coach-run" run)
        (let ((talk (idle (idle (tap (idle (hold run km '(340 #\w) 1.0) km 0.8) km 32) km 0.8) km 0.5)))
          (shot "46-coach-talk" talk)
          (shot "47-coach-talking" (idle (tap (idle (teleport talk 3.6 3.4) km 0.4) km 257) km 0.3))))))
  (let* ((claws (idle (teleport (lesson-game mods km 1) -3.0 2.5) km 0.8)))
    (shot "50-coach-claws" (idle (tap claws km #\f) km 0.3 0.016))
    (let ((guard (idle (teleport (loop with h = claws repeat 3 do (setf h (skip-step h)) finally (return h)) -3.0 -0.2) km 1.0)))
      (shot "51-coach-guard" guard)
      (shot "52-coach-dazed" (idle (tap guard km #\v) km 0.5 0.016))))
  (let* ((drawing (idle (tap (idle (teleport (lesson-game mods km 2) 0.0 3.0) km 1.0) km #\e) km 1.0)))
    (shot "53-coach-recipe-empty" drawing)
    (shot "54-coach-recipe-half" (idle (type-spell drawing km '(:open :light)) km 0.3))
    (shot "55-coach-recipe-wrong" (idle (type-spell drawing km '(:open :light :self)) km 0.3)))
  (shot "56-lesson-done" (idle (skip-lesson (lesson-game mods km 0)) km 0.6))
  (shot "57-grove-pause" (idle (tap (lesson-game mods km 0) km 256) km 0.3))
  (let ((book (idle (teleport (lesson-game mods km 4) 0.0 3.0) km 0.5)))
    (shot "58-spellbook"
          (idle (game-with book :world (book-put (book-put (book-put (game-world book) 1 '(:open :light :nearest-lantern :close))
                                                           2 '(:open :strike :nearest-foe :close))
                                                 3 '(:open :seq :open :light :nearest-lantern :close :open :strike :nearest-foe :close :close)))
                km 0.3)))
  ;; the field guide counts what has been defeated
  (let* ((counted (game-with base :world (world-set-flag (world-set-flag (game-world base) (defeated-key :imp) 7) (defeated-key :shell) 2))))
    (shot "59-journal-foes" (idle (press counted km #\j 262 262) km 0.2)))
  ;; ---- the bag --------------------------------------------------------------------------------------------------------
  (shot "40-bag" (idle (game-with base :world (world-with (game-world base) :hero (hero-with (game-hero base) :hp 4 :rice 3 :pots 2 :mon 120))) km 0.3))
  ;; ---- the spell shots -------------------------------------------------------------------------------------------
  (shot "01-hub" (idle (teleport hub -2.0 5.5) km 1.5))
  (let* ((court (idle (teleport base -30.0 18.0) km 1.0))
         (drawing (type-spell (tap court km #\e) km '(:seq :open :light :nearest-lantern :close :open :light :nearest-lantern :close))))
    (shot "02-court-draw" (idle drawing km 0.3))
    (let* ((full (type-spell drawing km '(:open :light :nearest-lantern :close :close)))
           (cast (idle (tap (tap full km 32) km #\m) km 2.2)))
      (shot "03-court-cast-slow" cast))
    (let* ((full (type-spell drawing km '(:open :light :nearest-lantern :close :close)))
           (done (cast-and-wait full km)))
      (shot "04-court-restored" (idle done km 3.5))))
  (let* ((court (idle (teleport base -30.0 18.0) km 0.5))
         (drawing (type-spell (tap court km #\e) km '(:open :light :self :close)))
         (cast (idle (tap drawing km 32) km 1.5)))
    (shot "05-blot" cast))
  (let* ((pool (game-with (idle (teleport base -8.0 -38.0) km 0.5) :solved '(:lantern-court :stone-garden)))
         (drawing (type-spell (tap pool km #\e) km '(:echo :open :leaf :open :map :light :all-lanterns :close :close :close)))
         (cast (idle (tap drawing km 32) km 1.4)))
    (shot "06-pool-echo" cast))
  ;; ---- story, people, shop, journal --------------------------------------------------------------------------------
  (shot "07-story-card" (idle (new-game :mods (load-mods *default-mods-directory*) :intro t) km 0.8))
  (let* ((near (idle (teleport base 3.4 5.2) km 0.3))
         (talk (tap near km 257)))
    (shot "08-bunbuku-talk" (idle talk km 0.4))
    (let ((shop (loop with g = talk repeat 10 until (eq (game-mode g) :shop) do (setf g (tap g km 257)) finally (return g))))
      (shot "09-shop" (idle shop km 0.2))))
  (shot "10-journal" (idle (tap (idle (teleport base -2.0 5.5) km 0.3) km #\j) km 0.2))
  ;; ---- the first ink ring --------------------------------------------------------------------------------------------
  (let* ((entered (idle (teleport (with-flags base :met-bunbuku) 16.0 -14.0) km 0.3))
         (ring (skip-cards entered km)))
    (shot "11-ink-ring-opens" (idle ring km 0.4))
    (let* ((fighting (idle ring km 2.5 0.016))
           (swung (tap fighting km #\f)))
      (shot "12-ink-ring-fight" fighting)
      (shot "13-claw-slash" (idle swung km 0.12 0.016))
      (let ((drummed (tap fighting km #\v)))
        (shot "14-belly-drum" (idle drummed km 0.25 0.016))))
    (let ((late (fold (lambda (g i) (declare (ignore i)) (fight-step g km)) (idle ring km 1.0) (make-list 320))))
      (shot "15-ring-aftermath" (idle late km 0.5))))
  ;; ---- bad luck and the boss ----------------------------------------------------------------------------------------
  (let* ((ring (skip-cards (idle (teleport (with-flags base :met-bunbuku) 16.0 -14.0) km 0.3) km))
         (hurt (let ((g (hero-with-hp ring 1)))
                 (loop repeat 800 until (eq (game-mode g) :defeat) do (setf g (idle g km 0.1 0.016)))
                 g)))
    (shot "16-defeat" (idle hurt km 0.9 0.016)))
  (let* ((late (game-with (with-flags base :met-bunbuku :ring-freed (list :solved :blight-heart))
                          :solved '(:lantern-court :stone-garden :moon-pool :blight-heart)))
         (den (idle (teleport late 64.0 -52.0) km 0.4))
         (den (skip-cards den km)))
    (shot "17-boss-den" (idle den km 3.0 0.016))
    (shot "18-boss-den-later" (idle den km 7.0 0.016)))))

;;; --- The Margins: the far regions, the leaf and the chart ------------------------------------------------------------

(when (wanted "margins")
(let* ((km (default-keymap))
       (mods (load-mods *default-mods-directory*))
       (base (new-game :mods mods :intro nil))
       (ids '(:lantern-court :stone-garden :moon-pool :reed-court :mirage-garden :quiet-bell :quote-grove))
       ;; restoring a shrine spreads a patch of colour around it; do the same for each, as the restore effect does
       (healed (idle (game-with base :solved ids      ; (and a few seconds for the "deed" toast to pass)
                                     :world (fold (lambda (w id) (let ((s (registry-shrine (game-registry base) id)))
                                                                   (world-add-zone w (v3-x (shrine-pos s)) (v3-z (shrine-pos s)) (shrine-reach s))))
                                                  (game-world base) ids))
                     km 7.0))
       (far (lambda (x z) (idle (teleport healed x z) km 1.6))))
  ;; each far region once its shrine is restored, a moment after arriving (the banner is still up)
  (shot "59-comma-marsh-blighted" (idle (teleport base -140.0 -30.0) km 1.2))
  (shot "60-comma-marsh" (funcall far -140.0 -30.0))
  (shot "61-ellipsis-dunes" (funcall far 150.0 40.0))
  (shot "62-footnote-peaks" (funcall far -22.0 146.0))
  (shot "63-quotation-wood" (funcall far -108.0 104.0))
  (shot "64-asterisk-barrens" (funcall far 104.0 -104.0))
  ;; the leaf: jump from the peaks and hold space
  (let* ((leaf (with-flags (idle (teleport healed -22.0 146.0) km 1.0) :leaf-glide))
         (high (game-with leaf :player (player-with (game-player leaf) :pos (v3+ (player-pos (game-player leaf)) (v3 0.0 16.0 0.0)))))
         (sailing (hold high km '(32 #\w) 1.6)))
    (shot "65-glide" sailing))
  ;; the chart, after a walk through every region
  (let* ((visited (fold (lambda (g p) (idle (teleport g (first p) (second p)) km 0.15))
                        base '((-150.0 -40.0) (-110.0 112.0) (-20.0 160.0) (155.0 45.0) (110.0 -112.0) (0.0 0.0))))
         (visited (fold (lambda (g id) (with-flags g (list :visited id))) visited '(:comma-marsh :ellipsis-dunes :footnote-peaks :quotation-wood :asterisk-barrens))))
    (shot "66-world-map-far" (idle (press visited km #\m) km 0.2)))))

(when (wanted "storybook")
  (let* ((km (default-keymap))
         (base (new-game :mods (load-mods *default-mods-directory*) :intro nil))
         (ids '(:lantern-court :stone-garden :moon-pool :reed-court :mirage-garden :quiet-bell :quote-grove))
         (healed (idle (game-with base :solved ids
                           :world (fold (lambda (w id) (let ((s (registry-shrine (game-registry base) id)))
                                      (world-add-zone w (v3-x (shrine-pos s)) (v3-z (shrine-pos s)) (shrine-reach s))))
                                        (game-world base) ids)) km 4.0)))
    (shot "01-hollow-blighted" (idle (teleport base -2.0 5.5) km 1.5))
    (shot "02-court-restored" (idle (teleport healed -30.0 18.0) km 1.5))
    (shot "03-comma-marsh" (idle (teleport healed -140.0 -30.0) km 1.6))
    (shot "04-ellipsis-dunes" (idle (teleport healed 150.0 40.0) km 1.6))
    (shot "05-footnote-peaks" (idle (teleport healed -22.0 146.0) km 1.6))
    (shot "06-quotation-wood" (idle (teleport healed -108.0 104.0) km 1.6))
    (let* ((court (idle (teleport base -30.0 18.0) km 1.0))
           (drawing (type-spell (tap court km #\e) km '(:open :light :nearest-lantern :close))))
      (shot "07-live-magic" (idle (tap drawing km 32) km 0.45 0.016)))
    (let* ((scene (idle (teleport healed -108.0 104.0) km 1.6))
           (photo (tap scene km #\p))
           (view (game-with photo :photo (photo-with (game-photo photo)
                                    :yaw 0.95 :pitch 0.14 :distance 10.0 :fov 0.85 :lift 1.3 :hide-ui t))))
      (shot "08-wood-photo" (idle view km 0.2)))
    (let* ((book (mapcar #'form-tokens '((:chain :nearest-foe) (:flare :nearest-foe) (:quake :nearest-foe))))
           (armed (game-with healed :solved (mapcar #'shrine-id (registry-all-shrines (game-registry base)))
                                   :world (world-set-flag (game-world healed) :spellbook (append book '(nil nil)))))
           (field (idle (teleport armed 6.0 -30.0) km 0.3))
           (field (game-with field :world (fold (lambda (w spec) (apply-effects (game-registry field) w
                                      (list (foe-spawn-effect (game-registry field) :imp (first spec) (second spec) (world-clock w)))))
                                      (game-world field) '((10.0 -33.0) (13.0 -29.0) (9.0 -26.0) (14.0 -34.0)))))
           (field (idle (hero-with-hp field 99) km 1.6 0.016)))
      (shot "09-chain" (idle (tap field km #\1) km 0.35 0.016))
      (shot "10-flare" (idle (tap field km #\2) km 0.35 0.016)))))

;;; --- The animation sheet and the bestiary: model lineups rather than game states ------------------------------------

(defun frame-shot (name frame &key (width 1280) (height 720))
  (let ((path (merge-pathnames (format nil "~A.png" name) (uiop:ensure-directory-pathname *out*))))
    (leaf-gl:render-frame-to-png path frame :width width :height height)
    (format t "wrote ~A~%" path)))

(when (wanted "storybook")
  (frame-shot "11-illustrated-enemies" (lineup-frame (subseq (creature-lineup :foes) 0 5)
              :columns 5 :gap 3.1 :distance 15.0 :pitch 0.24 :look-y 0.75 :turn 0.45)))

(when (wanted "models")
;; four rows of four poses, seen in profile; stack them for the whole sheet
(loop for start from 0 below (length +gallery-poses+) by 4 for row from 1
      do (frame-shot (format nil "20-animation-row-~D" row)
                     (gallery-frame :names (subseq +gallery-poses+ start (+ start 4)) :columns 4
                                    :distance 6.6 :gap 2.0 :pitch 0.14 :turn 1.1 :look-y 0.62)
                     :height 330))

(frame-shot "22-bestiary-foes" (lineup-frame (subseq (creature-lineup :foes) 0 20) :columns 5 :gap 4.1 :pitch 0.66 :distance 24.5 :look-y 0.4))
(frame-shot "22-bestiary-margin-foes" (lineup-frame (subseq (creature-lineup :foes) 20) :columns 4 :gap 4.6 :pitch 0.6 :distance 25.0 :look-y 0.7))
(frame-shot "23-bestiary-folk" (lineup-frame (creature-lineup :folk) :columns 3 :gap 3.4 :pitch 0.42 :distance 14.8 :look-y 0.8))
(frame-shot "24-bestiary-world" (lineup-frame (creature-lineup :world) :columns 4 :gap 3.4 :pitch 0.42 :distance 17.4 :look-y 0.8))
(frame-shot "25-bestiary-boss" (lineup-frame (creature-lineup :boss) :columns 4 :gap 6.0 :pitch 0.42 :distance 17.4 :look-y 0.8))
(frame-shot "26-scarecrow" (lineup-frame (creature-lineup :practice) :columns 4 :gap 3.0 :pitch 0.3 :distance 13.0 :look-y 1.0) :width 1100 :height 330)
(frame-shot "27-shapes" (lineup-frame (creature-lineup :shapes) :columns 6 :gap 3.3 :pitch 0.95 :distance 23.0 :look-y 0.3 :turn 0.5))
(frame-shot "28-rivals" (lineup-frame (creature-lineup :rivals) :columns 4 :gap 4.2 :pitch 0.5 :distance 23.0 :look-y 1.0)))

;;; --- The Moon Dojo and the spells' effects ------------------------------------------------------------------------------------

(defun rival-of-game (g) (first (world-of-kind (game-world g) (duel-rival (game-duel g)))))

(defun until-windup (g km move &key (limit 2400))
  "G stepped (the tanuki standing, and unbreakable) until the rival is part-way through winding up MOVE, so the warning is on the floor."
  (let ((g (hero-with-hp g 99)))
    (loop repeat limit
          for r = (rival-of-game g)
          until (and r (eq (entity-prop r :phase) :windup) (eq (entity-prop r :move) move) (> (- (world-clock (game-world g)) (entity-prop r :phase-at 0.0)) 0.4))
          do (setf g (idle g km 0.016 0.016)))
    g))

(defun in-the-ring (hall km label &optional (seconds 3.4))
  "The fight with LABEL's rival, entered from the hall of rivals and played on past the count-in."
  (idle (choose-row hall km label) km seconds 0.016))

(when (wanted "duel")
(let* ((km (default-keymap))
       (mods (load-mods *default-mods-directory*))
       (title (idle (new-game :mods mods :title t) km 3.0))
       (hall (idle (choose-row title km "Training" "Moon Dojo") km 0.4)))
  (shot "70-duel-hall" hall)
  (shot "71-duel-title" (idle (game-with title :menu (position "Training" (menu-rows title) :key #'menu-row-label :test #'string=)) km 0.2))
  (let ((count-in (idle (choose-row hall km "Gama") km 1.7 0.016)))
    (shot "72-duel-count-in" count-in))
  (let ((gama (in-the-ring hall km "Gama")))
    (shot "73-duel-fight" gama)
    (shot "74-duel-slam-warning" (until-windup gama km :slam))
    (let ((burning (idle (tap (hero-with-hp gama 99) km #\2) km 0.5 0.016)))
      (shot "75-duel-kindle" burning)
      (shot "76-duel-mark-and-strike" (idle (tap (idle (tap (idle (tap burning km #\1) km 0.9 0.016) km #\3) km 0.9 0.016) km #\4) km 0.5 0.016)))
    (shot "77-duel-mirror" (idle (tap (hero-with-hp (until-windup gama km :sweep) 99) km #\5) km 0.5 0.016))
    ;; the end of a round and the end of a match
    (let* ((rival (rival-of-game gama))
           (weak (game-with gama :world (world-update (game-world gama) (entity-id rival) (lambda (e) (entity-with-prop e :hp 1)))))
           (struck (idle (tap (hero-with-hp weak 99) km #\1) km 0.9 0.016)))
      (shot "78-duel-ko" struck))
    (shot "79-duel-results"
          (idle (finish-match (game-with gama :duel (duel-with (game-duel gama) :wins 2 :losses 1 :taken 4 :round 3))) km 0.3)))
  (shot "80-duel-kon-volley" (until-windup (in-the-ring hall km "Kon") km :volley))
  (shot "81-duel-kon-blink" (until-windup (in-the-ring hall km "Kon") km :blink))
  (let ((fukuro (in-the-ring hall km "Fukuro")))
    (shot "82-duel-fukuro-nova" (until-windup fukuro km :nova))
    (shot "83-duel-fukuro-rain" (until-windup fukuro km :rain)))
  (let* ((beaten (list :won 1 :lost 0 :best 71.0 :flawless nil))
         (champion-ready (game-with hall :settings (settings-with (game-settings hall)
                                                                  :duels (loop for k in '(:rival-gama :rival-kon :rival-fukuro) collect (cons k beaten)))))
         (champion-hall (idle champion-ready km 0.2)))
    (shot "84-duel-hall-champion" champion-hall)
    (shot "85-duel-daruma-sweep" (until-windup (in-the-ring champion-hall km "Daruma") km :sweep)))))

(when (wanted "duel")
;; the new spells in the valley: a ring of imps, and the spellbook filled with the eight
(let* ((km (default-keymap)) (mods (load-mods *default-mods-directory*))
       (base (new-game :mods mods :intro nil))
       (book (mapcar #'form-tokens '((:chain :nearest-foe) (:flare :nearest-foe) (:quake :nearest-foe) (:leech :nearest-foe) (:mark :nearest-foe))))
       (armed (game-with base :solved (mapcar #'shrine-id (registry-all-shrines (game-registry base)))
                              :world (world-set-flag (game-world base) :spellbook book)))
       (field (idle (teleport armed 6.0 -30.0) km 0.3))
       (field (game-with field :world (fold (lambda (w spec) (apply-effects (game-registry field) w (list (foe-spawn-effect (game-registry field) :imp (first spec) (second spec) (world-clock w)))))
                                            (game-world field) '((10.0 -33.0) (13.0 -29.0) (9.0 -26.0) (14.0 -34.0)))))
       (field (idle (hero-with-hp field 99) km 1.6 0.016)))
  (shot "86-spell-chain" (idle (tap field km #\1) km 0.35 0.016))
  (shot "87-spell-flare" (idle (tap field km #\2) km 0.35 0.016))
  (shot "88-spell-quake" (idle (tap field km #\3) km 0.3 0.016))
  (shot "89-spell-leech" (idle (tap field km #\4) km 0.35 0.016))))

;;; --- the spell workbench: the editor's states, made by typing the way a player does ----------------------------------------------------

(when (wanted "workbench")
(let* ((km (default-keymap)) (mods (load-mods *default-mods-directory*))
       (base (new-game :mods mods :intro nil))
       (armed (game-with base :solved (mapcar #'shrine-id (registry-all-shrines (game-registry base)))))
       (court (teleport armed -30.0 18.0))
       (open (idle (tap court km #\e) km 0.4 0.016)))
  (shot "90-workbench-empty" open)
  (shot "91-workbench-search" (idle (type-text open km "li") km 0.2 0.016))
  (let* ((spell '(:open :seq :open :light :nearest-lantern :close :open :repeat 3 :open :light :nearest-lantern :close :close :close))
         (typed (type-spell open km spell))
         (inside (tap (tap typed km 263) km 263))                               ; two steps back: inside the repeat
         (tried (tap inside km 341 #\t)))
    (shot "92-workbench-spell" (idle tried km 0.3 0.016)))
  (let* ((word '(:open :defword :double :open :n :close :open :* :n 2 :close :close))
         (use '(:open :say :open :map :double :open :range 5 :close :close :close))
         (typed (type-spell (type-spell open km word) km use))
         (typed (tap (tap typed km 263) km 263))
         (tried (tap typed km 341 #\t)))
    (shot "93-workbench-word" (idle tried km 0.3 0.016))
    (shot "94-workbench-keep" (idle (tap (type-text (tap (type-spell open km word) km 341 #\s) km "do") km 258) km 0.3 0.016)))
  (let* ((typed (type-spell open km '(:open :light :nearest-lantern :self :close :open :zork 5 :close :open :repeat 3 :close))))
    (shot "95-workbench-errors" (idle typed km 0.3 0.016)))
  (shot "96-controls" (idle (choose-row (tap court km 256) km "Settings" "Controls") km 0.2 0.016))))


;;; --- Craft: materials, weather, photo mode and the wardrobe --------------------------------------------------------------------------------

(defun swatch (name)
  "A lit ball of the surface NAME, for the materials sheet."
  (cons (string-downcase (symbol-name name))
        (lambda (root)
          (list (make-model-part :mesh :sphere :material :toon :surface name
                                 :inst (make-draw-inst :matrix (mat4-mul root (mat4-mul (mat4-translation (v3 0.0 0.8 0.0)) (mat4-scaling (v3 0.8 0.8 0.8))))
                                                       :color (v4 0.9 0.85 0.8 1.0) :params (v4 0.0 1.0 0.0 0.0)))))))

(defun weathered (game kind strength)
  "GAME's frame with KIND of weather laid over it at STRENGTH, whatever the region would have."
  (let ((f (game-frame (game-with game :settings (settings-with (game-settings game) :weather nil)))))
    (frame-with f :atmosphere (weather-atmosphere (frame-atmosphere f) kind strength)
                  :emitters (append (frame-emitters f) (weather-emitters kind strength (player-pos (game-player game)))))))

(when (wanted "craft")
(let* ((km (default-keymap))
       (mods (load-mods *default-mods-directory*))
       (base (new-game :mods mods :intro nil))
       (hub (idle base km 1.0))
       (names (mapcar #'surface-name (pmap-values (game-surface-table)))))
  ;; the materials sheet: every surface of the game's table on a ball
  (frame-shot "100-materials" (lineup-frame (mapcar #'swatch (sort (copy-list names) #'string< :key #'symbol-name)) :columns 7 :gap 2.6 :pitch 0.5 :distance 22.0 :look-y 0.4 :turn 0.0))
  ;; weather
  (let ((still (idle (teleport hub -2.0 5.5) km 1.0)))
    (loop for (kind name) in '((:rain "rain") (:snow "snow") (:mist "mist") (:dust "dust") (:blossom "blossom"))
          do (frame-shot (format nil "101-weather-~A" name) (weathered still kind 0.9))))
  ;; photo mode: the panel, then a clean picture under another sky with a filter and the casting pose
  (let* ((photo (tap (idle (teleport hub -2.0 5.5) km 0.6) km #\p))
         (framed (game-with photo :photo (photo-with (game-photo photo) :yaw 0.9 :pitch 0.25 :distance 5.0 :fov 0.7 :lift 0.9)))
         (dusk (idle (press framed km 258 258 258) km 0.4)))
    (shot "102-photo-panel" dusk)
    (shot "103-photo-clean" (idle (tap (press dusk km #\t #\t #\v) km #\h) km 0.8)))
  ;; the wardrobe: the screen with some things earned, and the tanuki in all of it
  (let* ((earned (game-with hub :world (fold (lambda (w d) (world-set-flag w (list :deed d) t)) (game-world hub) '(:first-blot :spell-slinger :spell-keeper :ring-breaker))))
         (dressed (game-with earned :world (wear (wear (wear (game-world earned) :head :mask) :neck :scarf) :hip :lantern))))
    (shot "104-wardrobe" (idle (choose-row (tap dressed km 256) km "Extras" "Wardrobe") km 1.2))
    (let ((looks (wardrobe-looks)))
      (frame-shot "105-wardrobe-head" (wardrobe-frame :looks (subseq looks 0 3) :columns 3 :distance 7.0 :gap 1.9 :look-y 0.55 :pitch 0.2))
      (frame-shot "106-wardrobe-body" (wardrobe-frame :looks (subseq looks 3 7) :columns 4 :distance 8.5 :gap 1.9 :look-y 0.55 :pitch 0.2 :turn -0.5))))
  ;; the Model Workshop: the tanuki on the studio stage, a sculpted mesh in a surface with its box, a mod's model at dusk, and a mod that would not load
  (let* ((open (idle (choose-row (tap hub km 256) km "Extras" "Workshop") km 1.5))
         (on (lambda (game label &rest props)
               (let* ((w (game-workshop game)) (i (position label (workshop-subjects w) :key #'first :test #'string=)))
                 (game-with game :workshop (apply #'workshop-with w :pick i :spin nil props))))))
    (shot "107-workshop-tanuki" (idle (game-with open :workshop (workshop-with (game-workshop open) :spin nil :outfit :all :pose 3)) km 0.3))
    (shot "108-workshop-teapot" (idle (funcall on open "teapot (mesh)" :dress :celadon :overlay :bounds :light :day) km 0.3))
    (shot "109-workshop-tea-set" (idle (funcall on open "tea-set (model)" :light :dusk) km 0.3))
    (shot "110-workshop-kasa" (idle (funcall on open "kasa (mesh)" :dress :straw :overlay :bounds :light :night) km 0.3))
    (let ((folder (merge-pathnames "tanuki-shots-mods/" (uiop:temporary-directory))))
      (ensure-directories-exist (merge-pathnames "typo/mod.lisp" folder))
      (ensure-directories-exist (merge-pathnames "tea-house/mod.lisp" folder))
      (uiop:copy-file (merge-pathnames "tea-house/mod.lisp" *default-mods-directory*) (merge-pathnames "tea-house/mod.lisp" folder))
      (with-open-file (o (merge-pathnames "typo/mod.lisp" folder) :direction :output :if-exists :supersede)
        (write-string "(define-mod typo (:requires (core)) (add-model :oops (lambda (e root time since) (list (make-model-part" o))
      (shot "111-workshop-problem" (idle (perform-requests (game-request (funcall on open "tea-set (model)") '(:reload-mods)) folder :mods-directory folder) km 0.3))
      (uiop:delete-directory-tree folder :validate t :if-does-not-exist :ignore)))))

;;; --- the feel group: dust at the feet, a hard landing, a toast, the hearts after a hit, and a rewarded dodge ---------------------------
(when (wanted "feel")
  (let* ((km (default-keymap)) (mods (load-mods *default-mods-directory*)) (base (new-game :mods mods :intro nil)) (hub (idle base km 1.0)))
    (shot "120-run-dust" (hold hub km (list #\w 340) 1.5))
    (let* ((pos (player-pos (game-player hub)))
           (falling (game-with hub :player (player-with (game-player hub) :pos (v3 (v3-x pos) (+ (v3-y pos) 6.0) (v3-z pos)) :grounded nil :vy -14.0)))
           (landed (loop with g = falling repeat 120 until (> (player-landed-at (game-player g)) 0.0) do (setf g (idle g km 0.016 0.016)) finally (return g))))
      (shot "121-hard-landing" (idle landed km 0.1 0.016)))
    (shot "122-toast" (idle (game-say hub "Autosaved. The moon remembers where you stood." 5.0) km 0.6))
    (let ((hurt (hero-with-hp hub 2))) (shot "123-hit-hearts" (idle (game-with hurt :hurt-at (game-time hurt)) km 0.1)))
    (let* ((rolling (tap hub km #\c)) (pos (player-pos (game-player rolling))))
      (shot "124-dodged" (idle (player-struck rolling (v3-x pos) (v3-z pos) 1.5 2) km 0.25 0.016)))))

;;; --- the primer group: Cho's ladder and guide at a shrine, and the lessons that prepare for the puzzles ---------------------------------
(when (wanted "primer")
  (let* ((km (default-keymap)) (mods (load-mods *default-mods-directory*)) (base (new-game :mods mods :intro nil))
         (centre (lambda (g id) (let ((p (shrine-pos (registry-shrine (game-registry g) id)))) (teleport g (v3-x p) (v3-z p)))))
         (garden (idle (funcall centre (game-with base :solved '(:lantern-court)) :stone-garden) km 1.0))
         (guided (idle (press garden km #\h #\h #\h #\h) km 0.4)))
    (shot "130-cho-clue" (idle (press garden km #\h) km 0.5))
    (shot "131-cho-shape" (idle (press garden km #\h #\h #\h) km 0.5))
    (shot "132-guide-explore" guided)
    (shot "133-guide-draw" (idle (press guided km #\e) km 0.3))
    (shot "134-guide-half" (idle (press guided km #\e #\r #\e #\p #\e #\a #\t 257 #\3 257) km 0.3))
    (let* ((reed (idle (funcall centre (game-with base :solved '(:lantern-court :stone-garden)) :reed-court) km 1.0))
           (reed (idle (press reed km #\h #\h #\h #\h) km 0.4)))
      (shot "135-guide-marker" reed))
    ;; the lessons
    (let* ((title (idle (new-game :mods mods :title t) km 3.0)) (lessons (idle (choose-row title km "Training" "Training Grove") km 0.3)))
      (shot "136-primer-lessons" (idle (press lessons km 264 264 264 264 264 264 264 264) km 0.2)))
    (let ((g (lesson-game mods km 7)))
      (setf g (idle (teleport g 0.0 3.0) km 1.0))
      (loop repeat 3 do (setf g (idle (skip-step g) km 0.3)))
      ;; turn the camera north, toward the practice moon pool
      (shot "137-lesson-echo" (idle (game-with g :rig (rig-with (game-rig g) :yaw 3.1416)) km 0.5)))
    (let ((g (lesson-game mods km 5)))
      (loop repeat 20 until (eq (game-mode g) :menu) do (setf g (idle (skip-step g) km 0.2)))
      (shot "138-offer-primer" (idle g km 0.4)))))

;;; ---- the menus: the title and pause screens, and the three doors (Practice, Extras, Settings) ---------------------------
(when (wanted "menus")
  (let* ((km (default-keymap)) (mods (load-mods *default-mods-directory*)) (hub (idle (new-game :mods mods :intro nil) km 1.0))
         (title (idle (new-game :mods mods :title t) km 3.0)) (paused (idle (tap hub km 256) km 0.3)))
    (shot "30-title" title)
    (shot "35-pause" paused)
    (shot "142-practice" (idle (choose-row paused km "Training") km 0.3))
    (shot "143-extras" (idle (choose-row paused km "Extras") km 0.3))
    (shot "33-options" (idle (choose-row paused km "Settings") km 0.3))
    (shot "145-settings-title" (idle (choose-row title km "Settings") km 0.3))
    (shot "42-lessons" (idle (choose-row title km "Training" "Training Grove") km 0.3))
    (shot "96-controls" (idle (choose-row paused km "Settings" "Controls") km 0.3))
    (shot "34-mods" (idle (choose-row title km "Extras" "Mods") km 0.3))))


;;; --- Effects: each kind caught mid-flight, the warnings on the ground, and the effect geometry on a sheet ------------------------------------

(defun fx-scene (game kind age &key (size 1.5) (hue :bolt) (life 1.0) (dist 3.2) (aim 1.0) (text "7"))
  "GAME with a KIND effect begun DIST in front of the tanuki, aimed across the screen, and played on AGE seconds."
  (let* ((km (default-keymap)) (g (idle game km 0.4 0.016))
         (pos (player-pos (game-player g))) (yaw (player-yaw (game-player g)))
         (x (+ (v3-x pos) (* dist (sin yaw)))) (z (+ (v3-z pos) (* dist (cos yaw))))
         (g (game-with g :world (world-flourish (game-world g) kind x z :to-x (+ x (* aim 3.5 (cos yaw))) :to-z (- z (* aim 3.5 (sin yaw)))
                                                :size size :life life :hue hue :text text))))
    (idle g km age 0.016)))

(defun warning-scene (game kind &key (radius 0.9) (progress 0.6))
  "GAME with an imp three steps in front of the tanuki, caught PROGRESS of the way through winding up a blow whose warning is KIND, aimed across the screen."
  (let* ((km (default-keymap)) (g (idle game km 0.3 0.016)) (registry (game-registry g)) (player (game-player g))
         (pos (player-pos player)) (yaw (player-yaw player))
         (x (+ (v3-x pos) (* 3.0 (sin yaw)))) (z (+ (v3-z pos) (* 3.0 (cos yaw)))) (ax (cos yaw)) (az (- (sin yaw)))
         (g (game-with g :world (apply-effects registry (game-world g) (list (foe-spawn-effect registry :imp x z (world-clock (game-world g)))))))
         (foe (find :imp (living-foes registry (game-world g)) :key #'entity-kind)) (clock (world-clock (game-world g)))
         (props `((:phase . :windup) (:phase-at . ,(- clock progress)) (:t-windup . 1.0) (:tele-kind . ,kind) (:tele-x . ,x) (:tele-z . ,z)
                  (:tele-r . ,radius) (:tele-len . 8.0) (:aim-x . ,ax) (:aim-z . ,az))))
    (game-with g :world (world-update (game-world g) (entity-id foe)
                                      (lambda (e) (reduce (lambda (e pair) (entity-with-prop e (car pair) (cdr pair))) props :initial-value e))))))

(defun fx-kit-frame ()
  "PURE: every kind of effect geometry in one picture, each lit with the material it is made for: flat things and shells on the floor, then the ribbons."
  (let* ((meshes (game-mesh-catalogue)) (columns 5) (gap 4.4) (gold (v4 1.0 0.78 0.45 1.0)) (blue (v4 0.55 0.8 1.0 1.0)) (green (v4 0.6 1.0 0.7 1.0))
         (entries
           (list (list "ring" :fx-ring :shell gold 1.3) (list "arc" :fx-arc :shell gold 1.3) (list "disc" :fx-disc :shell blue 1.3)
                 (list "sector" :fx-sector-3 :shell gold 1.4) (list "lane" :fx-lane :shell green 1.3)
                 (list "crescent" :fx-crescent-wide :shell gold 1.4) (list "orb" :fx-orb :shell blue 1.0 :rim 1.0) (list "dome" :fx-dome :shell blue 1.2 :rim 1.0)
                 (list "shaft" :fx-shaft :shell blue 1.1 :tall 1.8 :rim 0.8) (list "torus" :fx-torus :shell green 1.2)
                 (list "knot" :fx-knot :shell gold 1.1 :rim 0.6) (list "tetra" :fx-tetra :shell blue 0.8 :rim 0.6) (list "octa" :fx-octa :shell green 0.8 :rim 0.6)
                 (list "ico" :fx-ico :shell gold 0.8 :rim 0.6) (list "crystal" :fx-crystal :shell blue 1.0 :tall 1.9 :rim 1.0)
                 (list "helix" :fx-helix :energy gold 1.0 :tall 2.0 :width 0.05) (list "rays" :fx-rays :energy blue 1.2 :width 0.05)
                 (list "bolt" :fx-bolt-2 :energy blue 2.4 :width 0.05) (list "beam" :fx-beam-1 :energy green 2.4 :width 0.06)
                 (list "forks" :fx-fork-1 :energy gold 2.4 :width 0.05)))
         (rows (ceiling (length entries) columns))
         (xs (lambda (i) (* gap (- (mod i columns) (/ (1- columns) 2.0)))))
         (zs (lambda (i) (* gap 0.95 (- (floor i columns) (/ (1- rows) 2.0)))))
         (camera (make-camera :eye (v3 0.0 15.0 19.0) :target (v3 0.0 0.4 0.4) :fov 0.62))
         (groups (loop for material in '(:shell :energy)
                       collect (cons material
                                     (loop for (nil mesh m colour size . options) in entries for i from 0
                                           when (eq m material)
                                             collect (let ((tall (or (getf options :tall) size)) (width (or (getf options :width) 0.0)) (rim (or (getf options :rim) 0.0)))
                                                       (list mesh (make-draw-inst :matrix (mat4-trs (v3 (funcall xs i) 0.05 (funcall zs i)) (quat-identity) (v3 (* 0.75 size) (* 0.75 tall) (* 0.75 size)))
                                                                                  :color colour :params (v4 1.7 0.0 (float i 1.0) (if (eq m :shell) rim width)))))))))
         (batches (loop for (material . specs) in groups
                        append (loop for (mesh inst) in specs collect (batch-of (list :kit mesh) (pmap-get meshes mesh) material (list inst))))))
    (multiple-value-bind (proj view) (camera-projection-view camera (/ 1280.0 720.0))
      (make-frame :time 2.3 :camera camera :atmosphere (make-atmosphere :restoration 1.0 :fog-density 0.003 :horizon (v4 0.05 0.05 0.1 1.0) :zenith (v4 0.02 0.02 0.06 1.0) :ambient (v4 0.04 0.04 0.08 1.0))
                  :batches (append (list (batch-of :floor (pmap-get meshes :disc) :toon
                                                   (list (make-draw-inst :matrix (mat4-trs (v3 0 -0.01 0) (quat-identity) (v3 40 1 40)) :color (rgb 0.05 0.05 0.09) :params (v4 0 0 0 0)))))
                                   batches)
                  :postfx (make-postfx :vignette 0.2)
                  :ui (loop for (label) in entries for i from 0
                            collect (let* ((p (mat4-transform-point (mat4-mul proj view) (v3 (funcall xs i) 0.0 (+ 1.9 (funcall zs i)))))
                                           (sx (* 640.0 (+ 1.0 (v3-x p)))) (sy (* 360.0 (- 1.0 (v3-y p)))))
                                      (ui-text (- sx (/ (ui-text-width label 2) 2)) sy 2 label (v4 1.0 0.95 0.8 1.0))))))))

(when (wanted "fx")
  (let* ((km (default-keymap)) (mods (load-mods *default-mods-directory*)) (base (new-game :mods mods :intro nil)))
    (shot "150-fx-bolt" (fx-scene base :bolt 0.2 :size 1.4 :hue :bolt))
    (shot "151-fx-slash" (fx-scene base :slash 0.14 :size 1.6 :hue :gold :life 0.5))
    (shot "152-fx-pillar" (fx-scene base :pillar 0.4 :size 1.4 :hue :moon :life 1.2))
    (shot "153-fx-shock" (fx-scene base :shock 0.3 :size 4.0 :hue :earth :life 0.8))
    (shot "154-fx-dome" (fx-scene base :dome 0.35 :size 2.0 :hue :mirror :life 1.2))
    (shot "155-fx-fissure" (fx-scene base :fissure 0.3 :size 1.2 :hue :earth))
    (shot "156-fx-beam" (fx-scene base :beam 0.3 :size 1.2 :hue :leaf :life 1.2))
    (shot "157-fx-heal" (fx-scene base :heal 0.4 :size 1.2 :hue :leaf :life 1.4 :dist 0.0))
    (shot "158-fx-sigil" (fx-scene base :sigil 0.4 :size 1.6 :hue :gold :life 1.5 :dist 2.0))
    (shot "159-fx-runes" (fx-scene base :runes 0.5 :size 3.0 :hue :ink :life 1.6))
    (shot "160-fx-burst" (fx-scene base :burst 0.18 :size 1.8 :hue :fire :life 0.6))
    (shot "161-fx-fan-warning" (warning-scene base :fan :radius 0.6))
    (shot "162-fx-line-warning" (warning-scene base :line :radius 1.2))
    (frame-shot "163-fx-kit" (fx-kit-frame))))

;;; Combat polish proof: actual AI and actual keys; no forced poses or hit events.
(when (wanted "combat-polish")
  (let* ((km (default-keymap))
         (base (new-game :mods (load-mods *default-mods-directory*) :intro nil))
         ;; An isolated sparring fixture inside the same native valley. Keep the
         ;; landscape; remove unrelated enemies and arena triggers for repeatability.
         (base (game-with base
                          :world (world-add-zone
                                  (fold (lambda (w e) (world-remove w (entity-id e))) (game-world base)
                                        (remove-if-not
                                         (lambda (e) (or (entity-foe (game-registry base) e) (member (entity-kind e) '(:arena :blob))))
                                         (world-entity-list (game-world base)))) 0.0 8.0 32.0)
                          :rig (make-rig :yaw 0.0 :pitch 0.40 :focus (v3 0.0 1.5 8.0))))
         (base (idle (game-with base :player (player-with (game-player base) :yaw 3.14159)) km 0.6))
         (registry (game-registry base))
         (spawn (lambda (g kind x z)
                  (game-with g :world
                    (apply-effects registry (game-world g)
                                   (list (foe-spawn-effect registry kind x z (world-clock (game-world g))))))))
         (shell (funcall spawn base :shell 0.0 5.5))
         (shell (idle shell km 1.25 0.016)))
    (shot "01-shell-windup" shell)
    (let ((drum (idle (tap shell km #\v) km 0.64 0.016)))
      (shot "02-drum-impact" drum)
      (shot "03-shell-counter" (idle (tap (idle drum km 0.45 0.016) km #\f) km 0.16 0.016)))
    (let* ((imp (funcall spawn base :imp 0.0 5.5))
           (imp (idle imp km 1.25 0.016)))
      (shot "04-imp-warning" imp)
      (shot "05-roll" (idle (tap imp km #\d #\c) km 0.18 0.016)))
    (let* ((fight (funcall spawn base :imp 0.0 5.4))
           (fight (idle fight km 0.95 0.016))
           (swipe (idle (tap fight km #\f) km 0.15 0.016)))
      (shot "06-claw-swipe" swipe)
      (shot "07-second-claw" (idle (tap (idle swipe km 0.22 0.016) km #\f) km 0.15 0.016)))
    (let ((crowd (idle (funcall spawn (funcall spawn (funcall spawn base :imp 1.8 6.8)
                                             :imp -2.1 8.0) :imp 0.0 5.5) km 1.2 0.016)))
      (shot "08-crowd-pressure" crowd))))

(when (wanted "frontier")
  (let* ((km (default-keymap)) (base (new-game :intro nil)))
    (loop for (id title x z theme) in +frontier-villages+ for i from 1
          do (let* ((g (teleport base x (+ z 13.0)))
                    (g (game-with g :rig (make-rig :yaw 0.0 :pitch 0.40 :focus (v3 x (+ 1.5 (terrain-height (game-terrain g) x (+ z 13.0))) (+ z 13.0)))))
                    (g (idle (game-with g :player (player-with (game-player g) :yaw 3.14159)) km 0.45 0.016)))
               (shot (format nil "~2,'0d-~(~A~)" i id) g)))
    (let* ((g (teleport base -286.0 -115.0))
           (g (game-with g :rig (make-rig :yaw 0.0 :pitch 0.40 :focus (v3 -286.0 (+ 1.5 (terrain-height (game-terrain g) -286.0 -115.0)) -115.0))))
           (g (idle g km 1.3 0.016)))
      (shot "05-frontier-event" g))))
