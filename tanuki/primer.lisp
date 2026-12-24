;;;; primer.lisp — Cho's ladder: help for a player who is stuck at a shrine, one rung at a time.
;;;;
;;;; A shrine may carry CLUES (sentences, the gentlest first) and an ANSWER (the plays that solve it, see the SHRINE record).
;;;; Asking Cho for help (H) beside a shrine that is still waiting climbs one rung per press:
;;;;
;;;;     the idea  ->  the words  ->  the shape of the spell (derived from the answer: names kept, blanks for the rest)
;;;;               ->  the answer: the mandala is shown the spell, the palette glows at the next word, and a marker
;;;;                   stands where each play is to be cast from.
;;;;
;;;; Nothing here is stored but two counters in the world's flags, so a save keeps your place on the ladder:
;;;;     (:cho shrine-id)      how many rungs have been asked for
;;;;     (:guided shrine-id)   how many of the answer's plays have been cast (rewinding a cast takes the count back too)
;;;; Everything else is computed from the game: the rungs from the shrine, the guide from the rungs and the counters.

(in-package :tanuki)

(defparameter *help-range* 34.0 "How near a shrine the tanuki must be for Cho to help with its puzzle.")

;;; --- Which shrine? -------------------------------------------------------------------------------------------------

(defun nearest-shrine (game)
  "(values shrine distance) for the shrine closest to the tanuki."
  (let ((pos (player-pos (game-player game))) (best nil) (best-d 1e9))
    (dolist (s (registry-all-shrines (game-registry game)) (values best best-d))
      (let ((d (xz-distance (shrine-pos s) pos))) (when (< d best-d) (setf best s best-d d))))))

(defun shrine-open-p (g shrine)
  "Is SHRINE waiting to be solved: not yet restored, and everything it needs restored?"
  (let ((solved (game-solved g)))
    (and (not (member (shrine-id shrine) solved))
         (every (lambda (id) (member id solved)) (shrine-requires shrine)))))

(defun help-shrine (g)
  "The shrine Cho can help with: the nearest one, if it is within *HELP-RANGE* and waiting. Never in the training grove or a duel."
  (unless (side-trip-p g)
    (multiple-value-bind (shrine distance) (nearest-shrine g)
      (and shrine (< distance *help-range*) (shrine-open-p g shrine) shrine))))

;;; --- The rungs --------------------------------------------------------------------------------------------------------

