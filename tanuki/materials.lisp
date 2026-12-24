;;;; materials.lisp — the game's own textures and surfaces.
;;;;
;;;; Models name a surface with `:surface :fur`; the table below is what those names mean. Everything here is a function of nothing:
;;;; the textures are TEXTURE-SPECs (fields baked on the GPU the first time they are drawn) and the surfaces are plain records, so a mod can
;;;; add its own with ADD-SURFACE and use the same FIELD-* and TEX-* vocabulary to paint them.

(in-package :tanuki)

;;; --- Textures -------------------------------------------------------------------------------------------------------------------

(defparameter +bark-height+
  (field-warp (field-stripes 11 0 :duty 0.55 :softness 0.45) (field-fbm 6 :octaves 3 :seed 5) 0.35)
  "Deep furrows running up the trunk, wandering a little.")

(defparameter +bark-albedo+
  (texture-colour :bark-albedo 128
                  (tex-tint (tex-ramp (field-add (field-mul +bark-height+ 0.8) (field-mul (field-fbm 10 :seed 9) 0.2))
                                      (list (list 0.0 (rgb 0.34 0.26 0.20)) (list 0.55 (rgb 0.78 0.68 0.58)) (list 1.0 (rgb 1.0 0.94 0.86))))
                            (field-remap (field-fbm 3 :octaves 2 :seed 2) 0.8 1.0))))
(defparameter +bark-normal+ (texture-normal :bark-normal 128 +bark-height+ :strength 3.0))

(defparameter +stone-height+ (field-add (field-mul (field-cells 5 :seed 4) 0.55) (field-mul (field-fbm 7 :octaves 4 :seed 6) 0.45)))
(defparameter +stone-albedo+
  (texture-colour :stone-albedo 128
                  (tex-ramp (field-fbm 5 :octaves 4 :seed 8) (list (list 0.0 (rgb 0.62 0.62 0.64)) (list 0.5 (rgb 0.86 0.85 0.84)) (list 1.0 (rgb 1.0 0.98 0.96))))))
(defparameter +stone-normal+ (texture-normal :stone-normal 128 +stone-height+ :strength 2.5))

(defparameter +weave-height+ (field-mul (field-wave 12 0) (field-wave 0 12)))
(defparameter +weave-normal+ (texture-normal :weave-normal 64 +weave-height+ :strength 1.6))

(defparameter +paper-albedo+
  (texture-colour :paper-albedo 128
                  (tex-tint (tex-solid (rgb 1.0 0.97 0.9))
                            (field-add (field-remap (field-fbm 14 :octaves 3 :seed 12) 0.84 1.0) (field-mul (field-stripes 0 9 :duty 0.12 :softness 0.2) -0.05)))))

(defparameter +tile-height+ (field-bricks 6 12 :mortar 0.05 :stagger 0.5 :seed 3 :variation 0.2))
(defparameter +tile-normal+ (texture-normal :tile-normal 128 +tile-height+ :strength 3.5))

;;; Tiled cel-animation material library: pigment and deep seams baked from
;;; procedural fields, projected in model meters rather than stretched UVs.
(defparameter +illustrated-wood+
  (texture-colour :brushwood 256 (tex-illustrated (field-wood-planks :boards 6 :seed 11)
      :shadow (rgb .31 .22 .18) :middle (rgb .81 .65 .49) :light (rgb 1 .96 .80))))
(defparameter +illustrated-plaster+
  (texture-colour :limewash 256 (tex-illustrated (field-plaster-pigment :seed 43)
      :shadow (rgb .68 .63 .59) :middle (rgb .88 .85 .75) :light (rgb 1 .99 .92))))
(defparameter +illustrated-brick+
  (texture-colour :painted-bricks 256
    (tex-illustrated (field-mul (field-bricks 6 12 :mortar .028 :seed 42 :variation .26)
                                 (field-remap (field-brush-wash :seed 9) .76 1.05))
      :shadow (rgb .34 .28 .32) :middle (rgb .75 .59 .49) :light (rgb 1 .93 .82))))
