;;;; The Buried Margins — three walkable, roofless ancient complexes.
;;;; One blueprint supplies the masonry, physical collision, entrances,
;;;; inner gate, encounters, relics and map placement. No separate arena mode.
(in-package :tanuki)

(defparameter +ruins+
  '((:id :moss-archive :name "The Moss Archive" :x -85f0 :z -65f0 :floor 3.0 :theme :orchard
     :gate -5f0 :pass 5f0 :key 8f0 :secret -9f0 :boss :archive-warden
     :boss-name "The Archive Warden" :guards ((:lantern-moth -4 13) (:briar-maw 4 14))
     :lore "The animal scribes hid their names here when the first human king forbade living ink."
     :reward 45 :relic "Verdant Seal")
    (:id :sunken-script :name "Sunken Script" :x 257f0 :z 33f0 :floor 5.0 :theme :steppe
     :gate 5f0 :pass -5f0 :key -8f0 :secret 9f0 :boss :red-sentinel
     :boss-name "The Red Sentinel" :guards ((:paper-mantis 0 14) (:lantern-moth -7 15) (:imp 7 14))
     :lore "The caravan guards engraved a promise: the road belonged to every traveler, regardless of species."
     :reward 65 :relic "Amber Seal")
    (:id :frost-observatory :name "Frost Observatory" :x -160f0 :z 282f0 :floor 10.0 :theme :snow
     :gate 0f0 :pass 0f0 :key 9f0 :secret -9f0 :boss :hollow-astronomer
     :boss-name "The Hollow Astronomer" :guards ((:glass-wisp -6 13) (:paper-mantis 6 15) (:comma 0 13))
     :lore "Human and animal astronomers once counted the same moon. Their last equation was never finished."
     :reward 85 :relic "Winter Seal")))
