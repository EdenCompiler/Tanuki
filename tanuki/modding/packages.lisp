;;;; packages.lisp — the modular public API, declared once.
(in-package :tanuki)

(eval-when (:compile-toplevel :load-toplevel :execute)
  (defparameter *modelling-prefixes* '("GEO-" "MESH-" "SOLID-" "SHAPE-" "PATH-" "PAINT-" "FIELD-" "TEX-" "TEXTURE-" "SURFACE-" "VERTEX-" "FX-" "JOINT-POSE-")
    "Every Leaf function that starts like this is part of the modelling vocabulary a mod may use: the atelier (geo- generators and mesh-
modifiers), solids, outlines, painting, the texture DSL and surfaces. They are all pure.")
  (defparameter *modelling-extras*
    '("FORGE" "PROFILE-CURVE" "LOFT-SECTION" "MAKE-SURFACE" "MAKE-SOLID" "MAKE-TEXTURE-SPEC" "NOISE3" "FBM3" "WORLEY3" "TILE-NOISE" "TILE-FBM" "TILE-WORLEY" "RIBBON-MESH" "EDGE-RAMP" "ARC-LENGTH-SAMPLER" "MAKE-MOTION-TRACK" "SAMPLE-MOTION-TRACK" "MOTION-TRACK-DURATION" "MAKE-JOINT-POSE" "MAKE-SKELETON" "SKELETON-REST-POSE" "SKELETON-JOINT-INDEX" "SKELETON-WORLD-MATRICES" "SKELETON-SKIN-MATRICES" "SKELETON-SOCKET-MATRIX" "SKELETON-BIND-MESH" "MAKE-ANIMATION-CLIP" "SAMPLE-ANIMATION-CLIP" "BLEND-SKELETON-POSES" "CROSSFADE-ANIMATION" "BAKE-SKIN-CLIP" "MAKE-MESH-MORPH-TARGET")
    "The modelling names that do not start with one of the prefixes.")
  (defun modelling-vocabulary ()
    "PURE (given the loaded Leaf): the names, as strings, of Leaf's modelling vocabulary."
    (let ((names '()))
      (do-external-symbols (symbol :leaf)
        (let ((name (symbol-name symbol)))
          (when (or (member name *modelling-extras* :test #'string=)
                    (some (lambda (prefix) (eql 0 (search prefix name))) *modelling-prefixes*))
            (push name names))))
      (sort names #'string<))))

(eval-when (:compile-toplevel :load-toplevel :execute)
  (defparameter *mod-api-layout*
    '(
      (:content (:tanuki define-mod add-word add-noun add-shrine add-effect add-hook add-model add-mesh add-surface compose-installers grant-words mod-api-version mod-id mod-state-key add-translation registry-mod-metadata) )
      (:spells (:tanuki word-lambda reply group-nouns affect-word stone-mover ink-cost glyph-fail make-ref ref-id ref-p leaf-value-p value-text listify resolve-targets spell-ctx-world spell-ctx-registry spell-ctx-caster-pos spell-ctx-caster-yaw spell-ctx-range form-tokens make-play define-spell define-noun paid-reply magic-rank magic-budget mod-read-field mod-draft-field mod-commit-field) )
      (:world (:tanuki entity-id entity-kind entity-pos entity-prop entity-ref world-entity world-entity-list world-of-kind world-in-reach xz-distance world-flag world-hero world-clock moon-phase moon-light moon-name regions-visited weather-at weather-label hero-hp hero-max-hp hero-ink hero-max-ink hero-mon hero-praise hero-might hero-rice hero-pots hero-with effect-set effect-move effect-note effect-flag effect-gain effect-spend effect-story effect-spawn effect-remove effect-ward effect-damage) )
      (:quests (:tanuki all-have all-stones-home and-goals shrine-id shrine-pos shrine-title shrine-done-p add-story add-npc add-offer add-fragment add-quest add-placement add-region add-achievement rings-cleared charted-fraction world-found world-kills) )
      (:combat (:tanuki add-foe add-encounter foe-nouns foe-word self-word fx-patch fx-phase direction-to foe-phase phase-age add-rival add-duelist make-duel-move resolve-move duelist-brain aim-on-player aim-on-self aim-along aim-behind hit-at burst-here rival-parts rival-walk foe-xz arena-clamp rotate-xz glow-part foe-spawn-effect difficulty-factor burning-p marked-p living-foes wet-p icebound-p) )
      (:training (:tanuki add-lesson make-lesson-step game-world game-hero game-mode game-solved game-player game-tab player-pos practice-thing practice-things grove-distance fixed-point point-of draft-tokens tally tally-grew-p lantern-lit-p library) )
      (:vfx (:tanuki add-vfx fx-vfx world-flourish vfx-kind vfx-x vfx-z vfx-lift vfx-to-x vfx-to-z vfx-to-lift vfx-size vfx-life vfx-hue vfx-text vfx-origin vfx-target lens-point lens-ground lens-project hue-rgb hue-tint item-inst item-spray item-label fade-out ease-out at-scale segment-matrix strand-matrix aim-rotation shell-inst ribbon-inst) (:leaf make-emitter) )
      (:physics (:tanuki physics-laws-of physics-momentum-of physics-scale active-weaves weave-by-id weave-contains-p weave-vector weave-element body-mass body-momentum body-origin bodies-of world-body-p air-state air-baseline air-vortex-active-p ground-doses entity-dose dose-hue terrain-height terrain-region) (:leaf sweep-disc-slide ray-aabb-hit make-spatial-entry make-spatial-grid spatial-grid-query spatial-grid-circle-query segment-circle-candidates screen-relative-size select-screen-lod) )
      (:math (:leaf v3 v3-x v3-y v3-z v3+ v3- v3-lerp v3-len v4 rgb rgba hsv->rgb hex-color smoothstep lerpf clampf pulse +pi+ +tau+ v3* saturate unit-float hash2 v3-dot mat4-transform-point quat-identity mat4-trs mat4-scaling mat4-translation mat4-rotation-x mat4-rotation-y mat4-rotation-z mat4-mul) )
      (:models (:leaf define-model lathe-mesh tube-mesh pillow-mesh make-capsule-mesh make-sphere-mesh mesh-transform mesh-mirror mesh-deform mesh-displace mesh-smooth-normals mesh-flat-normals mesh-subdivide bend-deformer twist-deformer taper-deformer make-model-part make-draw-inst) )
      ))
  (defun public-api-symbols (module)
    (remove-duplicates
     (append (loop for (source . names) in (cdr (assoc module *mod-api-layout*))
                   append (loop for name in names
                                for symbol = (find-symbol (symbol-name name) source)
                                collect (or symbol (error "Missing API symbol ~A/~A" source name))))
             (when (eq module :models)
               (mapcar (lambda (name) (find-symbol name :leaf)) (modelling-vocabulary))))
     :test #'eq))
  (defun install-mod-api-packages ()
    (let ((umbrella (or (find-package :tanuki-api) (make-package :tanuki-api :use nil))))
      (dolist (entry *mod-api-layout*)
        (let* ((name (format nil "TANUKI-API/~A" (symbol-name (car entry))))
               (p (or (find-package name) (make-package name :use nil)))
               (symbols (public-api-symbols (car entry))))
          (import symbols p) (export symbols p)
          (import symbols umbrella) (export symbols umbrella)))
      umbrella))
  (install-mod-api-packages))

(defun mod-api-modules () (mapcar #'car *mod-api-layout*))
(defun mod-api-module-symbols (module)
  (sort (mapcar #'symbol-name (public-api-symbols module)) #'string<))

(defun api-symbol-p (symbol)
  (multiple-value-bind (found status) (find-symbol (symbol-name symbol) :tanuki-api)
    (and (eq found symbol) (eq status :external))))
