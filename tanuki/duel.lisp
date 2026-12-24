;;;; duel.lisp — the Moon Dojo's match: rounds, the count-in, the knock-out, the score and the record book.
;;;;
;;;; A duel is the ordinary game played on a fresh little world: only the dojo's ring and one rival, the tanuki with six
;;;; hearts and every word it could ever learn. All of it is a DUEL record in the game plus pure functions game -> game:
;;;; START-DUEL builds the world, BEGIN-ROUND resets the ring, and DUEL-TICK (called after every step, like the tutorial's
;;;; COACH-TICK) moves the match from phase to phase by the world's clock, which only runs while the fight does, so pausing
;;;; stops the count-in as well. The game the duel was started from is kept in the record, exactly as it was, and LEAVE-DUEL
;;;; gives it back. Nothing in the dojo is saved, counted towards a deed or paid out: only the record against each rival is kept.

(in-package :tanuki)

(defparameter +duel-wins+ 2 "Rounds that win a match: best of three.")
(defparameter +duel-hearts+ 6 "The tanuki's hearts in the ring, whatever the adventure's.")
(defparameter +duel-ink+ 8 "The tanuki's ink in the ring.")
(defparameter +duel-count-in+ 2.4 "Seconds from a round being set up to the word FIGHT.")
(defparameter +duel-rival-appears+ 1.3 "Seconds into the count-in when the rival rises out of the floor, so that it is ready at FIGHT.")
(defparameter +duel-ko-time+ 0.7 "Seconds of the world's clock a round's last moments last. They are played in slow motion.")
(defparameter +duel-slow-motion+ 0.35 "How fast time runs while a round is ending.")
(defparameter +duel-spells+
  '((:strike :nearest-foe) (:kindle :nearest-foe) (:snare :nearest-foe) (:shatter :nearest-stunned) (:mirror :self))
  "The spellbook the tanuki brings to the ring when its own is empty: a lance, a fire, a snare and the blow that breaks what is
snared, and a mirror. Slots 1 to 5.")

(defun duel-rival-def (g) (registry-rival (game-registry g) (duel-rival (game-duel g))))

;;; --- The record book ----------------------------------------------------------------------------------------------------------

(defun duel-record (settings kind) "(:won n :lost n :best seconds :flawless boolean) against KIND."  (cdr (assoc kind (settings-duels settings))))
(defun duel-beaten-p (settings kind) (plusp (getf (duel-record settings kind) :won 0)))

(defun rival-unlocked-p (g rival)
  "True once every rival that RIVAL needs has been beaten."
  (every (lambda (kind) (duel-beaten-p (game-settings g) kind)) (rival-needs rival)))

(defun note-duel-result (settings kind won seconds flawless)
  "PURE: SETTINGS with one more match against KIND written in: won or lost, the fastest win, and whether any win was flawless."
  (let* ((old (duel-record settings kind))
         (best (getf old :best)) (record (list :won (+ (getf old :won 0) (if won 1 0)) :lost (+ (getf old :lost 0) (if won 0 1))
                                               :best (if won (if best (min best seconds) seconds) best)
                                               :flawless (or (getf old :flawless) (and won flawless)))))
    (settings-with settings :duels (cons (cons kind record) (remove kind (settings-duels settings) :key #'car)))))

(defun format-record (record)
  "A line about a record: Won 2, lost 1. Fastest win 0:48. Flawless."
  (if (null record)
      "Not faced yet."
      (format nil "Won ~D, lost ~D.~@[ Fastest win ~A.~]~:[~; Flawless.~]" (getf record :won 0) (getf record :lost 0)
              (and (getf record :best) (format-playtime (getf record :best))) (getf record :flawless))))

;;; --- Setting up -------------------------------------------------------------------------------------------------------------------

(defun duel-world (difficulty book time)
  "The world of a duel: the dojo's ring and the tanuki, six hearts and full ink, BOOK in the spellbook, nothing else."
  (multiple-value-bind (cx cz) (dojo-centre)
    (let ((world (world-add (world-set-flag (world-set-flag (make-world :time time) :difficulty difficulty) :spellbook book)
                            :dojo (v3 cx 0.0 cz) :radius (getf +dojo+ :radius) :lit 0.0)))
      (world-with (world-set-flag world :elemental-practice t) :hero (make-hero :hp +duel-hearts+ :max-hp +duel-hearts+ :ink (float +duel-ink+ 1.0) :max-ink +duel-ink+)))))

(defun duel-start-position (terrain)
  "(values x z y) where the tanuki stands at the start of a round: on the near side of the ring."
  (multiple-value-bind (cx cz) (dojo-centre)
    (let ((z (+ cz 6.0))) (values cx z (terrain-height terrain cx z)))))

(defun begin-round (g)
  "The ring cleared, the tanuki at its end of it with full hearts and ink, the count-in started."
  (let* ((world (game-world g)) (hero (world-hero world))
         (world (fold (lambda (w e) (if (eq (entity-kind e) :dojo) w (world-remove w (entity-id e)))) world (world-entity-list world)))
         (world (world-with (world-set-flag world :mirror-until -1.0) :events '()
                            :hero (hero-with hero :hp (hero-max-hp hero) :ink (float (hero-max-ink hero) 1.0) :ward-until -1.0))))
    (multiple-value-bind (x z y) (duel-start-position (game-terrain g))
      (game-with g :mode :explore :scene '() :casts '() :snapshot nil :editor (make-editor) :freeze-until 0.0 :world world
                   :player (make-player :pos (v3 x y z) :yaw +pi+)
                   :rig (rig-with (start-rig) :yaw 0.0 :pitch 0.42 :focus (v3 x (+ y 1.5) z))
                   :duel (duel-with (game-duel g) :phase :intro :since (world-clock world) :winner nil)))))

(defun start-duel (g rival)
  "PURE: G taken to the Moon Dojo to face RIVAL (a foe kind). What G was (the title screen, the paused adventure, or the last
duel's results) is kept in the record so that leaving gives it back untouched. The adventure's difficulty and its spellbook, if it has
one, come along."
  (let* ((back (if (game-duel g) (duel-back (game-duel g)) g)) (registry (game-registry g))
         (mine (spellbook (game-world back)))
         (book (if (some #'identity mine) mine (mapcar #'form-tokens +duel-spells+)))
         (fresh (game-reset (game-with g :selected-race :tanuki) :difficulty (difficulty-of (game-world back)) :intro nil)))
    (begin-round (game-with fresh :world (world-set-flag (duel-world (difficulty-of (game-world back)) book (game-time g)) :hero-race :tanuki)
                                  :solved (mapcar #'shrine-id (registry-all-shrines registry))
                                  :duel (make-duel :rival rival :back back)))))

(defun leave-duel (g)
  "PURE: the game the duel was started from, with the settings, saves-on-disk list and requests the program has since added
(the record book among them); the title screen again, or the adventure resumed."
  (let* ((back (duel-back (game-duel g)))
         (back (game-with back :settings (game-settings g) :outbox (game-outbox g) :slots (game-slots g) :time (game-time g))))
    (if (eq (getf (game-scene back) :base) :title)
        back
        (game-with back :mode :explore :scene '() :menu 0))))

;;; --- The rounds -------------------------------------------------------------------------------------------------------------------

(defun duel-clock (g) (world-clock (game-world g)))
(defun duel-age (g) "Seconds, by the world's clock, since the phase began." (- (duel-clock g) (duel-since (game-duel g))))

(defun duel-rival-entities (g) (world-of-kind (game-world g) (duel-rival (game-duel g))))
(defun duel-rival-alive-p (g)
  (let ((kind (duel-rival (game-duel g))))
    (and (find kind (living-foes (game-registry g) (game-world g)) :key #'entity-kind) t)))

(defun duel-decided-p (d) (or (>= (duel-wins d) +duel-wins+) (>= (duel-losses d) +duel-wins+)))

(defun spawn-rival (g)
  "The rival rises out of the floor at its end of the ring and says its piece."
  (multiple-value-bind (cx cz) (dojo-centre)
    (let* ((registry (game-registry g)) (world (game-world g)) (kind (duel-rival (game-duel g))) (def (duel-rival-def g))
           (x cx) (z (- cz 6.0)) (clock (world-clock world))
           (world (world-flourish world :runes x z :lift 0.2 :size 4.0 :hue (rival-hue def) :life 1.4))
           (world (apply-effects registry world (list (foe-spawn-effect registry kind x z clock :arena-x cx :arena-z cz
                                                                          :arena-r (getf +dojo+ :radius))))))
      (game-say (game-with g :world world) (format nil "~A: \"~A\"" (rival-name def) (rival-taunt def)) 2.6))))

(defun finish-round (g winner)
  "The round is over: the score changes and the world slows down for the last moments."
  (let* ((d (game-duel g)) (hero (game-hero g)) (def (duel-rival-def g)) (clock (duel-clock g))
         (lost (- (hero-max-hp hero) (max 0 (hero-hp hero))))
         (you (eq winner :you)) (pp (player-pos (game-player g)))
         (world (if you (game-world g) (world-flourish (game-world g) :runes (v3-x pp) (v3-z pp) :lift 0.3 :size 4.0 :hue (rival-hue def) :life 1.3))))
    (game-say (game-with g :world world :shake (max 0.9 (game-shake g))
                           :duel (duel-with d :phase :ko :since clock :winner winner :taken (+ (duel-taken d) lost)
                                              :wins (+ (duel-wins d) (if you 1 0)) :losses (+ (duel-losses d) (if you 0 1))))
              (if you (format nil "~A: \"~A\"" (rival-name def) (rival-defeat def)) (format nil "~A takes the round." (rival-name def)))
              2.4)))

(defun spells-cast (world) (+ (world-flag world :casts 0) (world-flag world :book-casts 0)))

(defun finish-match (g)
  "The match is decided: the record is written and the results screen opens."
  (let* ((d (game-duel g)) (won (>= (duel-wins d) +duel-wins+)) (clock (duel-clock g)) (seconds (- clock (duel-started d)))
         (settings (note-duel-result (game-settings g) (duel-rival d) won seconds (zerop (duel-taken d)))))
    (game-request (game-with g :settings settings :mode :menu :menu 0 :scene (list :screen :duel-done :base :duel)
                               :duel (duel-with d :phase :over :since clock))
                  '(:settings))))

(defun tick-intro (g)
  (let ((age (duel-age g)))
    (cond ((and (>= age +duel-rival-appears+) (null (duel-rival-entities g))) (spawn-rival g))
          ((>= age +duel-count-in+) (game-with g :duel (duel-with (game-duel g) :phase :fight :since (duel-clock g))))
          (t g))))

(defun tick-fight (g)
  "The round ends the moment the rival falls or the tanuki's last heart goes. If both happen together, the tanuki wins it."
  (cond ((not (duel-rival-alive-p g)) (finish-round g :you))
        ((<= (hero-hp (game-hero g)) 0) (finish-round g :rival))
        (t g)))

(defun tick-ko (g)
  (if (< (duel-age g) +duel-ko-time+)
      g
      (let ((d (game-duel g)))
        (if (duel-decided-p d)
            (finish-match g)
            (begin-round (game-with g :duel (duel-with d :round (1+ (duel-round d)))))))))

(defun duel-tick (g)
  "PURE: called after every frame. Moves the match along when the fight is on; does nothing in menus or outside a duel."
  (let ((d (game-duel g)))
    (if (and d (eq (game-mode g) :explore))
        (ecase (duel-phase d)
          (:intro (tick-intro g)) (:fight (tick-fight g)) (:ko (tick-ko g)) (:over g))
        g)))

;;; --- Time and keys in the ring --------------------------------------------------------------------------------------------------

(defun duel-time-scale (g)
  "1, except in the last moments of a round, when time runs slow."
  (if (and (game-duel g) (eq (duel-phase (game-duel g)) :ko) (eq (game-mode g) :explore)) +duel-slow-motion+ 1.0))

(defun duel-input (g input)
  "INPUT as the ring allows it: while a round ends the tanuki cannot move or strike (only ESC, the pause menu, still works)."
  (if (and (game-duel g) (eq (duel-phase (game-duel g)) :ko))
      (input-with input :held 0 :released 0 :mouse-dx 0.0 :mouse-dy 0.0 :scroll 0.0
                        :pressed (logand (input-pressed input) (action-mask input :escape)))
      input))

;;; --- What the results say ---------------------------------------------------------------------------------------------------------

(defun duel-summary-lines (g)
  "The results card: who won, the rounds, the time, the hearts lost and spells cast, and whether it was flawless."
  (let* ((d (game-duel g)) (def (duel-rival-def g)) (won (>= (duel-wins d) +duel-wins+)) (seconds (- (duel-since d) (duel-started d))))
    (list (if won (format nil "You beat ~A, ~A." (rival-name def) (rival-epithet def)) (format nil "~A, ~A, wins the match." (rival-name def) (rival-epithet def)))
          (format nil "Rounds ~D - ~D.  Time ~A." (duel-wins d) (duel-losses d) (format-playtime seconds))
          (format nil "Hearts lost ~D.  Spells cast ~D." (duel-taken d) (spells-cast (game-world g)))
          (cond ((and won (zerop (duel-taken d))) "Flawless: not a single heart lost.")
                (won "The Moon Dojo applauds.")
                (t "Every round is a lesson. Ask for a rematch.")))))
