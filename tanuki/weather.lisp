;;;; weather.lisp — rain, snow, mist, dust and blossom-fall: the weather of each region as a pure function of the clock.
;;;;
;;;; The weather is not stored anywhere. WEATHER-AT answers "what is it doing in this region at this moment?" from the region and the
;;;; game clock alone, in turns of a few minutes that fade in and out, so a save needs nothing and a replay sees the same sky. The rest
;;;; are small pure functions that turn the answer into what the player sees: particles (WEATHER-EMITTERS), a changed sky and fog
;;;; (WEATHER-ATMOSPHERE), a rolling flash of lightning (WEATHER-FLASH), and a word for the HUD (WEATHER-LABEL).

(in-package :tanuki)

(defparameter +weather-turn+ 150.0 "Seconds one spell of weather lasts, fading in and out at its ends.")

(defparameter +climates+
  '((:hollow         (:clear 6) (:rain 2) (:mist 1) (:blossom 2))
    (:comma-marsh    (:mist 4) (:rain 3) (:clear 1))
    (:ellipsis-dunes (:clear 5) (:dust 3))
    (:footnote-peaks (:snow 5) (:mist 2) (:clear 2))
    (:quotation-wood (:rain 3) (:clear 3) (:mist 2) (:blossom 1))
    (:asterisk-barrens (:clear 3) (:mist 2) (:dust 1))
    (:moon-dojo      (:clear 8) (:blossom 1))
    (:moonpetal-orchard (:blossom 5) (:rain 2) (:clear 4))
    (:amber-steppe (:dust 4) (:clear 6))
    (:whitepine-tundra (:snow 6) (:mist 2) (:clear 2))
    (:lotus-fen (:mist 4) (:rain 3) (:clear 2)))
  "For each region, the kinds of weather it has and how likely each is, as (kind weight). A region that is not listed has fair skies and now and then rain.")

