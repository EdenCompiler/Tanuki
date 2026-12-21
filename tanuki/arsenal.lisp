;;;; arsenal.lisp — eight more spells for fighting, and the nouns that go with them. A mod, like everything else.
;;;;
;;;; The first combat verbs (STRIKE, SNARE, GUST ...) each do one thing to one foe. These work together:
;;;;
;;;;   KINDLE  sets a foe burning: a point of damage each second for four        FLARE   a burst of fire that hurts a crowd
;;;;   MARK    every blow on a marked foe does two more                           SHATTER six damage to a foe that is stunned
;;;;   LEECH   hurts a foe and heals you                                          CHAIN   lightning that jumps from foe to foe
;;;;   QUAKE   a crack in the ground along a line                                 MIRROR  turns the next blows back on whoever threw them
;;;;
;;;; so that SNARE then SHATTER, or MARK then STRIKE, are worth more than either is alone. Burning and marking are statuses:
;;;; props on the foe that say "until when" (see combat.lisp), read by the foe's colours, by handle-damage and by the effects
;;;; layer, which draws flames over a burning foe and a turning sigil over a marked one. Each word only RETURNS effects.

(in-package :tanuki)

;;; --- Reading the cast -----------------------------------------------------------------------------------------------------

(defun spell-might (ctx) (gear-spell-might (spell-ctx-world ctx)))

(defun foe-show (kind e hue &key (size 1.2) (life 0.7) (high nil))
  "The effect that puts a KIND of show on foe E, at its heart (or HIGH, over its head)."
  (list :vfx kind (v3-x (entity-pos e)) (v3-z (entity-pos e)) :lift (* (if high 1.0 0.55) (entity-height e)) :hue hue :size size :life life))

