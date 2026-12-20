;;;; input.lisp — LAYER 3: input as immutable snapshots.
;;;;
;;;; The platform layer reports *raw* facts (which key codes are down, where the cursor is).
;;;; INPUT-STEP is a pure function that turns (previous snapshot, raw facts, bindings) into the
;;;; next INPUT snapshot: which named actions are held, which were just pressed, how far the
;;;; mouse moved. Game code only ever sees actions like :forward — never key codes — which
;;;; is what makes rebinding (and mods) trivial.
;;;;
;;;; Key codes follow GLFW's numbering (letters/digits are ASCII), mouse buttons are
;;;; +mouse-base+ + n.

(in-package :leaf)

(export-api +key-space+ +key-escape+ +key-enter+ +key-tab+ +key-backspace+ +key-delete+
            +key-right+ +key-left+ +key-down+ +key-up+ +key-left-shift+ +key-left-ctrl+
            +key-left-bracket+ +key-right-bracket+ +key-comma+ +key-period+ +mouse-base+
            key-code
            raw-input make-raw-input raw-input-keys raw-input-cursor-x raw-input-cursor-y raw-input-scroll
            input make-input input-with input-held input-pressed input-released input-mouse-dx input-mouse-dy
            input-scroll
            keymap make-keymap keymap-p make-input-bindings input-step action-mask input-held-p input-pressed-p input-released-p
            input-merge input-consume initial-input)

(defconstant +key-space+ 32) (defconstant +key-comma+ 44) (defconstant +key-period+ 46)
(defconstant +key-left-bracket+ 91) (defconstant +key-right-bracket+ 93)
(defconstant +key-escape+ 256) (defconstant +key-enter+ 257) (defconstant +key-tab+ 258)
(defconstant +key-backspace+ 259) (defconstant +key-delete+ 261)
(defconstant +key-right+ 262) (defconstant +key-left+ 263) (defconstant +key-down+ 264) (defconstant +key-up+ 265)
(defconstant +key-left-shift+ 340) (defconstant +key-left-ctrl+ 341)
(defconstant +mouse-base+ 1000)

(defun key-code (character-or-code)
  "(key-code #\\w) => 87. Integers pass through."
  (if (characterp character-or-code) (char-code (char-upcase character-or-code)) character-or-code))

(define-record raw-input (:export t)
  "What the platform layer observed this frame."
  (keys '()) (cursor-x 0f0) (cursor-y 0f0) (scroll 0f0))

(define-record input (:export t)
  "The game's view of input. HELD / PRESSED / RELEASED are bit masks over named actions."
  (actions (pmap-empty)) (held 0 :type integer) (pressed 0 :type integer) (released 0 :type integer)
  (cursor-x 0f0 :type single-float) (cursor-y 0f0 :type single-float)
  (mouse-dx 0f0 :type single-float) (mouse-dy 0f0 :type single-float) (scroll 0f0 :type single-float))

(define-record keymap (:export t)
  "ACTIONS: action -> bit.  KEYS: key code -> bit."
  (actions (pmap-empty)) (keys (pmap-empty)))

(defun make-input-bindings (spec)
  "SPEC is a list of (action key...) — e.g. ((:forward #\\w 265) (:jump 32)). Pure."
  (let ((actions (pmap-empty)) (keys (pmap-empty)))
    (loop for (action . codes) in spec for bit = 1 then (ash bit 1)
          do (setf actions (pmap-put actions action bit))
             (dolist (code codes) (setf keys (pmap-put keys (key-code code) (logior bit (pmap-get keys (key-code code) 0))))))
    (make-keymap :actions actions :keys keys)))

(defun initial-input (keymap)
  "The input snapshot before anything has happened."
  (make-input :actions (keymap-actions keymap)))

(defun input-step (previous raw keymap)
  "PURE: (previous snapshot, raw platform facts, keymap) -> the next snapshot."
  (let* ((held (fold (lambda (mask code) (logior mask (pmap-get (keymap-keys keymap) code 0)))
                     0 (raw-input-keys raw)))
         (first-frame (and (zerop (input-held previous)) (zerop (input-cursor-x previous)) (zerop (input-cursor-y previous)))))
    (make-input :actions (keymap-actions keymap)
                :held held
                :pressed (logandc2 held (input-held previous))
                :released (logandc2 (input-held previous) held)
                :cursor-x (raw-input-cursor-x raw) :cursor-y (raw-input-cursor-y raw)
                :mouse-dx (if first-frame 0f0 (- (raw-input-cursor-x raw) (input-cursor-x previous)))
                :mouse-dy (if first-frame 0f0 (- (raw-input-cursor-y raw) (input-cursor-y previous)))
                :scroll (raw-input-scroll raw))))

(defun action-mask (input action) (pmap-get (input-actions input) action 0))
(defun input-held-p (input action) (logtest (input-held input) (action-mask input action)))
(defun input-pressed-p (input action) (logtest (input-pressed input) (action-mask input action)))
(defun input-released-p (input action) (logtest (input-released input) (action-mask input action)))

(defun input-merge (old new)
  "Fold an unconsumed snapshot OLD into the fresher NEW so presses are never lost when a
frame happens to run zero simulation steps."
  (input-with new :pressed (logior (input-pressed old) (input-pressed new))
                  :released (logior (input-released old) (input-released new))
                  :mouse-dx (+ (input-mouse-dx old) (input-mouse-dx new))
                  :mouse-dy (+ (input-mouse-dy old) (input-mouse-dy new))
                  :scroll (+ (input-scroll old) (input-scroll new))))

(defun input-consume (input)
  "The same snapshot with its one-shot parts (edges, motion) cleared."
  (input-with input :pressed 0 :released 0 :mouse-dx 0f0 :mouse-dy 0f0 :scroll 0f0))
