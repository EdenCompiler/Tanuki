;;;; Lantern Moth — an example mod: a new verb, a new creature, a new shrine.
;;;;
;;;; Everything a mod can do goes through the forms below. Copy this folder to start your own.
;;;;   (define-model ...)  describe a creature with parts (the same DSL the base game uses)
;;;;   (define-mod ...)    bundle content; each add-* form is one piece of content
;;;;   (add-word ...)      a verb for spells   (add-noun ...) a name for a value
;;;;   (add-model ...)     how an entity kind looks    (add-shrine ...) a puzzle site
;;;;   (add-hook ...)      react to an event            (add-effect ...) a new kind of change
;;;;   (add-foe ...)       a new enemy (pick a :style, or give a :brain)   (foe-nouns ...) names for it in spells
;;;;   (add-encounter ...) an ink ring full of waves        (add-story ...) a card sequence
;;;;   (add-npc ...)       someone to talk to, optionally with a shop       (add-offer ...) something to buy
;;;;   (add-quest ...)     an objective for Cho to hint at                  (add-fragment ...) a scrap of lore
;;;;   (add-achievement ...) a deed for the ledger: its :test sees (registry world solved)
;;;;   (add-lesson ...)    a lesson for the Training Grove: steps that wait until the player really does them
;;;;   (add-mesh ...)      a new shape for models to name with :mesh, sculpted from lathe-mesh, tube-mesh, pillow-mesh, mesh-transform ...
;;;; Words never change the world: they RETURN effects (reply result effect...).