(defun foes-near (ctx center range &key (except '()))
  "The living foes within RANGE paces of the entity CENTER, other than the ones in EXCEPT."
  (remove-if (lambda (e) (or (member (entity-id e) except) (> (xz-distance (entity-pos e) (entity-pos center)) range)))
             (living-foes (spell-ctx-registry ctx) (spell-ctx-world ctx))))

(defun distance-to-line (px pz ax az bx bz)
  "How far the point (PX, PZ) lies from the segment from (AX, AZ) to (BX, BZ)."
  (let* ((dx (- bx ax)) (dz (- bz az)) (len2 (max 0.0001 (+ (* dx dx) (* dz dz))))
         (u (max 0.0 (min 1.0 (/ (+ (* (- px ax) dx) (* (- pz az) dz)) len2)))))
    (sqrt (+ (expt (- px (+ ax (* u dx))) 2) (expt (- pz (+ az (* u dz))) 2)))))

(defun nearest-within (from candidates range)
  "The one of CANDIDATES nearest to the entity FROM, if any lies within RANGE paces."
  (let ((near (remove-if (lambda (e) (> (xz-distance (entity-pos e) (entity-pos from)) range)) candidates)))
    (first (sort near #'< :key (lambda (e) (xz-distance (entity-pos e) (entity-pos from)))))))

(defun chain-path (start others range links)
  "START and then up to LINKS more foes: each the nearest of OTHERS (not yet in the path) within RANGE of the one before it."
  (let ((next (and (plusp links) (nearest-within start others range))))
    (if next
        (cons start (chain-path next (remove next others :test #'eq) range (1- links)))
        (list start))))

(defparameter +chain-damage+ '(3 2 2 1) "What each foe along a lightning chain takes, first to last.")

;;; --- The words ------------------------------------------------------------------------------------------------------------

(defun kindle-word ()
  (add-word :kindle 1 "(KINDLE foe) burns for four seconds; on a soaked foe, triggers STEAM instead. 3 ink."
            (word-lambda (ctx target)
              (let ((foes (resolve-targets ctx "KINDLE" :foe target)))
                (ink-cost ctx "KINDLE" (* 3 (length foes)))
                (values target
                        (cons (list :spend-ink (* 3 (length foes)))
                              (loop for e in foes
                                    append (if (wet-p e (world-clock (spell-ctx-world ctx)))
                                               (steam-effects ctx e (mapcar #'entity-id foes))
                                               (list (foe-show :embers e :fire :size 1.0 :life 1.0)
                                                     (list :ignite (entity-id e) *burn-seconds*))))))))))

(defun flare-word ()
  (add-word :flare 1 "(FLARE foe) a burst of fire: two damage to the foe, one to every other foe within three paces, and all of them burn. 6 ink."
            (word-lambda (ctx target)
              (let* ((foes (resolve-targets ctx "FLARE" :foe target)) (cp (spell-ctx-caster-pos ctx)) (might (spell-might ctx))
                     (direct (mapcar #'entity-id foes)))
                (ink-cost ctx "FLARE" (* 6 (length foes)))
                (values target
                        (cons (list :spend-ink (* 6 (length foes)))
                              (loop for c in foes
                                    append (list* (foe-show :burst c :fire :size 2.4 :life 0.8) (foe-show :shock c :fire :size 3.4 :life 0.7)
                                                  (loop for e in (foes-near ctx c 3.2)
                                                        append (list (list :damage (entity-id e) (if (member (entity-id e) direct) (+ 2 might) 1) (v3-x cp) (v3-z cp) :pierce t :knock 2.0)
                                                                     (list :ignite (entity-id e) *burn-seconds*)))))))))))

(defun mark-word ()
  (add-word :mark 1 "(MARK foe) writes a glyph on a foe for eight seconds: every blow on it, claws and spells alike, does two more damage. 3 ink."
            (word-lambda (ctx target)
              (let ((foes (resolve-targets ctx "MARK" :foe target)))
                (ink-cost ctx "MARK" (* 3 (length foes)))
                (values target
                        (cons (list :spend-ink (* 3 (length foes)))
                              (loop for e in foes
                                    collect (foe-show :sigil e :gold :size 0.8 :life 0.9 :high t)
                                    collect (list :mark (entity-id e) 8.0))))))))

(defun leech-word ()
  (add-word :leech 1 "(LEECH foe) draws the life out of a foe: two damage to it, and one heart back to you for each foe it touches. Ignores shields. 5 ink."
            (word-lambda (ctx target)
              (let* ((foes (resolve-targets ctx "LEECH" :foe target)) (cp (spell-ctx-caster-pos ctx)) (might (spell-might ctx)))
                (ink-cost ctx "LEECH" (* 5 (length foes)))
                (values target
                        (cons (list :spend-ink (* 5 (length foes)))
                              (loop for e in foes
                                    collect (list :vfx :beam (v3-x (entity-pos e)) (v3-z (entity-pos e)) :lift (* 0.55 (entity-height e))
                                                         :to-x (v3-x cp) :to-z (v3-z cp) :to-lift 1.1 :hue :leaf :size 1.2 :life 0.9)
                                    collect (list :damage (entity-id e) (+ 2 might) (v3-x cp) (v3-z cp) :pierce t)
                                    collect (list :gain :hp 1))))))))

(defun chain-word ()
  (add-word :chain 1 "(CHAIN foe) lightning: three damage to the foe, then it leaps to the nearest foe within six paces (two), and two more after that (two, then one). Ignores shields. 6 ink."
            (word-lambda (ctx target)
              (let* ((start (first (resolve-targets ctx "CHAIN" :foe target))) (cp (spell-ctx-caster-pos ctx)) (might (spell-might ctx))
                     (path (progn (ink-cost ctx "CHAIN" 6)
                                  (chain-path start (foes-near ctx start 40.0 :except (list (entity-id start))) 6.0 (1- (length +chain-damage+))))))
                (values target
                        (cons (list :spend-ink 6)
                              (append (loop for (a b) on (cons nil path) while b
                                            collect (list :vfx :bolt (if a (v3-x (entity-pos a)) (v3-x cp)) (if a (v3-z (entity-pos a)) (v3-z cp))
                                                          :lift (if a (* 0.55 (entity-height a)) 1.2) :to-x (v3-x (entity-pos b)) :to-z (v3-z (entity-pos b))
                                                          :to-lift (* 0.55 (entity-height b)) :hue :bolt :size 1.0 :life 0.5))
                                      (loop for e in path for damage in +chain-damage+ for k from 0
                                            collect (list :damage (entity-id e) (+ damage (if (zerop k) might 0)) (v3-x cp) (v3-z cp) :pierce t)))))))))

(defun quake-word ()
  (add-word :quake 1 "(QUAKE foe) cracks the ground in a line from you through the foe and four paces beyond: every foe on the line takes three damage and is thrown back. 5 ink."
            (word-lambda (ctx target)
              (let* ((foes (resolve-targets ctx "QUAKE" :foe target)) (cp (spell-ctx-caster-pos ctx)) (might (spell-might ctx)))
                (ink-cost ctx "QUAKE" (* 5 (length foes)))
                (values target
                        (cons (list :spend-ink (* 5 (length foes)))
                              (loop for c in foes
                                    append (multiple-value-bind (ux uz dist) (direction-to cp (entity-pos c))
                                             (let ((ex (+ (v3-x cp) (* ux (+ dist 4.0)))) (ez (+ (v3-z cp) (* uz (+ dist 4.0)))))
                                               (list* (list :vfx :fissure (v3-x cp) (v3-z cp) :to-x ex :to-z ez :hue :earth :size 1.0 :life 1.0)
                                                      (list :shake 0.5)
                                                      (loop for e in (living-foes (spell-ctx-registry ctx) (spell-ctx-world ctx))
                                                            when (<= (distance-to-line (v3-x (entity-pos e)) (v3-z (entity-pos e)) (v3-x cp) (v3-z cp) ex ez)
                                                                     (+ 1.7 (foe-radius (entity-foe (spell-ctx-registry ctx) e))))
                                                              collect (list :damage (entity-id e) (+ 3 might) (v3-x cp) (v3-z cp) :pierce t :stun 0.8 :knock 4.0))))))))))))

(defun brittle-p (e) "A foe that cannot protect itself: rooted, dazed, drummed open." (eq (foe-phase e) :stunned))

(defun shatter-word ()
  (add-word :shatter 1 "(SHATTER foe) breaks a foe that cannot move: six damage to one that is stunned (snared, drummed, dazed), and only one to any other. Ignores shields. 4 ink."
            (word-lambda (ctx target)
              (let* ((foes (resolve-targets ctx "SHATTER" :foe target)) (cp (spell-ctx-caster-pos ctx)) (might (spell-might ctx)))
                (ink-cost ctx "SHATTER" (* 4 (length foes)))
                (values target
                        (append (list (list :spend-ink (* 4 (length foes))))
                                (unless (some #'brittle-p foes) (list (list :note "SHATTER wants a foe that is stunned: SNARE it first.")))
                                (loop for e in foes
                                      collect (foe-show (if (brittle-p e) :burst :ring) e :moon :size (if (brittle-p e) 2.0 0.8) :life 0.6)
                                      collect (list :damage (entity-id e) (+ (if (brittle-p e) 6 1) might) (v3-x cp) (v3-z cp) :pierce t :element :shatter)
                                      when (brittle-p e) collect (list :vfx :flash (v3-x (entity-pos e)) (v3-z (entity-pos e)) :hue :moon :size 0.35 :life 0.35)
                                      when (icebound-p e (world-clock (spell-ctx-world ctx)))
                                        append (list (list :patch (entity-id e) (list :frozen-until -1.0))
                                                     (foe-show :ice-fracture e :frost :size 1.7 :life .7)
                                                     (elemental-label e "ICE FRACTURE" :frost)
                                                     (list :reaction :fracture)))))))))

;;; --- Nouns for statuses ------------------------------------------------------------------------------------------------------

(defun status-nouns (name label test)
  "ALL-<name> and NEAREST-<name>: the foes within reach that are LABEL (a word for messages), judged by TEST (entity clock -> boolean)."
  (flet ((find-them (ctx)
           (let* ((world (spell-ctx-world ctx)) (registry (spell-ctx-registry ctx)) (clock (world-clock world)))
             (or (world-in-reach world (lambda (e) (and (entity-foe registry e) (foe-alive-p e) (funcall test e clock)))
                                 (spell-ctx-caster-pos ctx) (spell-ctx-range ctx) :registry registry)
                 (glyph-fail :nothing "No ~A foe lies within reach (~D paces)." label (reach-text ctx))))))
    (list (add-noun (intern (format nil "ALL-~A" name) :keyword) (format nil "Every ~A foe within reach." label)
                    (lambda (ctx) (mapcar #'entity-ref (find-them ctx))))
          (add-noun (intern (format nil "NEAREST-~A" name) :keyword) (format nil "The nearest ~A foe within reach." label)
                    (lambda (ctx) (entity-ref (first (find-them ctx))))))))

;;; --- Who teaches what ------------------------------------------------------------------------------------------------------------

(defparameter +arsenal-lessons+
  '((:lantern-court :kindle :all-burning :nearest-burning)
    (:stone-garden :mark :all-marked :nearest-marked :shatter :all-stunned :nearest-stunned)
    (:moon-pool :leech :chain)
    (:reed-court :quake)
    (:mirage-garden :mirror)
    (:quote-grove :flare))
  "Which shrine gives which of the new words when it is restored: (shrine-id name ...).")

(defparameter +arsenal-mod+
  (define-mod arsenal (:author "Dev" :version "1.0" :requires (core combat shrines margins)
                       :doc "Eight more spells for fighting: KINDLE, FLARE, MARK, LEECH, CHAIN, QUAKE, SHATTER and MIRROR.")
    (kindle-word) (flare-word) (mark-word) (leech-word) (chain-word) (quake-word) (shatter-word)
    (self-word :mirror "(MIRROR self) for eight seconds a mirror turns back every blow that would hurt you: you take nothing, and whoever threw it takes two. 3 ink."
               3 (list :mirror 8.0) (list :vfx-self :dome :mirror))
    (compose-installers (status-nouns "BURNING" "burning" #'burning-p))
    (compose-installers (status-nouns "MARKED" "marked" #'marked-p))
    (compose-installers (status-nouns "STUNNED" "stunned" (lambda (e clock) (declare (ignore clock)) (brittle-p e))))
    (compose-installers (loop for (shrine . names) in +arsenal-lessons+ collect (grant-words shrine names)))))