(defparameter +default-climate+ '((:clear 5) (:rain 1)))

(defun climate-of (region-id)
  (or (cdr (assoc region-id +climates+)) +default-climate+))

(defun name-hash (symbol)
  "PURE: a small number made from SYMBOL's name (stable from one run to the next, unlike SXHASH of a symbol in some Lisps)."
  (reduce (lambda (h c) (mod (+ (* h 31) (char-code c)) 100003)) (symbol-name symbol) :initial-value 7))

(defun pick-weighted (choices roll)
  "PURE: the kind from CHOICES, a list of (kind weight), that ROLL (0..1) lands on."
  (let ((target (* roll (reduce #'+ choices :key #'second))))
    (loop for (kind weight) in choices
          do (decf target weight)
          when (< target 0.0) return kind
          finally (return (first (first choices))))))

(defun weather-at (region-id clock)
  "PURE: (values kind strength) for REGION-ID at CLOCK: KIND is :clear :rain :snow :mist :dust or :blossom, STRENGTH is 0..1 (always 0
for :clear) and grows from nothing at the start of a spell to its height and back to nothing at the end."
  (let* ((turn (floor clock +weather-turn+)) (phase (/ (- clock (* turn +weather-turn+)) +weather-turn+))
         (salt (name-hash (or region-id :none)))
         (kind (pick-weighted (seasonal-climate region-id (* turn +weather-turn+)) (unit-float (hash2 turn salt))))
         (fade (* (smoothstep 0.0 0.2 phase) (- 1.0 (smoothstep 0.8 1.0 phase))))
         (power (+ 0.55 (* 0.45 (unit-float (hash2 (+ turn 977) salt))))))
    (if (eq kind :clear)
        (values :clear 0.0)
        (values kind (float (* fade power) 1.0)))))

(defun weather-label (kind)
  "PURE: the word for KIND, or NIL for fair weather."
  (ecase kind (:clear nil) (:rain "Rain") (:snow "Snow") (:mist "Mist") (:dust "Dust") (:blossom "Blossom-fall")))

(defun weather-emitters (kind strength pos)
  "PURE: the particles of KIND at STRENGTH falling around the tanuki at POS: a column of sky that follows it."
  (let ((x (v3-x pos)) (y (v3-y pos)) (z (v3-z pos)) (n (max 0.0 strength)))
    (if (< n 0.02)
        '()
        (ecase kind
          (:clear '())
          (:rain (list (make-emitter :kind :rain :origin (v3 x y z) :count (round (+ 80 (* 420 n))) :radius 13.0 :size 0.04 :speed 15.0 :gravity 0.55
                                     :color-a (v4 0.72 0.82 1.0 0.7) :color-b (v4 0.72 0.82 1.0 0.7) :seed 31.0)))
          (:snow (list (make-emitter :kind :snow :origin (v3 x y z) :count (round (+ 60 (* 440 n))) :radius 14.0 :size 0.11 :speed 13.0 :gravity 7.0
                                     :color-a (v4 0.95 0.97 1.0 1.0) :color-b (v4 0.95 0.97 1.0 1.0) :seed 37.0)))
          (:mist (list (make-emitter :kind :smoke :origin (v3 x (+ y 0.4) z) :count (round (+ 8 (* 22 n))) :radius 14.0 :size 3.6 :speed 0.4 :gravity 9.0
                                     :color-a (v4 0.82 0.86 0.92 (* 0.22 n)) :color-b (v4 0.82 0.86 0.92 0.0) :seed 41.0)))
          (:dust (list (make-emitter :kind :smoke :origin (v3 x (+ y 0.3) z) :count (round (+ 10 (* 30 n))) :radius 15.0 :size 2.4 :speed 0.8 :gravity 5.0
                                     :color-a (v4 0.88 0.72 0.5 (* 0.3 n)) :color-b (v4 0.8 0.6 0.4 0.0) :seed 43.0)))
          (:blossom (list (make-emitter :kind :petal :origin (v3 x y z) :count (round (+ 20 (* 80 n))) :radius 12.0 :size 0.12 :speed 9.0 :gravity 8.0
                                        :color-a (v4 1.0 0.58 0.76 1.0) :color-b (v4 1.0 0.85 0.9 1.0) :seed 47.0)))))))

(defun weather-atmosphere (atmosphere kind strength)
  "PURE: ATMOSPHERE as the weather changes it: rain darkens the sky and thickens the air, mist swallows the distance, snow brightens and cools
the light, dust turns the haze gold."
  (let ((n (max 0.0 strength)))
    (flet ((tinted (c target amount) (v4-mix c target (min 1.0 amount))))
      (ecase kind
        (:clear atmosphere)
        (:rain (atmosphere-with atmosphere
                                :clouds (v4 (+ .38 (* .60 (min n 1.0))) .94 .028 1.9)
                                :water-motion (v4 .8 .45 (+ .65 (* .9 n)) (+ 1.0 n))
                                :fog-density (* (atmosphere-fog-density atmosphere) (+ 1.0 (* 1.4 n)))
                                :sun-color (v4-gain (atmosphere-sun-color atmosphere) (- 1.0 (* 0.45 n)))
                                :ambient (v4-gain (atmosphere-ambient atmosphere) (- 1.0 (* 0.2 n)))
                                :fog-color (v4-gain (atmosphere-fog-color atmosphere) (- 1.0 (* 0.3 n)))
                                :horizon (tinted (atmosphere-horizon atmosphere) (v4 0.28 0.3 0.4 1.0) (* 0.5 n))
                                :stars (* (atmosphere-stars atmosphere) (- 1.0 (* 0.8 n)))))
        (:mist (atmosphere-with atmosphere
                                :fog-layer (v4 1.5 .13 .19 .95)
                                :clouds (v4 .69 .65 .028 .25)
                                :fog-density (* (atmosphere-fog-density atmosphere) (+ 1.0 (* 2.6 n)))
                                :fog-color (tinted (atmosphere-fog-color atmosphere) (v4 0.32 0.39 0.48 1.0) (* 0.6 n))
                                :stars (* (atmosphere-stars atmosphere) (- 1.0 (* 0.6 n)))))
        (:snow (atmosphere-with atmosphere
                                :clouds (v4 .76 .86 .030 .65)
                                :fog-density (* (atmosphere-fog-density atmosphere) (+ 1.0 (* 0.9 n)))
                                :fog-color (tinted (atmosphere-fog-color atmosphere) (v4 0.43 0.51 0.66 1.0) (* 0.5 n))
                                :ambient (v4-gain (atmosphere-ambient atmosphere) (+ 1.0 (* 0.25 n)))))
        (:dust (atmosphere-with atmosphere
                                :fog-layer (v4 2.0 .10 .28 .9)
                                :clouds (v4 .48 .50 .041 1.5)
                                :fog-density (* (atmosphere-fog-density atmosphere) (+ 1.0 (* 1.2 n)))
                                :fog-color (tinted (atmosphere-fog-color atmosphere) (v4 0.56 0.40 0.23 1.0) (* 0.6 n))
                                :horizon (tinted (atmosphere-horizon atmosphere) (v4 0.9 0.65 0.4 1.0) (* 0.4 n))))
        (:blossom atmosphere)))))

(defun weather-flash (kind strength clock)
  "PURE: lightning. In a hard rain the sky flickers white now and then, two quick strokes every eleven seconds or so, as a number to
add to the picture (0 when there is none)."
  (if (and (eq kind :rain) (> strength 0.75))
      (let ((phase (mod (+ clock 3.7) 11.0)))
        (* (min 1.0 (* 2.0 (- strength 0.7)))
           (cond ((< phase 0.18) (* 0.55 (sin (* 3.14159 (/ phase 0.18)))))
                 ((< 0.35 phase 0.6) (* 0.3 (sin (* 3.14159 (/ (- phase 0.35) 0.25)))))
                 (t 0.0))))
      0.0))

(defun chosen-sky (g)
  "The sky the photographer asked for in game G, or NIL when photo mode is off or leaves it to the region."
  (and (eq (game-mode g) :photo) (game-photo g) (not (eq (photo-sky (game-photo g)) :auto)) (photo-sky (game-photo g))))

(defun weather-here (g)
  "The weather over the tanuki in game G: (values kind strength). A photographer's choice of sky wins; otherwise it is whatever the region
has at this time, or fair when the player has turned the weather off."
  (let ((chosen (chosen-sky g)))
    (cond (chosen (values chosen (if (eq chosen :clear) 0.0 0.9)))
          ((settings-weather (game-settings g))
           (multiple-value-bind (kind strength) (air-weather-override g)
             (if kind (values kind strength)
                 (if (creative-weather (game-world g))
                     (values (creative-weather (game-world g)) (if (eq (creative-weather (game-world g)) :clear) 0.0 .85))
                 (let* ((pos (player-pos (game-player g))) (region (terrain-region (game-terrain g) (v3-x pos) (v3-z pos))))
                   (weather-at (and region (region-id region)) (world-clock (game-world g))))))))
          (t (values :clear 0.0)))))