(defparameter +illustrated-shingles+
  (texture-colour :painted-shingles 256 (tex-illustrated (field-roof-shingles :columns 7 :rows 10 :seed 25)
      :shadow (rgb .29 .23 .33) :middle (rgb .75 .63 .72) :light (rgb 1 .96 .90))))
(defparameter +illustrated-thatch+
  (texture-colour :painted-thatch 256 (tex-illustrated (field-wood-planks :boards 19 :seed 91)
      :shadow (rgb .46 .28 .14) :middle (rgb .84 .68 .42) :light (rgb 1 .96 .70))))
(defparameter +illustrated-stone+
  (texture-colour :painted-stones 256 (tex-illustrated (field-mul (field-bricks 4 8 :mortar .026 :seed 11 :variation .24)
                                               (field-remap (field-brush-wash :seed 51) .80 1.02))
      :shadow (rgb .38 .33 .42) :middle (rgb .77 .75 .73) :light (rgb 1 .98 .88))))
(defparameter +illustrated-cloth+
  (texture-colour :painted-cloth 128 (tex-illustrated (field-brush-wash :seed 88)
      :shadow (rgb .59 .49 .51) :middle (rgb .83 .76 .72) :light (rgb 1 .96 .90))))
(defparameter +road-earth-height+
  (field-mix (field-fbm 17 :seed 221) (field-invert (field-cells 31 :seed 37)) .28f0))
(defparameter +road-cobble-height+
  (field-warp (field-bricks 6 10 :mortar .055f0 :seed 46 :variation .12f0)
              (field-fbm 5 :seed 43) .07f0))
(defparameter +road-earth-map+
  (texture-colour :road-earth-pigment 256
    (tex-illustrated +road-earth-height+ :shadow (rgb .57 .40 .28)
      :middle (rgb .83 .72 .58) :light (rgb .98 .92 .77))))
(defparameter +road-stone-map+
  (texture-colour :road-stone-pigment 256
    (tex-illustrated +road-cobble-height+ :shadow (rgb .29 .25 .25)
      :middle (rgb .75 .69 .60) :light (rgb 1 .96 .82))))
(defparameter +road-straw-height+
  (field-mix (field-wood-planks :boards 35 :seed 19) (field-fbm 27 :seed 83) .36f0))
(defparameter +road-straw-map+
  (texture-colour :road-straw-pigment 256
    (tex-illustrated +road-straw-height+ :shadow (rgb .43 .31 .14)
      :middle (rgb .80 .65 .31) :light (rgb .97 .87 .54))))
(defun road-material (name albedo height scale strength)
  (make-surface :name name :style :illustration :roughness .97f0 :outline 0f0
                :albedo-map albedo :map-projection :triplanar :map-scale scale :map-strength .95f0
                :normal-map (texture-normal (intern (format nil "~A-NORMAL" name) :keyword) 256 height :strength strength)
                :normal-strength .7f0))

(defun inked-material (name map scale &optional (strength .92f0))
  (make-surface :name name :style :illustration :roughness .91f0 :specular 0f0
                :outline .66f0 :rim 0f0 :albedo-map map :map-scale scale
                :map-projection :triplanar :map-strength strength))

;;; --- Surfaces -------------------------------------------------------------------------------------------------------------------

(defun painted-valley-surface (surface)
  "The built-in world materials become illustrated pigments; luminous and
metallic accents keep their special shading. Mod-added materials are untouched."
  (if (member (surface-name surface)
              '(:matte :fur :fur-soft :fur-pale :skin :eye :nose :cloth :glaze
                :vermilion :timber :bark :leaf :stone :moss :straw :paper
                :bone :marble :wax :ink :silk :plastic :tile :storybook-default))
      (surface-with surface :style :illustration :bump 0.0 :normal-map nil
                            :pattern-amount (* (if (eq (surface-name surface) :tile) 0.70 0.24) (surface-pattern-amount surface))
                            :specular 0.0 :rim 0.0 :fuzz 0.0 :reflection 0.0)
      surface))

