;;;; frontier-data.lisp — the outer valley's map, before terrain generation.
(in-package :tanuki)

(defparameter +frontier-regions+
 '((:id :moonpetal-orchard :title "Moonpetal Orchard" :x -310.0 :z -95.0 :radius 102.0
    :blurb "Silver blossoms, orchard trails and the lanternmakers of Petalbrook."
    :lift 1.2 :hills 0.65 :ridge 0.4 :ground (0.0 0.0) :fog (0.72 0.48 0.65) :haze 1.25
    :plants ((:round 160) (:quote 110) (:grass 650) (:mushroom 60) (:rock 55))
    :motes (:kind :petal :a (1.0 0.72 0.82 1.0) :b (0.96 0.55 0.66 0.0) :count 32 :radius 16.0 :size 0.10 :speed 0.7 :gravity -0.4 :height 6.0))
   (:id :amber-steppe :title "Amber Steppe" :x 320.0 :z 100.0 :radius 103.0
    :blurb "Red sandstone, golden grasses and the caravan settlement of Sunreed."
    :lift 3.0 :hills 0.6 :ridge 0.7 :swell 2.8 :ground (1.0 0.0) :fog (0.96 0.62 0.35) :haze 1.2
    :plants ((:cactus 100) (:sandstone 120) (:dry-grass 850) (:rock 65))
    :motes (:kind :leaf :a (0.98 0.78 0.50 1.0) :b (0.86 0.68 0.40 0.0) :count 38 :radius 16.0 :size 0.1 :speed 1.2 :height 1.5))
   (:id :whitepine-tundra :title "Whitepine Tundra" :x -80.0 :z 330.0 :radius 101.0
    :blurb "High snowy ridges shelter Whitepine's hearths and watchposts."
    :lift 9.0 :hills 1.4 :ridge 2.4 :ground (1.0 1.0) :fog (0.73 0.86 0.98) :haze 1.55
    :plants ((:snow-pine 270) (:spire 75) (:frost-grass 520) (:ice-rock 70))
    :motes (:kind :snow :a (1.0 1.0 1.0 1.0) :b (0.76 0.86 1.0 0.0) :count 52 :radius 19.0 :size 0.07 :speed 0.6 :gravity -1.0 :height 8.0))
   (:id :lotus-fen :title "Lotus Fen" :x 185.0 :z -310.0 :radius 104.0
    :blurb "Reedy pools, willow groves and the dry islands of Lotus Landing."
    :lift -2.0 :hills 0.9 :ridge 0.15 :ground (0.0 1.0) :fog (0.42 0.67 0.60) :haze 1.7
    :plants ((:willow 130) (:reed 520) (:fen-grass 850) (:mushroom 80) (:rock 45))
    :motes (:kind :firefly :a (0.6 1.0 0.7 1.0) :b (0.8 0.95 0.43 0.0) :count 55 :radius 19.0 :size 0.09 :speed 0.45 :height 1.5))
   (:id :golden-basin :title "Golden Basin" :x -535.0 :z 260.0 :radius 114.0
    :blurb "The grain belt: windbreaks, wheat terraces, mills and Goldgrain's granaries."
    :lift 2.1 :hills .32 :ridge .18 :ground (.18 .08) :fog (.83 .72 .47) :haze .9
    :plants ((:round 130) (:grass 780) (:rock 30) (:dry-grass 240))
    :motes (:kind :leaf :a (.96 .86 .46 1.0) :b (.70 .53 .25 0.0) :count 32 :radius 18.0 :size .08 :speed .8 :height 3.0))
   (:id :ironwood-crags :title "Ironwood Crags" :x 535.0 :z -260.0 :radius 114.0
    :blurb "Copper-colored ridges shelter Ironvale's stoneworkers and toolsmiths."
    :lift 5.0 :hills 1.1 :ridge 2.1 :ground (.85 .28) :fog (.69 .54 .41) :haze 1.1
    :plants ((:sandstone 170) (:rock 175) (:cactus 65) (:dry-grass 480))
    :motes (:kind :leaf :a (.82 .62 .43 1.0) :b (.61 .44 .27 0.0) :count 25 :radius 16.0 :size .08 :speed .8 :height 2.0))))

