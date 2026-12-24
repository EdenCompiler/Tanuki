;;;; Wayfarer magic — a small immutable exploration subsystem.
;;;; The same Glyphcraft VM, SELF noun and ink economy power movement and combat.
(in-package :tanuki)

(defparameter +travel-spells+
  '((:tidewalk 2 16.0 :tide "Walk across water for 16 seconds. Return to your last bank if the ink fades.")
    (:windstep 2 14.0 :leaf "Jump much higher and hold SPACE to sail on the leaf for 14 seconds.")
    (:seekpath 1 0.0 :gold "Reveal nearby hidden treasure marks within 90 paces.")))

;; Coordinates coincide with the two bespoke terrain formations in terrain.lisp.
(defparameter +travel-caches+
  '((:moon-islet "Moon Islet" 0.0 32.0 :tide "A moonlit island surrounded by deep water. G casts TIDEWALK.")
    (:wind-crag "Wind Crag" 0.0 65.0 :leaf "The steep crown requires a magical leap. R casts WINDSTEP, then run and jump.")
    (:lost-stamp "Lost Stamp" -16.0 62.0 :gold "A forgotten stamp among the hills. Follow the golden guide.")
    (:petal-stamp "Petalbrook's Lost Seal" -245.0 -155.0 :gold "Search the southeast edge of Moonpetal Orchard.")
    (:amber-crag "Sunreed's Sunstone" 245.0 145.0 :leaf "A high sandstone mesa southwest of Sunreed. Leap onto its crown.")
    (:snow-crag "Whitepine Star" -5.0 365.0 :frost "An icy crag beyond Whitepine. Windstep carries you onto the peak.")
    (:lotus-islet "Lotus Pearl" 255.0 -258.0 :tide "A deep pond in Lotus Fen. Walk on the water to its island.")))

(defun travel-key (kind) (list :travel-until kind))
(defun travel-left (world kind)
  (max 0.0 (- (world-flag world (travel-key kind) -1.0) (world-clock world))))
(defun travel-active-p (world kind) (plusp (travel-left world kind)))
(defun travel-cache-known-p (world id) (world-flag world (list :travel-known id)))
(defun travel-cache-found-p (world id) (world-flag world (list :travel-found id)))
(defun travel-cache-pos (cache terrain) (terrain-point terrain (third cache) (fourth cache)))
(defun travel-available-p (g)
  (and (or (not (side-trip-p g)) (creative-p g)) (not (active-arena (game-world g)))))

