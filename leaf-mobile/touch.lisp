(defpackage :leaf-mobile
  (:use :cl :leaf)
  (:export #:make-touch-state #:touch-event #:touch-input #:touch-overlay
           #:touch-clear #:touch-state #:touch-keys))
(in-package :leaf-mobile)

;; Coordinates are Leaf's 1280x720 logical canvas, independent of DPI.
(defstruct finger id x y start-x start-y role)
(defstruct touch-state (fingers nil) (pulse nil) (x 0f0) (y 0f0)
  (dx 0f0) (dy 0f0) (keyboard nil))

(defparameter *play-buttons*
  '((1103 585 70 70 70 "Claw") (1184 503 70 70 86 "Drum")
    (1018 630 70 65 67 "Dodge") (1188 620 80 70 32 "Jump")
    (1105 494 72 72 69 "Magic") (1010 541 82 70 257 "Talk")
    (1194 313 72 52 256 "Pause") (1104 313 77 52 74 "Journal")))
(defparameter *menu-buttons*
  '((4 650 70 63 263 "<") (80 650 70 63 265 "Up")
    (156 650 70 63 264 "Down") (232 650 70 63 262 ">")
    (924 650 90 63 :keyboard "Keys") (1020 650 80 63 259 "Erase") (1106 650 80 63 257 "OK")
    (1192 650 84 63 256 "Back")))

(defun keyboard-buttons ()
  (append
   (loop for row in '("1234567890" "QWERTYUIOP" "ASDFGHJKL" "ZXCVBNM") for r from 0
         append (loop for c across row for col from 0
                      collect (list (+ 250 (* col 76) (* (max 0 (- 10 (length row))) 24))
                                    (+ 320 (* r 60)) 70 54 (char-code c) (string c))))
   '((250 560 85 54 91 "(") (341 560 85 54 93 ")")
     (432 560 85 54 45 "-") (523 560 85 54 46 ".")
     (614 560 170 54 32 "Space") (790 560 85 54 258 "Tab")
     (881 560 85 54 259 "Erase") (972 560 85 54 :keyboard "Hide"))))
(defun visible-buttons (state playing)
  (if playing *play-buttons*
      (append (when (touch-state-keyboard state) (keyboard-buttons)) *menu-buttons*)))
(defun button-at (state x y playing)
  (find-if (lambda (b) (destructuring-bind (bx by w h key name) b
                         (declare (ignore key name))
                         (and (<= bx x (+ bx w)) (<= by y (+ by h)))))
           (visible-buttons state playing)))

(defun touch-clear (state)
  (setf (touch-state-fingers state) nil (touch-state-pulse state) nil
        (touch-state-dx state) 0f0 (touch-state-dy state) 0f0) state)

(defun touch-event (state phase id x y playing)
  "Apply one pointer event; stable ids permit joystick + camera + attack together."
  (let ((finger (find id (touch-state-fingers state) :key #'finger-id)))
    (case phase
      (:cancel (touch-clear state))
      (:down
       (let* ((button (button-at state x y playing))
              (role (cond (button (fifth button))
                         ((and playing (< x 390) (> y 380)) :move)
                         (playing :camera) (t :click))))
         (push (make-finger :id id :x x :y y :start-x x :start-y y :role role)
               (touch-state-fingers state))
         (when (eq role :keyboard) (setf (touch-state-keyboard state) (not (touch-state-keyboard state))))
         (when (integerp role) (pushnew role (touch-state-pulse state)))
         (when (eq role :click)
           (setf (touch-state-x state) x (touch-state-y state) y)
           (pushnew +mouse-base+ (touch-state-pulse state)))))
      (:move
       (when finger
         (when (eq (finger-role finger) :camera)
           (incf (touch-state-dx state) (- x (finger-x finger)))
           (incf (touch-state-dy state) (- y (finger-y finger))))
         (setf (finger-x finger) x (finger-y finger) y)))
      (:up (setf (touch-state-fingers state) (remove id (touch-state-fingers state) :key #'finger-id)))))
  state)

(defun touch-keys (state)
  (remove-duplicates
   (append (touch-state-pulse state)
           (loop for f in (touch-state-fingers state) append
                 (let ((role (finger-role f)))
                   (cond ((integerp role) (list role))
                         ((eq role :move)
                          (let ((dx (- (finger-x f) (finger-start-x f)))
                                (dy (- (finger-y f) (finger-start-y f))))
                            (append (when (> dx 18) '(68)) (when (< dx -18) '(65))
                                    (when (> dy 18) '(83)) (when (< dy -18) '(87))
                                    (when (> (+ (* dx dx) (* dy dy)) 6400) '(340)))))))))))
(defun touch-input (state previous keymap playing)
  (let* ((raw (make-raw-input :keys (touch-keys state) :cursor-x (touch-state-x state)
                             :cursor-y (touch-state-y state)))
         (input (input-step previous raw keymap)))
    (setf input (input-with input :mouse-dx (if playing (touch-state-dx state) 0f0)
                            :mouse-dy (if playing (touch-state-dy state) 0f0))
          (touch-state-pulse state) nil (touch-state-dx state) 0f0 (touch-state-dy state) 0f0)
    input))
(defun touch-overlay (state playing)
  (let ((paper (v4 .99 .92 .73 .94)) (ink (v4 .13 .10 .17 .69)))
    (append
     (when playing
       (let* ((f (find :move (touch-state-fingers state) :key #'finger-role))
              (x (if f (finger-start-x f) 138f0)) (y (if f (finger-start-y f) 582f0))
              (dx (if f (max -55f0 (min 55f0 (- (finger-x f) x))) 0f0))
              (dy (if f (max -55f0 (min 55f0 (- (finger-y f) y))) 0f0)))
         (list (ui-round (- x 78) (- y 78) 156 156 78 ink)
               (ui-round (+ x dx -30) (+ y dy -30) 60 60 30 paper))))
     (loop for (x y w h key name) in (visible-buttons state playing)
           append (list (ui-round x y w h 14 (if (member key (touch-keys state)) (v4 .5 .32 .18 .92) ink))
                        (ui-text (+ x (/ (- w (ui-text-width name 1.45)) 2)) (+ y (/ h 2) -7)
                                 1.45 name paper))))))
