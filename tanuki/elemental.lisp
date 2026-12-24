;;;; elemental.lisp — Glyphcraft's elemental grammar. Pure spell effects, timed
;;;; statuses, reaction discoveries and mastery. All targets use existing VM
;;;; references and combat damage, so they also work with mod-defined foes.
(in-package :tanuki)

(defparameter +elemental-reactions+
  '((:steam "Steam burst" "KINDLE + DRENCH in either order. Water quenches the flames and releases scalding mist: 2 damage to the target, 1 to nearby foes.")
    (:freeze "Deep freeze" "DRENCH then RIME. Consume wetness to lock the foe in ice for 2.8 seconds. RIME alone only interrupts briefly.")
    (:conduction "Conduction" "DRENCH then SURGE. Water amplifies the bolt, and electricity jumps to up to three nearby soaked foes.")
    (:fracture "Ice fracture" "DRENCH, RIME, then SHATTER while the target is frozen. Break the ice for SHATTER's full six damage.")))

(defparameter +elemental-lessons+
  '((:lantern-court :drench :all-wet :nearest-wet)
    (:stone-garden :rime :all-frozen :nearest-frozen)
    (:moon-pool :surge :monsoon)))
(defparameter +wet-seconds+ 7.0)
(defparameter +ice-seconds+ 2.8)

(defun wet-p (e clock) (> (entity-prop e :wet-until -1.0) clock))
(defun icebound-p (e clock)
  (and (eq (foe-phase e) :stunned) (> (entity-prop e :frozen-until -1.0) clock)))

(defun known-reactions (world)
  (world-flag world :elemental-reactions nil))
