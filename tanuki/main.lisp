;;;; main.lisp — everything an entry point needs that does not touch a GPU: building a game with
;;;; mods, and driving a game with scripted keys (used by tests and by the screenshot tool).

(in-package :tanuki)

(defun game-with-mods (directory &key (cells 576))
  "A new game plus the mods found in DIRECTORY (or none when it is NIL). Returns (values game problems)."
  (multiple-value-bind (mods problems) (if directory (load-mods directory) (values '() '()))
    (values (new-game :mods mods :cells cells) problems)))

;;; --- Scripted play ---------------------------------------------------------------------------------------------------

(defun key-input (keymap &rest keys)
  "An input snapshot in which KEYS (characters or key codes) are newly pressed."
  (input-step (initial-input keymap) (make-raw-input :keys (mapcar #'key-code keys)) keymap))

(defun tap (game keymap &rest keys)
  "Press KEYS for one frame, then release them for one frame. Returns the new game."
  (let ((pressed (game-step game (apply #'key-input keymap keys) 0.016)))
    (game-step pressed (initial-input keymap) 0.016)))

(defun idle (game keymap seconds &optional (dt 0.05))
  "Let SECONDS pass with no input."
  (fold (lambda (g i) (declare (ignore i)) (game-step g (initial-input keymap) dt)) game (make-list (ceiling seconds dt))))

(defun char-keys (char)
  "The keys to hold down together to type CHAR on a US keyboard: (code) or (shift code)."
  (cond ((alpha-char-p char) (list (char-code (char-upcase char))))
        ((digit-char-p char) (list (char-code char)))
        (t (ecase char (#\- '(45)) (#\. '(46)) (#\/ '(47)) (#\= '(61)) (#\+ '(340 61)) (#\* '(340 56))
             (#\< '(340 44)) (#\> '(340 46)) (#\? '(340 47)) (#\! '(340 49)) (#\% '(340 53)) (#\_ '(340 45))))))

(defun type-text (game keymap text)
  "Type TEXT into the mandala's search box, a key at a time."
  (fold (lambda (g char) (apply #'tap g keymap (char-keys char))) game (coerce text 'list)))

(defun palette-has-p (game token)
  "May TOKEN be written on the page: is it in the palette, or is it a number or a name no word of the game goes by?"
  (or (numberp token) (member token (mapcar #'first (game-palette game)))
      (eq (token-kind (game-registry game) token) :name)))

(defun type-spell (game keymap tokens)
  "Draw a spell in the mandala the way a player would: [ opens a ring and ] leaves it; a word or a number is typed into the
search box and ENTER writes it."
  (fold (lambda (g token)
          (cond ((eq token :open) (tap g keymap 91))
                ((eq token :close) (tap g keymap 93))
                (t (unless (palette-has-p g token) (error "~S is not in the palette" token))
                   (tap (type-text g keymap (name-text token)) keymap 257))))
        game tokens))

(defun cast-and-wait (game keymap &key (seconds 40.0))
  "Press Space to cast and run until the spell ends (or SECONDS pass)."
  (let ((g (tap game keymap 32)))
    (loop repeat (ceiling seconds 0.05) while (eq (game-mode g) :cast)
          do (setf g (game-step g (initial-input keymap) 0.05)))
    g))

(defun teleport (game x z)
  (game-with game :player (player-with (game-player game) :pos (v3 x (terrain-height (game-terrain game) x z) z))))
