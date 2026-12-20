;;;; spellbook.lisp — five slots in which the tanuki keeps its favourite spells.
;;;;
;;;; A spell is just a list of tokens, so the spellbook is just a list of five such lists (or NIL for an empty slot),
;;;; kept in a world flag. Being a flag it is saved with the game, and — like the purse and the other flags — it is not
;;;; undone when the moon turns back. All of these are pure functions world -> world; the keys that use them (Shift+F1-F5
;;;; to write a slot, F1-F5 to call one back into the mandala, 1-5 to cast one at once) live in game.lisp.

(in-package :tanuki)

(defparameter +book-slots+ 5 "How many spells fit in the spellbook.")

(defun spellbook (world)
  "The five slots, each a list of tokens or NIL."
  (let ((book (world-flag world :spellbook)))
    (if (= (length book) +book-slots+) book (make-list +book-slots+ :initial-element nil))))

(defun book-slot (world n)
  "The spell in slot N (1-5), or NIL."
  (and (<= 1 n +book-slots+) (nth (1- n) (spellbook world))))

(defun book-put (world n tokens)
  "WORLD with TOKENS written into slot N. An empty spell clears the slot."
  (let ((book (spellbook world)))
    (world-set-flag world :spellbook
                    (loop for old in book for i from 1 collect (if (= i n) (and tokens (copy-list tokens)) old)))))

(defun book-count (world) (count-if #'identity (spellbook world)))

(defun spell-title (tokens)
  "A short name for a spell, made of its words: (:open :light :nearest-lantern :close) -> \"light nearest-lantern\"."
  (format nil "~{~(~A~)~^ ~}" (remove-if (lambda (token) (member token '(:open :close))) tokens)))

(defun clip-text (text width)
  "TEXT cut to WIDTH characters, with .. at the end when something was lost."
  (let ((text (localized text)))
    (if (<= (length text) width) text (concatenate 'string (subseq text 0 (max 0 (- width 2))) ".."))))
