(in-package :tanuki-tests)

(defun ruin-test-place (g d x z)
  (let* ((p (tk-call "RUIN-POINT" d x z))
         (ground (tk-call "TERRAIN-POINT" (tk-call "GAME-TERRAIN" g) (v3-x p) (v3-z p))))
    (tk-call "GAME-WITH" g :player (tk-call "MAKE-PLAYER" :pos ground) :mode :explore)))
(defun ruin-test-press (g)
  ;; Let the actual hit-stop and queued damage events finish before pressing.
  (dotimes (i 15) (setf g (tk-call "GAME-STEP" g (tk-call "INITIAL-INPUT" (keymap)) .016)))
  (tk-call "GAME-STEP" g (tk-call "KEY-INPUT" (keymap) 257) .016))
(defun ruin-test-defeat (g d stage)
  ;; The same damage pipeline as claws and glyphs, not removal of entities.
  (let ((w (world-of g)))
    (dolist (e (tk-call "RUIN-FOES" g d stage))
      (setf w (tk-call "HANDLE-DAMAGE" w (list :damage (tk-call "ENTITY-ID" e) 1000
                 (v3-x (tk-call "ENTITY-POS" e)) (v3-z (tk-call "ENTITY-POS" e)) :pierce t))))
    (tk-call "RUIN-TICK" (tk-call "GAME-WITH" g :world w))))
(deftest three-ruins-have-real-blueprints-and-bosses
  (let ((g (fresh-game)))
    (check= 3 (length (symbol-value (tk "+RUINS+"))))
    (dolist (d (symbol-value (tk "+RUINS+")))
      (check (tk-call "REGISTRY-FOE" (registry) (getf d :boss)))
      (check (tk-call "REGISTRY-MODEL" (registry) (getf d :boss)))
      (check (> (length (tk-call "RUIN-ARCHITECTURE" d (tk-call "GAME-TERRAIN" g))) 180))
      (check= (getf d :floor) (tk-call "TERRAIN-HEIGHT" (tk-call "GAME-TERRAIN" g) (getf d :x) (getf d :z))))))
(deftest explore-fight-key-boss-treasure-and-secret-persist
  (dolist (d (symbol-value (tk "+RUINS+")))
    (let* ((g (ruin-test-place (fresh-game) d 0 20))
           (g (tk-call "GAME-STEP" g (tk-call "INITIAL-INPUT" (keymap)) .016))
           (w (world-of g)))
      (check= :guard (tk-call "RUIN-PHASE" w d))
      (check= (length (getf d :guards)) (length (tk-call "RUIN-FOES" g d :guard)))
      (let ((g (ruin-test-press (ruin-test-place g d (getf d :secret) 19.5))))
        (check (tk-call "RUIN-SECRET-P" (world-of g) d))
        (let ((mon (tk-call "HERO-MON" (tk-call "GAME-HERO" g))))
          (check= mon (tk-call "HERO-MON" (tk-call "GAME-HERO" (ruin-test-press g)))))
        (setf g (ruin-test-defeat g d :guard))
        (check= :key (tk-call "RUIN-PHASE" (world-of g) d))
        (check (not (tk-call "RUIN-UNLOCKED-P" (world-of g) d)))
        (setf g (ruin-test-press (ruin-test-place g d (getf d :key) 0)))
        (check= :boss-ready (tk-call "RUIN-PHASE" (world-of g) d))
        (check (tk-call "RUIN-UNLOCKED-P" (world-of g) d))
        (setf g (tk-call "RUIN-TICK" (ruin-test-place g d (getf d :gate) -9)))
        (check= :boss (tk-call "RUIN-PHASE" (world-of g) d))
        (check= 1 (length (tk-call "RUIN-FOES" g d :boss)))
        (check (tk-call "RUIN-HUD" g))
        (setf g (ruin-test-defeat g d :boss))
        (check= :treasure (tk-call "RUIN-PHASE" (world-of g) d))
        (let* ((ink (tk-call "HERO-MAX-INK" (tk-call "GAME-HERO" g)))
               (g (ruin-test-press (ruin-test-place g d 0 -20))))
          (check= :done (tk-call "RUIN-PHASE" (world-of g) d))
          (check= (1+ ink) (tk-call "HERO-MAX-INK" (tk-call "GAME-HERO" g)))
          (let* ((saved (tk-call "SNAPSHOT-GAME" g))
                 (loaded (tk-call "RESTORE-GAME" (fresh-game) saved)))
            (check= :done (tk-call "RUIN-PHASE" (world-of loaded) d))
            (check (tk-call "RUIN-SECRET-P" (world-of loaded) d))
            (check= (1+ ink) (tk-call "HERO-MAX-INK" (tk-call "GAME-HERO" (ruin-test-press loaded))))))))))