(define-model moth-model (time perched)
  (:let ((flap (* (- 1.0 (* 0.7 perched)) 0.9 (sin (* time 20.0))))))
  (part body   :mesh :egg :rot (1.5708 0 0) :at (0 (+ 1.2 (* 0.2 (- 1.0 perched) (sin (* time 2.0)))) 0) :scale (0.09 0.26 0.09)
               :color (rgb 0.85 0.8 0.7))
  ;; the wings are the mod's own shapes (see add-mesh below), one the mirror image of the other
  (part wing-l :parent body :mesh :moth-wing :at (0.08 0.0 0.04) :rot (0 0 flap)
               :scale (0.42 0.42 0.42) :color (hex-color #xF4E8C8) :emissive (+ 0.6 (* 0.8 perched)) :corruptible 0.0 :material :glow)
  (part wing-r :parent body :mesh :moth-wing-r :at (-0.08 0.0 0.04) :rot (0 0 (- flap))
               :scale (0.42 0.42 0.42) :color (hex-color #xF4E8C8) :emissive (+ 0.6 (* 0.8 perched)) :corruptible 0.0 :material :glow))

;; A wisp: a small ghost-flame that bobs, and swells when it is about to strike. Animation is arithmetic on
;; the foe's phase (FOE-PHASE) and how long it has been in it (PHASE-AGE).
(define-model wisp-model (time swell)
  (part flame :mesh :sphere :at (0 (+ 0.9 (* 0.12 (sin (* time 3.0)))) 0) :scale ((+ 0.30 (* 0.2 swell)) (+ 0.38 (* 0.25 swell)) (+ 0.30 (* 0.2 swell)))
              :color (hex-color #x8FD6FF) :emissive (+ 1.0 (* 2.0 swell)) :corruptible 0.0 :material :glow)
  (part core :parent flame :mesh :sphere :scale (0.14 0.18 0.14) :color (hex-color #xFFFFFF) :emissive 3.0 :corruptible 0.0 :material :glow)
  (part tail :parent flame :mesh :wisp-tail :at (0 -0.1 -0.05) :scale (1.3 1.3 1.3) :color (hex-color #x8FD6FF)
             :emissive 1.2 :corruptible 0.0 :material :glow))

(define-mod lantern-moth (:author "Dev" :license "MIT" :version "1.0" :requires (core shrines visuals)
                          :doc "HUM lights a lantern and wakes the sprouts beside it. LURE calls moths home.")

  ;; ---- shapes: sculpted with Leaf's modelling functions, then named so models can use them -----------------------------------
  ;; A wing is an outline made plump (PILLOW-MESH), laid flat (MESH-TRANSFORM); its twin is the mirror image (MESH-MIRROR).
  (let ((wing (mesh-transform (pillow-mesh :moth-wing '((0.0 -0.15) (0.55 -0.5) (1.0 -0.25) (1.05 0.2) (0.6 0.55) (0.05 0.15))
                                           :thickness 0.05 :centre '(0.5 0.0))
                              (mat4-rotation-x -1.5708))))
    (compose-installers (list (add-mesh :moth-wing wing)
                              (add-mesh :moth-wing-r (mesh-mirror wing :x)))))
  ;; The wisp's tail is a tube along a path, thick at the flame and fading to nothing.
  (add-mesh :wisp-tail (tube-mesh :wisp-tail
                                  (lambda (u) (values 0.0 (- (* 0.6 u)) (- (* 0.25 u u) (* 0.75 u))))
                                  (lambda (u) (* 0.17 (- 1.0 (* 0.9 u))))
                                  :segments 10 :steps 10))

  ;; (HUM lantern): light it, and bloom every sleeping sprout within 6 paces of it.
  (add-word :hum 1 "(HUM lantern) lights a lantern and wakes the sprouts near it."
            (word-lambda (ctx target)
              (let* ((world (spell-ctx-world ctx))
                     (lanterns (resolve-targets ctx "HUM" :lantern target))
                     (sprouts (mapcan (lambda (lantern)
                                        (world-in-reach world :sprout (entity-pos lantern) 6.0 :pending :bloom))
                                      lanterns)))
                (values target
                        (append (mapcar (lambda (e) (list :set-prop (entity-id e) :lit t)) lanterns)
                                (mapcar (lambda (e) (list :set-prop (entity-id e) :bloom t)) sprouts))))))

  ;; (LURE moth): the moth settles. Moths are a new kind of entity, so the mod supplies its nouns too.
  (affect-word :lure :moth :perched "(LURE moth) calls a moth to rest.")
  (compose-installers (group-nouns :moth "MOTHS" "MOTH" :perched "wandering"))

  (add-model :moth (lambda (e root time since)
                     (declare (ignore since))
                     (moth-model root time (if (entity-prop e :perched) 1.0 0.0))))

  (add-shrine :id :moth-meadow :title "Moth Meadow" :pos (v3 -56.0 0.0 -6.0) :fuel 160
              :requires '(:moon-pool)
              :hint "Moths circle the lanterns. HUM lights a lantern and wakes the sprouts beside it; LURE calls a moth to rest."
              :lore "The moths remember where the light was."
              :entities '((:lantern -3.0 -4.0) (:lantern 4.0 -3.0) (:lantern 0.0 5.0)
                          (:sprout -2.0 -6.0) (:sprout 5.0 -5.0) (:sprout 1.0 7.0)
                          (:moth -5.0 0.0) (:moth 5.0 2.0))
              :goal (and-goals (all-have :lantern :lit) (all-have :sprout :bloom) (all-have :moth :perched)))

  ;; ---- combat: a new enemy, its spell names, and an ink ring that sends it at you -----------------------------------
  ;; :style :melee uses the built-in chase-wind-up-strike brain. Times are seconds; speeds are paces per second.
  (add-foe :kind :wisp :title "Lantern Wisp" :lore "A flame that forgot which lantern it belonged to." :hp 3 :speed 5.5 :radius 0.5
           :style :melee :windup 0.4 :strike 0.25 :recover 0.7 :lunge 13.0 :mon 3 :ink-chance 0.4)
  (compose-installers (foe-nouns :wisp "WISPS" "WISP"))
  (add-model :wisp (lambda (e root time since)
                     (declare (ignore since))
                     (let ((swell (if (eq (foe-phase e) :windup) (min 1.0 (* 2.5 (phase-age e (entity-prop e :now time)))) 0.0)))
                       (wisp-model root time swell))))

  (add-story :wisp-ring "The Wisp Ring"
             "The moths gather in a circle and fall silent. Something small and blue is burning in the grass."
             "\"Lanterns,\" Cho whispers. \"Lost ones. They want somewhere to be.\"")
  (add-encounter :id :wisp-ring :title "The Wisp Ring" :pos (v3 -56.0 0.0 -24.0) :radius 9.0
                 :waves '(((:wisp . 3)) ((:wisp . 4) (:imp . 1))) :requires '(:moth-meadow)
                 :mon 30 :praise 2 :heal 4 :intro :wisp-ring)
  (add-quest :id :wisp-ring :title "Calm the Wisp Ring (optional)" :side t
             :done (lambda (world solved) (declare (ignore solved)) (world-flag world (list :cleared :wisp-ring)))
             :text "Past the Moth Meadow, wisps circle an old stone ring. Step inside and press F to swing your claws.")

  ;; ---- people: Old Wick sells a lantern-oil that refills the brush -------------------------------------------------------
  (add-npc :id :wick :name "Old Wick" :kind :ume :pos (v3 -52.0 0.0 -2.0) :shop t
           :dialogue (lambda (world solved)
                       (declare (ignore solved))
                       (values (list (list "Old Wick" (if (world-flag world (list :cleared :wisp-ring))
                                                          "The wisps are home. Have some oil, on the house. (It is not on the house.)"
                                                          "Oil, lantern oil! Refills a brush. Does not refill a wisp.")))
                               '()
                               t)))
  (add-offer :id :lantern-oil :label "Lantern Oil" :doc "Refills your brush, and +1 maximum ink." :currency :mon :price 12 :limit 5
             :effect (lambda (hero)
                       (hero-with hero :max-ink (1+ (hero-max-ink hero)) :ink (float (1+ (hero-max-ink hero)) 1.0))))

  ;; ---- a scrap of lore in the meadow ------------------------------------------------------------------------------------
  (add-fragment :id :moth-diary :title "A Moth's Diary" :pos (v3 -58.0 0.0 -10.0)
                :text "Day 1: ate light. Day 2: ate more light. Day 3: the tanuki arrived and I wrote everything down. Day 4: I am a footnote now.")

  ;; ---- a deed for the journal's ledger: the tanuki gets a toast and a point of praise the first time this is true ----------
  (add-achievement :id :moth-friend :title "Friend of Moths" :doc "Calm the Wisp Ring." :praise 1
                   :test (lambda (registry world solved)
                           (declare (ignore registry solved))
                           (world-flag world (list :cleared :wisp-ring))))

  ;; ---- a lesson for the Training Grove ---------------------------------------------------------------------------------
  ;; A lesson is data. Each step says what to do (:text, the :keys to show, a :recipe spell to draw, a :point to walk to) and has
  ;; one function, :done, called after every frame with the game and the MARK, the game as it was when the step began.
  (add-lesson :id :moth-manners :title "Moth Manners" :blurb "Wake a sprout with HUM, the Lantern Moth's verb."
              :props '((:lantern -5.0 2.0) (:sprout -5.0 4.0))
              :steps (list
                      (make-lesson-step :id :stand :text "Walk to the marker, beside a lantern and a sleeping sprout."
                                        :point (fixed-point -3.0 3.0) :cheer "Close enough."
                                        :done (lambda (game mark) (declare (ignore mark)) (< (grove-distance game -3.0 3.0) 3.0)))
                      (make-lesson-step :id :hum :text "This mod adds a verb: HUM. Draw (hum nearest-lantern) and cast it, and the sprout beside the lantern wakes."
                                        :keys '("E" "SPACE") :recipe '(:open :hum :nearest-lantern :close) :modes '(:explore :draw :cast)
                                        :cheer "The sprout stretches."
                                        :done (lambda (game mark) (declare (ignore mark))
                                                (let ((sprout (practice-thing game :sprout))) (and sprout (entity-prop sprout :bloom)))))))

  (add-hook :shrine-solved
            (lambda (world shrine)
              (declare (ignore world))
              (when (eq (shrine-id shrine) :moth-meadow)
                (list (list :note "The moths remember the way home."))))))
