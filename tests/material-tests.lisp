;;;; Tests for the material layer: texture fields and baking, surfaces and presets, and the model DSL's :surface and EACH.

(in-package :leaf-tests)

;;; --- Texture fields -------------------------------------------------------------------------------------------------

(deftest fields-combine
  (let ((one (field-constant 1)) (half (field-constant .5)))
    (check-approx 1.5 (funcall (field-add one half) 0 0)) (check-approx .5 (funcall (field-mul one half) 0 0))
    (check-approx .5 (funcall (field-invert half) 0 0)) (check-approx .75 (funcall (field-mix one half .5) 0 0))
    (check-approx 1 (funcall (field-max one half) 0 0)) (check-approx .5 (funcall (field-min one half) 0 0))
    (check-approx 2 (funcall (field-remap one 1 2) 0 0)) (check-approx 7 (funcall (field-map #'+ one (field-constant 6)) 0 0))
    (check-approx 1 (funcall (field-smooth (field-constant .9) .2 .8) 0 0)) (check-approx 0 (funcall (field-smooth (field-constant .1) .2 .8) 0 0))
    (check-approx .5 (funcall (field-contrast (field-constant .5) 3) 0 0))
    (check (> (funcall (field-contrast (field-constant .7) 3) 0 0) .9))
    (check-approx 1 (funcall (field-ridged (field-constant .5)) 0 0)) (check-approx 0 (funcall (field-ridged (field-constant 1)) 0 0))))

(deftest patterned-fields
  (let ((checker (field-checker 4 4)))
    (check-approx 1 (funcall checker .1 .1)) (check-approx 0 (funcall checker .3 .1)) (check-approx 1 (funcall checker .3 .3)))
  (let ((bands (field-stripes 4 0 :duty .5 :softness .02)))
    (check (> (funcall bands .0625 0) .95) "inside the band") (check (< (funcall bands .1875 0) .05) "between bands")
    (check-approx (funcall bands .0625 .7) (funcall bands .0625 0) 1f-4))
  (let ((bricks (field-bricks 4 8 :mortar .06)))
    (check (< (funcall bricks 0.0 0.0625) .05) "the mortar line between courses")
    (check (> (funcall bricks .125 .0625) .4) "the middle of a brick"))
  (check-approx (funcall (field-gradient :u) .3 .9) .3) (check-approx (funcall (field-gradient :v) .3 .9) .9)
  (let ((warped (field-warp (field-gradient :u) (field-noise 4) .5)))
    (check (/= (funcall warped .3 .3) .3) "warping moves the lookup"))
  (check-approx (funcall (field-shift (field-gradient :u) .25 0) .5 0) .75)
  (check-approx (funcall (field-tile (field-gradient :u) 2 1) .25 0) .5)
  (dolist (f (list (field-noise 4) (field-fbm 4) (field-cells 4)))
    (dolist (u '(.05 .4 .93)) (check (<= -.01 (funcall f u .31) 1.01)))))

(deftest colour-fields
  (let ((ramp (tex-ramp (field-gradient :u) (list (list 0 (rgb 0 0 0)) (list 1 (rgb 1 1 1))))))
    (check-approx .25 (funcall ramp .25 0)) (check-approx 0 (funcall ramp -1 0)) (check-approx 1 (funcall ramp 2 0)))
  (multiple-value-bind (r g b a) (funcall (tex-mix (tex-solid (rgb 1 0 0)) (tex-solid (rgb 0 0 1)) (field-constant .25)) 0 0)
    (check-approx .75 r) (check-approx 0 g) (check-approx .25 b) (check-approx 1 a))
  (multiple-value-bind (r g b) (funcall (tex-tint (tex-solid (rgb 1 .5 0)) (field-constant .5)) 0 0) (check-approx .5 r) (check-approx .25 g) (check-approx 0 b)))

;;; --- Baking ------------------------------------------------------------------------------------------------------------------

(defun pixel (bytes width x y) (let ((o (* 4 (+ x (* y width))))) (list (aref bytes o) (aref bytes (+ o 1)) (aref bytes (+ o 2)) (aref bytes (+ o 3)))))

(deftest textures-bake-to-rgba-bytes
  (let* ((spec (texture-colour :flat '(8 4) (tex-solid (rgb 1 0 .5)))) (bytes (render-texture-spec spec)))
    (check= 8 (texture-spec-width spec)) (check= 4 (texture-spec-height spec)) (check (eq :flat (texture-spec-key spec)))
    (check= (* 8 4 4) (length bytes)) (check= '(255 0 128 255) (pixel bytes 8 3 2)))
  (let ((ramp (render-texture-spec (texture-colour :ramp 16 (tex-ramp (field-gradient :u) (list (list 0 (rgb 0 0 0)) (list 1 (rgb 1 1 1))))))))
    (check (< (first (pixel ramp 16 0 5)) (first (pixel ramp 16 8 5)) (first (pixel ramp 16 15 5))) "left dark, right light")))

(deftest baked-noise-tiles-without-a-seam
  (let* ((n 64) (bytes (render-texture-spec (texture-colour :cloud n (tex-tint (tex-solid (rgb 1 1 1)) (field-fbm 4 :octaves 3)))))
         (seam 0) (inner 0))
    (dotimes (y n)
      (incf seam (abs (- (first (pixel bytes n 0 y)) (first (pixel bytes n (1- n) y)))))
      (incf inner (abs (- (first (pixel bytes n 31 y)) (first (pixel bytes n 32 y))))))
    (check (< seam (* 2 (max inner 1))) (format nil "the wrap-around edge differs no more than any other (~A vs ~A)" seam inner))))

(deftest normal-maps-lean-with-the-slope
  (let ((flat (render-texture-spec (texture-normal :flat-n 16 (field-constant .5)))))
    (check= '(128 128 255 255) (pixel flat 16 5 5)))
  (let* ((ramp (render-texture-spec (texture-normal :ramp-n 16 (field-gradient :u) :strength 2))) (p (pixel ramp 16 8 8)))
    (check (< (first p) 120) "rising to the right leans the normal left") (check (< (abs (- (second p) 128)) 3)) (check (> (third p) 200)))
  (let* ((ramp (render-texture-spec (texture-normal :ramp-v 16 (field-gradient :v)))) (p (pixel ramp 16 8 8)))
    (check (< (second p) 124) "rising in v leans the normal down in v")))

(deftest orm-packs-three-fields
  (let ((p (pixel (render-texture-spec (texture-orm :orm 4 :occlusion 1 :roughness .5 :metalness (field-constant 1))) 4 1 1)))
    (check= '(255 128 255 255) p)))

;;; --- Surfaces --------------------------------------------------------------------------------------------------------------

(deftest surfaces-become-uniforms
  (let* ((gold (surface-preset :gold)) (u (surface-uniforms gold)))
    (check (eq :gold (surface-name gold))) (check-approx 1 (surface-metalness gold)) (check (eq :smooth (surface-style gold)))
    (check-approx 1 (v4-y (getf u :surf-a))) (check-approx 1 (v4-y (getf u :surf-b))))
  (let ((u (surface-uniforms (make-surface :pattern :marble :pattern-scale 3 :bump 1))))
    (check-approx (position :marble +surface-patterns+) (v4-x (getf u :surf-p))) (check-approx 3 (v4-y (getf u :surf-p))) (check-approx 1 (v4-w (getf u :surf-p))))
  (let ((plain (surface-uniforms nil)))
    (check-approx 0 (v4-x (getf plain :surf-p))) (check-approx 0 (v4-z (getf plain :surf-a))) (check-approx 1 (v4-w (getf plain :surf-a)))
    (check-approx 0 (v4-z (getf plain :surf-m)))))

(deftest surface-presets-and-overrides
  (dolist (entry (surface-presets))
    (let ((s (surface-preset (first entry)))) (check (eq (first entry) (surface-name s))) (check (<= 0 (surface-roughness s) 1)) (check (<= 0 (surface-metalness s) 1))
      (check (member (surface-pattern s) +surface-patterns+))))
  (let ((wood (surface-preset :wood :roughness 0.1 :name :polished)))
    (check-approx 0.1 (surface-roughness wood)) (check (eq :polished (surface-name wood))) (check (eq :wood (surface-pattern wood))))
  (check-error (surface-preset :unobtainium))
  (check-error (surface-pattern-id :plaid))
  (let ((s (surface-with (surface-preset :gold) :metalness .5))) (check-approx .5 (surface-metalness s)) (check (eq :gold (surface-name s)))))

(deftest surface-textures-go-on-their-units
  (let* ((a (texture-colour :a 4 (tex-solid (rgb 1 1 1)))) (n (texture-normal :n 4 (field-constant 0))) (o (texture-orm :o 4))
         (entries (surface-textures (make-surface :albedo-map a :normal-map n :orm-map o))))
    (check= '(3 4 5) (mapcar #'first entries)) (check (eq a (second (first entries))))
    (check= nil (surface-textures (make-surface))) (check= nil (surface-textures nil))
    (check= '(4) (mapcar #'first (surface-textures (make-surface :normal-map n))))))

;;; --- Model DSL: surfaces and EACH ------------------------------------------------------------------------------------------

(define-model test-flower (time)
  (part stem :mesh :cylinder :at (0 0 0) :scale (0.1 1 0.1) :surface :wood)
  (each (i 6)
    (part petal :parent stem :mesh :sphere :at ((* 0.5 (cos (* i 1.0471976))) 1 (* 0.5 (sin (* i 1.0471976)))) :scale (0.2 0.05 0.2) :surface :silk)))

(deftest each-repeats-parts-with-an-index
  (let* ((parts (test-flower (mat4-identity) 0.0)))
    (check= 7 (length parts))
    (let ((petals (rest parts)))
      (dolist (p petals)
        (let ((c (mat4-position (draw-inst-matrix (model-part-inst p))))) (check-approx .5 (sqrt (+ (* (v3-x c) (v3-x c)) (* (v3-z c) (v3-z c)))) 1f-3) (check-approx 1 (v3-y c) 1f-3)))
      (check (> (abs (- (v3-x (mat4-position (draw-inst-matrix (model-part-inst (first petals)))))
                        (v3-x (mat4-position (draw-inst-matrix (model-part-inst (fourth petals))))))) .9) "opposite petals"))))

(deftest parts-group-by-surface
  (let* ((parts (test-flower (mat4-identity) 0.0)) (table (surface-table (surface-preset :wood) (surface-preset :silk)))
         (batches (model-parts->batches :flower (unit-mesh-catalogue) parts :surfaces table)))
    (check= 2 (length batches))
    (let ((petals (find :sphere batches :key (lambda (b) (mesh-data-key (batch-mesh b))))))
      (check (eq :silk (surface-name (batch-surface petals)))) (check= 6 (batch-count petals)))
    (let ((stem (find :cylinder batches :key (lambda (b) (mesh-data-key (batch-mesh b)))))) (check (eq :wood (surface-name (batch-surface stem))))))
  (let ((plain (model-parts->batches :flower (unit-mesh-catalogue) (test-flower (mat4-identity) 0.0))))
    (check (every (lambda (b) (null (batch-surface b))) plain) "no table, no surfaces"))
  (let ((same (model-parts->batches :x (unit-mesh-catalogue)
                                    (list (make-model-part :mesh :sphere :inst (make-draw-inst) :surface :a) (make-model-part :mesh :sphere :inst (make-draw-inst) :surface :b)))))
    (check= 2 (length same))))

;;; --- The header clause (:surface NAME), the frame's capture and the screen-effect fields ------------------------------------------------

(define-model test-stool (time)
  (:surface :timber)
  (part seat :mesh :cylinder :at (0 0.5 0) :scale (0.4 0.05 0.4))                           ; takes the default
  (part leg :mesh :cylinder :at (0 0.25 0) :scale (0.05 0.25 0.05) :surface :iron)           ; its own
  (part glint :mesh :sphere :at (0 0.6 0) :scale (0.05 0.05 0.05) :material :glow))          ; lit parts are not painted with it

(deftest a-model-can-name-a-default-surface
  (let ((surfaces (mapcar #'model-part-surface (test-stool (mat4-identity) 0.0))))
    (check= '(:timber :iron nil) surfaces)))

(deftest frames-can-ask-to-be-captured-and-do-not-by-default
  (check (null (frame-capture (make-frame))))
  (check= "shot.png" (frame-capture (frame-with (make-frame) :capture "shot.png"))))

(deftest the-screen-effect-fields-start-neutral-and-are-settable
  (let ((p (make-postfx)))
    (check-approx 0.0 (postfx-aberration p)) (check-approx 0.0 (postfx-radial p)) (check-approx 0.0 (postfx-flash p))
    (let ((q (postfx-with p :aberration 0.01 :radial 0.02 :flash 0.5 :focus (v2 0.25 0.75) :shock (v4 0.5 0.5 0.3 0.02))))
      (check-approx 0.01 (postfx-aberration q)) (check-approx 0.02 (postfx-radial q)) (check-approx 0.5 (postfx-flash q))
      (check-approx 0.25 (v2-x (postfx-focus q))) (check-approx 0.3 (v4-z (postfx-shock q)))
      ;; the original is untouched
      (check-approx 0.0 (postfx-aberration p)))))

(deftest illustration-textures-tile-and-have-pigment-variation
  (dolist (f (list (field-brush-wash :seed 7) (field-wood-planks :seed 9)
                   (field-roof-shingles :seed 11) (field-plaster-pigment :seed 19)))
    (let ((samples nil))
      (dotimes (i 20)
        (let* ((u (/ i 20f0)) (v (/ (mod (* i 7) 19) 19f0)) (a (funcall f u v)))
          (push a samples)
          (check (<= 0f0 a 1f0))
          (check-approx a (funcall f (+ u 1f0) v) .0005f0)
          (check-approx a (funcall f u (+ v 1f0)) .0005f0)))
      (check (> (- (apply #'max samples) (apply #'min samples)) .05f0))))
  (let* ((spec (texture-colour :paint 32 (tex-illustrated (field-roof-shingles))))
         (pixels (render-texture-spec spec))
         (surface (make-surface :albedo-map spec :map-projection :triplanar :map-strength .72f0))
         (uniforms (surface-uniforms surface)))
    (check= (* 32 32 4) (length pixels))
    (check-approx 1f0 (v4-y (getf uniforms :surf-o)))
    (check-approx .72f0 (v4-z (getf uniforms :surf-o)))))

(deftest illustration-roof-volumes-have-valid-meshes
  (dolist (style '(:gable :gambrel :swept :barrel :shed :monitor))
    (let ((mesh (geo-profile-roof 5f0 7f0 2f0 style)))
      (check (null (mesh-problems mesh)))
      (check (getf (mesh-topology mesh) :watertight))
      (multiple-value-bind (lo hi) (mesh-bounds mesh)
        (check-approx 5f0 (- (v3-x hi) (v3-x lo)))
        (check-approx 7f0 (- (v3-z hi) (v3-z lo)))
        (check-approx 2f0 (- (v3-y hi) (v3-y lo))))))
  (dolist (style '(:bell :lotus :cap))
    (let ((mesh (geo-pavilion-roof style)))
      (check (null (mesh-problems mesh)))
      (check (> (mesh-triangle-count mesh) 100)))))