(defun game-surface-table ()
  "PURE. The materials the game's own models name with :surface."
  (apply #'surface-table (mapcar #'painted-valley-surface (list
   (surface-preset :matte :name :storybook-default :style :illustration)
   ;; the tanuki's coat: dense, a little streaky, soft at the edges
   (surface-preset :fur :pattern-colour (v4 0.04 0.025 0.025 1))
   (surface-preset :matte :name :tanuki-coat :pattern :none :bump 0 :rim 0 :specular 0 :style :illustration :outline 0.95)
   (surface-preset :matte :name :tanuki-limb :pattern :none :bump 0 :rim 0 :specular 0 :style :illustration :outline 0.45)
   (surface-preset :glass :name :tanuki-eye :roughness 0.32 :specular 0.28 :reflection 0.10 :rim 0 :outline 0.2 :style :smooth)
   (surface-preset :fur :name :fur-soft :pattern :none :bump 0 :fuzz 1.0 :rim 1.5)
   (surface-preset :fur :name :fur-pale :pattern-colour (v4 0.55 0.42 0.3 1) :pattern-amount 0.15 :fuzz 0.45)
   (surface-preset :skin :name :nose :roughness 0.1 :specular 1.0 :reflection 0.25 :fuzz 0 :translucency 0 :style :smooth)
   (surface-preset :glass :name :eye :roughness 0.04 :specular 1.0 :reflection 0.5 :rim 0 :outline 0.3)
   (inked-material :cloth +illustrated-cloth+ .72f0 .75f0)
   (surface-preset :lacquer :name :glaze :roughness 0.12 :specular 1.0 :reflection 0.3)
   (surface-preset :lacquer :name :vermilion :roughness 0.22 :specular 0.8 :reflection 0.2 :rim 0.8)
   (inked-material :timber +illustrated-wood+ .45f0)
   (surface-preset :wood :name :bark :roughness 0.95 :pattern :none :bump 0 :albedo-map +bark-albedo+ :normal-map +bark-normal+ :map-scale 2 :normal-strength 1.2)
   (surface-preset :leaf :pattern :noise :pattern-scale 5 :pattern-amount 0.25 :pattern-colour (v4 0.05 0.22 0.08 1))
   (inked-material :stone +illustrated-stone+ .40f0)
   (surface-preset :moss :pattern-colour (v4 0.08 0.2 0.06 1))
   (inked-material :straw +illustrated-thatch+ .37f0)
   (surface-preset :paper :albedo-map +paper-albedo+ :map-scale 2 :pattern :none :translucency 0.3 :specular 0.1)
   (surface-preset :iron)
   (surface-preset :gold)
   (surface-preset :bronze)
   (surface-preset :bone)
   (surface-preset :ice)
   (surface-preset :marble)
   (surface-preset :jade)
   (surface-preset :wax)
   (surface-preset :ink)
   (surface-preset :silk)
   (surface-preset :plastic)
   (surface-preset :matte)
   (road-material :straw-road +road-straw-map+ +road-straw-height+ .48f0 1.25f0)
   (road-material :glyph-paving +road-stone-map+ +road-cobble-height+ .28f0 1.6f0)
   (road-material :forge-paving +road-stone-map+ +road-cobble-height+ .42f0 2.5f0)
   (road-material :frost-paving +road-stone-map+ +road-cobble-height+ .22f0 1.7f0)
   (inked-material :terracotta-road +illustrated-brick+ .35f0)
   (road-material :earth-road +road-earth-map+ +road-earth-height+ .70f0 1.5f0)
   (road-material :cobble +road-stone-map+ +road-cobble-height+ .37f0 2.2f0)
   (road-material :stone-road +road-stone-map+ +road-cobble-height+ .30f0 1.8f0)
   (inked-material :boardwalk +illustrated-wood+ .48f0)
   (inked-material :painted-plaster +illustrated-plaster+ .35f0 .82f0)
   (inked-material :painted-brick +illustrated-brick+ .42f0)
   (inked-material :painted-shingles +illustrated-shingles+ .44f0)
   (inked-material :painted-thatch +illustrated-thatch+ .30f0)
   (inked-material :painted-slate +illustrated-shingles+ .62f0)
   (inked-material :painted-cutstone +illustrated-stone+ .37f0)
   (surface-preset :brick :name :tile :albedo-map nil :normal-map nil :map-scale 2 :pattern :inlay :pattern-colour (rgb 0.18 0.12 0.23) :pattern-amount 0.95 :bump 0)))))