;; (id name x z palette) — coordinates are not scaled from the old world.
(defparameter +frontier-villages+
 '((:petalbrook "Petalbrook" -310.0 -95.0 :orchard)
   (:sunreed "Sunreed" 320.0 100.0 :steppe)
   (:whitepine "Whitepine" -80.0 330.0 :snow)
   (:lotus-landing "Lotus Landing" 185.0 -310.0 :fen)
   (:goldgrain "Goldgrain" -535.0 260.0 :orchard)
   (:ironvale "Ironvale" 535.0 -260.0 :steppe)))

(defparameter +village-resident-roles+
  '("Keeper" "Courier" "Forager" "Baker" "Smith" "Gardener" "Watch" "Carpenter" "Weaver" "Fisher" "Traveler" "Miller"
    "Herbalist" "Cook" "Mason" "Potter" "Tailor" "Scribe" "Woodcutter" "Porter" "Teacher" "Merchant" "Apprentice" "Caretaker"))
(defparameter +village-layout-scale+ 1.50f0)
(defparameter +village-radius+ 86.0)
(defun frontier-region-p (id) (find id +frontier-regions+ :key (lambda (r) (getf r :id))))
(defun village-by-id (id) (assoc id +frontier-villages+))
(defun village-distance (v pos) (destructuring-bind (id name x z theme) v
                                  (declare (ignore id name theme)) (sqrt (+ (expt (- (v3-x pos) x) 2) (expt (- (v3-z pos) z) 2)))))