(defun elemental-master-p (world)
  (>= (length (intersection (known-reactions world) (mapcar #'first +elemental-reactions+))) 3))
(defun elemental-free-p (world)
  (or (creative-world-p world) (world-flag world :arena-trial) (world-flag world :elemental-practice)))
(defun tempest-available-p (world)
  (or (elemental-master-p world) (elemental-free-p world)))

(defun discover-reaction (world fx)
  "First discovery is saved. Three distinct reactions unlock TEMPEST and a
   one-time permanent ink capacity upgrade, outside isolated practice modes."
  (let* ((kind (second fx)) (lesson (assoc kind +elemental-reactions+))
         (known (known-reactions world)))
    (if (or (null lesson) (member kind known)) world
        (let* ((w (world-set-flag world :elemental-reactions (cons kind known)))
               (w (world-note w (format nil "Reaction discovered: ~A!" (second lesson)))))
          (if (and (elemental-master-p w) (not (world-flag w :elemental-master-reward))
                   (not (elemental-free-p w)))
              (world-note
               (world-hero-update (world-set-flag w :elemental-master-reward t)
                 (lambda (h) (hero-with h :max-ink (1+ (hero-max-ink h))
                                      :ink (min (+ 1.0 (hero-ink h)) (float (1+ (hero-max-ink h)) 1.0)))))
               "Elemental mastery! TEMPEST is learned. Maximum ink +1.")
              w)))))

(defun elemental-label (e text hue)
  (list :vfx :text (v3-x (entity-pos e)) (v3-z (entity-pos e))
        :lift (+ (entity-height e) .65) :hue hue :size 1.0 :life (cond ((string= text "SOAKED") .48) ((string= text "FROZEN") .72) (t 1.10)) :text text))

(defun elemental-damage (ctx e amount &rest opts)
  (let ((p (spell-ctx-caster-pos ctx)))
    (list* :damage (entity-id e) amount (v3-x p) (v3-z p) :pierce t :silent-stun-label (zerop amount) opts)))

(defun elemental-targets (ctx name target)
  (let ((foes (remove-duplicates (resolve-targets ctx name :foe target) :key #'entity-id)))
    (when (some (lambda (e) (eq (foe-phase e) :gaping)) foes)
      (glyph-fail :wrong-kind "An open head needs SEAL, not an elemental glyph."))
    foes))

(defun steam-effects (ctx e &optional splash-exclude)
  (let* ((id (entity-id e))
         (near (foes-near ctx e 3.5 :except (cons id splash-exclude))))
    (append (list (list :patch id (list :burn-until -1.0 :wet-until -1.0))
                  (foe-show :steam-cloud e :steam :size 2.4 :life 1.15)
                  (elemental-label e "STEAM" :steam)
                  (elemental-damage ctx e 2 :stun .55)
                  (list :reaction :steam))
            (loop for other in (subseq near 0 (min 4 (length near)))
                  collect (elemental-damage ctx other 1 :stun .25)))))

(defun drench-effects (ctx e &optional splash-exclude)
  "Douse fire if present; plain water sets a timed status without damage."
  (let* ((clock (world-clock (spell-ctx-world ctx))) (id (entity-id e)))
    (if (burning-p e clock)
        (steam-effects ctx e splash-exclude)
        (list (list :patch id (list :wet-until (+ clock +wet-seconds+)))
              (foe-show :water-splash e :tide :size 1.3 :life .65)
              (elemental-label e "SOAKED" :tide)))))

(defun drench-word ()
  (add-word :drench 1 "(DRENCH foe) soaks for 7s. Burning foes release a steam burst instead. 2 ink each."
    (word-lambda (ctx target)
      (let* ((foes (elemental-targets ctx "DRENCH" target)) (cost (* 2 (length foes)))
             (ids (mapcar #'entity-id foes)))
        (ink-cost ctx "DRENCH" cost)
        (values target (cons (list :spend-ink cost)
                        (loop for e in foes append (drench-effects ctx e ids))))))))

(defun rime-word ()
  (add-word :rime 1 "(RIME foe) chills briefly, or consumes SOAKED to freeze for 2.8s. Follow with SHATTER. 3 ink each."
    (word-lambda (ctx target)
      (let* ((clock (world-clock (spell-ctx-world ctx))) (foes (elemental-targets ctx "RIME" target)) (cost (* 3 (length foes))))
        (ink-cost ctx "RIME" cost)
        (values target
          (cons (list :spend-ink cost)
                (loop for e in foes for wet = (wet-p e clock)
                      append (if wet
                                 (list (list :patch (entity-id e) (list :wet-until -1.0 :frozen-until (+ clock +ice-seconds+)))
                                       (elemental-damage ctx e 0 :stun +ice-seconds+)
                                       (foe-show :ice-bloom e :frost :size 1.45 :life .9)
                                       (elemental-label e "FROZEN" :frost)
                                       (list :reaction :freeze))
                                 (list (elemental-damage ctx e 0 :stun .65)
                                       (foe-show :ring e :frost :size .85 :life .5))))))))))

(defun surge-effects (ctx start &key (links 3) (damage 2))
  (let* ((world (spell-ctx-world ctx)) (clock (world-clock world))
         (wet (wet-p start clock)) (cp (spell-ctx-caster-pos ctx))
         (others (remove-if-not (lambda (e) (wet-p e clock))
                                (remove-if (lambda (e) (eq (foe-phase e) :gaping)) (foes-near ctx start 30.0 :except (list (entity-id start))))))
         (path (if wet (chain-path start others 5.5 links) (list start))))
    (append (loop for (a b) on (cons nil path) while b
                  collect (list :vfx :bolt (if a (v3-x (entity-pos a)) (v3-x cp))
                                           (if a (v3-z (entity-pos a)) (v3-z cp))
                                           :lift (if a (* .55 (entity-height a)) 1.1)
                                           :to-x (v3-x (entity-pos b)) :to-z (v3-z (entity-pos b))
                                           :to-lift (* .55 (entity-height b)) :hue :storm
                                           :size (if wet 1.15 .75) :life .65))
            (loop for e in path for i from 0
                  append (append (when wet (list (list :patch (entity-id e) (list :wet-until -1.0))
                                                 (foe-show :shock e :storm :size 1.2 :life .55)))
                                 (list (elemental-damage ctx e (+ (if wet (if (zerop i) (1+ damage) damage) damage)
                                                                  (if (zerop i) (spell-might ctx) 0))
                                                         :element :storm :stun (if wet .65 .15)))))
            (when wet (list (elemental-label start "CONDUCTION" :storm) (list :reaction :conduction))))))

(defun surge-word ()
  (add-word :surge 1 "(SURGE foe) deals 2 damage; soaked targets take 3 and chain to up to 3 nearby soaked foes. Consumes water. 5 ink."
    (word-lambda (ctx target)
      (let ((e (first (elemental-targets ctx "SURGE" target))))
        (ink-cost ctx "SURGE" 5)
        (values target (cons (list :spend-ink 5) (surge-effects ctx e)))))))

(defun monsoon-word ()
  (add-word :monsoon 1 "(MONSOON foe) drenches the target and up to 4 foes within 4.5 paces. Combines with fire, RIME or SURGE. 6 ink."
    (word-lambda (ctx target)
      (let* ((e (first (elemental-targets ctx "MONSOON" target)))
             (near (sort (remove-if (lambda (e) (eq (foe-phase e) :gaping)) (foes-near ctx e 4.5 :except (list (entity-id e)))) #'<
                         :key (lambda (x) (xz-distance (entity-pos e) (entity-pos x)))))
             (foes (cons e (subseq near 0 (min 4 (length near))))) (ids (mapcar #'entity-id foes)))
        (ink-cost ctx "MONSOON" 6)
        (values target (list* (list :spend-ink 6) (foe-show :water-splash e :tide :size 4.5 :life 1.1)
                             (loop for x in foes append (drench-effects ctx x ids))))))))

(defun tempest-word ()
  (add-word :tempest 1 "(TEMPEST foe) master glyph: 8 ink. A powerful bolt through up to 4 soaked foes; wetness is consumed. Earn 3 different reactions."
    (word-lambda (ctx target)
      (unless (tempest-available-p (spell-ctx-world ctx))
        (glyph-fail :locked "TEMPEST requires three distinct elemental reactions. Read your Glyphs journal."))
      (let ((e (first (elemental-targets ctx "TEMPEST" target))))
        (ink-cost ctx "TEMPEST" 8)
        (values target (list* (list :spend-ink 8)
                              (foe-show :thunder-crown e :storm :size 3.2 :life .95)
                              (surge-effects ctx e :links 4 :damage 4)))))))

(defun elemental-journal-rows (g)
  (let* ((w (game-world g)) (known (known-reactions w))
         (usable (game-glyph-permit g)))
    (append
     (magic-journal-rows w)
     (list (list (format nil "Mastery ~D / 3" (min 3 (length known)))
                 "Discover three different reactions to learn TEMPEST and increase maximum ink by one. Arena practice is isolated from the adventure."
                 (elemental-master-p w)))
     (loop for (id title hint) in +elemental-reactions+
           collect (list (format nil "~A ~A" (if (member id known) "[x]" "[ ]") title) hint (member id known)))
     (loop for (shrine . names) in +elemental-lessons+
           append (loop for name in names when (registry-word (game-registry g) name)
                        collect (list (format nil "~A ~A" (if (funcall usable name) "[x]" "[ ]") name)
                                      (format nil "~A ~A" (if (funcall usable name) "Learned." (format nil "Restore ~A to learn this glyph." shrine))
                                              (magic-word-doc w name (word-doc (registry-word (game-registry g) name))))
                                      (funcall usable name))))
     (list (list "TEMPEST" (if (tempest-available-p w) "Learned. Powerful wet lightning chain for 8 ink."
                               "Locked. Discover three distinct reactions.") (tempest-available-p w))))))

;;; Visuals: native procedural geometry and GPU particles, no textures needed.
(defun paint-water-splash (v age lens) (art-water v age lens))
(defun paint-steam-cloud (v age lens) (art-steam v age lens))
(defun paint-ice-bloom (v age lens) (art-ice v age lens))
(defun paint-ice-fracture (v age lens) (art-fracture v age lens))
(defun paint-thunder-crown (v age lens) (art-tempest v age lens))

(defun elemental-auras (e clock time lens)
  (cond ((icebound-p e clock) (persistent-ice-marks e clock time lens))
        ((wet-p e clock) (persistent-water-marks e clock time lens))
        (t nil)))

(defparameter +elemental-mod+
  (define-mod elemental (:author "Dev" :version "1.0" :requires (arsenal visual-effects)
                         :doc "Elemental Glyphcraft: timed water and frost, four reactions and mastery.")
    (drench-word) (rime-word) (surge-word) (monsoon-word) (tempest-word)
    (add-effect :reaction #'discover-reaction)
    (compose-installers (status-nouns "WET" "soaked" #'wet-p))
    (compose-installers (status-nouns "FROZEN" "frozen" #'icebound-p))
    (add-vfx :water-splash #'paint-water-splash)
    (add-vfx :steam-cloud #'paint-steam-cloud)
    (add-vfx :ice-bloom #'paint-ice-bloom)
    (add-vfx :ice-fracture #'paint-ice-fracture)
    (add-vfx :thunder-crown #'paint-thunder-crown)
    (compose-installers (loop for (shrine . names) in +elemental-lessons+ collect (grant-words shrine names)))))
