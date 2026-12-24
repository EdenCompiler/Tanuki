;;;; Demo polish: make the simulation legible without changing the difficulty.
;;;; This module returns values, not render commands; guidance can be tested
;;;; without a GPU and all countdowns use the same clock as combat.
(in-package :tanuki)

(defun focused-demo-p (g)
  (and (not (side-trip-p g))
       (or (pilgrimage-p (game-world g)) (demo-p (game-world g)) (world-flag (game-world g) :witness-demo))))

(defun chapter-progress (g)
  "Return completed, total and current ordinal, or NIL for the open adventure."
  (when (focused-demo-p g)
    (let* ((entries (quest-list g)) (total (length entries))
           (done (count-if #'cdr entries))
           (current (position-if-not #'cdr entries)))
      (values done total (and current (1+ current))))))

(defun chapter-objective-label (g q)
  (multiple-value-bind (done total ordinal) (chapter-progress g)
    (declare (ignore done))
    (if (and ordinal (or (pilgrimage-p (game-world g)) (world-flag (game-world g) :witness-demo)))
        (format nil "~D/~D  ~A" ordinal total (localized (quest-title q)))
        (localized (quest-title q)))))

(defun chapter-context-tip (g)
  "One concise action at a time; the journal and H provide longer guidance."
  (when (pilgrimage-p (game-world g))
    (return-from chapter-context-tip (let ((s (pilgrimage-stage (game-world g)))) (case (and s (pilgrim-kind s)) (:talk "Follow path; Enter at witness") (:shrine "Light the three lanterns (1)") (:light "Light all lanterns (1)") (:bloom "Bloom all sleeping sprouts (2)") (:battle "Follow trail to ink clearing") (otherwise "All colors restored.")))))
  (when (and (focused-demo-p g) (world-flag (game-world g) :witness-demo))
    (case (witness-phase (game-world g))
      (:bell "Enter to listen at the bell.")
      (:first "Follow the trail to the stone.")
      (:ambush "Follow the lakeside trail.")
      (:second "Read the next standing stone.")
      (:redactor "Follow the trail to Bell Court.")
      (:altar "Enter at the bell to choose.")
      (:done "Chapter complete. Explore freely."))))

(defun current-arena-progress (g)
  "Wave, total waves, enemies left, seconds until next wave or victory."
  (let* ((w (game-world g)) (r (game-registry g))
         (a (find :active (world-of-kind w :arena) :key (lambda (e) (entity-prop e :state))))
         (id (and a (entity-prop a :encounter))) (enc (and id (registry-encounter r id))))
    (when enc
      (values (entity-prop a :wave 1) (length (encounter-waves enc))
              (length (arena-foes r w id))
              (let ((lull (entity-prop a :lull-at)))
                (and lull (max 0.0 (- 1.4 (- (world-clock w) lull)))))))))

(defun threat-windup-fraction (e clock)
  (saturate (/ (max 0.0 (phase-age e clock)) (max .05 (entity-prop e :t-windup .5)))))

(defun threat-action-text (e def)
  ;; Use actual brain-written attack and telegraph shapes. For the older
  ;; combat styles, avoid promising a safe direction when they track aim.
  (case (entity-prop e :attack)
    (:edict "Leave all three seals")
    (:annulus "Inside hollow ring or outside")
    (:curse "Leave the marked circle")
    (:slam "Move out of the ring")
    (:charge "Roll sideways  C")
    (:slash "Step beyond the sweep")
    (:fan "Avoid the ink volley")
    (:summon "Watch for summoned foes")
    (otherwise
     (case (foe-style def)
       ((:charger :ranged) "Roll sideways  C")
       (:head "Move outside the bite")
       (otherwise "Dodge the wind-up  C")))))

(defun combat-cue (g)
  "One highest-priority readable cue. Return (label instruction progress).
   Countdown is a normalized fraction of the actual enemy windup duration.
   Consider only nearby living threats, not entities that are dying or out
   of range. Shield and recovery advice does not claim guaranteed safety."
  (let* ((world (game-world g)) (clock (world-clock world)) (r (game-registry g))
         (p (player-pos (game-player g)))
         (foes (stable-sort (remove-if-not
                             (lambda (e) (< (xz-distance p (entity-pos e)) 13.0))
                             (living-foes r world))
                            #'< :key (lambda (e) (xz-distance p (entity-pos e)))))
         (attackers (remove-if-not (lambda (e) (eq (foe-phase e) :windup)) foes))
         (threat (first (stable-sort attackers #'> :key (lambda (e) (threat-windup-fraction e clock)))))
         (gaping (find :gaping foes :key #'foe-phase))
         (guard (find-if (lambda (e) (entity-prop e :shield)) foes))
         (recovery (find-if (lambda (e) (member (foe-phase e) '(:stunned :recover))) foes)))
    (cond (threat (list "INCOMING ATTACK" (threat-action-text threat (entity-foe r threat))
                         (threat-windup-fraction threat clock)))
          (gaping (list "MOUTH OPEN" "Finish with SEAL" nil))
          (guard (list "SHIELD UP" "Drum  V  or cast STRIKE" nil))
          (recovery (list "OPENING" "Strike while it recovers" nil))
          (t nil))))