(defun village-culture (id) (if (member id '(:sunreed :whitepine :goldgrain)) :human :animal))
(defun village-npc-id (id role) (intern (string-upcase (format nil "~A-~A" id role)) :keyword))
(defun npc-village-id (nid)
  (when nid
    (let ((n (symbol-name nid)))
      (loop for (id name x z theme) in +frontier-villages+ for prefix = (concatenate 'string (symbol-name id) "-")
            when (and (>= (length n) (length prefix)) (string= prefix n :end2 (length prefix))) return id))))
(defun village-role (nid)
  (let ((id (npc-village-id nid)))
    (when id (find-if (lambda (role) (eq (village-npc-id id role) nid)) +village-resident-roles+))))

(defun village-yaw (v)
  "The main street faces outwards from the Hollow, aligning with the trade road."
  (atan (third v) (fourth v)))
(defun village-local->world (v lx lz)
  (let* ((a (village-yaw v)) (cs (cos a)) (sn (sin a)))
    (values (+ (third v) (* +village-layout-scale+ lx cs) (* +village-layout-scale+ lz sn))
            (+ (fourth v) (* +village-layout-scale+ (- lx) sn) (* +village-layout-scale+ lz cs)))))
(defun village-world-point (v lx lz)
  (multiple-value-bind (x z) (village-local->world v lx lz) (v3 x 0.0 z)))

(defun village-layout (theme)
  "Road-first parcel blocks. Inner frontages are commercial, outlying
   frontages residential or utility. Larger shops/storehouses receive
   deeper lots along outer roads. Stable per-lot variation preserves NPC homes."
  (let ((bend (case theme (:orchard 1.1) (:fen -1.2) (:snow 0.6) (t 0.0))))
    (loop for row in '(-44.0 -30.0 -15.0 15.0 30.0 44.0) for j from 0 append
          (loop for col in '(-28.0 -10.0 10.0 28.0) for i from 0
                for inner = (< (abs col) 15)
                for dx = (+ col (* bend (sin (+ (* j 1.4) i))))
                for dz = (+ row (* .48 (cos (+ j (* i 1.8)))))
                for face = (if (plusp col) -1.5708 1.5708)
                for role = (cond ((and inner (member j '(2 3))) :shop)
                                 ((and (not inner) (member j '(0 5))) :storehouse)
                                 ((and (not inner) (member j '(1 4))) :workshop)
                                 ((and inner (= (mod (+ i j) 4) 0)) :cottage)
                                 (t :home))
                for scale = (+ .94 (* .035 (mod (+ (* j 3) i) 5)))
                collect (list dx dz face scale role)))))

(defun village-road-segments (v)
  "Each (x z x z half-width kind) uses world coordinates. Shared by terrain,
   the visible street network, villagers and cartography."
  (labels ((road (x z xx zz width kind)
             (multiple-value-bind (a b) (village-local->world v x z)
               (multiple-value-bind (c d) (village-local->world v xx zz)
                 (list a b c d (* width 1.25f0) kind)))))
    (append (list (road 0 -58 0 53 3.0 :main)
                  (road -18.5 -49 -18.5 49 2.0 :side)
                  (road 18.5 -49 18.5 49 2.0 :side)
                  (road -37.0 0 37.0 0 2.4 :cross)
                  (road 0.0 -10.5 0.0 10.5 9.4 :plaza))
            (loop for z in '(-37.0 -22.0 22.0 37.0)
                  collect (road -36 z 36 z 2.0 :cross)))))

(defun village-resident-lane (index)
  "A resident's assigned walking lane and home z. No house or market stall is on these centerlines."
  (let ((lanes #(-18.5 18.5 0.0)) (rows #(-38.0 -14.0 30.0)))
    (values (+ (aref lanes (mod index 3)) (if (evenp index) -0.7 0.7))
            (aref rows (mod (floor (- index 3) 3) 3)))))

(defun animal-body-form (nid)
  "Mix upright, ground-walking and serpentine citizens without rerolling names."
  (let ((i (or (position (village-role nid) +village-resident-roles+ :test #'equal) 0)))
    (cond ((and (eq (npc-village-id nid) :lotus-landing) (member i '(9 14))) :serpentfolk)
          ((member i '(6 11 17 22)) :serpentine)
          ((member i '(0 4 8 12 15 19 23)) :quadruped)
          (t :biped))))

(defun animal-species (nid)
  (let* ((id (npc-village-id nid)) (role (village-role nid))
         (i (or (position role +village-resident-roles+ :test #'equal) 0))
         (form (animal-body-form nid)))
    (cond ((member form '(:serpentine :serpentfolk)) :snake)
          ((eq form :quadruped)
           (nth (mod i 3) (if (eq id :lotus-landing) '(:otter :tanuki :fox) '(:fox :tanuki :otter))))
          (t (case id
               (:petalbrook (cond ((equal role "Keeper") :fox) ((equal role "Courier") :hare)
                                 (t (nth (mod i 3) '(:tanuki :fox :hare)))))
               (:lotus-landing (cond ((equal role "Keeper") :frog) ((equal role "Courier") :otter)
                                    (t (nth (mod i 3) '(:tanuki :frog :otter)))))
               (t :tanuki))))))

(defun roof-tint (theme)
  (case theme (:orchard (rgb 0.52 0.25 0.37)) (:steppe (rgb 0.70 0.31 0.17))
              (:snow (rgb 0.67 0.80 0.87)) (t (rgb 0.19 0.37 0.36))))


;;; Shared centerline and cross-section for rendered trail and atlas.
(defun frontier-road-point (x z t0 &optional (offset 0.0))
  "The same lateral sway and world coordinates as FRONTIER-ROAD-BATCHES."
  (let* ((len (sqrt (+ (* x x) (* z z)))) (side (+ offset (* 1.1 (sin (* 35.0 t0))))))
    (values (+ (* x t0) (* (/ z len) side)) (- (* z t0) (* (/ x len) side)))))


;;; Each village has a cultural identity independent of the human/animal axis.
(defparameter +village-traditions+
 '((:petalbrook :title "Lantern Guild" :trade "Lantern craft and orchard fruit"
    :custom "At moonrise, every family lights a blossom lantern for an absent traveler."
    :promise "No blade in the ancestral orchard; visitors may share its springs."
    :memory "Humans fenced the springs and felled the elder grove. We protect the trees that carry our histories."
    :cycle 96.0 :market 0.42 :craft 0.76)
   (:sunreed :title "Caravan Compact" :trade "Mechanical textiles, sandstone and caravan supplies"
    :custom "We greet a guest with water before counting their coins. The market closes in the noon heat."
    :promise "Keep brush magic outside the adobe courtyard until the Compact knows you."
    :memory "A blighted spell burned our stored grain. We cannot cast magic; the caravan trusts sealed imported artifacts, not wandering spellcasters."
    :cycle 110.0 :market 0.52 :craft 0.71)
   (:whitepine :title "Hearth Oath" :trade "Woodworking, wool and mountain tools"
    :custom "Each family keeps a communal hearth. A bell on the roof calls lost walkers through the snow."
    :promise "Share firewood freely, but make no spell near a crowded hearth without permission."
    :memory "A winter spell broke the watchtower in a storm. Snowbound families remember every loss."
    :cycle 105.0 :market 0.24 :craft 0.61)
   (:lotus-landing :title "Reed Covenant" :trade "Fishing, reed-weaving and boat craft"
    :custom "We tie lotus knots at the dock to remember which currents brought our ancestors home."
    :promise "Never dam the shared channels. The river belongs to every family."
    :memory "Human hunters set traps in the reeds; our families learned to hide on the islands."
     :cycle 80.0 :market 0.30 :craft 0.83)
   (:goldgrain :title "Granary Assembly" :trade "Grain, gear-driven mills and flour"
    :custom "Every household counts its sheaves in the public granary before the winter bell."
    :promise "No family may hoard the harvest while a neighbor goes hungry."
    :memory "The last failed harvest taught us that an empty granary can topple a city."
    :cycle 104.0 :market .43 :craft .72)
   (:ironvale :title "Forge League" :trade "Metal tools and stone"
    :custom "Each smith stamps tools with the mark of the household that forged them."
    :promise "A sound plough is owed to the growers who feed the valley."
    :memory "We remember the famine when a mountain pass closed; a full forge cannot feed a child."
    :cycle 112.0 :market .48 :craft .76)))
(defun village-tradition (id) (rest (assoc id +village-traditions+)))
(defun village-tradition-name (id) (getf (village-tradition id) :title "Local tradition"))
(defun village-local-role-line (id role)
  (case id
    (:petalbrook (cond ((equal role "Smith") "I bend copper for lantern cages; no two blossom patterns are alike.")
                       ((equal role "Gardener") "We prune the ancestral trees into living family marks.")
                       ((equal role "Baker") "Our mooncakes always leave one share for the traveler.")
                       (t "Lantern guild families pass patterns down through their own kin.")))
    (:sunreed (cond ((equal role "Watch") "Caravan watch marks the dust seasons with colored pennants.")
                    ((equal role "Weaver") "Our mechanical textile mill runs from imported seals and gears.")
                    ((equal role "Miller") "Water and grain are shared before the market opens.")
                    (t "Every courtyard owes a cup of water to a passing traveler.")))
    (:whitepine (cond ((equal role "Carpenter") "Our machine shop builds rail switches and pumps; the winter railway connects our heated houses.")
                      ((equal role "Watch") "We light the watchtower brazier when the blizzard arrives.")
                      ((equal role "Baker") "The hearth bread is baked for the whole quarter, not one household.")
                      (t "Our Hearth Oath binds neighbors to keep each other's stoves warm.")))
    (:lotus-landing (cond ((equal role "Fisher") "We leave the first catch to the fen and share the rest.")
                         ((equal role "Weaver") "The knot in a reed roof identifies the family who wove it.")
                         ((equal role "Carpenter") "Our floors rise on stilts; every deck has a way to the water.")
                         (t "The Reed Covenant says no one owns the current.")))
    (:goldgrain (if (equal role "Miller") "Our steam mill packs flour onto the railway for Sunreed and Whitepine." "The railway carries our harvest to the industrial towns."))
    (:ironvale (if (equal role "Smith") "Our enchanted forges shape ploughs by lawful glyphs. The human gears are noisy and crude." "Our enchanted forge runs without smoke or a human engine; stone and iron cannot feed us."))))

(defun architect-blueprint (theme seed role)
  "Plan a footprint inside a real lot. Large functions get space, ordinary
   homes vary by household. The same plan feeds facade, roof and collision."
  (let* ((variant (mod seed 4)) (r (lambda (k) (unit-float (hash2 seed k))))
         (width (case role (:cottage (+ 4.8 (* 1.0 (funcall r 1))))
                            (:shop (+ 6.3 (* 1.2 (funcall r 1))))
                            ((:workshop :storehouse) (+ 7.6 (* 1.4 (funcall r 1))))
                            (:hall (+ 9.0 (* .65 (funcall r 1))))
                            (t (+ 5.9 (* 1.95 (funcall r 1))))))
         (depth (case role (:cottage (+ 4.6 (* 1.2 (funcall r 2))))
                            (:shop (+ 5.8 (* 1.5 (funcall r 2))))
                            ((:workshop :storehouse) (+ 6.9 (* 1.3 (funcall r 2))))
                            (:hall (+ 7.2 (* .6 (funcall r 2))))
                            (t (+ 5.2 (* 2.1 (funcall r 2))))))
         (height (case role ((:workshop :storehouse :hall) (+ 3.15 (* .75 (funcall r 3))))
                            (t (+ 2.70 (* .55 (funcall r 3))))))
         (deck (case theme (:fen (+ .65 (* .5 (funcall r 4)))) (:snow .30) (t .20)))
         (roof (case theme (:orchard (+ 1.50 (* .85 (funcall r 5))))
                            (:snow (+ 1.80 (* .85 (funcall r 5))))
                            (:fen (+ 1.45 (* .73 (funcall r 5))))
                            (t (+ .75 (* .45 (funcall r 5)))))))
    (list :theme theme :seed seed :role role :variant variant :width (* width 1.48f0) :depth (* depth 1.55f0) :height height
          :deck deck :roof roof :color (mod (+ seed (floor (* 7 (funcall r 6)))) 4)
          :sides (if (member variant '(1 3)) 8 6)
          :porch (or (eq role :workshop) (member variant '(1 2))))))
(defun village-hall-radius (theme)
  (let ((plan (architect-blueprint theme (+ 80 (or (position theme '(:orchard :steppe :snow :fen)) 0)) :hall)))
    (+ .15f0 (* .5f0 (sqrt (+ (expt (* 1.22f0 (getf plan :width)) 2)
                                  (expt (* 1.12f0 (getf plan :depth)) 2)))))))

(defun architect-house-radius (theme seed role)
  (let* ((b (architect-blueprint theme seed role)) (w (getf b :width)) (d (getf b :depth)))
    (+ 0.10 (* 0.5 (sqrt (+ (* w w) (* d d)))))))


(defparameter +civic-farm-villages+ '(:goldgrain :lotus-landing :petalbrook))
(defun village-farm-layout (id)
  "Walkable field beds outside the residential quarters. The same layout supplies production."
  (case id
    (:goldgrain '((-43 -40) (-43 -26) (-43 27) (-43 42) (43 -40) (43 40)))
    (:lotus-landing '((-43 -40) (-43 40) (43 -40) (43 40)))
    (:petalbrook '((-43 -40) (-43 40)))
    (otherwise nil)))

(defun military-post-local (i)
  (list (* (if (evenp i) -1f0 1f0) (if (< i 4) 3.9f0 8.5f0))
        (+ -47f0 (* 3.4f0 (floor i 2)))))


;;; The industrial rail corridor is intentionally restricted to human towns.
;;; Coordinates describe track centerlines; station buildings occupy the
;;; north-side platform, not the rails or existing village lots.
(defparameter +railway-stations+
  '((:sunreed 320f0 166f0) (:whitepine -80f0 397f0) (:goldgrain -535f0 326f0)))
(defparameter +railway-routes+
  '((:sunreed :whitepine
      ((320f0 166f0) (280f0 166f0) (210f0 202f0) (140f0 268f0) (55f0 343f0) (-32f0 397f0) (-80f0 397f0)))
    (:whitepine :goldgrain
      ((-80f0 397f0) (-128f0 397f0) (-230f0 386f0) (-337f0 352f0) (-465f0 326f0) (-535f0 326f0)))))
(defun railway-station (id) (assoc id +railway-stations+))
(defun railway-plan-path (route)
  (path-through (loop for (x z) in (third route) collect (v3 x 0 z))))
(defparameter +railway-plan-samples+
  (loop for r in +railway-routes+ collect
    (let ((path (railway-plan-path r)))
      (loop for i to 90 collect
        (multiple-value-bind (x y z) (funcall path (/ i 90f0))
          (declare (ignore y)) (list x z))))))
(defun rail-segment-distance (x z a b)
  (destructuring-bind (ax az) a
    (destructuring-bind (bx bz) b
      (let* ((dx (- bx ax)) (dz (- bz az)) (d (+ (* dx dx) (* dz dz)))
             (u (clampf (/ (+ (* (- x ax) dx) (* (- z az) dz)) (max .001f0 d)) 0f0 1f0)))
        (sqrt (+ (expt (- x (+ ax (* u dx))) 2) (expt (- z (+ az (* u dz))) 2)))))))
(defun railway-clearance-p (x z radius)
  ;; Broad bounding test keeps ordinary forest generation inexpensive.
  (and (<= -550f0 x 335f0) (<= 150f0 z 415f0)
       (or (some (lambda (stop) (and (< (abs (- x (second stop))) (+ 8f0 radius)) (< (abs (- z (+ (third stop) 3.25f0))) (+ 4f0 radius)))) +railway-stations+)
       (some (lambda (sampled)
               (loop for (a b) on sampled while b
                     thereis (< (rail-segment-distance x z a b) radius)))
             +railway-plan-samples+))))

(defparameter +border-fronts+
  '((:orchard-march :petalbrook :sunreed 70f0 150f0 62)
    (:reed-march :lotus-landing :whitepine -20f0 -125f0 56)
    (:forge-march :ironvale :goldgrain 110f0 -255f0 67)))
