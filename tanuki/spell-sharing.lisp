;;;; Portable spell postcards. The format is a bounded, ASCII Glyphcraft
;;;; sentence, never a Common Lisp form read or evaluated by the host.
(in-package :tanuki)

(defconstant +share-max-chars+ 8192)
(defconstant +share-max-tokens+ 256)
(defconstant +share-max-depth+ 32)

(defun share-space-p (c)
  (member c '(#\Space #\Tab #\Newline #\Return)))

(defun share-number (word)
  ;; The mandala creates integers and single floats. Accept decimal notation
  ;; with enough digits to round-trip a single float without a Lisp reader.
  (let* ((negative (and (plusp (length word)) (char= (char word 0) #\-)))
         (body (if negative (subseq word 1) word))
         (dot (position #\. body))
         (whole (subseq body 0 dot)) (fraction (if dot (subseq body (1+ dot)) "")))
    (when (and (plusp (+ (length whole) (length fraction)))
               (<= (+ (length whole) (length fraction)) 18)
               (every #'digit-char-p whole) (every #'digit-char-p fraction)
               (or (not dot) (plusp (length fraction))))
      (let* ((scale (expt 10 (length fraction)))
             (n (+ (if (plusp (length whole)) (parse-integer whole) 0)
                   (/ (if (plusp (length fraction)) (parse-integer fraction) 0) scale)))
             (value (if negative (- n) n)))
        (when (<= (abs value) 1000000000)
          (if dot (float value 1.0) value))))))

(defun share-word (word)
  (or (share-number word)
      (when (and (valid-name-text-p word) (<= (length word) 24)
                 (every (lambda (c) (<= 32 (char-code c) 126)) word)
                 (not (char= (char word 0) #\%))
                 (not (member word '("OPEN" "CLOSE") :test #'string-equal)))
        (name-token word))
      (error "Invalid glyph or number in spell code.")))

(defun spell-share-code (tokens)
  "Export exact page tokens using a human-readable versioned format."
  (unless (and tokens (<= (length tokens) +share-max-tokens+)
               (not (nth-value 1 (parse-tokens tokens))))
    (error "A shared page must contain 1-256 balanced glyph tokens."))
  (let ((code (format nil "TQ1 ~{~A~^ ~}"
                      (mapcar (lambda (tok)
                                (if (floatp tok) (format nil "~F" tok) (token-text tok)))
                              tokens))))
    (unless (equal tokens (decode-spell-share-code code))
      (error "This page contains a glyph that cannot be shared."))
    code))

(defun decode-spell-share-code (code)
  "Read only TQ1 lexical tokens. Limit length, nesting and token count before validation."
  (unless (and (stringp code) (<= 4 (length code) +share-max-chars+))
    (error "Spell code is missing or too long."))
  (let* ((text (string-trim '(#\Space #\Tab #\Newline #\Return) code))
         (end (length text)) (i 3) (depth 0) (tokens nil) (count 0))
    (unless (and (> end 3) (string-equal "TQ1" text :end2 3)
                 (share-space-p (char text 3)))
      (error "Not a Tanuki TQ1 spell code."))
    (labels ((emit (token)
               (incf count)
               (when (> count +share-max-tokens+) (error "Too many glyphs (256 maximum)."))
               (push token tokens)))
      (loop while (< i end) for c = (char text i)
            do (cond ((share-space-p c) (incf i))
                     ((char= c #\()
                      (incf depth) (when (> depth +share-max-depth+) (error "Too many nested rings."))
                      (emit :open) (incf i))
                     ((char= c #\))
                      (decf depth) (when (minusp depth) (error "Unmatched closing parenthesis."))
                      (emit :close) (incf i))
                     (t (let ((start i))
                          (loop while (and (< i end) (not (share-space-p (char text i)))
                                           (not (find (char text i) "()"))) do (incf i))
                          (emit (share-word (subseq text start i)))))))
      (unless (zerop depth) (error "Unclosed ring in spell code."))
      (setf tokens (nreverse tokens))
      (when (nth-value 1 (parse-tokens tokens)) (error "The spell code is empty."))
      tokens)))

;; Only the windowed shell supplies these hooks; pure tests can bind a local
;; clipboard. No file or network access occurs when decoding shared glyphs.

(defun receive-shared-spell (g text)
  "Validate against the recipient's current learned glyphs, then open in the
mandala. No spell is cast, and no slots or archive entries are overwritten."
  (unless (grimoire-editable-p g) (return-from receive-shared-spell (grimoire-note g "Read-only until the interrupted action is complete.")))
  (handler-case
      (let* ((tokens (canonical-player-tokens (decode-spell-share-code text)))
             (err (grimoire-page-error g tokens)))
        (if err (grimoire-note g (format nil "Import blocked: ~A" err))
            (game-say (game-with g :editor (editor-load (game-editor g) tokens)
                                  :mode :draw :scene nil :menu 0)
                      "Shared spell imported. Review, edit, or inscribe it." 4.0)))
    (error (e) (grimoire-note g (format nil "Import blocked: ~A" e)))))

(defun grimoire-copy-share (g)
  (let ((tokens (grimoire-current-tokens g)))
    (handler-case
        (cond ((null tokens) (grimoire-note g "Select a spell to copy."))
              ((grimoire-page-error g tokens) (grimoire-note g (grimoire-page-error g tokens)))
              (t (game-request g (list :copy-spell (spell-share-code tokens)))))
      (error (e) (grimoire-note g (format nil "Cannot copy spell: ~A" e))))))
(defun grimoire-paste-share (g) (if (grimoire-editable-p g) (game-request g '(:paste-spell)) (grimoire-note g "Read-only until the interrupted action is complete.")))