(defun ruin-id (d) (getf d :id))
(defun ruin-point (d x z) (v3 (+ (getf d :x) x) 0 (+ (getf d :z) z)))
(defun ruin-near (g &optional (margin 0.0))
  (when (and (fboundp 'campaign-atlas-remote-p) (campaign-atlas-remote-p (game-world g))) (return-from ruin-near nil))
  (let ((p (player-pos (game-player g))))
    (find-if (lambda (d) (and (<= (abs (- (v3-x p) (getf d :x))) (+ 14.0 margin))
                             (<= (abs (- (v3-z p) (getf d :z))) (+ 23.0 margin)))) +ruins+)))
(defun ruin-site-list ()
  (loop for d in +ruins+ collect (make-site :x (getf d :x) :z (getf d :z)
                                          :radius 29.0 :ramp 8.0 :height (getf d :floor))))
;;; One authoritative floor datum. Every room, portal, boss and altar shares
;;; the same height as its physical paving. The foundation is applied AFTER
;;; other terrain shaping (including the campaign's later witness/battle sites).
(defparameter +ruin-floor-half-width+ 14.15f0)
(defparameter +ruin-floor-half-length+ 22.15f0)
(defparameter +ruin-foundation-recess+ .12f0)
(defparameter +ruin-foundation-pad+ 5.5f0)
(defparameter +ruin-foundation-blend+ 7.5f0)

(defun ruin-floor-level (d)
  (float (getf d :floor) 1f0))
(defun ruin-floor-containing (x z &optional (margin 0.0))
  (find-if (lambda (d)
             (and (<= (abs (- x (getf d :x))) (+ +ruin-floor-half-width+ margin))
                  (<= (abs (- z (getf d :z))) (+ +ruin-floor-half-length+ margin))))
           +ruins+))
(defun ruin-floor-level-at (x z)
  "NIL outside a paved ruin; otherwise the exact top of its physical floor."
  (let ((d (ruin-floor-containing x z))) (and d (ruin-floor-level d))))
(defun ruin-foundation-height (h x z)
  "Protect the rectangular foundations from overlapping terrain sites.
   Terrain under the continuous stone slab is recessed so there is no
   co-planar terrain/paving flicker. The outer apron blends into the land."
  (loop for d in +ruins+
        for dx = (- (abs (- x (getf d :x))) (+ +ruin-floor-half-width+ +ruin-foundation-pad+))
        for dz = (- (abs (- z (getf d :z))) (+ +ruin-floor-half-length+ +ruin-foundation-pad+))
        for edge = (max dx dz)
        when (< edge +ruin-foundation-blend+)
          do (setf h (lerpf (- (ruin-floor-level d) +ruin-foundation-recess+) h
                             (smoothstep 0.0 +ruin-foundation-blend+ (max 0.0 edge)))))
  (float h 1f0))

(defun ruin-recover-position (terrain pos)
  "A save made while under an older ground surface is safely raised to its
   support height. Do not move X/Z or snap down a legitimate airborne save."
  (v3 (v3-x pos) (max (v3-y pos) (terrain-height terrain (v3-x pos) (v3-z pos))) (v3-z pos)))

(defun ruin-phase (w d) (world-flag w (list :ruin-phase (ruin-id d)) :unseen))
(defun ruin-secret-p (w d) (world-flag w (list :ruin-secret (ruin-id d))))
(defun ruin-unlocked-p (w d) (member (ruin-phase w d) '(:boss-ready :boss :treasure :done)))
(defun ruin-segments (d)
  "Each wall segment is (x1 z1 x2 z2 height). Openings actually have no collision."
  (let ((g (getf d :gate)) (p (getf d :pass)) (s (getf d :secret)))
    (append '((-14 -22 -14 22 3.4) (14 -22 14 22 3.4) (-14 -22 14 -22 4.3)
              (-14 22 -3.2 22 3.9) (3.2 22 14 22 3.9))
            (list (list -14 8 (- p 3.2) 8 2.8) (list (+ p 3.2) 8 14 8 2.8)
                  (list -14 -6 (- g 3.2) -6 4.0) (list (+ g 3.2) -6 14 -6 4.0)
                  ;; A broken screen conceals the side cache; enter around its open end.
                  (list (* .6 s) 17 (* .6 s) 21 2.1))
            (case (getf d :theme)
              (:orchard '((-14 -16 -10 -16 2.8) (10 -16 14 -16 2.8)))
              (:steppe '((-12 -21 -12 -12 3.8) (12 -21 12 -12 3.8)))
              (:snow '((-14 -12 -10 -12 2.8) (10 -12 14 -12 2.8)
                       (-5 -22 -5 -19 3.5) (5 -22 5 -19 3.5)))))))
(defun ruin-line-circles (d ax az bx bz &optional (r .64))
  (let* ((len (sqrt (+ (expt (- bx ax) 2) (expt (- bz az) 2))))
         (n (max 1 (ceiling (/ len .66)))))
    (loop for i from 0 to n for f = (/ i (float n 1f0))
          collect (list (+ (getf d :x) (lerpf (float ax 1f0) (float bx 1f0) f))
                        (+ (getf d :z) (lerpf (float az 1f0) (float bz 1f0) f)) r))))
(defun ruin-static-circles ()
  (loop for d in +ruins+ append
        (loop for (a b c e h) in (ruin-segments d) append
              (ruin-line-circles d a b c e))
        append (loop for x in '(-12 12) append
                      (loop for z in '(-20 -8 10) collect (list (+ (getf d :x) x) (+ (getf d :z) z) .85)))))
(defvar *ruin-gate-collider-cache* (make-hash-table :test #'eq :weakness :key))
(defun ruin-colliders (g)
  (when (dungeon-active-p (game-world g)) (return-from ruin-colliders (dungeon-colliders g)))
  (let ((d (ruin-near g 18.0)) (base (regional-recovery-colliders g (opening-recovery-colliders g (destructible-colliders g)))))
    (if (and d (not (side-trip-p g)) (not (ruin-unlocked-p (game-world g) d)))
        (let* ((cache (or (gethash base *ruin-gate-collider-cache*)
                          (setf (gethash base *ruin-gate-collider-cache*) (make-hash-table :test #'eq))))
               (x (getf d :gate)))
          (or (gethash d cache)
              (setf (gethash d cache)
                    (concatenate '(simple-array single-float (*)) base
                                 (pack-circles (ruin-line-circles d (- x 3.1) -6 (+ x 3.1) -6 .38))))))
        base)))

(defun ruin-palette (d)
  (case (getf d :theme)
    (:orchard (list (rgb .39 .49 .37) (rgb .62 .66 .49) (rgb .91 .71 .36) (rgb .31 .67 .51)))
    (:steppe (list (rgb .55 .30 .19) (rgb .84 .59 .36) (rgb 1 .74 .31) (rgb .85 .33 .20)))
    (:snow (list (rgb .32 .44 .52) (rgb .66 .75 .80) (rgb .67 .94 1) (rgb .41 .65 .84)))))
(defun ruin-architecture (d terrain)
  "Masonry courses, true portals, relief panels and paving. The wall blueprint is
   also the collision blueprint. Blocks use incised stone materials, not a facade."
  (let* ((palette (ruin-palette d)) (dark (first palette)) (stone (second palette))
         (gold (third palette)) (accent (fourth palette)) (pieces nil)
         (ox (getf d :x)) (oz (getf d :z)) (y (ruin-floor-level d)))
    (declare (ignore terrain))
    (labels ((part (mesh x h z sx sy sz color &key (yaw 0f0) (surface :stone) (emissive 0f0))
               (push (piece mesh 0.75 (list (instance-at (+ ox x) (+ y h) (+ oz z)
                                         sx sy sz color :yaw yaw :emissive emissive :corruptible 0.0))
                            :toon surface) pieces))
             (box (x h z w ht dep color &key (yaw 0f0) (surface :stone))
               (part :box x h z (* .5 w) (* .5 ht) (* .5 dep) color :yaw yaw :surface surface))
             (post (x z ht)
               (box x .24 z 1.85 .48 1.85 dark)
               (part :cylinder x .48 z .64 (- ht .85) .64 stone)
               (box x (- ht .23) z 1.65 .46 1.65 dark)
               (box x ht z 1.44 .22 1.44 gold))
             (portal (x z ht)
               ;; Actual framed arch geometry with open center; columns lean neither into the gap nor onto its walk path.
               (part (architect-key :frame :door) x (* ht .5) z 9.6 ht 2.5 gold)
               (post (- x 3.8) z ht) (post (+ x 3.8) z ht)
               (part (architect-emblem-key (getf d :theme)) x (+ ht .48) (+ z .64) 1.45 1.45 1.1 gold :surface :gold))
             (wall (ax az bx bz ht)
               (let* ((len (sqrt (+ (expt (- bx ax) 2) (expt (- bz az) 2))))
                      (yaw (atan (- az bz) (- bx ax))) (n (ceiling (/ len 2.0))) (w (/ len n))
                      (rows (max 2 (round (/ ht .68)))) (rh (/ ht rows)))
                 (dotimes (row rows)
                   (dotimes (i n)
                     (let* ((f (/ (+ i .5) n))
                            (h (if (= row (1- rows)) (* rh (+ .65 (* .34 (unit-float (hash2 (+ i (* 77 row)) (round (+ bx bz 100))))))) rh))
                            (c (tint stone .095 (mod (hash2 i (+ 19 (* row 91))) 997))))
                       (box (lerpf (float ax 1f0) (float bx 1f0) f) (+ (* row rh) (* .5 h))
                            (lerpf (float az 1f0) (float bz 1f0) f) (- w .04) h 1.21 c :yaw yaw))))
                 (box (* .5 (+ ax bx)) .16 (* .5 (+ az bz)) (+ len .10) .32 1.55 dark :yaw yaw)
                 (box (* .5 (+ ax bx)) (- ht .10) (* .5 (+ az bz)) len .18 1.4 dark :yaw yaw))))
      ;; A real continuous stone foundation closes the seams beneath the
      ;; decorative tiles. Its top is a hair below the tiled walking surface.
      ;; Top of every tile = the authoritative collision height (not center Y).
      (box 0 -.10 0 (* 2 +ruin-floor-half-width+) .18 (* 2 +ruin-floor-half-length+) dark :surface :stone)
      (loop for z from -20 to 20 by 4 do
        (loop for x from -12 to 12 by 4 do
          (box x -.035 z 3.91 .07 3.91 (if (evenp (+ (floor x 4) (floor z 4))) dark stone) :surface :tile)))
      (dolist (segment (ruin-segments d)) (apply #'wall segment))
      (portal 0 22 5.8) (portal (getf d :pass) 8 4.5) (portal (getf d :gate) -6 5.2)
      (loop for x in '(-12 12) do (post x -20 5.6) (post x -8 3.5) (post x 10 3.4))
      ;; An inlaid celestial diagram, surrounding plinths and ruin-specific ornament.
      (part :disc 0 .009 -15 7.2 .07 7.2 accent :surface :tile)
      (dotimes (i 12)
        (let ((a (* +tau+ (/ i 12.0))))
          (part :box (* 6.6 (sin a)) .016 (+ -15 (* 6.6 (cos a))) .15 .008 .62 gold :yaw a :surface :gold)))
      (loop for x in '(-11 11) do
        (box x .33 -18 1.9 .66 1.9 dark)
        (part :cylinder x .66 -18 .63 1.3 .63 stone)
        (part :sphere x 2.0 -18 .40 .40 .40 gold :surface :gold :emissive .4))
      (case (getf d :theme)
        (:orchard (loop for x in '(-12 12) do
                    (dotimes (i 5) (part :sphere (+ x (if (minusp x) .45 -.45)) (+ 1 (* i .38)) (+ 3 (* .2 (sin i))) .32 .44 .27 accent))))
        (:steppe (dotimes (i 5) (box (- (* i 5) 10) 4.55 -22 2.1 .7 1.42 gold)))
        (:snow (loop for x in '(-12 12) do (part :sphere x 5.8 -20 .53 .42 .53 accent :surface :gold :emissive .5)))))
    pieces))
(defun ruin-scenery-batches (registry terrain)
  (group-pieces (loop for d in +ruins+ append (ruin-architecture d terrain))
                (registry-catalogue registry) (registry-surface-table registry)))

(defun ruin-boss-model (base scale tint)
  (lambda (e root time since)
    (declare (ignore since))
    (let* ((look (foe-look e)) (root (foe-root (mat4-mul root (mat4-scaling (v3 scale scale scale))) look)))
      (mapcar (lambda (p)
                (let* ((i (model-part-inst p)) (c (draw-inst-color i)))
                  (model-part-with p :inst (draw-inst-with i :color
                    (v4 (* (v4-x c) (v4-x tint)) (* (v4-y c) (v4-y tint)) (* (v4-z c) (v4-z tint)) (v4-w c))))))
              (funcall base root time look)))))
(defparameter +ruins-mod+
  (define-mod buried-margins (:author "Dev" :version "1.0" :requires (combat creatures margin-creatures) :doc "Three ruins and their guardians.")
    (add-foe :kind :archive-warden :title "Archive Warden" :hp 20 :speed 2.4 :radius 1.4 :reach 3.2
             :windup 1.0 :strike .32 :recover 1.45 :damage 2 :shield t :poise t :mon 12
             :lore "Armored living jade. Drum or pierce its guard.")
    (add-foe :kind :red-sentinel :title "Red Sentinel" :hp 24 :speed 3.2 :radius 1.3 :style :charger :aggro 24.0 :keep 13.0
             :windup .85 :strike 1.1 :recover 1.5 :damage 2 :lunge 17.0 :poise t :mon 16
             :lore "A living red stroke. Dodge its rush and punish its recovery.")
    (add-foe :kind :hollow-astronomer :title "Hollow Astronomer" :hp 30 :speed 2.6 :radius 1.5 :style :summoner :aggro 25.0
             :keep 8.0 :windup 1.0 :recover 1.6 :damage 2 :mon 20 :poise t :minion :comma :brood 3
             :lore "A frozen star that writes smaller marks into being. Defeat the source.")
    (add-model :archive-warden (ruin-boss-model #'shell-model 1.55 (rgb .86 1.55 1.15)))
    (add-model :red-sentinel (ruin-boss-model #'dash-model 1.45 (rgb 1.8 .63 .54)))
    (add-model :hollow-astronomer (ruin-boss-model #'asterisk-model 1.35 (rgb .72 1.10 1.65)))))

(defun ruin-foes (g d stage)
  (remove-if-not (lambda (e) (and (eq (entity-prop e :ruin) (ruin-id d)) (eq (entity-prop e :ruin-stage) stage)))
                 (living-foes (game-registry g) (game-world g))))
(defun ruin-set-phase (g d phase message)
  (game-say (game-with g :snapshot nil :world (world-set-flag (game-world g) (list :ruin-phase (ruin-id d)) phase)) message 4.0))
(defun ruin-spawn (g d stage specs)
  (let ((w (game-world g)) (reg (game-registry g)))
    (dolist (spec specs)
      (destructuring-bind (kind x z) spec
        (let ((p (ruin-point d x z)))
          (setf w (apply-effects reg w
                     (list (foe-spawn-effect reg kind (v3-x p) (v3-z p) (world-clock w)
                               :ruin (ruin-id d) :ruin-stage stage
                               :height (case kind (:archive-warden 2.8) (:red-sentinel 2.2) (:hollow-astronomer 3.5) (otherwise (foe-height kind))))
                           (list :vfx :runes (v3-x p) (v3-z p) :size 3.0 :hue :moon :life 1.2)))))))
    (game-with g :world w)))
(defun ruin-tick (g)
  (if (or (side-trip-p g) (and (pilgrimage-p (game-world g)) (not (pilgrimage-complete-p (game-world g)))) (not (eq (game-mode g) :explore))) g
      (let* ((d (ruin-near g)) (w (game-world g)) (p (player-pos (game-player g))))
        (if (null d) g
            (let ((z (- (v3-z p) (getf d :z))))
              (case (ruin-phase w d)
                (:unseen (if (> z 8.5)
                             (ruin-spawn (ruin-set-phase g d :guard (message-format "~A: the courtyard awakens." (getf d :name))) d :guard (getf d :guards)) g))
                (:guard (if (null (ruin-foes g d :guard)) (ruin-set-phase g d :key "The court is quiet. Find the inscribed key in the side chamber.") g))
                (:boss-ready (if (< z -8) (ruin-spawn (ruin-set-phase g d :boss (getf d :boss-name)) d :boss (list (list (getf d :boss) 0 -16))) g))
                (:boss (if (null (ruin-foes g d :boss)) (ruin-set-phase g d :treasure "The guardian falls. Claim the relic at the far altar.") g))
                (otherwise g)))))))
(defun ruin-interaction (g)
  "Return (ruin action point prompt) only within physical reach."
  (unless (side-trip-p g)
    (let* ((d (ruin-near g)) (p (player-pos (game-player g))) (w (game-world g)))
      (when d
        (let ((candidates (append
            (unless (ruin-secret-p w d) (list (list :secret (ruin-point d (getf d :secret) 19.5) "Reveal concealed cache")))
            (when (eq (ruin-phase w d) :key) (list (list :key (ruin-point d (getf d :key) 0) "Take the inscribed key")))
            (when (eq (ruin-phase w d) :treasure) (list (list :relic (ruin-point d 0 -20) "Claim the ancient seal"))))))
          (loop for (action point prompt) in candidates
                when (< (xz-distance point p) 2.25) return (list d action point prompt)))))))
(defun ruin-interact (g)
  (destructuring-bind (d action point prompt) (ruin-interaction g)
    (declare (ignore prompt))
    (let* ((w (game-world g)) (w (world-flourish w :pillar (v3-x point) (v3-z point) :size 2.2 :hue :gold :life 1.2))
           (g (game-with g :world w :snapshot nil)))
      (case action
        (:secret (game-request (game-say (game-with g :world
                        (world-hero-update (gear-reward-cache (world-set-flag w (list :ruin-secret (ruin-id d)) t))
                          (lambda (h) (hero-with h :mon (+ 15 (hero-mon h)) :rice (1+ (hero-rice h)) :pots (1+ (hero-pots h))))))
                       (message-format "Hidden cache: +15 mon, rice, ink. ~A" (getf d :lore)) 7.0) '(:save :auto)))
        (:key (game-request (ruin-set-phase g d :boss-ready "The inscribed key opens the inner gate. A guardian waits beyond.") '(:save :auto)))
        (:relic (let* ((w (world-hero-update w (lambda (h) (hero-with h :mon (+ (getf d :reward) (hero-mon h))
                                                                    :praise (+ 2 (hero-praise h)) :max-ink (1+ (hero-max-ink h))
                                                                    :ink (float (1+ (hero-max-ink h)) 1f0)))))
                       (g (ruin-set-phase (game-with g :world (gear-reward-relic w)) d :done
                                           (message-format "~A recovered! +~D mon, +2 praise, +1 maximum ink." (getf d :relic) (getf d :reward)))))
                  (game-request g '(:save :auto))))))))
(defun ruin-objective (g d)
  (case (ruin-phase (game-world g) d)
    (:unseen "Enter the courtyard") (:guard "Defeat the court guardians")
    (:key "Find the inscribed key in the side chamber") (:boss-ready "Enter the inner sanctum")
    (:boss (message-format "Defeat ~A" (getf d :boss-name))) (:treasure "Claim the ancient seal at the altar")
    (:done "Relic recovered. Explore freely.")))
(defun ruin-pins (g)
  (unless (side-trip-p g)
    (loop for d in +ruins+ collect (list (if (eq (ruin-phase (game-world g) d) :done) :ruin-done :ruin)
                                         (getf d :x) (+ (getf d :z) 22)))))
(defun ruin-dynamic-batches (g)
  "Animated-world objects: a real blocking portcullis, key, concealed cache, altar."
  (let ((d (ruin-near g 42.0)) (pieces nil) (w (game-world g)))
    (when (and d (not (side-trip-p g)))
      (let* ((ox (getf d :x)) (oz (getf d :z)) (y (ruin-floor-level d))
             (gold (third (ruin-palette d))) (dark (first (ruin-palette d))))
        (labels ((item (mesh x h z sx sy sz c &optional (glow 0f0) (surf :stone))
                   (push (piece mesh 1.0 (list (instance-at (+ ox x) (+ y h) (+ oz z) sx sy sz c :emissive glow :corruptible 0f0)) :toon surf) pieces))
                 (altar (x z active)
                   (item :box x .31 z .95 .32 .7 dark)
                   (item :box x .70 z .73 .08 .57 gold 0f0 :gold)
                   (when active (item :sphere x (+ 1.15 (* .14 (sin (* 2.5 (game-time g))))) z .32 .42 .32 gold .85 :gold))))
          (unless (ruin-unlocked-p w d)
            (dotimes (i 9) (item :box (+ (getf d :gate) (* (- i 4) .70)) 1.95 -6 .12 1.94 .16 gold 0 :gold))
            (dolist (h '(.55 3.4)) (item :box (getf d :gate) h -6 3.15 .11 .19 dark)))
          (altar (getf d :key) 0 (eq (ruin-phase w d) :key))
          (altar 0 -20 (eq (ruin-phase w d) :treasure))
          (unless (ruin-secret-p w d)
            (item :box (getf d :secret) .27 19.5 .55 .30 .40 dark)
            (item :box (getf d :secret) .59 19.5 .60 .12 .46 gold 0 :gold)))
        (group-pieces pieces (game-meshes g) (game-surfaces g))))))

(defun ruin-journal-rows (g)
  (loop for d in +ruins+ for phase = (ruin-phase (game-world g) d)
        collect (list (format nil "~A: ~A" (if (eq phase :done) "[x]" "[ ]") (getf d :name))
                      (message-format "Entrance: ~D, ~D. ~A. ~A~%Relic: ~A. Hidden cache: ~A."
                              (round (getf d :x)) (round (+ 22 (getf d :z))) (ruin-objective g d)
                              (if (or (eq phase :done) (ruin-secret-p (game-world g) d)) (getf d :lore) "Explore the ruins to uncover their history.")
                              (getf d :relic) (if (ruin-secret-p (game-world g) d) "found" "undiscovered"))
                      (eq phase :done))))

(defun ruin-camera (g camera)
  "Raise the orbit inside roofless rooms; pull the boom in before a wall
   that would cover Poko. Test the same blueprint used for actual collisions.
   Retain camera yaw and lens; never place the eye directly over the target."
  (let ((d (and (not (side-trip-p g)) (ruin-near g 3.0))))
    (if (null d) camera
        (let* ((p (player-pos (game-player g))) (yaw (rig-yaw (game-rig g)))
               (x (- (v3-x p) (getf d :x))) (z (- (v3-z p) (getf d :z)))
               (ux (sin yaw)) (uz (cos yaw)) (horizontal 7.0) (rise 8.6)
               (walls (append (ruin-segments d)
                              (unless (ruin-unlocked-p (game-world g) d)
                                (list (list (- (getf d :gate) 3.1) -6 (+ (getf d :gate) 3.1) -6 4.0))))))
          (dolist (s walls)
            (destructuring-bind (ax az bx bz height) s
              (let* ((vx (- bx ax)) (vz (- bz az)) (det (- (* ux vz) (* uz vx))))
                (unless (< (abs det) .0001)
                  (let* ((dx (- ax x)) (dz (- az z)) (distance (/ (- (* dx vz) (* dz vx)) det))
                         (along (/ (- (* dx uz) (* dz ux)) det)))
                    (when (and (> distance 0) (< distance horizontal) (<= -.07 along 1.07)
                               (< (+ 1.1 (* rise (/ distance horizontal))) (+ height .9)))
                      (setf horizontal (max .48 (- distance 1.05)))))))))
          (let ((target (v3+ p (v3 0 1.1 0))))
            (camera-with camera :target target
                         :eye (v3 (+ (v3-x target) (* ux horizontal))
                                  (+ (v3-y target) rise)
                                  (+ (v3-z target) (* uz horizontal)))))))))
