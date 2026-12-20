;;;; Tests for the bigger world: regions, the shape and colour of the land, the Margins' four courts and the people and
;;;; foes that live there, the leaf, the moon, the compass and old saves. Same style as tanuki-tests.lisp (whose helpers
;;;; it uses): one small expression per check.

(in-package :tanuki-tests)

(defvar *far-terrain* nil)
(defun far-terrain () (or *far-terrain* (setf *far-terrain* (tk-call "BUILD-TERRAIN" (registry) :cells 16))))
(defun height-at (x z) (tk-call "TERRAIN-HEIGHT" (far-terrain) x z))
(defun region-id-at (x z) (let ((r (tk-call "TERRAIN-REGION" (far-terrain) x z))) (and r (tk-call "REGION-ID" r))))
(defun distance-xz (a b) (tk-call "XZ-DISTANCE" a b))

(defun heights-in (id)
  "The terrain heights on a grid across region ID, wherever that region owns the ground."
  (let* ((region (tk-call "REGISTRY-REGION" (registry) id)) (rad (tk-call "REGION-RADIUS" region)) (found '()))
    (loop for dx from (- rad) to rad by 4.0
          do (loop for dz from (- rad) to rad by 4.0
                   do (let ((x (+ (tk-call "REGION-X" region) dx)) (z (+ (tk-call "REGION-Z" region) dz)))
                        (when (eq id (region-id-at x z)) (push (height-at x z) found)))))
    found))

(defun median (numbers) (nth (floor (length numbers) 2) (sort (copy-list numbers) #'<)))

;;; --- Regions: the map is data --------------------------------------------------------------------------------------------

(deftest regions-are-data
  (let* ((r (registry)) (regions (tk-call "REGISTRY-REGIONS" r)))
    (check= '(:hollow :comma-marsh :ellipsis-dunes :footnote-peaks :quotation-wood :asterisk-barrens :moon-dojo :moonpetal-orchard :amber-steppe :whitepine-tundra :lotus-fen :golden-basin :ironwood-crags :jade-coast :sable-reach :crownlands)
            (mapcar (tk "REGION-ID") regions))
    (check= '(:hollow :comma-marsh :ellipsis-dunes :footnote-peaks :quotation-wood :asterisk-barrens :moonpetal-orchard :amber-steppe :whitepine-tundra :lotus-fen :golden-basin :ironwood-crags :jade-coast :sable-reach :crownlands)      ; the dojo is not on the map
            (mapcar (tk "REGION-ID") (tk-call "VALLEY-REGIONS" r)))
    (check (tk-call "REGISTRY-REGION" r :comma-marsh))
    (check (null (tk-call "REGISTRY-REGION" r :nowhere)))
    (check= :hollow (tk-call "REGION-ID" (tk-call "REGION-AT" regions 0.0 0.0)))
    (check= :footnote-peaks (tk-call "REGION-ID" (tk-call "REGION-AT" regions -20.0 160.0)))
    (check (null (tk-call "REGION-AT" regions 0.0 -150.0)))                  ; the wilds between the regions
    (dolist (region regions)
      (check (plusp (length (tk-call "REGION-TITLE" region))))
      (check (plusp (length (tk-call "REGION-BLURB" region)))))
    ;; a registry with no mods has no regions at all, and the terrain still builds
    (check (null (tk-call "REGISTRY-REGIONS" (tk-call "EMPTY-REGISTRY"))))))

(deftest a-mod-can-add-a-region
  (let* ((r (funcall (tk-call "ADD-REGION" :id :salt-flats :title "The Salt Flats" :blurb "White, flat and very bright."
                                           :x 0.0 :z -170.0 :radius 40.0 :lift -1.0 :hills 0.2 :ground '(1.0 0.0) :plants '((:rock 20)))
                     (registry)))
         (flats (tk-call "REGISTRY-REGION" r :salt-flats)))
    (check flats)
    (check= "The Salt Flats" (tk-call "REGION-TITLE" flats))
    (check= 16 (length (tk-call "VALLEY-REGIONS" r)))
    (check (null (tk-call "REGISTRY-REGION" (registry) :salt-flats)))        ; the old registry is untouched
    ;; and the land, the map and the sky all notice it
    (let ((terrain (tk-call "BUILD-TERRAIN" r :cells 8)))
      (check= :salt-flats (tk-call "REGION-ID" (tk-call "TERRAIN-REGION" terrain 0.0 -170.0)))
      (check (> (tk-call "GROUND-AT" (tk-call "REGISTRY-REGIONS" r) 0.0 -170.0) 0.9)))))

;;; --- The land --------------------------------------------------------------------------------------------------------------

(deftest the-world-is-bigger
  (check (>= (symbol-value (tk "*TERRAIN-SIZE*")) 480.0))
  (check (> (tk-call "WORLD-RADIUS" (far-terrain)) 200.0))
  ;; the peaks' shrine stands on a high terrace, the marsh court on an island above the water
  (check-approx 11.0 (height-at -22.0 164.0) 0.5)
  (check-approx 0.0 (height-at -152.0 -38.0) 0.5)
  (check (> (median (heights-in :footnote-peaks)) 6.0))
  (check (> (median (heights-in :asterisk-barrens)) 2.0)))

(deftest the-marsh-has-ponds-and-the-dunes-do-not
  (check (some (lambda (h) (< h (symbol-value (tk "*WATER-LEVEL*")))) (heights-in :comma-marsh)))
  (check (notany (lambda (h) (< h (symbol-value (tk "*WATER-LEVEL*")))) (heights-in :ellipsis-dunes)))
  (check (notany (lambda (h) (< h (symbol-value (tk "*WATER-LEVEL*")))) (heights-in :footnote-peaks))))

(deftest the-dunes-roll
  ;; short ridges: along a line through the dunes the height rises and falls several times
  (let* ((heights (loop for x from 120.0 to 190.0 by 3.0 collect (height-at x 45.0)))
         (turns (loop for (a b c) on heights while c count (and (/= a b) (< (* (- b a) (- c b)) 0.0)))))
    (check (>= turns 2) turns)))

(deftest the-ground-takes-its-colour-from-the-region
  (let ((regions (tk-call "REGISTRY-REGIONS" (registry))))
    (flet ((ground (x z) (multiple-value-list (tk-call "GROUND-AT" regions x z))))
      (check= '(0.0 0.0) (ground 0.0 0.0))                                   ; meadow
      (check (> (second (ground -150.0 -40.0)) 0.9))                         ; wet: the marsh
      (check (> (first (ground 155.0 45.0)) 0.9))                            ; dry: sand
      (check (and (> (first (ground -20.0 160.0)) 0.9) (> (second (ground -20.0 160.0)) 0.9))))))   ; frost

(deftest the-hollow-has-passes-toward-the-far-regions
  (let ((regions (tk-call "REGISTRY-REGIONS" (registry))) (to-marsh (atan -40.0 -150.0)))
    (check (> (tk-call "PASS-OPENNESS" regions (* 108.0 (cos to-marsh)) (* 108.0 (sin to-marsh))) 0.9))
    (check (< (tk-call "PASS-OPENNESS" regions 0.0 -108.0) 0.15))            ; due south there is only the lip
    ;; so the rim is lower in a pass than between two passes
    (check (> (height-at 0.0 -108.0) (+ 3.0 (height-at (* 108.0 (cos to-marsh)) (* 108.0 (sin to-marsh))))))))

(deftest nothing-of-chapter-two-stands-in-water
  (let ((r (registry)) (wet '()))
    (flet ((check-dry (what pos) (when (and (> (distance-xz pos (v3 0.0 0.0 0.0)) 99.0) (< (height-at (v3-x pos) (v3-z pos)) -1.0))
                                   (push (list what (v3-x pos) (v3-z pos)) wet))))
      (dolist (f (tk-call "REGISTRY-FRAGMENTS" r)) (check-dry (tk-call "FRAGMENT-ID" f) (tk-call "FRAGMENT-POS" f)))
      (dolist (n (tk-call "REGISTRY-NPCS" r)) (check-dry (tk-call "NPC-ID" n) (tk-call "NPC-POS" n)))
      (dolist (e (tk-call "REGISTRY-ENCOUNTERS" r)) (check-dry (tk-call "ENCOUNTER-ID" e) (tk-call "ENCOUNTER-POS" e)))
      (dolist (p (tk-call "REGISTRY-PLACEMENTS" r)) (check-dry :tree (v3 (second p) 0.0 (third p))))
      (dolist (s (tk-call "REGISTRY-ALL-SHRINES" r))
        (dolist (e (tk-call "SHRINE-ENTITIES" s))
          (unless (eq (first e) :pool)
            (check-dry (list (tk-call "SHRINE-ID" s) (first e)) (v3 (+ (v3-x (tk-call "SHRINE-POS" s)) (second e)) 0.0 (+ (v3-z (tk-call "SHRINE-POS" s)) (third e))))))))
    (check (null wet) wet)))

(deftest everything-new-lies-beyond-the-old-world
  ;; old saves are upgraded by adding every entity 100 paces or more from the circle, so nothing new may stand closer
  (let* ((registry (registry)) (world (tk-call "BUILD-WORLD" registry))
         (far (remove-if-not (lambda (e) (>= (distance-xz (tk-call "ENTITY-POS" e) (v3 0.0 0.0 0.0)) 100.0)) (tk-call "WORLD-ENTITY-LIST" world))))
    (check (> (length far) 60))
    (dolist (id '(:reed-court :mirage-garden :quiet-bell :quote-grove))
      (check (>= (distance-xz (tk-call "SHRINE-POS" (tk-call "REGISTRY-SHRINE" registry id)) (v3 0.0 0.0 0.0)) 100.0) id))
    (dolist (e (tk-call "REGISTRY-ENCOUNTERS" registry))
      (when (member (tk-call "ENCOUNTER-ID" e) '(:comma-ring :reed-ring :dust-ring :mirage-ring :footnote-ring :icicle-ring :quote-ring :barren-ring :asterisk-den))
        (check (>= (distance-xz (tk-call "ENCOUNTER-POS" e) (v3 0.0 0.0 0.0)) 100.0) (tk-call "ENCOUNTER-ID" e))))))

(deftest the-scenery-fills-every-region-and-stays-affordable
  (let* ((scenery (tk-call "BUILD-SCENERY" (registry) (far-terrain)))
         (batches (tk-call "SCENERY-BATCHES" scenery))
         (instances (reduce #'+ (mapcar (lambda (b) (tk-call "BATCH-COUNT" b)) batches))))
    (check (plusp (length batches)))
    (check (every (lambda (b) (plusp (tk-call "BATCH-COUNT" b))) batches))
    (check (< 3000 instances 40000) instances)                              ; plenty to see, few enough to draw
    (check (plusp (length (tk-call "SCENERY-COLLIDERS" scenery))))))

(deftest the-chart-shows-the-biomes
  (let ((chart (tk-call "BUILD-CHART" (far-terrain))))
    (flet ((biome-at (x z) (multiple-value-bind (col row) (tk-call "CHART-CELL" x z) (floor (svref chart (tk-call "CHART-INDEX" col row)) 5))))
      (check= 0 (biome-at 0.0 0.0))
      (check= 1 (biome-at 155.0 45.0))                                       ; sand
      (check= 2 (biome-at -135.0 -60.0))                                     ; marsh
      (check= 3 (biome-at -20.0 160.0)))))                                   ; frost

;;; --- The four courts of the Margins ------------------------------------------------------------------------------------------------

(defun shrine-spot (id dx dz)
  (tk-call "V3+" (tk-call "SHRINE-POS" (tk-call "REGISTRY-SHRINE" (registry) id)) (v3 dx 0.0 dz)))

(defun cast-at (world pos form &optional (fuel 160)) (nth-value 1 (run-form form :world world :pos pos :fuel fuel)))

(deftest the-margins-have-four-more-shrines
  (let ((r (registry)))
    (check= 8 (length (tk-call "REGISTRY-ALL-SHRINES" r)))
    (check= '(:reed-court :mirage-garden :quiet-bell :quote-grove)
            (mapcar (tk "SHRINE-ID") (last (tk-call "REGISTRY-ALL-SHRINES" r) 4)))
    ;; each needs something that comes before it, and no shrine waits for one that does not exist
    (dolist (s (tk-call "REGISTRY-ALL-SHRINES" r))
      (dolist (need (tk-call "SHRINE-REQUIRES" s)) (check (tk-call "REGISTRY-SHRINE" r need))))
    (check= 62.0 (tk-call "SHRINE-REACH" (tk-call "REGISTRY-SHRINE" r :reed-court)))
    (check= 120.0 (tk-call "SHRINE-REACH" (tk-call "REGISTRY-SHRINE" r :blight-heart)))
    (check= 26.0 (tk-call "SHRINE-REACH" (tk-call "REGISTRY-SHRINE" r :lantern-court)))))

(deftest reed-court-needs-all-four-directions
  (let* ((world (tk-call "BUILD-WORLD" (registry))))
    (flet ((push-stone (world dx dz verb)
             (cast-at world (shrine-spot :reed-court dx dz) (list :repeat 2 (list verb :nearest-stone)))))
      (let* ((w1 (push-stone world -8.0 2.0 :south)) (w2 (push-stone w1 8.0 -2.0 :north))
             (w3 (push-stone w2 0.0 8.0 :west)) (w4 (push-stone w3 0.0 -8.0 :shove)))
        (check (not (solved-p :reed-court world)))
        (check (not (solved-p :reed-court w3)))                              ; three of four is not enough
        (check (solved-p :reed-court w4))))
    ;; SHOVE alone, however often, cannot do it
    (check (not (third (solve :reed-court '(:repeat 8 (:shove :all-stones))))))))

(deftest the-mirage-garden-wants-one-spell-three-times
  (let* ((world (tk-call "BUILD-WORLD" (registry)))
         (tend '(:seq (:map :light :all-lanterns) (:map :bloom :all-sprouts) (:map :calm :all-wisps))))
    (flet ((tend-at (world dx dz) (cast-at world (shrine-spot :mirage-garden dx dz) tend 220)))
      (let* ((w1 (tend-at world -26.0 6.0)) (w2 (tend-at w1 14.0 26.0)) (w3 (tend-at w2 13.0 -27.0)))
        (check (not (solved-p :mirage-garden world)))
        (check (not (solved-p :mirage-garden w2)))
        (check (solved-p :mirage-garden w3))
        ;; from the middle nothing is in reach: the oases are a walk apart
        (check (not (solved-p :mirage-garden (tend-at world 0.0 0.0))))))))

(deftest the-quiet-bell-wants-the-whole-terrace
  (let* ((world (tk-call "BUILD-WORLD" (registry))))
    (flet ((push-stone (world dx dz verb) (cast-at world (shrine-spot :quiet-bell dx dz) (list :repeat 4 (list verb :nearest-stone)) 300)))
      (let* ((w1 (push-stone world 6.0 4.0 :west)) (w2 (push-stone w1 6.0 -4.0 :west)) (w3 (push-stone w2 -8.0 0.0 :shove))
             (w4 (cast-at w3 (shrine-spot :quiet-bell 0.0 0.0) '(:seq (:map :light :all-lanterns) (:map :bloom :all-sprouts) (:map :calm :all-wisps)) 300)))
        (check (funcall (tk-call "ALL-STONES-HOME") w3 :quiet-bell) "stones alone are home")
        (check (not (solved-p :quiet-bell w3)) "but the goal is not yet met")
        (check (solved-p :quiet-bell w4))))))

(deftest the-quote-grove-needs-an-echo-of-an-echo
  (let ((light-and-bloom '(:seq (:map :light :all-lanterns) (:map :bloom :all-sprouts))))
    ;; two echoes, one inside the other: the water hands the spell on from pool to pool
    (check (third (solve :quote-grove (list :echo (list :leaf (list :echo (list :leaf light-and-bloom)))))))
    ;; one echo reaches only as far as the first pool's own shore
    (check (not (third (solve :quote-grove (list :echo (list :leaf light-and-bloom))))))
    ;; casting straight from the shore reaches nothing
    (check (not (third (solve :quote-grove light-and-bloom))))))

(deftest an-echo-never-echoes-itself
  ;; from a pool with no other pool in reach the nearest pool is still the one it stands in (it just fails to go on)
  (let* ((world (tk-call "BUILD-WORLD" (registry))) (pool (first (tk-call "WORLD-OF-KIND" world :pool))))
    (check (eq pool (tk-call "ECHO-POOL" world (tk-call "ENTITY-POS" pool) 14.0)))
    ;; with a second pool beside it, an echo cast from the first goes to the second
    (let* ((w2 (tk-call "WORLD-ADD" world :pool (tk-call "V3+" (tk-call "ENTITY-POS" pool) (v3 6.0 0.0 0.0))))
           (other (first (last (tk-call "WORLD-OF-KIND" w2 :pool)))))
      (check (not (eq (tk-call "ENTITY-ID" other) (tk-call "ENTITY-ID" pool))))
      (check= (tk-call "ENTITY-ID" other) (tk-call "ENTITY-ID" (tk-call "ECHO-POOL" w2 (tk-call "ENTITY-POS" pool) 14.0))))))

(deftest the-margins-words-are-earned
  (let ((base '(:lantern-court :stone-garden :moon-pool :blight-heart)) (r (registry)))
    (flet ((usable (&rest done) (tk-call "UNLOCKED-NAMES" r (append base done))))
      ;; the Stone Garden teaches the other three directions, so the Reed Court can be solved when the player gets there
      (dolist (word '(:west :north :south))
        (check (not (funcall (tk-call "UNLOCKED-NAMES" r '(:lantern-court)) word)))
        (check (funcall (tk-call "UNLOCKED-NAMES" r '(:lantern-court :stone-garden)) word)))
      (check (not (funcall (usable :reed-court) :beckon)))
      (check (funcall (usable :mirage-garden) :beckon))
      (check (not (funcall (usable :reed-court) :phase)))
      (check (funcall (usable :quiet-bell) :phase))
      (check (funcall (usable) :light)))))                                   ; the first word was never locked

(deftest stones-obey-all-four-directions
  (let* ((world (tk-call "BUILD-WORLD" (registry))) (stone (first (tk-call "WORLD-OF-KIND" world :stone))) (p (tk-call "ENTITY-POS" stone))
         (step (symbol-value (tk "*STONE-STEP*"))))
    (dolist (case '((:shove 1 0) (:west -1 0) (:north 0 1) (:south 0 -1)))
      (let* ((w (cast-at world p (list (first case) (list :%value (tk-call "ENTITY-REF" stone)))))
             (q (tk-call "ENTITY-POS" (tk-call "WORLD-ENTITY" w (tk-call "ENTITY-ID" stone)))))
        (check-approx (+ (v3-x p) (* step (second case))) (v3-x q))
        (check-approx (+ (v3-z p) (* step (third case))) (v3-z q))))))

;;; --- BECKON and PHASE ----------------------------------------------------------------------------------------------------------------

(defun foe-x (world kind) (v3-x (tk-call "ENTITY-POS" (foe-of world kind))))

(deftest beckon-draws-a-foe-toward-you
  (let ((world (spawn (world-of (fresh-game)) :imp 10.0 0.0)))
    (check-approx 10.0 (foe-x world :imp))
    (check-approx 4.0 (foe-x (cast-at world (v3 0.0 0.0 0.0) '(:beckon :nearest-imp)) :imp))        ; six paces nearer
    ;; never into your lap
    (let ((close (spawn (world-of (fresh-game)) :imp 4.0 0.0)))
      (check-approx 2.5 (foe-x (cast-at close (v3 0.0 0.0 0.0) '(:beckon :nearest-imp)) :imp)))
    ;; and it costs a little ink
    (let ((paid (cast-at world (v3 0.0 0.0 0.0) '(:beckon :nearest-imp))))
      (check (< (tk-call "HERO-INK" (tk-call "WORLD-HERO" paid)) (tk-call "HERO-INK" (tk-call "WORLD-HERO" world)))))))

(deftest beckon-cannot-move-the-heavy
  (let ((world (spawn (world-of (fresh-game)) :shell 10.0 0.0)))
    (check-approx 10.0 (foe-x (cast-at world (v3 0.0 0.0 0.0) '(:beckon :nearest-shell)) :shell))))

(deftest phase-tells-the-moon
  (flet ((phase-at (clock) (tk-call "VM-VALUE" (run-form :phase :world (tk-call "WORLD-WITH" (tk-call "BUILD-WORLD" (registry)) :clock clock)))))
    (check= 0 (phase-at 0.0))
    (check= 4 (phase-at 320.0))
    (check= 2 (phase-at 160.0))))

;;; --- The moon and the sky -----------------------------------------------------------------------------------------------------------

(deftest the-moon-keeps-a-calendar
  (check= 0 (tk-call "MOON-PHASE" 0.0))
  (check= 4 (tk-call "MOON-PHASE" 320.0))
  (check= 0 (tk-call "MOON-PHASE" 640.0))
  (check= 6 (tk-call "MOON-PHASE" 480.0))
  (check-approx 1.0 (tk-call "MOON-LIGHT" 0.0))
  (check-approx 0.0 (tk-call "MOON-LIGHT" 320.0) 1e-4)
  (check-approx 1.0 (tk-call "MOON-INK-FACTOR" 0.0))
  (check-approx 0.7 (tk-call "MOON-INK-FACTOR" 320.0))
  (check= "Full moon" (tk-call "MOON-NAME" 0.0))
  (check= "New moon" (tk-call "MOON-NAME" 320.0)))

(deftest a-dark-moon-slows-the-ink
  (flet ((ink-after (clock)
           (let* ((g (fresh-game))
                  (g (with-world g (tk-call "WORLD-WITH" (world-of g) :clock clock :hero (tk-call "HERO-WITH" (hero-of g) :ink 0.0)))))
             (tk-call "HERO-INK" (tk-call "WORLD-HERO" (world-of (tk-call "REGEN-INK" g 5.0)))))))
    (check (> (ink-after 0.0) (ink-after 320.0)))
    (check (plusp (ink-after 320.0)))))

(deftest each-region-has-its-own-sky
  (let ((regions (tk-call "REGISTRY-REGIONS" (registry))))
    (flet ((fog-at (x z) (tk-call "ATMOSPHERE-FOG-COLOR" (tk-call "ATMOSPHERE-AT" regions x z 0.0)))
           (density-at (x z) (tk-call "ATMOSPHERE-FOG-DENSITY" (tk-call "ATMOSPHERE-AT" regions x z 0.0))))
      (check (not (equalp (fog-at 0.0 0.0) (fog-at -150.0 -40.0))))
      (check (not (equalp (fog-at -150.0 -40.0) (fog-at 155.0 45.0))))
      (check (> (density-at -150.0 -40.0) (density-at 0.0 0.0)))            ; the marsh is hazy
      (check (< (density-at 155.0 45.0) (density-at -150.0 -40.0))))
    ;; and the night is darker when the moon is new
    (check (> (tk-call "ATMOSPHERE-STARS" (tk-call "ATMOSPHERE-AT" regions 0.0 0.0 320.0))
              (tk-call "ATMOSPHERE-STARS" (tk-call "ATMOSPHERE-AT" regions 0.0 0.0 0.0))))
    ;; regions drift specks of their own around the tanuki
    (check (null (tk-call "REGION-EMITTERS" (tk-call "REGISTRY-REGION" (registry) :hollow) (v3 0.0 0.0 0.0))))
    (check (plusp (length (tk-call "REGION-EMITTERS" (tk-call "REGISTRY-REGION" (registry) :comma-marsh) (v3 -150.0 0.0 -40.0)))))))

(deftest arriving-in-a-region-is-remembered-and-announced
  (let* ((registry (registry)) (world (tk-call "BUILD-WORLD" registry)))
    (multiple-value-bind (w banner) (tk-call "ENTER-REGION" registry world 0.0 0.0)
      (check (null banner))                                                  ; the Hollow's first visit is silent
      (check (tk-call "WORLD-FLAG" w (list :visited :hollow)))
      (check= (tk-call "HERO-PRAISE" (tk-call "WORLD-HERO" world)) (tk-call "HERO-PRAISE" (tk-call "WORLD-HERO" w)))   ; ...and pays nothing
      (multiple-value-bind (w2 banner2) (tk-call "ENTER-REGION" registry w -150.0 -40.0)
        (check (search "The Comma Marsh" banner2))
        (check (search "mud" banner2))                                       ; the first time, the blurb too
        (check (tk-call "WORLD-FLAG" w2 (list :visited :comma-marsh)))
        (check= (1+ (tk-call "HERO-PRAISE" (tk-call "WORLD-HERO" w))) (tk-call "HERO-PRAISE" (tk-call "WORLD-HERO" w2)))
        ;; standing still says nothing more
        (check (null (nth-value 1 (tk-call "ENTER-REGION" registry w2 -150.0 -40.0))))
        ;; leave through the wilds and come back: the name, but no blurb and no second point of praise
        (let ((w3 (tk-call "ENTER-REGION" registry w2 0.0 -150.0)))
          (multiple-value-bind (w4 banner4) (tk-call "ENTER-REGION" registry w3 -150.0 -40.0)
            (check= "The Comma Marsh" banner4)
            (check= (tk-call "HERO-PRAISE" (tk-call "WORLD-HERO" w2)) (tk-call "HERO-PRAISE" (tk-call "WORLD-HERO" w4)))))
        (check= 2 (tk-call "REGIONS-VISITED" registry w2))))))

(deftest the-game-announces-regions-as-you-walk
  (let* ((g (idle (tk-call "TELEPORT" (fresh-game) -150.0 -40.0) 0.3)))
    (check (tk-call "WORLD-FLAG" (world-of g) (list :visited :comma-marsh)))
    (check (search "Comma Marsh" (tk-call "GAME-TOAST" g)))))

;;; --- The compass and the quests' coordinates -----------------------------------------------------------------------------------

(deftest the-compass-turns-with-the-camera
  (check-approx 0.0 (tk-call "BEARING-OF" 0.0 0.0 -1.0))                      ; straight ahead is -z at yaw 0
  (check-approx pi (abs (tk-call "BEARING-OF" 0.0 0.0 1.0)))                  ; behind
  (check-approx (/ pi 2) (abs (tk-call "BEARING-OF" 0.0 1.0 0.0)))
  (let ((marks (tk-call "COMPASS-MARKS" 0.7)))
    (check= '("N" "E" "S" "W") (mapcar #'first marks))
    (flet ((turn (a b) (abs (let ((d (mod (- b a) (* 2 pi)))) (if (> d pi) (- d (* 2 pi)) d)))))
      (check-approx pi (turn (second (first marks)) (second (third marks))) 1e-4)           ; north and south are opposite
      (check-approx (/ pi 2) (turn (second (first marks)) (second (second marks))) 1e-4))))

(deftest every-main-quest-points-somewhere
  (let ((main (remove-if (tk "QUEST-SIDE") (tk-call "REGISTRY-QUESTS" (registry))))
        (w (tk-call "BUILD-WORLD" (registry))))
    (check (>= (length main) 14))
    (dolist (q (remove :first-cast main :key (tk "QUEST-ID")))
      (let ((at (tk-call "QUEST-TARGET" q w)))
        (check (and (consp at) (realp (first at)) (realp (second at))) (tk-call "QUEST-ID" q))))))

(deftest the-far-regions-quest-points-at-the-next-unvisited-one
  (let* ((q (find :far-regions (tk-call "REGISTRY-QUESTS" (registry)) :key (tk "QUEST-ID"))) (w (tk-call "BUILD-WORLD" (registry))))
    (check= '(-150.0 -40.0) (tk-call "QUEST-TARGET" q w))
    (let ((w2 (tk-call "WORLD-SET-FLAG" w (list :visited :comma-marsh) t)))
      (check= '(155.0 45.0) (tk-call "QUEST-TARGET" q w2))
      (check (not (funcall (tk-call "QUEST-DONE" q) w2 '()))))
    (let ((all (reduce (lambda (w id) (tk-call "WORLD-SET-FLAG" w (list :visited id) t)) (symbol-value (tk "+FAR-REGION-IDS+")) :initial-value w)))
      (check (funcall (tk-call "QUEST-DONE" q) all '()))
      (check (null (tk-call "QUEST-TARGET" q all))))))

(deftest the-hud-draws-in-every-region
  (dolist (spot '((0.0 8.0) (-150.0 -40.0) (155.0 45.0) (-20.0 160.0) (-110.0 112.0) (110.0 -112.0)))
    (let ((frame (tk-call "GAME-FRAME" (idle (tk-call "TELEPORT" (fresh-game) (first spot) (second spot)) 0.3))))
      (check (plusp (length (frame-ui frame))) spot)
      (check (plusp (length (frame-batches frame))) spot))))

;;; --- The leaf -----------------------------------------------------------------------------------------------------------------------

(defun held-jump () (tk-call "INPUT-STEP" (tk-call "INITIAL-INPUT" (keymap)) (make-raw-input :keys (list 32)) (keymap)))

(defun fall (g &key glide (seconds 1.0))
  "A tanuki dropped from 60 paces up, holding JUMP, after SECONDS."
  (let ((player (tk-call "MAKE-PLAYER" :pos (v3 0.0 60.0 0.0) :grounded nil)) (held (tk-call "INPUT-STEP" (held-jump) (make-raw-input :keys (list 32)) (keymap))))
    (dotimes (i (round seconds 0.05) player)
      (setf player (tk-call "PLAYER-STEP" player held 0.0 (* i 0.05) 0.05 (tk-call "GAME-TERRAIN" g) (tk-call "GAME-COLLIDERS" g) :glide glide)))))

(deftest the-leaf-slows-a-fall
  (let* ((g (fresh-game)) (plain (fall g)) (leaf (fall g :glide t)))
    (check (> (v3-y (tk-call "PLAYER-POS" leaf)) (+ 5.0 (v3-y (tk-call "PLAYER-POS" plain)))))
    (check (>= (tk-call "PLAYER-VY" leaf) (- 0.0 (symbol-value (tk "*GLIDE-FALL*")) 0.01)))
    (check (> (tk-call "PLAYER-GLIDE01" leaf) 0.5))
    (check (< (tk-call "PLAYER-GLIDE01" plain) 0.05))))

(deftest the-leaf-needs-a-held-jump-and-the-air
  (let* ((player (tk-call "MAKE-PLAYER" :pos (v3 0.0 60.0 0.0) :grounded nil)) (none (tk-call "INITIAL-INPUT" (keymap))))
    (check (tk-call "GLIDING-P" player (held-jump) t t))
    (check (not (tk-call "GLIDING-P" player none t t)))                      ; jump not held
    (check (not (tk-call "GLIDING-P" player (held-jump) nil t)))             ; the leaf not yet learned
    (check (not (tk-call "GLIDING-P" player (held-jump) t nil)))             ; keys switched off
    (check (not (tk-call "GLIDING-P" (tk-call "MAKE-PLAYER" :pos (v3 0.0 0.0 0.0)) (held-jump) t t)))))   ; on the ground

(deftest the-edge-of-the-world-is-a-wall
  (let* ((g (fresh-game)) (terrain (tk-call "GAME-TERRAIN" g)) (limit (tk-call "WORLD-RADIUS" terrain))
         (player (tk-call "PLAYER-STEP" (tk-call "MAKE-PLAYER" :pos (v3 400.0 0.0 0.0)) (tk-call "INITIAL-INPUT" (keymap)) 0.0 0.0 0.05 terrain (tk-call "GAME-COLLIDERS" g))))
    (check (<= (sqrt (+ (expt (v3-x (tk-call "PLAYER-POS" player)) 2) (expt (v3-z (tk-call "PLAYER-POS" player)) 2))) (+ limit 0.01)))))

(deftest gliding-is-counted-in-the-ledger
  (let* ((registry (registry)) (w (tk-call "WORLD-SET-FLAG" (tk-call "BUILD-WORLD" registry) :glide-time 31.0))
         (deeds (mapcar (tk "ACHIEVEMENT-ID") (tk-call "NEW-DEEDS" registry w '()))))
    (check (member :leaf-glider deeds))
    (check (not (member :leaf-glider (mapcar (tk "ACHIEVEMENT-ID") (tk-call "NEW-DEEDS" registry (tk-call "WORLD-SET-FLAG" w :glide-time 5.0) '())))))))

;;; --- Bunbuku and the other four ----------------------------------------------------------------------------------------------------

(defun dialogue-of (id) (tk-call "NPC-DIALOGUE" (find id (tk-call "REGISTRY-NPCS" (registry)) :key (tk "NPC-ID"))))
(defun said (lines word) (some (lambda (line) (search word (second line))) lines))

(deftest bunbuku-hands-over-the-leaf-once-the-pool-is-awake
  (let ((talk (dialogue-of :bunbuku)) (world (tk-call "BUILD-WORLD" (registry))))
    (multiple-value-bind (lines effects) (funcall talk world '())
      (declare (ignore lines))
      (check (not (member '(:flag :leaf-glide t) effects :test #'equal))))
    (multiple-value-bind (lines effects) (funcall talk world '(:lantern-court :stone-garden :moon-pool))
      (check (member '(:flag :leaf-glide t) effects :test #'equal))
      (check (said lines "SPACE"))
      (let ((after (tk-call "APPLY-EFFECTS" (registry) world effects)))
        (check (tk-call "WORLD-FLAG" after :leaf-glide))
        ;; and he does not hand it over twice
        (check (not (member '(:flag :leaf-glide t) (nth-value 1 (funcall talk after '(:lantern-court :stone-garden :moon-pool))) :test #'equal)))))))

(deftest bunbuku-opens-the-margins-after-the-ending
  (let* ((talk (dialogue-of :bunbuku)) (world (tk-call "WORLD-SET-FLAG" (tk-call "BUILD-WORLD" (registry)) :won t))
         (all '(:lantern-court :stone-garden :moon-pool :blight-heart)))
    (multiple-value-bind (lines effects) (funcall talk world all)
      (check (said lines "Margins"))
      (check (member '(:flag :margins-open t) effects :test #'equal))
      (check (member '(:story :margins-call) effects :test #'equal))
      (let ((after (tk-call "APPLY-EFFECTS" (registry) world effects)))
        (check (not (member '(:story :margins-call) (nth-value 1 (funcall talk after all)) :test #'equal)))
        ;; later he keeps count of the four courts
        (check (said (funcall talk after (append all '(:reed-court))) "1 of the Margins"))
        (check (said (funcall talk after (append all '(:reed-court :mirage-garden :quiet-bell :quote-grove))) "4 of the Margins"))))))

(deftest the-folk-of-the-margins-remember-you
  (dolist (id '(:gama :kon :daruma :fukuro))
    (let* ((talk (dialogue-of id)) (world (tk-call "BUILD-WORLD" (registry))))
      (multiple-value-bind (first-lines first-effects) (funcall talk world '())
        (check (plusp (length first-lines)) id)
        (check (find :flag first-effects :key #'first) id)                   ; the first meeting is remembered...
        (let* ((after (tk-call "APPLY-EFFECTS" (registry) world first-effects))
               (praise (tk-call "HERO-PRAISE" (tk-call "WORLD-HERO" after))))
          (check (= (1+ (tk-call "HERO-PRAISE" (tk-call "WORLD-HERO" world))) praise) id)    ; ...and pays a point of praise, once
          (multiple-value-bind (lines effects) (funcall talk after '())
            (check (not (equal lines first-lines)) id)
            (check (null effects) id)))))))

(deftest only-kon-keeps-a-shop-and-the-lines-fit-the-progress
  (let ((registry (registry)))
    (dolist (id '(:bunbuku :kon)) (check (tk-call "NPC-SHOP" (find id (tk-call "REGISTRY-NPCS" registry) :key (tk "NPC-ID"))) id))
    (dolist (id '(:gama :daruma :fukuro)) (check (not (tk-call "NPC-SHOP" (find id (tk-call "REGISTRY-NPCS" registry) :key (tk "NPC-ID")))) id))
    (flet ((met (&rest flags) (reduce (lambda (w f) (tk-call "WORLD-SET-FLAG" w f t)) flags :initial-value (tk-call "BUILD-WORLD" registry))))
      (check (said (funcall (dialogue-of :gama) (met :met-gama) '()) "NEAREST-STONE"))
      (check (said (funcall (dialogue-of :gama) (met :met-gama) '(:reed-court)) "Kon"))
      (check (said (funcall (dialogue-of :fukuro) (met :met-fukuro) '(:quote-grove)) "Barrens"))
      (check (said (funcall (dialogue-of :kon) (met :met-kon) '(:mirage-garden)) "BECKON")))))

;;; --- Foes of the margins ----------------------------------------------------------------------------------------------------------

(deftest the-margins-bring-four-new-foes
  (let ((r (registry)))
    (dolist (kind '(:comma :tilde :dagger :asterisk))
      (check (tk-call "REGISTRY-FOE" r kind) kind)
      (check (tk-call "REGISTRY-MODEL" r kind) kind)
      (check (plusp (length (tk-call "FOE-LORE" (tk-call "REGISTRY-FOE" r kind)))) kind))
    (check= :weaver (tk-call "FOE-STYLE" (tk-call "REGISTRY-FOE" r :tilde)))
    (check= :charger (tk-call "FOE-STYLE" (tk-call "REGISTRY-FOE" r :dagger)))
    (check= :summoner (tk-call "FOE-STYLE" (tk-call "REGISTRY-FOE" r :asterisk)))
    ;; each can be named in a spell
    (dolist (noun '(:all-commas :nearest-comma :all-tildes :nearest-tilde :all-daggers :nearest-dagger :all-asterisks :nearest-asterisk))
      (check (tk-call "REGISTRY-NOUN" r noun) noun))))

(deftest every-new-model-builds-in-every-state
  (let ((root (mat4-identity)) (catalogue (tk-call "REGISTRY-CATALOGUE" (registry))))
    (dolist (name '("COMMA-MODEL" "TILDE-MODEL" "DAGGER-MODEL" "ASTERISK-MODEL"))
      (dolist (phase '(:emerge :chase :windup :strike :recover :stunned :dying))
        (let ((parts (funcall (tk name) root 1.0 (tk-call "FOE-LOOK" (tk-call "LOOK-AT-PHASE" phase 0.3)))))
          (check (plusp (length parts)) (list name phase))
          (check (null (unknown-meshes parts catalogue)) (list name (unknown-meshes parts catalogue))))))
    (dolist (name '("GAMA-MODEL" "KON-MODEL" "DARUMA-MODEL" "FUKURO-MODEL"))
      (dolist (talk '(0.0 1.0))
        (let ((parts (funcall (tk name) root 1.0 talk)))
          (check (plusp (length parts)) name)
          (check (null (unknown-meshes parts catalogue)) (list name (unknown-meshes parts catalogue))))))))

(deftest a-tilde-weaves-where-an-imp-walks-straight
  (let* ((g (fresh-game)) (terrain (tk-call "GAME-TERRAIN" g)) (colliders (tk-call "GAME-COLLIDERS" g)) (pp (v3 0.0 0.0 0.0)))
    (flet ((lateral-spread (kind)
             (let ((world (spawn (world-of g) kind 0.0 -16.0)) (time 0.0) (xs '()))
               (loop repeat 40
                     do (incf time 0.05)
                        (setf world (tk-call "COMBAT-STEP" (registry) (tk-call "WORLD-WITH" world :clock time) pp time 0.05 terrain colliders))
                        (when (member (tk-call "FOE-PHASE" (foe-of world kind)) '(:chase))
                          (push (v3-x (tk-call "ENTITY-POS" (foe-of world kind))) xs)))
               (if xs (- (reduce #'max xs) (reduce #'min xs)) 0.0))))
      (check (< (lateral-spread :imp) 0.3))
      (check (> (lateral-spread :tilde) 0.5)))))

(deftest the-great-asterisk-calls-commas
  (let* ((g (fresh-game)) (terrain (tk-call "GAME-TERRAIN" g)) (colliders (tk-call "GAME-COLLIDERS" g))
         (world (spawn (world-of g) :asterisk 0.0 -14.0)) (time 0.0))
    (loop repeat 200
          do (incf time 0.05)
             (setf world (tk-call "COMBAT-STEP" (registry) (tk-call "WORLD-WITH" world :clock time) (v3 0.0 0.0 0.0) time 0.05 terrain colliders)))
    (check (some (lambda (e) (eq (tk-call "ENTITY-KIND" e) :comma)) (tk-call "LIVING-FOES" (registry) world)))))

(deftest a-dagger-charges-in-a-straight-line
  (let* ((g (fresh-game)) (terrain (tk-call "GAME-TERRAIN" g)) (colliders (tk-call "GAME-COLLIDERS" g))
         (world (spawn (world-of g) :dagger 0.0 -14.0)) (time 0.0) (phases '()))
    (loop repeat 160
          do (incf time 0.05)
             (setf world (tk-call "COMBAT-STEP" (registry) (tk-call "WORLD-WITH" world :clock time) (v3 0.0 0.0 0.0) time 0.05 terrain colliders))
             (pushnew (tk-call "FOE-PHASE" (foe-of world :dagger)) phases))
    (dolist (phase '(:chase :windup :strike :recover)) (check (member phase phases) phase))))

;;; --- The rings, the den, the story --------------------------------------------------------------------------------------------------

(deftest the-asterisk-den-waits-for-everything
  (let* ((r (registry)) (den (find :asterisk-den (tk-call "REGISTRY-ENCOUNTERS" r) :key (tk "ENCOUNTER-ID"))))
    (check= '(:reed-court :mirage-garden :quiet-bell :quote-grove) (tk-call "ENCOUNTER-REQUIRES" den))
    (check= '(:won) (tk-call "ENCOUNTER-REQUIRES-FLAGS" den))
    (check= :margins-ending (tk-call "ENCOUNTER-CLEAR" den))
    (check= 3 (length (tk-call "ENCOUNTER-WAVES" den)))
    (check= '((:asterisk . 1)) (third (tk-call "ENCOUNTER-WAVES" den)))))

(deftest every-ring-of-the-margins-is-reachable-and-has-its-foes
  (let ((r (registry)) (ids (symbol-value (tk "+MARGIN-RINGS+"))))
    (check= 8 (length ids))
    (dolist (id ids)
      (let ((enc (find id (tk-call "REGISTRY-ENCOUNTERS" r) :key (tk "ENCOUNTER-ID"))))
        (check enc id)
        (dolist (need (tk-call "ENCOUNTER-REQUIRES" enc)) (check (tk-call "REGISTRY-SHRINE" r need) (list id need)))))))

(deftest solving-a-new-shrine-tells-its-story-and-restores-its-land
  (let* ((registry (registry)) (world (tk-call "BUILD-WORLD" registry)))
    (dolist (case '((:reed-court :reed-done 62.0) (:mirage-garden :mirage-done 62.0) (:quiet-bell :bell-done 62.0) (:quote-grove :grove-done 70.0)))
      (let* ((shrine (tk-call "REGISTRY-SHRINE" registry (first case)))
             (after (tk-call "RUN-HOOKS" registry :shrine-solved world shrine)))
        (check (find (list :story (second case)) (tk-call "WORLD-EVENTS" after) :test #'equal) (first case))
        (check (tk-call "REGISTRY-STORY" registry (second case)) (first case))
        (check (find (third case) (tk-call "WORLD-ZONES" after) :key #'v4-w) (first case))
        (check (= 1 (length (tk-call "WORLD-ZONES" after))) (first case))))))     ; one patch of restored land, not two

(deftest chapter-two-has-its-deeds-and-quests
  (let* ((r (registry)) (ids (mapcar (tk "QUEST-ID") (tk-call "REGISTRY-QUESTS" r))))
    (dolist (id '(:margins-call :reed-court :mirage-garden :quiet-bell :quote-grove :asterisk :far-regions :margin-rings :margin-notes))
      (check (member id ids) id))
    (let ((deeds (mapcar (tk "ACHIEVEMENT-ID") (tk-call "REGISTRY-ACHIEVEMENTS" r))))
      (dolist (id '(:far-traveller :leaf-glider :court-keeper :margin-walker :note-collector :star-closed)) (check (member id deeds) id)))
    ;; walking into every region earns the title
    (let* ((all (reduce (lambda (w id) (tk-call "WORLD-SET-FLAG" w (list :visited id) t))
                        (mapcar (tk "REGION-ID") (tk-call "REGISTRY-REGIONS" r)) :initial-value (tk-call "BUILD-WORLD" r))))
      (check (member :far-traveller (mapcar (tk "ACHIEVEMENT-ID") (tk-call "NEW-DEEDS" r all '()))))
      (check (not (member :far-traveller (mapcar (tk "ACHIEVEMENT-ID") (tk-call "NEW-DEEDS" r (tk-call "BUILD-WORLD" r) '()))))))
    ;; the Margin-keeper needs all four courts
    (check (member :court-keeper (mapcar (tk "ACHIEVEMENT-ID") (tk-call "NEW-DEEDS" r (tk-call "BUILD-WORLD" r) '(:reed-court :mirage-garden :quiet-bell :quote-grove)))))
    (check (not (member :court-keeper (mapcar (tk "ACHIEVEMENT-ID") (tk-call "NEW-DEEDS" r (tk-call "BUILD-WORLD" r) '(:reed-court))))))))

(deftest every-scrap-of-the-margins-can-be-found
  (let* ((r (registry)) (fragments (tk-call "REGISTRY-FRAGMENTS" r))
         (notes (symbol-value (tk "+MARGIN-NOTES+"))))
    (check= 14 (length notes))
    (dolist (note notes)
      (let ((f (find (first note) fragments :key (tk "FRAGMENT-ID"))))
        (check f (first note))
        (check (plusp (length (tk-call "FRAGMENT-TEXT" f))) (first note))))
    (let ((w (tk-call "BUILD-WORLD" r)))
      (check (not (tk-call "MARGIN-NOTES-FOUND-P" w)))
      (check (tk-call "MARGIN-NOTES-FOUND-P" (tk-call "WORLD-WITH" w :found (mapcar #'first notes)))))))

;;; --- Old saves ----------------------------------------------------------------------------------------------------------------------

(deftest an-old-chart-is-laid-onto-the-new-one
  (check= 0 (tk-call "WIDEN-FOG" 0))
  (check= (ash 1 (+ (* 20 80) 20)) (tk-call "WIDEN-FOG" 1))
  (check= (ash 1 (+ (* 21 80) 22)) (tk-call "WIDEN-FOG" (ash 1 (+ (* 1 40) 2))))
  (check= (logior (ash 1 (+ (* 20 80) 20)) (ash 1 (+ (* 59 80) 59))) (tk-call "WIDEN-FOG" (logior 1 (ash 1 1599)))))

(deftest an-old-save-gains-the-new-world
  (let* ((registry (registry)) (full (tk-call "BUILD-WORLD" registry))
         ;; what a version 1 save held: only the entities of the old Hollow, some of them changed by play
         (old (reduce (lambda (w e) (if (>= (distance-xz (tk-call "ENTITY-POS" e) (v3 0.0 0.0 0.0)) 100.0) (tk-call "WORLD-REMOVE" w (tk-call "ENTITY-ID" e)) w))
                      (tk-call "WORLD-ENTITY-LIST" full) :initial-value full))
         (lantern (first (tk-call "WORLD-OF-KIND" old :lantern)))
         (played (tk-call "WORLD-SET-FLAG" (tk-call "APPLY-EFFECT" registry old (list :set-prop (tk-call "ENTITY-ID" lantern) :lit t)) :fog 1)))
    (check (< (length (tk-call "WORLD-ENTITY-LIST" old)) (length (tk-call "WORLD-ENTITY-LIST" full))))
    (let ((migrated (tk-call "MIGRATE-WORLD" registry played 1)))
      (check= (length (tk-call "WORLD-ENTITY-LIST" full)) (length (tk-call "WORLD-ENTITY-LIST" migrated)))
      (check (tk-call "ENTITY-PROP" (tk-call "WORLD-ENTITY" migrated (tk-call "ENTITY-ID" lantern)) :lit))      ; what you did is kept
      (check= (ash 1 (+ (* 30 80) 30)) (tk-call "WORLD-FLAG" migrated :fog))                                   ; the chart is widened
      (check (tk-call "WORLD-OF-KIND" migrated :wisp)))
    ;; a current save is left exactly alone
    (check (eq played (tk-call "MIGRATE-WORLD" registry played 3)))))

(deftest a-version-one-save-file-still-loads
  (let* ((g (fresh-game)) (data (tk-call "SNAPSHOT-GAME" g :stamp 1)))
    (check= 3 (second data))
    ;; a game restored from it is the same game
    (let ((back (tk-call "RESTORE-GAME" g data)))
      (check= (tk-call "GAME-TIME" g) (tk-call "GAME-TIME" back)))
    (check-error (tk-call "RESTORE-GAME" g (list* :tanuki-save 99 (cddr data))))))

;;; --- A mod can add a whole region ----------------------------------------------------------------------------------------------

(deftest the-salt-flats-mod-adds-a-whole-region
  (let* ((mods (tk-call "LOAD-MOD-FILE" (merge-pathnames "mods/salt-flats/mod.lisp" (asdf:system-source-directory :tanuki))))
         (registry (tk-call "INSTALL-MODS" (registry) mods))
         (terrain (tk-call "BUILD-TERRAIN" registry :cells 8))
         (world (tk-call "BUILD-WORLD" registry))
         (quest (find :salt-walk (tk-call "REGISTRY-QUESTS" registry) :key (tk "QUEST-ID"))))
    (check= 13 (length (tk-call "VALLEY-REGIONS" registry)))
    ;; the terrain obeys it: the pan is dry sand
    (check= :salt-flats (tk-call "REGION-ID" (tk-call "TERRAIN-REGION" terrain 0.0 -168.0)))
    (check (loop for x from -30.0 to 30.0 by 10.0
                 always (loop for z from -190.0 to -146.0 by 11.0
                              always (> (tk-call "TERRAIN-HEIGHT" terrain x z) (symbol-value (tk "*WATER-LEVEL*"))))))
    ;; the place has its lore, and the compass has somewhere to point
    (check (find :salt-note (tk-call "REGISTRY-FRAGMENTS" registry) :key (tk "FRAGMENT-ID")))
    (check (tk-call "WORLD-OF-KIND" world :fragment))
    (check= '(0.0 -168.0) (tk-call "QUEST-TARGET" quest world) :test #'equal)
    ;; walking onto it shows the banner once and ticks the quest off
    (check (not (funcall (tk-call "QUEST-DONE" quest) world '())))
    (multiple-value-bind (arrived banner) (tk-call "ENTER-REGION" registry world 0.0 -168.0)
      (check (search "The Salt Flats" banner))
      (check (funcall (tk-call "QUEST-DONE" quest) arrived '())))
    ;; the base game, without the mod, has no such place
    (check (not (tk-call "REGISTRY-REGION" (registry) :salt-flats)))))

;;; --- The living frontier ------------------------------------------------------------------------------------------------

(deftest frontier-is-a-fourfold-area-expansion
  (let ((terrain (far-terrain)))
    (check-approx 1440.0 (tk-call "TERRAIN-SIZE" terrain))
    (check (> (tk-call "WORLD-RADIUS" terrain) 680.0))
    (dolist (v (symbol-value (tk "+FRONTIER-VILLAGES+")))
      (destructuring-bind (id title x z theme) v
        (declare (ignore id title theme))
        (check (> (sqrt (+ (* x x) (* z z))) 240.0))
        (check (> (height-at x z) -1.2))
        (check (< (sqrt (+ (* x x) (* z z))) (tk-call "WORLD-RADIUS" terrain)))))))

(deftest frontier-biomes-and-distinct-weather
  (dolist (id '(:moonpetal-orchard :amber-steppe :whitepine-tundra :lotus-fen))
    (let ((region (tk-call "REGISTRY-REGION" (registry) id)))
      (check region)
      (check= id (region-id-at (tk-call "REGION-X" region) (tk-call "REGION-Z" region)))
      (check (plusp (length (tk-call "REGION-PLANTS" region))))))
  (check (assoc :snow (tk-call "CLIMATE-OF" :whitepine-tundra)))
  (check (assoc :dust (tk-call "CLIMATE-OF" :amber-steppe))))

(deftest frontier-village-has-houses-folk-and-wildlife
  (let* ((g (fresh-game)) (w (world-of g)))
    (check= 144 (length (tk-call "WORLD-OF-KIND" w :frontier-house)))
    (check= 144 (length (tk-call "WORLD-OF-KIND" w :frontier-folk)))
    (check= 24 (length (tk-call "WORLD-OF-KIND" w :frontier-hare)))
    (check= 24 (length (tk-call "WORLD-OF-KIND" w :frontier-bird)))
    (dolist (kind '(:frontier-house :frontier-folk :frontier-hare :frontier-bird :frontier-beacon))
      (let ((e (first (tk-call "WORLD-OF-KIND" w kind))))
        (check (plusp (length (tk-call "ENTITY-PARTS" g e))))))))

(deftest discovering-a-village-unlocks-an-actual-waystone
  (let* ((g (tk-call "TELEPORT" (fresh-game) -310.0 -95.0))
         (there (tk-call "FRONTIER-STEP" g 0.05))
         (w (world-of there)))
    (check (tk-call "WORLD-FLAG" w '(:settlement :petalbrook)))
    (check (assoc :petalbrook (tk-call "WAYSTONES" (registry) '() w)))
    (check (some (lambda (zone) (> (v4-w zone) 30.0)) (tk-call "WORLD-ZONES" w)))))

(deftest wildlife-actually-moves-and-flees
  (let* ((g (fresh-game)) (e (first (tk-call "WORLD-OF-KIND" (world-of g) :frontier-hare)))
         (p (tk-call "ENTITY-POS" e)) (pp (v3 (+ (v3-x p) 1.0) 0.0 (v3-z p)))
         (q (tk-call "FRONTIER-WILDLIFE-STEP" e pp 1.0 0.10 (tk-call "GAME-TERRAIN" g) (pack-circles '()))))
    (check (> (distance-xz pp (tk-call "ENTITY-POS" q)) (distance-xz pp p)))
    (check (not (tk-call "REGISTRY-FOE" (registry) :frontier-hare)))))

(deftest frontier-event-spawns-three-raiders-and-rewards-once
  (let* ((g (fresh-game)) (w (world-of g)) (beacon (first (tk-call "WORLD-OF-KIND" w :frontier-beacon)))
         (p (tk-call "ENTITY-POS" beacon)) (id (tk-call "ENTITY-ID" beacon))
         (started (tk-call "FRONTIER-EVENT-STEP" g w beacon p))
         (foes (tk-call "EVENT-FOES" (registry) started id)))
    (check= 3 (length foes))
    (check= :active (prop started id :event-state))
    (let* ((cleared (reduce (lambda (w e) (tk-call "WORLD-REMOVE" w (tk-call "ENTITY-ID" e))) foes :initial-value started))
           (done (tk-call "FRONTIER-EVENT-STEP" g cleared (entity-now cleared id) p)))
      (check= :quiet (prop done id :event-state))
      (check= 8 (tk-call "HERO-MON" (tk-call "WORLD-HERO" done)))
      (let ((village (tk-call "ENTITY-PROP" beacon :village)))
        (check= (+ 14 (tk-call "VILLAGE-REPUTATION" w village)) (tk-call "VILLAGE-REPUTATION" done village)))
      (check (> (prop done id :next-at) (tk-call "WORLD-CLOCK" done)))
      (check= 0 (length (tk-call "EVENT-FOES" (registry) (tk-call "FRONTIER-EVENT-STEP" g done (entity-now done id) p) id))))))

(deftest version-two-saves-gain-the-frontier-without-duplicating-the-hollow
  (let* ((r (registry)) (full (tk-call "BUILD-WORLD" r))
         (old (reduce (lambda (w e) (if (> (distance-xz (tk-call "ENTITY-POS" e) (v3 0.0 0.0 0.0)) 240.0)
                                       (tk-call "WORLD-REMOVE" w (tk-call "ENTITY-ID" e)) w))
                      (tk-call "WORLD-ENTITY-LIST" full) :initial-value full))
         (migrated (tk-call "MIGRATE-WORLD" r old 2)))
    (check= (length (tk-call "WORLD-ENTITY-LIST" full)) (length (tk-call "WORLD-ENTITY-LIST" migrated)))
    (check= 144 (length (tk-call "WORLD-OF-KIND" migrated :frontier-house)))
    (check= (length (tk-call "WORLD-OF-KIND" old :lantern)) (length (tk-call "WORLD-OF-KIND" migrated :lantern)))))

;;; --- Cultures and village reputation -------------------------------------------------------------------------------------

(deftest three-human-and-three-animal-villages
  (let ((g (fresh-game)) (ids (mapcar #'first (symbol-value (tk "+FRONTIER-VILLAGES+")))))
    (check= 3 (count :human ids :key (tk "VILLAGE-CULTURE")))
    (check= 3 (count :animal ids :key (tk "VILLAGE-CULTURE")))
    (dolist (e (tk-call "WORLD-OF-KIND" (world-of g) :frontier-folk))
      (check (tk-call "NPC-VILLAGE-ID" (tk-call "ENTITY-PROP" e :npc)))
      (check (>= (length (tk-call "ENTITY-PARTS" g e)) 15)))
    (check= :fox (tk-call "ANIMAL-SPECIES" :petalbrook-keeper))
    (check= :frog (tk-call "ANIMAL-SPECIES" :lotus-landing-keeper))))

(deftest reputation-is-local-bounded-and-cultures-have-different-starting-trust
  (let* ((w (world-of (fresh-game))) (changed (tk-call "CHANGE-REPUTATION" w :sunreed 150)))
    (check= -10 (tk-call "VILLAGE-REPUTATION" w :sunreed))
    (check= 0 (tk-call "VILLAGE-REPUTATION" w :petalbrook))
    (check= 100 (tk-call "VILLAGE-REPUTATION" changed :sunreed))
    (check= -10 (tk-call "VILLAGE-REPUTATION" changed :whitepine))
    (check= -100 (tk-call "VILLAGE-REPUTATION" (tk-call "CHANGE-REPUTATION" changed :sunreed -300) :sunreed))
    (check= :honored (tk-call "REPUTATION-RANK" 50))
    (check= :trusted (tk-call "REPUTATION-RANK" 25))
    (check= 20 (tk-call "REPUTATION-DISCOUNT" 25))))

(deftest humans-mistrust-magic-until-trusted-animals-do-not
  (let* ((w (world-of (fresh-game))) (human (v3 320.0 0.0 100.0)) (animal (v3 -310.0 0.0 -95.0))
         (after (tk-call "PUBLIC-MAGIC-REPUTATION" w human)))
    (check= -14 (tk-call "VILLAGE-REPUTATION" after :sunreed))
    (check (eq w (tk-call "PUBLIC-MAGIC-REPUTATION" w animal)))
    (let ((trusted (tk-call "CHANGE-REPUTATION" w :sunreed 35)))
      (check (eq trusted (tk-call "PUBLIC-MAGIC-REPUTATION" trusted human))))))

(deftest greeting-builds-trust-once-and-human-keeper-unlocks-shop
  (let* ((g (fresh-game)) (w (world-of g)) (r (registry))
         (keeper (dialogue-of :sunreed-keeper)) (courier (dialogue-of :sunreed-courier)))
    (multiple-value-bind (lines effects shop) (funcall keeper w nil)
      (check (search "no magic" (apply #'concatenate 'string (mapcar #'second lines))))
      (check (null shop))
      (let ((one (tk-call "APPLY-EFFECTS" r w effects)))
        (check= -4 (tk-call "VILLAGE-REPUTATION" one :sunreed))
        (let ((again (tk-call "APPLY-EFFECTS" r one (nth-value 1 (funcall keeper one nil)))))
          (check= -4 (tk-call "VILLAGE-REPUTATION" again :sunreed)))
        (let ((two (tk-call "APPLY-EFFECTS" r one (nth-value 1 (funcall courier one nil)))))
          (check= 2 (tk-call "VILLAGE-REPUTATION" two :sunreed))
          (check (nth-value 2 (funcall keeper two nil))))))))

(deftest animal-villagers-remember-human-harms
  (let ((w (world-of (fresh-game))))
    (check (some (lambda (line) (search "fenced" (second line))) (funcall (dialogue-of :petalbrook-keeper) w nil)))
    (check (some (lambda (line) (search "traps" (second line))) (funcall (dialogue-of :lotus-landing-keeper) w nil)))))

(deftest reputation-actually-changes-trading-prices-and-access
  (let* ((g (with-hero (fresh-game) :mon 100)) (w (world-of g)) (offer (offer-named :rice))
         (price (tk-call "EFFECTIVE-OFFER-PRICE" w offer :sunreed)))
    (multiple-value-bind (refused message) (tk-call "BUY-OFFER" w offer :sunreed)
      (check (eq refused w)) (check (search "not trade" message)))
    (let* ((trusted (tk-call "CHANGE-REPUTATION" w :sunreed 35))
           (discount (tk-call "EFFECTIVE-OFFER-PRICE" trusted offer :sunreed))
           (bought (tk-call "BUY-OFFER" trusted offer :sunreed)))
      (check (< discount price))
      (check= (- 100 discount) (tk-call "HERO-MON" (tk-call "WORLD-HERO" bought)))
      (check= 1 (tk-call "HERO-RICE" (tk-call "WORLD-HERO" bought))))))

(deftest trust-gifts-are-earned-once
  (let* ((w (tk-call "CHANGE-REPUTATION" (world-of (fresh-game)) :petalbrook 25))
         (one (tk-call "VILLAGE-GIFT-EFFECT" w '(:village-gift :petalbrook 25)))
         (two (tk-call "VILLAGE-GIFT-EFFECT" one '(:village-gift :petalbrook 25))))
    (check= 1 (tk-call "HERO-RICE" (tk-call "WORLD-HERO" one)))
    (check (eq one two))))

(deftest returning-village-lore-is-a-real-local-favor
  (let* ((w (tk-call "WORLD-WITH" (world-of (fresh-game)) :found '(:petalbrook-tale)))
         (talk (dialogue-of :petalbrook-courier)) (after (tk-call "APPLY-EFFECTS" (registry) w (nth-value 1 (funcall talk w nil)))))
    (check= 14 (tk-call "VILLAGE-REPUTATION" after :petalbrook))
    (check= 4 (tk-call "HERO-MON" (tk-call "WORLD-HERO" after)))
    (let ((twice (tk-call "APPLY-EFFECTS" (registry) after (nth-value 1 (funcall talk after nil)))))
      (check= 14 (tk-call "VILLAGE-REPUTATION" twice :petalbrook)))))

(deftest threatening-residents-costs-trust-but-fighting-ink-does-not
  (let* ((g (fresh-game)) (w (world-of g))
         (e (find :petalbrook-keeper (tk-call "WORLD-OF-KIND" w :frontier-folk) :key (lambda (e) (tk-call "ENTITY-PROP" e :npc))))
         (pos (tk-call "ENTITY-POS" e))
         (player (tk-call "MAKE-PLAYER" :pos (v3 (v3-x pos) 0.0 (- (v3-z pos) 1.0)) :yaw 0.0 :combo 1))
         (after (tk-call "CIVILIAN-CLAW-REPUTATION" (registry) w player)))
    (check= -15 (tk-call "VILLAGE-REPUTATION" after :petalbrook))
    (check (> (tk-call "WORLD-FLAG" after '(:alarm-until :petalbrook)) 0.0))
    (let ((attacked (spawn w :imp (v3-x pos) (v3-z pos))))
      (check= 0 (tk-call "VILLAGE-REPUTATION" (tk-call "CIVILIAN-CLAW-REPUTATION" (registry) attacked player) :petalbrook)))))

(deftest reputation-is-visible-in-the-journal
  (let* ((g (tk-call "GAME-WITH" (fresh-game) :mode :journal :tab 5))
         (items (tk-call "HUD-JOURNAL" g)))
    (check (member "REPUTATION" (tk-call "JOURNAL-TABS") :test #'string=))
    (check (> (length items) 20))))

(deftest human-sleeves-remain-between-shoulder-and-elbow
  ;; A 6.5-aspect capsule in a freeform part had protruded over the head.
  ;; Bound the entire procedural silhouette in all poses and both climates.
  (dolist (theme '(:steppe :snow))
    (dolist (clock '(0.0 0.15 0.32 0.73))
      (let* ((parts (tk-call "FRONTIER-HUMAN" (mat4-identity) clock 1.0 theme "Keeper"))
             (meshes (tk-call "REGISTRY-CATALOGUE" (registry))) (top -100.0))
        (dolist (part parts)
          (let* ((mesh (pmap-get meshes (model-part-mesh part)))
                 (vertices (mesh-data-vertices mesh))
                 (m (draw-inst-matrix (model-part-inst part))))
            (loop for i from 0 below (length vertices) by 12
                  do (setf top (max top (v3-y (mat4-transform-point m (v3 (aref vertices i) (aref vertices (+ i 1)) (aref vertices (+ i 2))))))))))
        (check (< top 2.35) top)))))

(deftest settlements-have-organized-lots-and-civic-street-networks
  (let ((g (fresh-game)))
    (dolist (v (symbol-value (tk "+FRONTIER-VILLAGES+")))
      (let* ((lots (tk-call "VILLAGE-LAYOUT" (fifth v)))
             (streets (tk-call "VILLAGE-ROAD-SEGMENTS" v))
             (w (world-of g)))
        (check= 24 (length lots))
        (check= 9 (length streets))
        (check= 24 (count (first v) (tk-call "WORLD-OF-KIND" w :frontier-house)
                          :key (lambda (e) (tk-call "ENTITY-PROP" e :village))))
        (check= 24 (count (first v) (tk-call "WORLD-OF-KIND" w :frontier-folk)
                          :key (lambda (e) (tk-call "NPC-VILLAGE-ID" (tk-call "ENTITY-PROP" e :npc)))))
        (check (find (first v) (tk-call "WORLD-OF-KIND" w :village-gate) :key (lambda (e) (tk-call "ENTITY-PROP" e :village))))
        (check (find (first v) (tk-call "WORLD-OF-KIND" w :village-well) :key (lambda (e) (tk-call "ENTITY-PROP" e :village))))
        ;; The central avenue is clear, and no pair of house foundations overlap.
        (loop for a in lots do (check (> (abs (first a)) 7.5)))
        (loop for (a . rest) on lots do
          (loop for b in rest do (check (> (sqrt (+ (expt (- (first a) (first b)) 2)
                                                    (expt (- (second a) (second b)) 2))) 8.0))))))))

(deftest named-residents-remain-social-and-new-residents-have-lanes
  (let* ((g (fresh-game)) (w (world-of g)) (id :petalbrook)
         (v (tk-call "VILLAGE-BY-ID" id))
         (e (find :petalbrook-baker (tk-call "WORLD-OF-KIND" w :frontier-folk)
                  :key (lambda (a) (tk-call "ENTITY-PROP" a :npc)))))
    (check e)
    (check (tk-call "REGISTRY-NPC" (registry) :petalbrook-keeper))
    (check (tk-call "REGISTRY-NPC" (registry) :petalbrook-courier))
    ;; Cultural timetables have distinct home/market/work phases. A single
    ;; fixed timestamp can now legitimately land on a rest phase.
    (check (some (lambda (clock)
                   (let ((moved (tk-call "FRONTIER-VILLAGER-STEP" (registry) e v clock 0.25
                                         (tk-call "GAME-TERRAIN" g) (tk-call "GAME-COLLIDERS" g))))
                     (not (equalp (tk-call "ENTITY-POS" e) (tk-call "ENTITY-POS" moved)))))
                 '(0.0 15.0 30.0 45.0 60.0 75.0 90.0 105.0)))))

(deftest village-residents-start-at-distinct-roadside-positions
  (let* ((g (fresh-game)) (w (world-of g)))
    (dolist (v (symbol-value (tk "+FRONTIER-VILLAGES+")))
      (let* ((folk (remove-if-not (lambda (e) (eq (first v) (tk-call "NPC-VILLAGE-ID" (tk-call "ENTITY-PROP" e :npc))))
                                  (tk-call "WORLD-OF-KIND" w :frontier-folk)))
             (positions (mapcar (lambda (e) (let ((p (tk-call "ENTITY-POS" e))) (list (v3-x p) (v3-z p)))) folk)))
        (check= 24 (length (remove-duplicates positions :test #'equalp)))))))

(deftest new-foundry-fixtures-are-closed-and-actually-used
  (let* ((g (fresh-game)) (meshes (tk-call "GAME-MESHES" g)) (w (world-of g))
         (gate (first (tk-call "WORLD-OF-KIND" w :village-gate)))
         (lamp (first (tk-call "WORLD-OF-KIND" w :frontier-lantern)))
         (hall (first (tk-call "WORLD-OF-KIND" w :village-hall))))
    (dolist (key '(:foundry-gate :foundry-arch-trim :foundry-crest :foundry-lattice :foundry-lantern-cage :foundry-lotus :foundry-stone-foot))
      (let ((mesh (pmap-get meshes key)))
        (check mesh) (check (null (mesh-problems mesh)))
        (check (getf (mesh-topology mesh) :watertight) (format nil "~A has invalid topology" key))))
    (check (find :foundry-gate (tk-call "ENTITY-PARTS" g gate) :key #'model-part-mesh))
    (check (find :foundry-lantern-cage (tk-call "ENTITY-PARTS" g lamp) :key #'model-part-mesh))
    (check (find :foundry-lotus (tk-call "ENTITY-PARTS" g lamp) :key #'model-part-mesh))
    (check (find :foundry-lattice (tk-call "ENTITY-PARTS" g hall) :key #'model-part-mesh))))

(deftest workshop-exposes-new-topology-report
  (let* ((g (fresh-game)) (w (tk-call "WORKSHOP-SET-GROUP" (tk-call "WORKSHOP-FOR" g) :meshes))
         (i (position :foundry-gate (tk-call "WORKSHOP-SUBJECTS" w) :key #'third))
         (w (tk-call "WORKSHOP-WITH" w :pick i :overlay :topology))
         (r (tk-call "WORKSHOP-REPORT" w nil)))
    (check (getf (getf r :topology) :watertight))
    (check= 0 (getf (getf r :topology) :boundary-edges))))

(deftest sculptor-fixtures-are-closed-and-used-in-village
  (let* ((g (fresh-game)) (meshes (tk-call "GAME-MESHES" g)) (w (world-of g))
         (gate (first (tk-call "WORLD-OF-KIND" w :village-gate)))
         (lamp (first (tk-call "WORLD-OF-KIND" w :frontier-lantern)))
         (hall (first (tk-call "WORLD-OF-KIND" w :village-hall))))
    (dolist (key '(:sculptor-moon-relief :sculptor-vine-panel :sculptor-lantern-cap :sculptor-finial :sculptor-stone-base))
      (let ((mesh (pmap-get meshes key)))
        (check mesh) (check (null (mesh-problems mesh)))
        (check (getf (mesh-topology mesh) :watertight) (format nil "~A has invalid topology" key))))
    (check (find :sculptor-moon-relief (tk-call "ENTITY-PARTS" g gate) :key #'model-part-mesh))
    (check (find :sculptor-vine-panel (tk-call "ENTITY-PARTS" g gate) :key #'model-part-mesh))
    (check (find :sculptor-lantern-cap (tk-call "ENTITY-PARTS" g lamp) :key #'model-part-mesh))
    (check (find :sculptor-finial (tk-call "ENTITY-PARTS" g lamp) :key #'model-part-mesh))
    (check (find :sculptor-stone-base (tk-call "ENTITY-PARTS" g lamp) :key #'model-part-mesh))
    (check (find :sculptor-moon-relief (tk-call "ENTITY-PARTS" g hall) :key #'model-part-mesh))))

(deftest sculptor-roof-skins-have-closed-eaves
  (let* ((g (fresh-game)) (meshes (tk-call "GAME-MESHES" g)))
    (dolist (key '(:cottage-roof :sculptor-tiled-roof))
      (let ((m (pmap-get meshes key)))
        (check m)
        (check (null (mesh-problems m)))
        (check (getf (mesh-topology m) :watertight))
        (check (> (mesh-triangle-count m) 2000))))))

(deftest organic-creatures-and-garden-assets-integrate
  (let* ((g (fresh-game)) (meshes (tk-call "GAME-MESHES" g)) (w (world-of g))
         (hare (first (tk-call "WORLD-OF-KIND" w :frontier-hare)))
         (bird (first (tk-call "WORLD-OF-KIND" w :frontier-bird)))
         (garden (first (tk-call "WORLD-OF-KIND" w :village-garden))))
    (dolist (key '(:organic-hare-body :organic-hare-ear :organic-bird-body :organic-human-head
                   :organic-hand-l :organic-hand-r :organic-garden-tree :organic-leaf
                   :organic-wing-l-0 :organic-wing-l-2 :organic-wing-l-4 :organic-wing-r-0 :organic-wing-r-4))
      (let ((m (pmap-get meshes key)))
        (check m) (check (null (mesh-problems m)))
        (check (getf (mesh-topology m) :watertight) (format nil "Invalid organic mesh: ~A" key))))
    (check (find :organic-hare-body (tk-call "ENTITY-PARTS" g hare) :key #'model-part-mesh))
    (check (find :organic-hare-ear (tk-call "ENTITY-PARTS" g hare) :key #'model-part-mesh))
    (check (find :organic-bird-body (tk-call "ENTITY-PARTS" g bird) :key #'model-part-mesh))
    (check (find :organic-garden-tree (tk-call "ENTITY-PARTS" g garden) :key #'model-part-mesh))
    (let* ((human (tk-call "FRONTIER-HUMAN" (mat4-identity) 0.0 0.0 :snow "Keeper")))
      (check (find :organic-human-head human :key #'model-part-mesh))
      (check (find :organic-hand-l human :key #'model-part-mesh))
      (check (find :organic-hand-r human :key #'model-part-mesh)))))

(deftest organic-bird-uses-different-baked-skin-poses
  (let* ((g (fresh-game)) (m (tk-call "GAME-MESHES" g))
         (a (pmap-get m :organic-wing-l-0)) (b (pmap-get m :organic-wing-l-4))
         (pose-a (tk-call "FRONTIER-BIRD" (mat4-identity) 0.0))
         (pose-b (tk-call "FRONTIER-BIRD" (mat4-identity) 0.18)))
    (check (= (mesh-vertex-count a) (mesh-vertex-count b)))
    (check (not (equalp (mesh-data-vertices a) (mesh-data-vertices b))))
    (check (not (equal (mapcar #'model-part-mesh pose-a) (mapcar #'model-part-mesh pose-b))))))

(deftest organic-lod-cuts-triangles-without-losing-closed-surfaces
  (let* ((g (fresh-game)) (meshes (tk-call "GAME-MESHES" g))
         (human (tk-call "FRONTIER-HUMAN" (mat4-identity) 0.0 0.0 :snow "Keeper"))
         (distant (tk-call "ORGANIC-LOD-PARTS" human 50.0)))
    (dolist (pair '((:organic-human-head :organic-human-head-low)
                    (:organic-hand-l :organic-hand-l-low) (:organic-hand-r :organic-hand-r-low)
                    (:organic-hare-body :organic-hare-body-low) (:organic-bird-body :organic-bird-body-low)))
      (let ((hi (pmap-get meshes (first pair))) (lo (pmap-get meshes (second pair))))
        (check hi) (check lo)
        (check (< (mesh-triangle-count lo) (* 0.6 (mesh-triangle-count hi))))
        (check (getf (mesh-topology lo) :watertight))))
    (check (find :organic-human-head-low distant :key #'model-part-mesh))
    (check (find :organic-hand-l-low distant :key #'model-part-mesh))))

(deftest organic-garden-trunk-has-matching-collider
  (let* ((g (fresh-game)) (garden (first (tk-call "WORLD-OF-KIND" (world-of g) :village-garden)))
         (p (tk-call "ENTITY-POS" garden)) (yaw (tk-call "ENTITY-PROP" garden :yaw 0.0))
         (scenery (tk-call "GAME-SCENERY" g)))
    (multiple-value-bind (x z) (tk-call "AROUND" (v3-x p) (v3-z p) yaw 0.0 -1.1)
      (check (find-if (lambda (c) (and (< (abs (- x (first c))) 0.001)
                                      (< (abs (- z (second c))) 0.001)
                                      (< (abs (- 0.37 (third c))) 0.001)))
                      (tk-call "SCENERY-COLLIDERS" scenery))))))

(deftest architect-all-144-lots-are-distinct-and-renderable
  (let* ((g (fresh-game)) (w (world-of g)) (meshes (tk-call "GAME-MESHES" g))
         (houses (tk-call "WORLD-OF-KIND" w :frontier-house)))
    (check= 144 (length houses))
    (check= 144 (length (remove-duplicates (mapcar (lambda (e) (tk-call "ENTITY-PROP" e :house-seed)) houses))))
    (dolist (v (symbol-value (tk "+FRONTIER-VILLAGES+")))
      (let* ((id (first v)) (theme (fifth v))
             (local (remove-if-not (lambda (e) (eq id (tk-call "ENTITY-PROP" e :village))) houses))
             (plans (mapcar (lambda (e) (tk-call "ARCHITECT-BLUEPRINT" theme (tk-call "ENTITY-PROP" e :house-seed)
                                               (tk-call "ENTITY-PROP" e :house-role))) local)))
        (check= 24 (length local))
        (check= 4 (length (remove-duplicates (mapcar (lambda (p) (getf p :variant)) plans))))
        (check= 24 (length (remove-duplicates (mapcar (lambda (p) (list (getf p :width) (getf p :depth) (getf p :height))) plans) :test #'equal)))
        (dolist (e local)
          (let ((ps (tk-call "ENTITY-PARTS" g e)))
            (check (> (length ps) 20))
            (check (every (lambda (p) (pmap-get meshes (model-part-mesh p))) ps))
            (check (some (lambda (p) (member (model-part-surface p) '(:painted-shingles :painted-slate :painted-thatch))) ps))))))))
(deftest cultural-identities-have-distinct-customs-and-schedules
  (let* ((g (fresh-game)) (w (world-of g))
         (ids '(:petalbrook :sunreed :whitepine :lotus-landing))
         (profiles (mapcar (lambda (id) (tk-call "VILLAGE-TRADITION" id)) ids)))
    (dolist (k '(:title :custom :trade :cycle :market))
      (check= 4 (length (remove-duplicates (mapcar (lambda (p) (getf p k)) profiles) :test #'equal))))
    (loop for id in ids for profile in profiles
          for keeper = (tk-call "VILLAGE-NPC-ID" id "Keeper")
          do (check (some (lambda (line) (search (getf profile :title) (second line))) (funcall (dialogue-of keeper) w nil))))
    (check= 4 (length (remove-duplicates (mapcar (lambda (id) (tk-call "VILLAGE-LOCAL-ROLE-LINE" id "Gardener")) ids) :test #'equal)))))
(deftest architect-kit-topology-and-cultural-roofs
  (let* ((g (fresh-game)) (meshes (tk-call "GAME-MESHES" g)))
    (dolist (m (symbol-value (tk "+ARCHITECT-KIT+")))
      (check (pmap-get meshes (mesh-data-key m)))
      (check (null (mesh-problems m)))
      (check (getf (mesh-topology m) :watertight)))
    (loop for theme in '(:orchard :steppe :snow :fen)
          for roof in '(:cottage-roof :architect-hip :sculptor-tiled-roof :architect-pyramid)
          for seed in '(1003 2001 3003 4001)
          do (check (find roof (tk-call "ARCHITECT-HOUSE" (mat4-identity) theme seed :home) :key #'model-part-mesh)))))

(deftest generated-population-has-144-stable-individuals
  (let* ((g (fresh-game)) (w (world-of g)) (folk (tk-call "WORLD-OF-KIND" w :frontier-folk))
         (profiles (mapcar (lambda (e) (tk-call "RESIDENT-OF" (tk-call "ENTITY-PROP" e :npc))) folk))
         (meshes (tk-call "GAME-MESHES" g)))
    (check= 144 (length profiles))
    (check= 144 (length (remove-duplicates (mapcar (lambda (p) (getf p :name)) profiles) :test #'equal)))
    (check= 8 (length (remove-duplicates (mapcar (lambda (p) (getf p :temperament)) profiles))))
    (check= 24 (length (remove-duplicates (mapcar (lambda (p) (getf p :role)) profiles) :test #'equal)))
    (dolist (p profiles)
      (let ((again (tk-call "RESIDENT-PROFILE" (getf p :id))))
        (check= (getf p :name) (getf again :name))
        (check= (getf p :home) (getf again :home))
        (check= (getf p :schedule) (getf again :schedule))
        (check-approx (getf p :speed) (getf again :speed))))
    (dolist (e folk)
      (let ((parts (tk-call "ENTITY-PARTS" g e)))
        (check (> (length parts) 14))
        (check (every (lambda (part) (pmap-get meshes (model-part-mesh part))) parts))))))

(deftest residents-show-distinct-avatars-and-careers
  (let* ((g (fresh-game)) (w (world-of g)) (folk (tk-call "WORLD-OF-KIND" w :frontier-folk))
         (signatures (mapcar (lambda (e)
                               (mapcar (lambda (p) (list (model-part-mesh p)
                                                  (draw-inst-color (model-part-inst p))
                                                  (draw-inst-matrix (model-part-inst p))))
                                       (tk-call "ENTITY-PARTS" g e))) folk)))
    (check= 144 (length (remove-duplicates signatures :test #'equalp)))
    (dolist (mesh (symbol-value (tk "+RESIDENT-MESHES+")))
      (check (getf (mesh-topology mesh) :watertight))
      (check (null (mesh-problems mesh))))))

(deftest residents-have-workplaces-and-changing-routine
  (let* ((profile (tk-call "RESIDENT-OF" :petalbrook-baker))
         (courier (tk-call "RESIDENT-OF" :petalbrook-courier))
         (clock (- 0.0 (getf profile :offset))))
    (check (not (equalp (getf profile :work) (getf courier :work))))
    (check= :home (tk-call "RESIDENT-ACTIVITY" profile clock))
    (check= :work (tk-call "RESIDENT-ACTIVITY" profile (+ clock (* .15 (getf profile :cycle)))))
    (check= :home (tk-call "RESIDENT-ACTIVITY" profile (+ clock (* .96 (getf profile :cycle)))))
    (check (not (equalp (getf profile :home) (getf profile :work))))))

(deftest resident-dialogue-keeps-personal-familiarity-and-role
  (let* ((g (fresh-game)) (w (world-of g)) (r (registry))
         (p (tk-call "RESIDENT-OF" :petalbrook-baker))
         (talk (dialogue-of :petalbrook-baker)))
    (multiple-value-bind (lines effects shop) (funcall talk w nil)
      (check (not shop))
      (check (search (getf p :name) (second (first lines))))
      (let ((after (tk-call "APPLY-EFFECTS" r w effects)))
        (check (tk-call "WORLD-FLAG" after '(:known-resident :petalbrook-baker)))
        (check= 1 (tk-call "VILLAGE-REPUTATION" after :petalbrook))
        (let ((again (tk-call "APPLY-EFFECTS" r after (nth-value 1 (funcall talk after nil)))))
          (check= 1 (tk-call "VILLAGE-REPUTATION" again :petalbrook)))))))

(deftest residents-continue-routines-offscreen
  (let* ((g (fresh-game)) (w (world-of g)) (folk (tk-call "WORLD-OF-KIND" w :frontier-folk))
         (later (tk-call "GAME-WITH" g :world (tk-call "WORLD-WITH" w :clock 21.0)))
         (after (world-of (tk-call "FRONTIER-STEP" later .05))))
    (check (some (lambda (e) (let ((m (entity-now after (tk-call "ENTITY-ID" e))))
                               (> (distance-xz (tk-call "ENTITY-POS" e) (tk-call "ENTITY-POS" m)) .002))) folk))
    (dolist (e folk)
      (let ((m (entity-now after (tk-call "ENTITY-ID" e))))
        (check (<= (distance-xz (tk-call "ENTITY-POS" e) (tk-call "ENTITY-POS" m)) 4.0))))))

(deftest residents-journal-lists-the-generated-population
  (let* ((g (tk-call "GAME-WITH" (fresh-game) :mode :journal :tab 6 :menu 0))
         (rows (tk-call "JOURNAL-ROWS" g 6)))
    (check= 144 (length rows))
    (check (member "RESIDENTS" (tk-call "JOURNAL-TABS") :test #'equal))
    (check (search "Workplace:" (second (first rows))))
    (check (> (length (tk-call "HUD-JOURNAL" g)) 20))))

(deftest resident-presentation-varies-within-each-culture
  (let ((profiles (mapcar #'cdr (symbol-value (tk "+RESIDENT-PROFILES+")))))
    (dolist (id '(:petalbrook :sunreed :whitepine :lotus-landing))
      (let ((as (mapcar (lambda (p) (getf p :appearance))
                        (remove-if-not (lambda (p) (eq id (getf p :village))) profiles))))
        (check= 4 (length (remove-duplicates (mapcar (lambda (p) (getf p :clothes)) as))))
        (check= 5 (length (remove-duplicates (mapcar (lambda (p) (getf p :hair-style)) as))))
        (check= 3 (length (remove-duplicates (mapcar (lambda (p) (getf p :presentation)) as))))))))

(deftest animal-populations-have-three-body-plans
  (let ((profiles (mapcar #'cdr (symbol-value (tk "+RESIDENT-PROFILES+")))))
    (dolist (v '(:petalbrook :lotus-landing))
      (let ((ps (remove-if-not (lambda (p) (eq (getf p :village) v)) profiles)))
        (check= (if (eq v :lotus-landing) 11 13) (count :biped ps :key (lambda (p) (getf p :body-form))))
        (check= 7 (count :quadruped ps :key (lambda (p) (getf p :body-form))))
        (check= 4 (count :serpentine ps :key (lambda (p) (getf p :body-form))))
        (check= (if (eq v :lotus-landing) 6 4) (count :snake ps :key (lambda (p) (getf p :species))))))))

(deftest upright-animal-arms-are-visible-and-attach-to-shoulders
  (let* ((p (tk-call "RESIDENT-OF" :petalbrook-baker))
         (parts (tk-call "RESIDENT-ANIMAL" (mat4-identity) 0.0 0.0 p :home))
         (fur (getf (getf p :appearance) :fur))
         (paws (remove-if-not (lambda (part)
                               (let ((m (draw-inst-matrix (model-part-inst part))))
                                 (and (equalp fur (draw-inst-color (model-part-inst part)))
                                      (member (model-part-mesh part) '(:organic-hand-l :organic-hand-r))
                                      (> (abs (aref m 12)) .50)
                                      (> (aref m 13) .35)
                                      (< (aref m 13) .90))))
                             parts)))
    (check (>= (length paws) 2))
    (check (some (lambda (p) (plusp (aref (draw-inst-matrix (model-part-inst p)) 12))) paws))
    (check (some (lambda (p) (minusp (aref (draw-inst-matrix (model-part-inst p)) 12))) paws))))

(deftest quadruped-four-paws-and-alternating-gait
  (let* ((p (tk-call "RESIDENT-OF" :petalbrook-smith))
         (a (tk-call "RESIDENT-ANIMAL" (mat4-identity) .00 1.0 p :work))
         (b (tk-call "RESIDENT-ANIMAL" (mat4-identity) .40 1.0 p :work))
         (feet (lambda (parts) (remove-if-not (lambda (part)
                                               (let ((m (draw-inst-matrix (model-part-inst part))))
                                                 (and (eq (model-part-mesh part) :creature-paw)
                                                      (< (aref m 13) .25)
                                                      (> (abs (aref m 12)) .12))))
                                             parts))))
    (check (find (tk-call "QUAD-BODY-KEY" (getf p :species)) a :key #'model-part-mesh))
    (check= 4 (length (funcall feet a)))
    (check= 4 (length (funcall feet b)))
    (check (not (equalp (mapcar (lambda (p) (draw-inst-matrix (model-part-inst p))) (funcall feet a))
                        (mapcar (lambda (p) (draw-inst-matrix (model-part-inst p))) (funcall feet b)))))))

(deftest snake-poses-are-watertight-and-actually-change
  (let ((meshes (symbol-value (tk "+ANIMAL-RIG-MESHES+"))))
    (check= 38 (length meshes))
    (dolist (mesh meshes)
      (check (null (mesh-problems mesh)))
      (check (getf (mesh-topology mesh) :watertight)))
    (let* ((p (tk-call "RESIDENT-OF" :lotus-landing-watch))
           (a (tk-call "RESIDENT-ANIMAL" (mat4-identity) .0 1.0 p :work))
           (b (tk-call "RESIDENT-ANIMAL" (mat4-identity) .18 1.0 p :work))
           (idle (tk-call "RESIDENT-ANIMAL" (mat4-identity) .18 0.0 p :home)))
      (check (not (eq (model-part-mesh (first a)) (model-part-mesh (first b)))))
      (check= :npc-snake--1 (model-part-mesh (first idle)))
      (check (not (equalp (mesh-data-vertices (nth 5 meshes)) (mesh-data-vertices (nth 6 meshes))))))))

(deftest demo-campaign-real-input-playthrough
  (load (asdf:system-relative-pathname :tanuki "bin/demo-driver.lisp"))
  (let* ((g (tk-call "DEMO-DRIVE" (title-game :settings (seen-tutorial))))
         (w (world-of g)))
    (check= :demo-complete (screen-of g))
    (check= 7 (tk-call "DEMO-QUEST-PROGRESS" w (tk-call "GAME-SOLVED" g)))
    (check= 3 (tk-call "WORLD-KILLS" w))
    (check (tk-call "WORLD-FLAG" w :demo-complete))
    (check (not (tk-call "WORLD-FLAG" w :won)))
    (check (>= (tk-call "VILLAGE-REPUTATION" w :sunreed) 25))
    (check (tk-call "WORLD-OF-KIND" w :accord-lantern))
    (check (member '(:save :auto) (outbox-of g) :test #'equal))
    (let* ((snapshot (tk-call "SNAPSHOT-GAME" g))
           (restored (tk-call "RESTORE-GAME" (fresh-game) snapshot)))
      (check (tk-call "WORLD-FLAG" (world-of restored) :demo-complete))
      (check= 7 (tk-call "DEMO-QUEST-PROGRESS" (world-of restored) (tk-call "GAME-SOLVED" restored)))
      (check= :explore (mode-of (idle restored .1))))
    (check= :explore (mode-of (choose g "Keep Exploring")))
    (check= :title (screen-of (choose g "Return to Title")))))

(deftest demo-unlocks-dont-fake-village-discovery
  (let* ((g (tk-call "DEMO-START" (fresh-game))) (w (world-of g))
         (r (registry)))
    (check (not (tk-call "DEMO-WAYSTONE-P" w :petalbrook)))
    (let ((lit (tk-call "WORLD-SET-FLAG" w :demo-lantern t)))
      (check (tk-call "DEMO-WAYSTONE-P" lit :petalbrook))
      (check (not (tk-call "WORLD-FLAG" lit '(:settlement :petalbrook))))
      (check (find :petalbrook (tk-call "WAYSTONES" r '() lit) :key #'first))
      (check (not (tk-call "DEMO-WAYSTONE-P" lit :sunreed))))
    (check (find :demo-loose-bracket (tk-call "WORLD-OF-KIND" w :arena)
                 :key (lambda (e) (tk-call "ENTITY-PROP" e :encounter))))
    (check (not (find :demo-loose-bracket (tk-call "WORLD-OF-KIND" (world-of (fresh-game)) :arena)
                      :key (lambda (e) (tk-call "ENTITY-PROP" e :encounter)))))))

(deftest seal-is-a-real-editable-verb
  (let* ((tokens (tk-call "FORM-TOKENS" '(:seal :nearest-gaping)))
         (palette (tk-call "PALETTE-ENTRIES" (registry) '(:moon-pool))))
    (multiple-value-bind (form blot) (tk-call "PARSE-TOKENS" tokens)
      (check= '(:seal :nearest-gaping) form)
      (check (null blot)))
    (check (assoc :seal palette))
    (check (not (assoc :close palette)))))

(deftest demo-retry-checkpoint-resets-the-ring
  (let* ((g (flagged (tk-call "DEMO-START" (fresh-game)) :demo-sun))
         (w (world-of g)) (arena (find :demo-loose-bracket (tk-call "WORLD-OF-KIND" w :arena)
                                          :key (lambda (e) (tk-call "ENTITY-PROP" e :encounter))))
         (w (tk-call "WORLD-PUT" w (tk-call "ENTITY-WITH-PROPS" arena '(:state :active :wave 1))))
         (retry (tk-call "RESPAWN" (with-world g w))))
    (check= :explore (mode-of retry))
    (check (not (tk-call "ACTIVE-ARENA" (world-of retry))))
    (check-approx (tk-call "HERO-MAX-HP" (hero-of retry)) (tk-call "HERO-HP" (hero-of retry)))
    (check (< (distance-xz (tk-call "PLAYER-POS" (tk-call "GAME-PLAYER" retry)) (tk-call "DEMO-ROAD-POINT")) 25.0))))

(deftest demo-quest-order-cannot-skip-the-opening
  (let* ((g (tk-call "DEMO-START" (fresh-game)))
         (g (tk-call "GAME-WITH" g :solved '(:lantern-court)))
         (next (tk-call "DEMO-TICK" g)))
    (check (not (tk-call "WORLD-FLAG" (world-of next) :demo-lantern)))
    (check (not (nth-value 0 (tk-call "DEMO-TALK" (world-of g) '(:lantern-court) :petalbrook-keeper))))
    (check (tk-call "WORLD-FLAG" (world-of (tk-call "DEMO-TICK" (flagged g :demo-met))) :demo-lantern))))

(deftest opening-cinematic-is-playable-from-both-entry-points
  (let* ((demo (tk-call "DEMO-START" (fresh-game)))
         (full (tk-call "NEW-GAME" :cells 16 :intro t))
         (shots (symbol-value (tk "+INTRO-SHOTS+"))))
    (check= 7 (length shots))
    (dolist (g (list demo full))
      (check (tk-call "INTRO-ACTIVE-P" g))
      (dolist (shot shots)
        (destructuring-bind (id a b) shot
          (let* ((time (+ (tk-call "GAME-TIME" g) a (* .55 (- b a))))
                 (q (tk-call "GAME-WITH" g :time time))
                 (f (tk-call "GAME-FRAME" q)))
            (check= id (tk-call "INTRO-SHOT-AT" (tk-call "INTRO-CLOCK" q)))
            (check (frame-batches f))
            (check (frame-ui f))
            (check (every (lambda (batch) (batch-mesh batch)) (frame-batches f))))))
      (check-approx 0.0 (tk-call "WORLD-CLOCK" (world-of g))))))

(deftest opening-natural-handoff-and-skip-match
  (let* ((g (tk-call "DEMO-START" (fresh-game)))
         (skip (press g 256))
         (duration (symbol-value (tk "+INTRO-DURATION+")))
         (at-end (tk-call "GAME-WITH" g :time (+ (tk-call "GAME-TIME" g) (- duration .01))))
         (last-camera (frame-camera (tk-call "GAME-FRAME" at-end)))
         (live (idle at-end .04 .02))
         (live-camera (tk-call "GAME-CAMERA" live)))
    (check= :explore (mode-of skip))
    (check= :explore (mode-of live))
    (check= :demo-meet (tk-call "QUEST-ID" (tk-call "CURRENT-QUEST" live)))
    (check (tk-call "WORLD-FLAG" (world-of live) :demo-campaign))
    (check (equalp (tk-call "PLAYER-POS" (tk-call "GAME-PLAYER" live))
                   (tk-call "PLAYER-POS" (tk-call "GAME-PLAYER" skip))))
    (check (< (v3-len (v3- (camera-eye last-camera) (camera-eye live-camera))) .08))
    (check (< (v3-len (v3- (camera-target last-camera) (camera-target live-camera))) .08))
    (check-approx 0.02 (tk-call "WORLD-CLOCK" (world-of live)) .03)))

(deftest cinematic-is-visual-only-and-seekable
  (let* ((g (tk-call "DEMO-START" (fresh-game)))
         (world (world-of g))
         (n (length (tk-call "WORLD-ENTITY-LIST" world)))
         (next (press g 257)))
    (check (tk-call "INTRO-ACTIVE-P" next))
    (check (>= (tk-call "INTRO-CLOCK" next) 4.5))
    (check= :trade (tk-call "INTRO-SHOT-AT" (tk-call "INTRO-CLOCK" next)))
    (check= n (length (tk-call "WORLD-ENTITY-LIST" (world-of next))))
    (check (null (tk-call "WORLD-FLAG" (world-of next) :demo-met)))
    (check-approx 0.0 (tk-call "WORLD-CLOCK" (world-of next)))
    (check= 0 (tk-call "WORLD-KILLS" (world-of next)))))

(deftest opening-score-is-code-generated-and-exact-length
  (let ((pcm (tk-call "INTRO-SCORE-PCM")))
    (check= (* 33 22050) (length pcm))
    (check (typep pcm '(simple-array (signed-byte 16) (*))))
    (check (some (lambda (x) (> (abs x) 1000)) pcm))
    (check (< (abs (aref pcm (1- (length pcm)))) 25))
    (check (eq pcm (tk-call "INTRO-SCORE-PCM")))))


(deftest tanuki-tail-and-wing-bakes-use-actual-new-geometry
  (let* ((g (fresh-game)) (m (tk-call "GAME-MESHES" g))
         (left (pmap-get m :tanuki-tail-pose-0)) (rest (pmap-get m :tanuki-tail))
         (right (pmap-get m :tanuki-tail-pose-6)))
    (check (and left right rest))
    (check (equalp (mesh-data-indices left) (mesh-data-indices rest)))
    (check (equalp (mesh-data-indices right) (mesh-data-indices rest)))
    (check (not (equalp (mesh-data-vertices left) (mesh-data-vertices right))))
    (check (getf (mesh-topology left) :watertight))
    (check (getf (mesh-topology right) :watertight))
    (check (not (eq (tk-call "TANUKI-TAIL-KEY" 0f0 1f0 0f0)
                    (tk-call "TANUKI-TAIL-KEY" 2.4f0 1f0 0f0))))
    (dolist (key '(:organic-wing-l-5 :organic-wing-l-8 :organic-wing-r-5 :organic-wing-r-8))
      (let ((mesh (pmap-get m key))) (check mesh) (check (null (mesh-problems mesh)))))))

(deftest indexed-scenery-visibility-matches-linear-reference
  (let* ((g (fresh-game)) (scenery (tk-call "GAME-SCENERY" g))
         (chunks (tk-call "SCENERY-CHUNKS" scenery))
         (grid (tk-call "SCENERY-PARTITION" chunks))
         (size (symbol-value (tk "+SCENERY-TILE-SIZE+"))))
    (check (= (spatial-grid-count grid) (length chunks)))
    (dolist (pos (list (v3 -160 0 80) (v3 0 0 0) (v3 160 0 -80)))
      (dolist (r '(86f0 115f0 146f0))
        (let ((indexed (spatial-grid-circle-query grid (v3-x pos) (v3-z pos) r))
              (linear (remove-if-not (lambda (chunk)
                          (destructuring-bind (cx cz) (car chunk)
                            (let ((x (* cx size)) (z (* cz size)))
                              (and (<= (- (v3-x pos) r) (+ x size))
                                   (>= (+ (v3-x pos) r) x)
                                   (<= (- (v3-z pos) r) (+ z size))
                                   (>= (+ (v3-z pos) r) z))))) chunks)))
          (check (equal indexed linear)))))))

(deftest each-culture-has-multiple-real-building-silhouettes
  (let* ((g (fresh-game)) (w (world-of g)) (meshes (tk-call "GAME-MESHES" g))
         (houses (tk-call "WORLD-OF-KIND" w :frontier-house))
         (signatures nil))
    (dolist (v (symbol-value (tk "+FRONTIER-VILLAGES+")))
      (let* ((id (first v))
             (local (remove-if-not (lambda (e) (eq id (tk-call "ENTITY-PROP" e :village))) houses))
             (styles (remove-duplicates (mapcar (lambda (e) (tk-call "VILLAGE-BUILDING-STYLE" id
                                 (tk-call "ENTITY-PROP" e :house-seed) (tk-call "ENTITY-PROP" e :house-role))) local))))
        (check (>= (length styles) 3))
        (push (sort (copy-list styles) #'string< :key #'symbol-name) signatures)
        (dolist (e local)
          (let ((parts (tk-call "ENTITY-PARTS" g e)))
            (check (> (length parts) 20))
            (check (every (lambda (p) (pmap-get meshes (model-part-mesh p))) parts))))))
    (check= 6 (length (remove-duplicates signatures :test #'equal)))))

(deftest cave-camera-clears-rock-roof
  (let* ((g (fresh-game)) (terrain (tk-call "GAME-TERRAIN" g))
         (cave (first (symbol-value (tk "+WORLD-CAVES+"))))
         (p (tk-call "TERRAIN-POINT" terrain (third cave) (fourth cave)))
         (g (tk-call "GAME-WITH" g :player (tk-call "MAKE-PLAYER" :pos p)))
         (camera (tk-call "CAVE-INTERIOR-CAMERA" g (make-camera))))
    (check camera)
    (check (< (- (v3-y (camera-eye camera)) (v3-y p)) 2.1f0))
    (check (< (abs (- (v3-x (camera-eye camera)) (v3-x p))) 2.8f0))))
