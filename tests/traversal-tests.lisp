(in-package :tanuki-tests)

(deftest travel-glyphs-are-real-self-spells
  (dolist (spec '((:tidewalk 2 16.0) (:windstep 2 14.0) (:seekpath 1 0.0)))
    (destructuring-bind (name cost seconds) spec
      (let* ((w (tk-call "BUILD-WORLD" (registry))) (ink (tk-call "HERO-INK" (tk-call "WORLD-HERO" w))))
        (multiple-value-bind (vm next) (run-form (list name :self) :world w)
          (check= :done (tk-call "VM-STATUS" vm))
          (check= (- ink cost) (tk-call "HERO-INK" (tk-call "WORLD-HERO" next)))
          (check= seconds (tk-call "TRAVEL-LEFT" next name))
          (check= ink (tk-call "HERO-INK" (tk-call "WORLD-HERO" w))))
        (multiple-value-bind (vm next) (run-form (list name 7) :world w)
          (check= :blot (tk-call "VM-STATUS" vm))
          (check= ink (tk-call "HERO-INK" (tk-call "WORLD-HERO" next))))))))

(deftest seekpath-reveals-and-pins-only-nearby-unclaimed-caches
  (let* ((w (tk-call "MAKE-WORLD"))
         (far (tk-call "TRAVEL-REVEAL" w (v3 300 0 300)))
         (near (tk-call "TRAVEL-REVEAL" w (v3 0 0 8))))
    (check (null (tk-call "TRAVEL-PINS" far)))
    (check= 3 (length (tk-call "TRAVEL-PINS" near)))
    (check (tk-call "TRAVEL-CACHE-KNOWN-P" near :moon-islet))
    (check= 2 (length (tk-call "TRAVEL-PINS" (tk-call "WORLD-SET-FLAG" near '(:travel-found :moon-islet) t))))))

(deftest tidewalk-uses-water-surface-and-recalls-to-bank
  (let* ((g (fresh-game)) (terrain (tk-call "GAME-TERRAIN" g))
         (bank (tk-call "TERRAIN-POINT" terrain 0.0 15.0))
         (water (v3 0 -1.2 22))
         (w (tk-call "WORLD-SET-FLAG" (world-of g) :travel-bank bank))
         (w (tk-call "WORLD-SET-FLAG" w '(:travel-until :tidewalk) 4.0))
         (p (tk-call "MAKE-PLAYER" :pos water))
         (p2 (tk-call "PLAYER-STEP" p (tk-call "INITIAL-INPUT" (keymap)) 0.0 0.1 .016 terrain (tk-call "GAME-COLLIDERS" g) :waterwalk t)))
    (check (< (tk-call "TERRAIN-HEIGHT" terrain 0.0 22.0) -1.2))
    (check= -1.2 (v3-y (tk-call "PLAYER-POS" p2)))
    (let* ((w (tk-call "WORLD-WITH" w :clock 5.0))
           (g (tk-call "GAME-WITH" g :world w :player p2))
           (safe (tk-call "TRAVEL-SAFE-RESTORE" g)))
      (check (< (v3-xz-dist bank (tk-call "PLAYER-POS" (tk-call "GAME-PLAYER" safe))) .01))
      (check (tk-call "PLAYER-GROUNDED" (tk-call "GAME-PLAYER" safe))))))

(deftest windstep-boosts-the-same-real-jump
  (let* ((g (fresh-game)) (terrain (tk-call "GAME-TERRAIN" g))
         (input (tk-call "KEY-INPUT" (keymap) 32)) (p (tk-call "GAME-PLAYER" g))
         (normal (tk-call "PLAYER-STEP" p input 0.0 0.1 .016 terrain (tk-call "GAME-COLLIDERS" g)))
         (wind (tk-call "PLAYER-STEP" p input 0.0 0.1 .016 terrain (tk-call "GAME-COLLIDERS" g) :windstep t)))
    (check (> (tk-call "PLAYER-VY" wind) (* 2 (tk-call "PLAYER-VY" normal))))
    (check (not (tk-call "PLAYER-GROUNDED" wind)))))

(deftest treasure-collection-is-once-and-requires-the-right-height
  (let* ((g (fresh-game)) (terrain (tk-call "GAME-TERRAIN" g))
         (w (tk-call "TRAVEL-REVEAL" (world-of g) (v3 0 0 8)))
         (base (tk-call "TERRAIN-POINT" terrain 0.0 65.0))
         (pos (v3 0 1.8 65))
         (g (tk-call "GAME-WITH" g :world w :player (tk-call "MAKE-PLAYER" :pos pos)))
         (low (tk-call "TRAVEL-COLLECT" g))
         (high (tk-call "TRAVEL-COLLECT" (tk-call "GAME-WITH" g :player (tk-call "MAKE-PLAYER" :pos base))))
         (again (tk-call "TRAVEL-COLLECT" high)))
    (check (not (tk-call "TRAVEL-CACHE-FOUND-P" (world-of low) :wind-crag)))
    (check (tk-call "TRAVEL-CACHE-FOUND-P" (world-of high) :wind-crag))
    (check= (+ 12 (tk-call "HERO-MON" (tk-call "WORLD-HERO" w))) (tk-call "HERO-MON" (tk-call "GAME-HERO" high)))
    (check= (tk-call "HERO-MON" (tk-call "GAME-HERO" high)) (tk-call "HERO-MON" (tk-call "GAME-HERO" again)))))

(deftest travel-reveals-have-native-draw-items
  (let* ((g (fresh-game)) (w (tk-call "TRAVEL-REVEAL" (world-of g) (v3 0 0 8)))
         (items (tk-call "TRAVEL-ITEMS" (tk-call "GAME-WITH" g :world w))))
    (check (plusp (length items)))
    (dolist (it items)
      (check (pmap-get (tk-call "GAME-MESHES" g) (second it)))
      (check (every #'finite-number-p (coerce (draw-inst-matrix (fourth it)) 'list))))))

(deftest wayfarer-mastery-rewards-all-seven-and-far-biomes
  (let* ((w (tk-call "MAKE-WORLD"))
         (outer (tk-call "TRAVEL-REVEAL" w (v3 255 0 -258))))
    (check (tk-call "TRAVEL-CACHE-KNOWN-P" outer :lotus-islet))
    (check (not (tk-call "TRAVEL-CACHE-KNOWN-P" outer :moon-islet)))
    (dolist (cache (symbol-value (tk "+TRAVEL-CACHES+")))
      (setf w (tk-call "WORLD-SET-FLAG" w (list :travel-found (first cache)) t)))
    (check (tk-call "TRAVEL-MASTER-P" w))
    (let ((buff (tk-call "TRAVEL-EFFECT" w (list :travel :windstep (v3 0 0 8)))))
      (check= 20.0 (tk-call "TRAVEL-LEFT" buff :windstep)))))

(deftest water-and-crag-are-real-obstacles-without-the-glyphs
  (let* ((g (fresh-game)) (terrain (tk-call "GAME-TERRAIN" g)) (colliders (tk-call "GAME-COLLIDERS" g)))
    (dolist (spec '((15.0 22.0) (56.5 65.0)))
      (let* ((p (tk-call "MAKE-PLAYER" :pos (tk-call "TERRAIN-POINT" terrain 0.0 (first spec))))
             (km (keymap)) (input (tk-call "KEY-INPUT" km #\w)))
        (dotimes (i 180)
          (setf p (tk-call "PLAYER-STEP" p input (float pi 1.0) (* i .016) .016 terrain colliders)
                input (tk-call "INPUT-CONSUME" input)))
        (check (< (v3-z (tk-call "PLAYER-POS" p)) (second spec)))))))

(deftest travel-bank-and-discovery-survive-the-world-save-codec
  (let* ((w (tk-call "TRAVEL-REVEAL" (tk-call "MAKE-WORLD") (v3 0 0 8)))
         (w (tk-call "WORLD-SET-FLAG" w :travel-bank (v3 0 1 15)))
         (copy (tk-call "DECODE-WORLD" (tk-call "ENCODE-WORLD" w))))
    (check (tk-call "TRAVEL-CACHE-KNOWN-P" copy :moon-islet))
    (check= 15.0 (v3-z (tk-call "WORLD-FLAG" copy :travel-bank)))))