(defun spell-skeleton (tokens)
  "The shape of a spell as text: every ring keeps the verb it starts with, and every other word or number is a blank.
(:open :repeat 3 :open :shove :all-stones :close :close) is \"(repeat _ (shove _))\"."
  (let ((pieces '()) (head nil))
    (dolist (token tokens)
      (case token
        (:open (push "(" pieces) (setf head t))
        (:close (push ")" pieces) (setf head nil))
        (t (push (if head (token-display token) "_") pieces) (setf head nil))))
    (with-output-to-string (out)
      (let ((previous nil))
        (dolist (piece (nreverse pieces))
          (when (and previous (string/= previous "(") (string/= piece ")")) (write-char #\Space out))
          (write-string piece out)
          (setf previous piece))))))

(defun answer-skeleton (plays)
  "The shapes of the spells in PLAYS, each once, side by side."
  (format nil "~{~A~^   ~}" (remove-duplicates (mapcar (lambda (play) (spell-skeleton (getf play :spell))) plays) :test #'string= :from-end t)))

(defun ladder-rungs (shrine)
  "PURE: the rungs of SHRINE's ladder, gentlest first, each (kind text): :CLUE (a sentence of the shrine's own), :SHAPE (the skeleton of
the answer) and, last, :ANSWER (shown by the guide). A shrine with neither clues nor an answer has its hint for a single rung."
  (let ((clues (shrine-clues shrine)) (answer (shrine-answer shrine)))
    (if (and (null clues) (null answer))
        (list (list :clue (shrine-hint shrine)))
        (append (mapcar (lambda (clue) (list :clue clue)) clues)
                (when answer (list (list :shape (answer-skeleton answer)) (list :answer "")))))))

(defun lessons-for (registry shrine-id)
  "(number . lesson) for each training lesson that prepares for SHRINE-ID, numbered the way the lesson list numbers them."
  (loop for lesson in (registry-lessons registry) for n from 1
        when (member shrine-id (lesson-for lesson)) collect (cons n lesson)))

(defun cho-asked (g shrine) (world-flag (game-world g) (list :cho (shrine-id shrine)) 0))

(defun rung-text (g shrine k)
  "What Cho says for rung K (counting from 0) of SHRINE's ladder."
  (let* ((rungs (ladder-rungs shrine)) (n (length rungs)) (rung (nth k rungs)) (lessons (and (zerop k) (lessons-for (game-registry g) (shrine-id shrine)))))
    (message-format "Cho (~D/~D): ~A~@[ The training grove has ~{lesson ~D, ~A~^, and ~}, for just this.~]"
            (1+ k) n
            (ecase (first rung)
              (:clue (second rung))
              (:shape (message-format "The shape of it is ~A. The blanks are yours to fill. Ask me once more and I will guide your hand." (second rung)))
              (:answer (if (rest (shrine-answer shrine))
                           (message-format "~D plays, one after another. Press E: the words glow in the mandala, and a marker shows where to stand." (length (shrine-answer shrine)))
                           "Press E: the words glow in the mandala, and I will tell you when it is whole.")))
            (loop for (number . lesson) in lessons append (list number (lesson-title lesson))))))

(defun ask-cho (g)
  "PURE: (values game text). Cho is asked for help: if a shrine is waiting nearby, the next rung of its ladder is said (TEXT) and the
count of rungs asked for goes up by one, never past the last. TEXT is NIL when there is no shrine to help with."
  (let ((shrine (help-shrine g)))
    (if (null shrine)
        (values g nil)
        (let* ((n (length (ladder-rungs shrine))) (asked (cho-asked g shrine)) (world (game-world g)))
          (values (game-with g :world (world-set-flag world (list :cho (shrine-id shrine)) (min n (1+ asked))))
                  (rung-text g shrine (min asked (1- n))))))))

;;; --- The guide --------------------------------------------------------------------------------------------------------------

(defun guided-count (g shrine) (world-flag (game-world g) (list :guided (shrine-id shrine)) 0))

(defun guide-state (g)
  "PURE: NIL, or a plist describing the guide: :SHRINE, :PLAY (the one to cast now), :INDEX (from 0) and :TOTAL. The guide is on once
Cho has been asked for every rung down to the answer, and stays on until the shrine is restored."
  (let ((shrine (help-shrine g)))
    (when (and shrine (shrine-answer shrine) (>= (cho-asked g shrine) (length (ladder-rungs shrine))))
      (let* ((plays (shrine-answer shrine)) (total (length plays)) (index (min (guided-count g shrine) (1- total))))
        (list :shrine shrine :play (nth index plays) :index index :total total)))))

(defun guide-spell (g)
  "The spell the guide wants drawn now, or NIL."
  (getf (getf (guide-state g) :play) :spell))

(defun guide-marker (g)
  "(x z) of the place the guide wants the next play cast from, while the tanuki is farther than two paces from it; otherwise NIL."
  (let ((state (guide-state g)))
    (when state
      (destructuring-bind (dx dz) (or (getf (getf state :play) :at) '(0.0 0.0))
        (let* ((pos (shrine-pos (getf state :shrine))) (x (+ (v3-x pos) dx)) (z (+ (v3-z pos) dz)))
          (when (> (xz-distance (player-pos (game-player g)) (v3 x 0.0 z)) 2.0) (list x z)))))))

(defun guide-undone (registry before now)
  "NOW with the counts of guided plays taken from BEFORE. A rewind puts the puzzle back as it was, so the plays made on it since
are still to be made; the counts (which live in the world's flags, and flags are otherwise left alone by a late rewind) go back with it."
  (fold (lambda (world shrine)
          (let* ((key (list :guided (shrine-id shrine))) (then (world-flag before key 0)))
            (if (eql then (world-flag world key 0)) world (world-set-flag world key then))))
        now (registry-all-shrines registry)))

(defun guided-world (g tokens world)
  "WORLD, with the count of guided plays raised if TOKENS are the spell the guide asked for: called as a cast begins,
on the world the cast will run in, so a rewind (which brings back the world from before) takes the count back too."
  (let ((state (guide-state g)))
    (if (and state (equal tokens (getf (getf state :play) :spell)))
        (let ((key (list :guided (shrine-id (getf state :shrine)))))
          (world-set-flag world key (1+ (world-flag world key 0))))
        world)))
