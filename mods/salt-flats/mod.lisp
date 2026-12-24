;;;; Salt Flats — an example mod: a whole new region.
;;;;
;;;; A region is just data. It says where it is, how it lifts and roughens the ground, what colour the ground and the
;;;; sky turn there, which plants grow, and what drifts through the air. The terrain, the map, the sky, the arrival
;;;; banner ("The Salt Flats: ...") and the compass all read it, so this file adds a place without touching the game.
;;;;
;;;;   :x :z :radius     where it is and how far it reaches (the far regions sit about 160 paces from the stone circle)
;;;;   :lift :hills :ridge :swell   height added, gentle hills, rocky ridges, long dunes   (0 / 1 / 1 / 0 are the Hollow's)
;;;;   :ground (u v)     0..1 dry and wet: (0 0) meadow, (1 0) sand, (0 1) marsh, (1 1) frost
;;;;   :fog (r g b) :haze   the tint of the sky there and how thick the air is
;;;;   :plants ((kind count) ...)   kinds: :pine :snow-pine :round :quote :willow :reed :cactus :spire :mushroom :rock
;;;;                                :sandstone :ice-rock :grass :dry-grass :fen-grass :frost-grass
;;;;   :motes plist      drifting specks: :kind (:firefly :leaf :spark :bloom :curse) :a :b (colours) :count :radius :size :speed
;;;;
;;;; The lists are quoted, because in a mod an add-... call is an ordinary function call.
;;;; Anything else about the place (people, rings, scraps of lore, quests) is added the usual way, at coordinates in the region.

(define-mod salt-flats (:author "Dev" :license "MIT" :version "1.0" :requires (core lore)
                        :doc "A white salt pan south of the Hollow, with a few scraps of lore and an objective to walk it.")

  (add-region :id :salt-flats :title "The Salt Flats" :x 0.0 :z -168.0 :radius 44.0
              :blurb "A white pan where nothing grows but small, stubborn things, and the sky is very large."
              :lift -1.0 :hills 0.15 :ridge 0.0 :ground '(1.0 0.0) :fog '(0.95 0.95 0.90) :haze 0.6
              :plants '((:rock 22) (:dry-grass 90) (:sandstone 12))
              :motes '(:kind :leaf :a (1.0 1.0 0.95 1.0) :b (0.9 0.95 1.0 1.0) :count 28 :radius 18.0 :size 0.07 :speed 0.7 :gravity -0.05 :height 1.2 :seed 23.0))

  (add-fragment :id :salt-note :title "Salt" :pos (v3 6.0 0.0 -160.0)
                :text "The Scribe spilled a whole jar of ink here and tried to wipe it up with sand. It dried as salt. Everything he ever crossed out is in this white.")
  (add-fragment :id :salt-star :title "A Small Hope" :pos (v3 -14.0 0.0 -178.0)
                :text "One blue flower grows in the middle of the pan. It does not know it is impossible.")
  (add-placement :withered 0.0 -184.0)

  (add-quest :id :salt-walk :title "Walk the Salt Flats" :side t
             :done (lambda (world solved) (declare (ignore solved)) (world-flag world (list :visited :salt-flats)))
             :at '(0.0 -168.0)
             :text "South of the Hollow, between the Barrens and the Marsh, lies a white pan the maps do not mention. Walk onto it."))
