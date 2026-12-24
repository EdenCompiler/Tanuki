;;;; Paper Crane — an example mod for the Moon Dojo: a fifth rival, a move of her own, and a kind of visual effect.
;;;;
;;;;   (add-duelist ...)    a whole rival in one form: the foe, its brain, its model, and its place in the dojo's hall
;;;;   (make-duel-move ...) one thing a rival can do: where it may be used, how long the warning lasts, what happens when it lands
;;;;   (add-vfx ...)        a new kind of visual effect: a painter (vfx age lens) -> items to draw
;;;;   (fx-vfx ...)         the effect that starts one          (hit-at ...) the effect that hurts the tanuki within r paces of a spot
;;;;
;;;; A rival's moves are warnings first: AIM says what the warning on the floor looks like, and the blow comes only when the warning
;;;; has filled. Whatever a move does, it returns effects; it never changes the world itself.

;; Tsuru, folded from a single sheet. Every part is a plain shape; the wings flap with time, and TALK is unused here.
(define-model crane-model (time talk)
  (:let ((flap (* 0.35 (sin (* time 3.0))))))
  (part body :mesh :egg :at (0 1.1 0) :rot (0.3 0 0) :scale (0.42 0.30 0.62) :color (hex-color #xF6F1E4) :emissive 0.15 :corruptible 0.0)
  (part neck :mesh :capsule-6.5 :at (0 1.55 0.38) :rot (-0.35 0 0) :scale (0.07 0.34 0.07) :color (hex-color #xF6F1E4) :emissive 0.15 :corruptible 0.0)
  (part head :mesh :egg :at (0 1.95 0.55) :rot ((* 0.12 talk (sin (* time 8.0))) 0 0) :scale (0.14 0.12 0.2) :color (hex-color #xF6F1E4) :emissive 0.15 :corruptible 0.0)
  (part beak :mesh :cone :at (0 1.93 0.78) :rot (1.57 0 0) :scale (0.04 0.18 0.04) :color (hex-color #xE8A93A) :emissive 0.3 :corruptible 0.0)
  (part crown :mesh :sphere :at (0 2.04 0.52) :scale (0.05 0.05 0.05) :color (hex-color #xD94040) :emissive 0.8 :corruptible 0.0)
  (part wing-l :mesh :box :at (0.28 1.28 -0.05) :rot (0 0 (+ 0.5 flap)) :scale (0.62 0.012 0.34) :color (hex-color #xFFFFFF) :emissive 0.25 :corruptible 0.0
        :mirror (wing-r))
  (part tail :mesh :cone :at (0 1.02 -0.55) :rot (-1.3 0 0) :scale (0.10 0.36 0.10) :color (hex-color #xF6F1E4) :emissive 0.15 :corruptible 0.0)
  (part leg-l :mesh :capsule-6.5 :at (0.10 0.55 0.02) :scale (0.016 0.34 0.016) :color (hex-color #x6B5A4A) :corruptible 0.0 :mirror (leg-r)))

(define-mod paper-crane (:author "Dev" :license "MIT" :version "1.0" :requires (core combat visual-effects rivals)
                         :doc "Tsuru the Paper Crane joins the Moon Dojo. Her Gale Fold lands where the warning stood.")
  ;; The effect: six feathers loosen from the spot and drift upward, fading. Painters are pure: the same age gives the same picture.
  (add-vfx :feather
           (lambda (v age lens)
             (let* ((origin (vfx-origin v lens)) (fade (fade-out age (vfx-life v))) (reach (* (vfx-size v) age)) (colour (hue-rgb (vfx-hue v) :a)))
               (mapcar (lambda (k)
                         (let ((angle (* k 1.047)))
                           (item-inst :sphere :glow
                                      (at-scale (v3+ origin (v3 (* reach (cos angle)) (* 1.4 age) (* reach (sin angle)))) 0.14 0.03 0.07)
                                      colour (* 1.6 fade))))
                       '(0 1 2 3 4 5)))))
  (add-duelist
   :kind :rival-tsuru :name "Tsuru" :epithet "the Paper Crane" :hue :moon :needs '(:rival-gama)
   :blurb "A crane folded from the margin of a lost letter. She is light on her feet and heavier than she looks when she lands."
   :taunt "Fold, or be folded!" :defeat "Creased, then. I shall smooth myself out."
   :foe '(:hp 17 :speed 4.0 :radius 0.7 :keep 5.0 :damage 1 :lunge 14.0)
   :model #'crane-model :lift 0.5
   :moves (list :blink :volley
                ;; the Gale Fold: leap, hang over the warning, come down on it. Nothing hurts until she lands.
                (make-duel-move :name :gale-fold :near 2.0 :far 14.0 :windup 0.9 :strike 0.5 :recover 1.0 :track 0.5
                                :aim (aim-on-player :circle 3.0)
                                :release (lambda (e def hue time) (declare (ignore def time)) (list (burst-here e hue 1.6)))
                                :land (lambda (e def hue time)
                                        (declare (ignore time))
                                        (let ((x (entity-prop e :tele-x 0.0)) (z (entity-prop e :tele-z 0.0)))
                                          (list (hit-at def x z 3.0) (fx-vfx :feather x z :lift 0.3 :size 3.0 :hue hue :life 0.9)
                                                (fx-vfx :shock x z :lift 0.2 :size 3.0 :hue hue :life 0.5))))))))
