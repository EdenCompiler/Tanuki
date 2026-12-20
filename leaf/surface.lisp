;;;; surface.lisp — LAYER 3: how a skin answers to light.
;;;;
;;;; A SURFACE is plain immutable data describing a material, the way a three.js MeshStandardMaterial does, in a vocabulary that suits
;;;; the game's woodblock-print look. A batch (frame.lisp) names one; the toon shader reads it:
;;;;
;;;;   colour      comes from the instance colour times the colour painted on the mesh's vertices (painting.lisp), times the ALBEDO map
;;;;   roughness   0 mirror .. 1 chalk: the size of the highlight        metalness   0 lacquer, wood, skin .. 1 metal
;;;;   specular    brightness of the highlight (0 = none, the plain toon look; metals want 1)        reflection  how much sky shows in it (metals always show some)
;;;;   rim         strength of the moonlit edge (1 = the old look, 0 = none)
;;;;   fuzz        a soft velvety sheen at grazing angles: fur, felt, moss, peach skin
;;;;   translucency  light shining through thin things: leaves, paper, ears
;;;;   pattern     a procedural pattern in the object's own space (it moves with the object, needs no UV map): :noise :stripes :spots :scales :wood
;;;;               :weave :bricks :marble :fur :checker :grain :hatch, drawn in PATTERN-COLOUR at PATTERN-AMOUNT, PATTERN-SCALE repeats per unit,
;;;;               and BUMP makes its relief catch the light
;;;;   maps        ALBEDO-MAP, NORMAL-MAP and ORM-MAP (occlusion, roughness, metalness) TEXTURE-SPECs (texture.lisp), tiled MAP-SCALE times over the mesh's UVs
;;;;   style       :toon (the banded look) or :smooth (continuous shading, for things that should read as realistic)
;;;;   outline     multiplier on the ink outline of the batch (0 removes it)
;;;;
;;;; SURFACE-PRESET names ready-made ones (:gold :wood :stone :cloth :fur ...), and SURFACE-WITH changes any field of one.

(in-package :leaf)

(export-api +surface-patterns+ surface-pattern-id surface-uniforms surface-textures default-surface surface-preset surface-presets surface-table)

(define-record surface (:export t)
  "A material. See the file header for what every field does."
  (name :default)
  (style :toon)
  (roughness 0.65f0) (metalness 0f0) (specular 0f0)
  (reflection 0f0) (rim 1f0) (fuzz 0f0) (translucency 0f0)
  (pattern :none) (pattern-scale 4f0) (pattern-amount 0.5f0)
  (pattern-colour (v4 0 0 0 1)) (bump 0f0)
  (albedo-map nil) (normal-map nil) (orm-map nil) (map-scale 1f0) (normal-strength 1f0)
  (outline 1f0)
  (map-projection :uv) (map-strength 1f0))

(defparameter +surface-patterns+ '(:none :noise :stripes :spots :scales :wood :weave :bricks :marble :fur :checker :grain :hatch :inlay)
  "The procedural patterns the toon shader knows, by number.")

(defun surface-pattern-id (pattern)
  (or (position pattern +surface-patterns+) (error "unknown surface pattern ~S (try one of ~S)" pattern +surface-patterns+)))

(defun default-surface () "The surface a batch has when it names none: the game's original matte toon look." (load-time-value (make-surface :name :default)))

(defun surface-uniforms (surface)
  "PURE: the shader uniforms for SURFACE, as a property list the renderer hands to SET-UNIFORMS. (Numbers may be given as integers.)"
  (let ((s (or surface (default-surface))))
    (flet ((v (a b c d) (v4 (float a 1f0) (float b 1f0) (float c 1f0) (float d 1f0))) (flag (x) (if x 1f0 0f0)))
      (list :surf-a (v (surface-roughness s) (surface-metalness s) (surface-specular s) (surface-rim s))
            :surf-b (v (surface-fuzz s) (case (surface-style s) (:illustration 2f0) (:smooth 1f0) (t 0f0)) (surface-translucency s) (surface-reflection s))
            :surf-p (v (surface-pattern-id (surface-pattern s)) (surface-pattern-scale s) (surface-pattern-amount s) (surface-bump s))
            :surf-c (surface-pattern-colour s)
            :surf-m (v (surface-map-scale s) (surface-normal-strength s) (flag (surface-albedo-map s)) (flag (surface-normal-map s)))
            :surf-o (v (flag (surface-orm-map s)) (if (eq (surface-map-projection s) :triplanar) 1f0 0f0) (surface-map-strength s) 0)))))

