;;;; loop.lisp — LAYER 3: the clock and the generic game loop.
;;;;
;;;; RUN-LOOP is a higher-order function: it owns *no* game knowledge. Everything it does
;;;; arrives as a function argument, and the game state is threaded through it as a value
;;;; (the only mutable thing here is the loop's own local variable).
;;;;
;;;;   init    ()                     -> state
;;;;   poll    (previous-input)       -> input        ; the platform shell
;;;;   step    (state input dt)       -> state        ; PURE game logic
;;;;   view    (state)                -> frame        ; PURE: state to picture
;;;;   present (frame)                -> ignored      ; the renderer
;;;;   done-p  (state)                -> boolean
;;;;   now     ()                     -> seconds (double)

(in-package :leaf)

(export-api clock make-clock clock-advance clock-dt run-loop)

(define-record clock (:export t)
  "Fixed-timestep accumulator: the simulation always advances in equal DT slices."
  (accumulator 0d0 :type double-float) (dt (/ 1d0 60d0) :type double-float) (max-steps 5 :type fixnum))

(defun clock-advance (clock frame-seconds)
  "PURE. Returns (values new-clock steps-to-run). Caps catch-up so a stall cannot spiral."
  (let* ((acc (+ (clock-accumulator clock) (max 0d0 (min 0.25d0 (float frame-seconds 1d0)))))
         (steps (min (clock-max-steps clock) (floor acc (clock-dt clock)))))
    (values (clock-with clock :accumulator (if (= steps (clock-max-steps clock))
                                               (mod acc (clock-dt clock))
                                               (max 0d0 (- acc (* steps (clock-dt clock))))))
            steps)))

(defun run-loop (&key init poll step view present done-p now (hz 60) (max-steps 5))
  "Run until DONE-P. Returns the final state."
  (let* ((state (funcall init))
         (clock (make-clock :dt (/ 1d0 hz) :max-steps max-steps))
         (pending (funcall poll nil))
         (last (funcall now)))
    (loop until (funcall done-p state)
          do (let* ((t0 (funcall now)) (frame-seconds (- t0 last)))
               (setf last t0)
               (setf pending (input-merge pending (funcall poll pending)))
               (multiple-value-bind (next-clock steps) (clock-advance clock frame-seconds)
                 (setf clock next-clock)
                 (dotimes (i steps)
                   (setf state (funcall step state pending (float (clock-dt clock) 1f0)))
                   (setf pending (input-consume pending))))
               (funcall present (funcall view state))))
    state))
