;;;; Mobile simulation policy: the full world keeps its clock and economy.
;;;; Global work has a 5 Hz budget, local combat retains its 30 Hz steps.
(in-package :tanuki)
(defun worldsim-step (g dt)
  (let* ((w (game-world g))
         (clock (world-clock w))
         (last (world-flag w :mobile-global-update -1f0))
         (local-soldiers (and (not (active-arena w))
                              (some (lambda (e)
                                      (and (military-soldier-active-p w e)
                                           (< (xz-distance (entity-pos e) (player-pos (game-player g))) 92f0)))
                                    (world-of-kind w :civic-soldier)))))
    (when local-soldiers (setf g (military-live-step g dt)))
    ;; Civic turn processing catches up each missed turn using the original
    ;; clock-based implementation; no trades, population or wars are dropped.
    (if (and (>= clock last) (< (- clock last) .20f0)) g
        (let* ((g (sandbox-progression-step (civic-live-step g)))
               (w (world-set-flag (game-world g) :mobile-global-update clock))
               (g (game-with g :world w)))
          (if (or (side-trip-p g) (active-arena w)) g
              (let* ((season (season-at clock)) (old (world-flag w :season-announced :spring))
                     (save nil))
                (unless (eq season old)
                  (setf w (world-set-flag w :season-announced season))
                  (setf g (game-say g (format nil "~A arrives. The valley's harvest and markets change." (season-name clock)) 5.0)))
                (dolist (route +caravan-routes+)
                  (let* ((id (first route)) (before (caravan-state w id))
                         (next (caravan-step g w id)) (after (caravan-state next id)))
                    (when (or (not (eq (getf before :active) (getf after :active)))
                              (> (getf after :deliveries 0) (getf before :deliveries 0)))
                      (setf save t))
                    (setf w next)))
                (let ((next (game-with g :world w)))
                  (if save (game-request next '(:save :auto)) next))))))))