(defun surface-textures (surface)
  "PURE: the texture maps SURFACE uses as a list of (unit spec): albedo on unit 3, normal on 4, orm on 5."
  (let ((s (or surface (default-surface))))
    (remove nil (list (and (surface-albedo-map s) (list 3 (surface-albedo-map s)))
                      (and (surface-normal-map s) (list 4 (surface-normal-map s)))
                      (and (surface-orm-map s) (list 5 (surface-orm-map s)))))))

(defun surface-table (&rest surfaces)
  "A pmap from each surface's name to the surface: what MODEL-PARTS->BATCHES looks :surface names up in."
  (fold (lambda (table s) (pmap-put table (surface-name s) s)) (pmap-empty) surfaces))

;;; --- Presets ----------------------------------------------------------------------------------------------------------------------

(defun surface-presets ()
  "PURE: the preset table, name -> list of SURFACE fields."
  '((:matte      :roughness 0.9 :specular 0.05)
    (:plastic    :roughness 0.35 :specular 0.55 :style :smooth)
    (:lacquer    :roughness 0.18 :specular 0.9 :reflection 0.25 :rim 0.7)
    (:gold       :roughness 0.28 :metalness 1.0 :specular 1.0 :reflection 0.5 :style :smooth :rim 0.5)
    (:iron       :roughness 0.55 :metalness 1.0 :specular 0.8 :reflection 0.25 :style :smooth :pattern :grain :pattern-scale 2.5 :pattern-amount 0.25 :bump 0.15)
    (:bronze     :roughness 0.4 :metalness 0.9 :specular 0.9 :reflection 0.35 :pattern :noise :pattern-scale 3 :pattern-amount 0.35 :bump 0.2)
    (:wood       :roughness 0.7 :specular 0.12 :pattern :wood :pattern-scale 3.5 :pattern-amount 0.55 :bump 0.18)
    (:stone      :roughness 0.85 :specular 0.08 :pattern :grain :pattern-scale 2 :pattern-amount 0.3 :bump 0.3)
    (:cobble     :roughness 0.9 :specular 0.05 :pattern :scales :pattern-scale 2.5 :pattern-amount 0.5 :bump -0.8)
    (:brick      :roughness 0.9 :specular 0.05 :pattern :bricks :pattern-scale 3 :pattern-amount 0.8 :bump -0.6)
    (:marble     :roughness 0.25 :specular 0.6 :reflection 0.15 :pattern :marble :pattern-scale 2 :pattern-amount 0.55 :style :smooth)
    (:cloth      :roughness 0.95 :specular 0 :fuzz 0.35 :pattern :weave :pattern-scale 9 :pattern-amount 0.15 :bump 0.12)
    (:silk       :roughness 0.35 :specular 0.5 :fuzz 0.25 :style :smooth :rim 0.7)
    (:fur        :roughness 1.0 :specular 0 :fuzz 0.4 :pattern :fur :pattern-scale 9 :pattern-amount 0.25 :bump 0.3 :rim 1.2)
    (:leaf       :roughness 0.6 :specular 0.2 :translucency 0.7 :fuzz 0.1)
    (:paper      :roughness 0.95 :specular 0 :translucency 0.9 :pattern :grain :pattern-scale 8 :pattern-amount 0.15 :outline 0.6)
    (:jade       :roughness 0.2 :specular 0.7 :translucency 0.5 :reflection 0.2 :style :smooth)
    (:bone       :roughness 0.55 :specular 0.2 :pattern :grain :pattern-scale 6 :pattern-amount 0.15)
    (:skin       :roughness 0.6 :specular 0.2 :fuzz 0.25 :translucency 0.25)
    (:wax        :roughness 0.5 :specular 0.3 :translucency 0.8 :style :smooth)
    (:moss       :roughness 1.0 :specular 0 :fuzz 0.6 :pattern :noise :pattern-scale 12 :pattern-amount 0.4 :bump 0.4)
    (:ice        :roughness 0.1 :specular 1.0 :reflection 0.45 :translucency 0.4 :style :smooth)
    (:glass      :roughness 0.05 :specular 1.0 :reflection 0.6 :style :smooth :rim 1.6 :outline 0.4)
    (:ink        :roughness 0.3 :specular 0.4 :reflection 0.1 :pattern :hatch :pattern-scale 5 :pattern-amount 0.12)))

(defun surface-preset (name &rest overrides)
  "A named material from SURFACE-PRESETS, its fields overridden by OVERRIDES: (surface-preset :wood :pattern-colour (rgb .2 .1 .05) :bump .4).
The surface takes the preset's name unless you give a :name."
  (let ((fields (cdr (or (assoc name (surface-presets)) (error "unknown surface preset ~S (try one of ~S)" name (mapcar #'first (surface-presets)))))))
    (apply #'make-surface                                     ; the leftmost value of a repeated keyword wins, so overrides come first
           (append overrides (list :name name) (loop for (k v) on fields by #'cddr append (list k v))))))
