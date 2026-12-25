;;;; step.lisp — the one step function of the game, and nothing else.
;;;;
;;;;     (game-step game input dt)  ->  a new game
;;;;
;;;; Each mode's step is a small function game -> game (game.lisp, menu.lisp); this file only chooses.

(in-package :tanuki)

(defun earned-combat-magic-step (before stepped dt)
  "The mandala slows danger rather than freezing it; casting is a commitment.
   A damaging hit cancels a still-running spell. Paid effects are never refunded."
  (if (or (not (member (game-mode before) '(:draw :cast)))
          (trial-p before) (dueling-p before) (creative-p before) (not (magic-threat-p before))
          (not (member (game-mode stepped) '(:draw :cast :explore))))
      stepped
      (if (frozen-p stepped) stepped
          (let* ((hp (hero-hp (game-hero stepped)))
                 (amount (* dt (if (eq (game-mode before) :draw) .35 .68)))
                 (advanced (advance-clock stepped amount))
                 (advanced (game-with advanced :world
                                      (air-step (game-registry advanced) (game-world advanced)
                                                (player-pos (game-player advanced)) amount (game-terrain advanced) (ruin-colliders advanced))))
                 (g (react-to-events (run-foes (body-live-step advanced amount) amount))))
            (cond ((<= (hero-hp (game-hero g)) 0) (begin-defeat g))
                  ((and (< (hero-hp (game-hero g)) hp) (member (game-mode g) '(:draw :cast)))
                   (game-say (game-with g :mode :explore :casts nil :snapshot nil
                                  :world (magic-cooldown-world (game-world g)))
                             "Your concentration broke! Dodge, then cast from an opening." 2.1))
                  (t g))))))

(defun game-step (game input dt)
  "PURE. (game, input snapshot, seconds) -> game. In a duel the last moments of a round run in slow motion and the keys are
held back (see DUEL-TIME-SCALE and DUEL-INPUT)."
  ;; The Grimoire is a universal pause overlay, even in a countdown.
  ;; In the text editor Ctrl+K remains the explicit hotkey so K is typeable.
  (unless (dungeon-active-p (game-world game)) (setf game (road-game-sync game)))
  (when (and (not (spell-sandbox-p game)) (input-pressed-p input :civilizations) (eq (game-mode game) :explore))
    (return-from game-step (push-screen (open-screen game :pause) :civilizations)))
  (when (and (input-pressed-p input :letter-k)
             (member (game-mode game) '(:explore :cast :story :talk :shop :journal :photo)))
    (return-from game-step (open-grimoire game)))
  (when (and (input-held-p input :ctrl) (input-pressed-p input :letter-b)
             (or (member (game-mode game) '(:explore :draw :cast :story :talk :shop :journal :photo))
                 (grimoire-screen-p game)))
    (let* ((w (game-world game))
           (id (if (eq (main-discipline w) :covenant) :margin :covenant))
           (g (game-with game :world (main-discipline-select w id)
                         :editor (if (and (school-dsl-active-p game) (eq (game-mode game) :draw))
                                     (editor-clear (game-editor game)) (game-editor game)))))
      (return-from game-step (game-say g (format nil "Main discipline: ~A." (main-discipline-name id)) 2.5))))
  (let* ((*world-query-cache* (make-hash-table :test #'eq)) (input (trial-input game (duel-input game input))) (dt (* dt (duel-time-scale game))) (time (+ (game-time game) dt))
         (g (game-with game :time time :world (world-with (game-world game) :time time)
                            :shake (* (game-shake game) (exp (* -6.0 dt))))))
    (let* ((clicked (when (input-pressed-p input :click) (ui-click g input)))
           (stepped (or clicked
                        (ecase (game-mode g)
                          (:explore (step-explore (if (dungeon-active-p (game-world g)) g (roaming-tick g)) input dt))
                          (:draw (step-draw g input dt))
                          (:cast (step-cast g input dt))
                          (:story (step-story g input dt))
                          (:talk (step-talk g input dt))
                          (:shop (step-shop g input dt))
                          (:journal (step-journal g input dt))
                          (:defeat (step-defeat g input dt))
                          (:photo (step-photo g input dt))
                          (:menu (step-menu g input dt)))))
           (stepped (if (or (spell-sandbox-p game) (spell-sandbox-p stepped))
                        (return-from game-step stepped)
                        (earned-combat-magic-step game stepped dt)))
           (next (if (dungeon-active-p (game-world stepped))
                     stepped
                     (crime-encounter-tick
                      (campaign-tick
                       (if (campaign-atlas-remote-p (game-world stepped)) stepped
                           (road-game-sync (pilgrimage-tick (ruin-tick (trial-tick game (demo-tick (duel-tick (coach-tick (check-shrines stepped)))) dt))))))))))
      (setf next (cho-tick (progression-tick (adventure-tick next))))
      (if (and (world-notes (game-world next))
               (not (eq (world-notes (game-world game)) (world-notes (game-world next)))))
          (game-with next :note-at time)
          next))))