(defun travel-reveal (world pos)
  (let ((w world) (count 0))
    ;; The old seven authored valley caches belong to that map, not every
    ;; remote district. A paid Seekpath also charts nearby new trail marks.
    (unless (and (campaign-p w) (campaign-atlas-remote-p w))
      (dolist (cache +travel-caches+)
        (destructuring-bind (id title x z hue hint) cache
          (declare (ignore title hue hint))
          (when (and (not (travel-cache-found-p w id)) (<= (xz-distance pos (v3 x 0 z)) 90.0))
            (unless (travel-cache-known-p w id) (incf count))
            (setf w (world-set-flag w (list :travel-known id) t)
                  w (reveal-around w x z))))))
    (when (and (campaign-p w) (not (dungeon-active-p w)) (fboundp 'exploration-local-sites))
      (dolist (r (exploration-local-sites w))
        (when (and (not (exploration-state w r :done)) (<= (xz-distance pos (exploration-pos w r)) 90f0))
          (unless (exploration-state w r :seek-revealed) (incf count))
          (setf w (exploration-set w r :seek-revealed t)))))
    (world-note w (if (plusp count) (format nil "Seekpath revealed ~D new treasure or trail marks. Check the map." count)
                       "No new hidden marks nearby. Revealed marks stay on your map."))))

(defun travel-effect (world fx)
  (destructuring-bind (op kind pos) fx
    (declare (ignore op))
    (destructuring-bind (name cost duration hue hint) (assoc kind +travel-spells+)
      (declare (ignore name cost hint))
      (let ((w (if (eq kind :seekpath) (travel-reveal world pos)
                   (world-set-flag world (travel-key kind) (+ (world-clock world) duration (if (travel-master-p world) 6.0 0.0))))))
        (world-note
         (world-flourish w (case kind (:tidewalk :water-splash) (:windstep :ring) (t :pillar))
                         (v3-x pos) (v3-z pos) :size 2.5 :hue hue :life 1.0)
         (case kind (:tidewalk "Tidewalk: walk on the water.")
               (:windstep "Windstep: run, jump high, then hold SPACE to glide.")
               (t (first (world-notes w)))))))))

(defun travel-master-p (world)
  (every (lambda (cache) (travel-cache-found-p world (first cache))) +travel-caches+))

(defun travel-word (spec)
  (destructuring-bind (name cost duration hue doc) spec
    (declare (ignore duration hue))
    (add-word name 1 (format nil "(~A SELF) ~A ~D ink." name doc cost)
      (word-lambda (ctx target)
        (unless (and (ref-p target) (= 0 (ref-id target))) (glyph-fail :type "Traversal glyphs target SELF."))
        (when (or (active-arena (spell-ctx-world ctx)) (world-flag (spell-ctx-world ctx) :arena-trial)) (glyph-fail :locked "Travel magic cannot escape a sealed ink ring."))
        (ink-cost ctx (symbol-name name) cost)
        (reply target (list :spend-ink cost) (list :travel name (spell-ctx-caster-pos ctx)))))))

(defparameter +traversal-mod+
  (define-mod traversal (:author "Dev" :version "1.0" :requires (elemental) :doc "Wayfarer glyphs, water walking, soaring and treasure marks.")
    (compose-installers (mapcar #'travel-word +travel-spells+))
    (add-effect :travel #'travel-effect)))

(defun travel-dry-p (terrain pos)
  (>= (terrain-height terrain (v3-x pos) (v3-z pos)) *wade-limit*))

(defun travel-safe-restore (g)
  "If Tidewalk expires over water, return to the last genuinely dry position.
The bank flag is serializable and independent of the render clock."
  (let* ((w (game-world g)) (terrain (game-terrain g)) (p (game-player g)) (pos (player-pos p)))
    (if (or (not (world-flag w :travel-bank)) (travel-active-p w :tidewalk) (travel-dry-p terrain pos))
        g
        ;; Only recover from water entered with the spell (or a saved traversal state).
        (let ((bank (world-flag w :travel-bank)))
          (if (and bank (v3-p bank) (travel-dry-p terrain bank))
              (let ((safe (terrain-point terrain (v3-x bank) (v3-z bank))))
                (game-say (game-with g :player (player-with p :pos safe :vel (v3 0 0 0) :vy 0.0 :grounded t)
                                       :rig (rig-with (game-rig g) :focus (v3+ safe (v3 0 1.5 0)))
                                       :world (world-flourish w :ring (v3-x safe) (v3-z safe) :hue :tide :size 2.0))
                          "Tidewalk faded; the current carried you back to the bank."))
              g)))))

(defun travel-track (g old)
  (let* ((w (game-world g)) (p (game-player g)) (pos (player-pos p)) (terrain (game-terrain g))
         (clock (world-clock w)))
    (when (travel-active-p w :tidewalk)
      (cond ((travel-dry-p terrain pos)
             (when (player-grounded p) (setf w (world-set-flag w :travel-bank pos))))
            ((and (null (world-flag w :travel-bank)) (travel-dry-p terrain (player-pos old)))
             (setf w (world-set-flag w :travel-bank (player-pos old)))))
      (when (and (player-grounded p) (not (travel-dry-p terrain pos))
                 (> (- clock (world-flag w :travel-splash-at -10.0)) .19))
        (setf w (world-set-flag w :travel-splash-at clock)
              w (world-flourish w :ring (v3-x pos) (v3-z pos)
                               :lift (+ .12 (- (v3-y pos) (terrain-height terrain (v3-x pos) (v3-z pos))))
                               :hue :tide :size 1.5 :life .52))))
    (when (and (travel-active-p w :windstep) (not (player-grounded p))
               (> (- clock (world-flag w :travel-wind-at -10.0)) .13))
      (setf w (world-set-flag w :travel-wind-at clock)
            w (world-flourish w :ring (v3-x pos) (v3-z pos) :size .60 :life .65 :hue :leaf
                             :lift (- (v3-y pos) (terrain-height terrain (v3-x pos) (v3-z pos))))))
    (game-with g :world w)))

(defun travel-collect (g)
  (if (not (travel-available-p g)) g
      (let* ((w (game-world g)) (p (game-player g)) (pos (player-pos p)) (terrain (game-terrain g)))
        (dolist (cache +travel-caches+ g)
          (destructuring-bind (id title x z hue hint) cache
            (declare (ignore hint))
            ;; Cheap flags and planar range before sampling terrain, even
            ;; when roaming at 60 Hz on a large map.
            (when (and (player-grounded p) (travel-cache-known-p w id)
                       (not (travel-cache-found-p w id))
                       (< (xz-distance pos (v3 x 0 z)) 1.8)
                       (< (abs (- (v3-y pos) (terrain-height terrain x z))) 1.0))
              (setf w (world-set-flag w (list :travel-found id) t)
                    w (world-hero-update w (lambda (h) (hero-with h :mon (+ (hero-mon h) 12)
                                                                   :pots (min 9 (1+ (hero-pots h)))
                                                                   :praise (1+ (hero-praise h)))))
                    w (gear-reward-travel w)
                    w (world-flourish w :pillar x z :hue hue :size 2.2 :life 1.4)
                    g (game-say (game-request (game-with g :world w) '(:save :auto))
                                (if (travel-master-p w)
                                    "Wayfarer mastery! Tidewalk and Windstep now last 6 seconds longer."
                                    (format nil "~A recovered! +12 mon, +1 ink pot, +1 praise." title)) 6.0))))))))

(defun travel-shortcut (g kind)
  "The hotkeys use ordinary glyph parsing and VM evaluation, including ink and reputation."
  (if (not (travel-available-p g)) (game-say g "Travel glyphs are for the open valley." 2.0)
      (begin-cast (game-with g :editor (editor-load (game-editor g) (form-tokens (list kind :self)))))))

(defun travel-journal-rows (g)
  (let ((w (game-world g)))
    (append (list (list (format nil "Wayfarer ~D / ~D" (count-if (lambda (c) (travel-cache-found-p w (first c))) +travel-caches+) (length +travel-caches+))
                        "Recover all seven treasure marks across the Hollow and four outer biomes to extend Tidewalk and Windstep by six seconds." (travel-master-p w)))
            (loop for (name cost duration hue hint) in +travel-spells+
                  collect (list (format nil "~A" name) (format nil "~A ~D ink. Use the G / R / T shortcuts or write (~A SELF)." hint cost name) t))
            (loop for (id title x z hue hint) in +travel-caches+
                  collect (list (if (travel-cache-known-p w id) title "Undiscovered treasure")
                                (cond ((travel-cache-found-p w id) "Recovered. The reward is yours.")
                                      ((travel-cache-known-p w id) hint)
                                      (t "Explore the valley and cast SEEKPATH (T) to reveal a nearby mark."))
                                (travel-cache-found-p w id))))))

(defun travel-pins (world)
  (loop for (id title x z) in +travel-caches+
        when (and (travel-cache-known-p world id) (not (travel-cache-found-p world id)))
        collect (list :cache x z)))

(defun travel-items (g)
  "World-space ink circles and a bobbing glass stamp for revealed caches.
Only nearby marks are drawn; no collision or gameplay state is changed here."
  (when (travel-available-p g)
    (let* ((w (game-world g)) (p (game-player g)) (pos (player-pos p)) (time (game-time g)) (out nil))
      (when (travel-active-p w :tidewalk)
        (push (art-circle (v3+ pos (v3 0 .08 0)) .95 :tide .95 (* time 1.1)) out))
      (when (travel-active-p w :windstep)
        (dotimes (i 3)
          (let ((a (+ (* time 3.0) (* i (/ +tau+ 3)))))
            (push (art-stroke :fx-comet-stroke (v3+ pos (v3 (* .65 (cos a)) .37 (* .65 (sin a))))
                              (scaling .70 .55 .70) a :leaf 1.35 .065 (float i)) out))))
      (dolist (cache +travel-caches+)
        (destructuring-bind (id title x z hue hint) cache
          (declare (ignore title hint))
          (when (and (travel-cache-known-p w id) (not (travel-cache-found-p w id))
                     (< (xz-distance pos (v3 x 0 z)) 100.0))
            (let* ((base (terrain-point (game-terrain g) x z .09))
                   (top (v3+ base (v3 0 (+ 1.35 (* .22 (sin (* 2 time)))) 0))))
              (push (art-circle base 1.55 hue 1.3 time) out)
              (push (art-circle (v3+ base (v3 0 .04 0)) .84 hue 1.1 (- time)) out)
              (push (shell-inst :fx-octa (mat4-trs top (art-yaw time) (scaling .52 .82 .52))
                                (hue-rgb hue :a) 1.4 :rim .85) out)
              (dotimes (i 4)
                (push (art-circle (v3+ base (v3 0 (+ 2.0 (* i 1.4)) 0))
                                  (+ .48 (* .22 i)) hue .85 (+ time i)) out))))))
      out)))
