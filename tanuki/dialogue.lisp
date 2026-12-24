;;;; Inkvoice — the NPC dialogue typewriter. Pure timing from the game clock,
;;;; separate from text layout, quest effects and the frozen adventure clock.
(in-package :tanuki)

(defun wrap-text (string width)
  "Greedy word wrap to lines of at most WIDTH characters."
  (let ((string (localized string)) (lines '()) (line ""))
    (dolist (word (let ((words '()) (start 0))
                    (loop for i from 0 to (length string)
                          do (when (or (= i (length string)) (char= (char string i) #\Space))
                               (when (> i start) (push (subseq string start i) words))
                               (setf start (1+ i))))
                    (nreverse words)))
      (if (and (plusp (length line)) (> (+ (length line) 1 (length word)) width))
          (progn (push line lines) (setf line word))
          (setf line (if (plusp (length line)) (concatenate 'string line " " word) word))))
    (when (plusp (length line)) (push line lines))
    (nreverse lines)))

(defparameter +dialogue-speeds+ '(:slow :normal :fast :instant))
(defun dialogue-rate (speed)
  (case speed (:slow 18.0) (:fast 60.0) (otherwise 32.0)))
(defun dialogue-pause (char speed)
  (let ((factor (case speed (:slow 1.2) (:fast .60) (otherwise 1.0))))
    (* factor (case char ((#\. #\! #\?) .18) ((#\, #\: #\;) .09) (otherwise 0.0)))))

(defun dialogue-count (text elapsed speed)
  "Number of full characters visible at ELAPSED seconds. After punctuation
we pause briefly; using time instead of frame counts makes pacing independent
of FPS. The first letter appears immediately."
  (if (eq speed :instant) (length text)
      (let ((delay 0.0) (count 0) (step (/ 1.0 (dialogue-rate speed))))
        (loop for char across text while (<= delay elapsed)
              do (incf count) (incf delay (+ step (dialogue-pause char speed))))
        count)))

(defun dialogue-wrap (text)
  (wrap-text text 72))
(defun dialogue-flat (lines)
  (format nil "~{~A~^ ~}" lines))

(defun dialogue-current-text (g)
  (let* ((scene (game-scene g)) (line (nth (getf scene :line 0) (getf scene :lines))))
    (traveler-personalized-text g (localized-for g (or (second line) "")))))

(defun dialogue-count-for (g lines)
  (let* ((scene (game-scene g)) (text (dialogue-flat lines))
         (started (getf scene :voice-start)))
    (if (or (null started) (getf scene :voice-complete))
        (length text)
        (dialogue-count text (max 0.0 (- (game-time g) started)) (settings-dialogue-speed (game-settings g))))))

(defun dialogue-complete-p (g)
  (let ((lines (dialogue-wrap (dialogue-current-text g))))
    (>= (dialogue-count-for g lines) (length (dialogue-flat lines)))))

(defun dialogue-visible-lines (g full-lines)
  "Slice the already wrapped final dialogue. Words never jump between lines
as letters appear, even if the frame rate fluctuates."
  (let ((left (dialogue-count-for g full-lines)))
    (loop for line in full-lines while (plusp left)
          collect (subseq line 0 (min left (length line)))
          do (decf left (1+ (length line))))))

(defun dialogue-start (g)
  (game-with g :scene (list* :voice-start (game-time g) :voice-complete nil
                             (remove-key (remove-key (game-scene g) :voice-start) :voice-complete))))

(defun dialogue-reveal (g)
  "Reveal the rest of this line only. Do not advance or apply any effects."
  (game-with g :scene (list* :voice-complete t (remove-key (game-scene g) :voice-complete))))