(deftest inner-gates-block-then-open-for-real-movement
  (dolist (d (symbol-value (tk "+RUINS+")))
    (let* ((g (ruin-test-place (fresh-game) d (getf d :gate) -3.8))
           (p (tk-call "GAME-PLAYER" g)) (km (keymap))
           (input (tk-call "KEY-INPUT" km #\w))
           (target (+ (getf d :z) -6.0))
           (terrain (tk-call "GAME-TERRAIN" g)))
      (flet ((walk (state)
               (let ((p p) (i input))
                 (dotimes (n 100)
                   (setf p (tk-call "PLAYER-STEP" p i 0.0 (* n .016) .016 terrain (tk-call "RUIN-COLLIDERS" state))
                         i (tk-call "INPUT-CONSUME" i)))
                 (v3-z (tk-call "PLAYER-POS" p)))))
        (check (> (walk g) target))
        (check (< (walk (tk-call "GAME-WITH" g :world
                        (tk-call "WORLD-SET-FLAG" (world-of g) (list :ruin-phase (getf d :id)) :boss-ready))) target))))))

(deftest ruin-camera-protects-the-player-from-foreground-walls
  (let* ((d (first (symbol-value (tk "+RUINS+"))))
         ;; Player is 1.8 paces inside the entrance wall, beside the arch.
         (g (ruin-test-place (fresh-game) d 8 20.2))
         (p (tk-call "PLAYER-POS" (tk-call "GAME-PLAYER" g)))
         (g (tk-call "GAME-WITH" g :rig
                     (tk-call "MAKE-RIG" :yaw 0.0 :focus (v3+ p (v3 0 1.1 0)))))
         (camera (tk-call "GAME-CAMERA" g)))
    (check (< (v3-z (camera-eye camera)) (+ (getf d :z) 22.0)))
    (check (> (- (v3-y (camera-eye camera)) (v3-y p)) 6.0))))

(deftest ruin-floors-override-overlapping-pilgrimage-sites
  ;; At default 960-world size the old Moss Archive and Frost Observatory
  ;; were carved below their visible paving by later campaign landmarks.
  (let* ((g (tk-call "NEW-GAME" :cells 192 :intro nil))
         (terrain (tk-call "GAME-TERRAIN" g)))
    (dolist (d (symbol-value (tk "+RUINS+")))
      (let ((level (getf d :floor)))
        ;; Dense grid includes the room's corners, all three portals,
        ;; the boss sanctum and both sides of the overlapping sites.
        (loop for x from -14 to 14 do
          (loop for z from -22 to 22 for p = (tk-call "RUIN-POINT" d x z)
                do (check-approx level (tk-call "TERRAIN-HEIGHT" terrain (v3-x p) (v3-z p)))
                   (check (< (tk-call "TERRAIN-VISUAL-HEIGHT" terrain (v3-x p) (v3-z p)) (- level .08)))))
        ;; The entire physical, visible tile surface sits on the same plane.
        (let* ((pieces (tk-call "RUIN-ARCHITECTURE" d terrain))
               (tiles (remove-if-not (lambda (p) (and (eq (first p) :box) (eq (fifth p) :tile))) pieces)))
          (check= 77 (length tiles))
          (dolist (piece tiles)
            (dolist (inst (fourth piece))
              (check-approx level (v3-y (mat4-transform-point (draw-inst-matrix inst) (v3 0 1 0)))))))))))

(deftest ruin-floor-landing-after-jump-roll-and-cast
  (let* ((g (tk-call "NEW-GAME" :cells 192 :intro nil)) (km (keymap))
         (terrain (tk-call "GAME-TERRAIN" g)))
    (dolist (d (symbol-value (tk "+RUINS+")))
      (let* ((g (ruin-test-place g d 0 19)) (p (tk-call "GAME-PLAYER" g))
             (level (getf d :floor))
             (colliders (tk-call "RUIN-COLLIDERS" g))
             (t0 0.0) (air nil))
        (labels ((step-one (keys enabled)
                   (incf t0 .016)
                   (setf p (tk-call "PLAYER-STEP" p (apply (tk "KEY-INPUT") km keys) 0.0 t0 .016 terrain colliders :enabled enabled))
                   (let ((pos (tk-call "PLAYER-POS" p)))
                     (check (>= (v3-y pos) (- level .0001)))
                     (when (> (v3-y pos) (+ level .1)) (setf air t)))))
          (step-one '(#\Space #\w) t)
          (dotimes (i 75) (step-one nil t))
          (check air)
          (check (tk-call "PLAYER-GROUNDED" p))
          (check-approx level (v3-y (tk-call "PLAYER-POS" p)))
          (step-one '(#\c #\w) t)
          (dotimes (i 40) (step-one nil t))
          ;; Disabled movement during the mandala still integrates support.
          (dotimes (i 20) (step-one nil nil))
          (check-approx level (v3-y (tk-call "PLAYER-POS" p))))))))

(deftest old-underfloor-save-is-raised-without-changing-horizontal-location
  (let ((g (fresh-game)))
    (dolist (d (symbol-value (tk "+RUINS+")))
      (let* ((p (tk-call "RUIN-POINT" d 3 12))
             (bad (v3 (v3-x p) (- (getf d :floor) 4) (v3-z p)))
             (g (tk-call "GAME-WITH" g :player (tk-call "MAKE-PLAYER" :pos bad)))
             (loaded (tk-call "RESTORE-GAME" g (tk-call "SNAPSHOT-GAME" g)))
             (pos (tk-call "PLAYER-POS" (tk-call "GAME-PLAYER" loaded))))
        (check-approx (v3-x bad) (v3-x pos))
        (check-approx (v3-z bad) (v3-z pos))
        (check-approx (getf d :floor) (v3-y pos))))))

(deftest ruin-entrance-apron-and-closed-gate-have-continuous-support
  (let* ((g (tk-call "NEW-GAME" :cells 192 :intro nil))
         (terrain (tk-call "GAME-TERRAIN" g)))
    (dolist (d (symbol-value (tk "+RUINS+")))
      (let ((last nil))
        (loop for z from 37.0 downto 19.0 by .25
              for p = (tk-call "RUIN-POINT" d 0 z)
              for h = (tk-call "TERRAIN-HEIGHT" terrain (v3-x p) (v3-z p))
              do (when last (check (< (abs (- h last)) 1.0)))
                 (setf last h)))
      ;; Closing/opening the gate must never alter vertical collision.
      (let* ((p (tk-call "RUIN-POINT" d (getf d :gate) -6.0))
             (h (tk-call "TERRAIN-HEIGHT" terrain (v3-x p) (v3-z p)))
             (open (tk-call "GAME-WITH" g :world (tk-call "WORLD-SET-FLAG" (world-of g) (list :ruin-phase (getf d :id)) :boss-ready))))
        (check-approx (getf d :floor) h)
        (check-approx h (tk-call "TERRAIN-HEIGHT" (tk-call "GAME-TERRAIN" open) (v3-x p) (v3-z p)))))))

(deftest dungeon-paving-is-above-actual-render-terrain-grid
  ;; At the actual low-cost 192-cell mesh, every grid vertex that could
  ;; contribute to a triangle under the dungeon is part of the recessed
  ;; foundation. Thus interpolation cannot draw a hill through the paving.
  (let* ((g (tk-call "NEW-GAME" :cells 192 :intro nil))
         (terrain (tk-call "GAME-TERRAIN" g))
         (vertices (mesh-data-vertices (tk-call "TERRAIN-MESH" terrain)))
         (samples 0))
    (loop for i from 0 below (length vertices) by +vertex-floats+
          for x = (aref vertices i) for y = (aref vertices (+ i 1)) for z = (aref vertices (+ i 2))
          for ruin = (tk-call "RUIN-FLOOR-CONTAINING" x z 5.0)
          when ruin do
            (incf samples)
            (check (< y (- (getf ruin :floor) .08))))
    (check (> samples 40))))
