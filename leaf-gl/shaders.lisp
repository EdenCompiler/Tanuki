;;;; shaders.lisp — every shader in the renderer, written in Leaf's s-expression GLSL DSL.
;;;;
;;;; Reusable pieces are CHUNKS ((include name) splices them in). The look is deliberately
;;;; "moonlit woodblock print": banded toon lighting, inked outlines, paper grain, and a
;;;; world that is ink-wash grey until the player's spells restore it.

(in-package :leaf-gl)

;;; ===== Shared chunks ==============================================================================

(define-glsl-chunk noise-chunk
  (uniform int render-tier) ;; 0 full, 1 performance, 2 low-end
  (defun saturate ((float x)) float (return (clamp x 0.0 1.0)))
  (defun hash11 ((float x)) float (return (fract (* (sin (* x 127.1)) 43758.5453))))
  (defun hash12 ((vec2 p)) float
    (let ((vec3 p3 (fract (* (.xyx p) 0.1031))))
      (incf p3 (dot p3 (+ (.yzx p3) 33.33)))
      (return (fract (* (+ (.x p3) (.y p3)) (.z p3))))))
  (defun vnoise ((vec2 p)) float
    (let ((vec2 i (floor p)) (vec2 f (fract p)))
      (setf f (* f f (- 3.0 (* 2.0 f))))
      (return (mix (mix (hash12 i) (hash12 (+ i (vec2 1.0 0.0))) (.x f))
                   (mix (hash12 (+ i (vec2 0.0 1.0))) (hash12 (+ i (vec2 1.0 1.0))) (.x f))
                   (.y f)))))
  (defun fbm2 ((vec2 p)) float
    (let ((float s 0.0) (float a 0.5))
      (for (i 0 4)
        (when (and (> render-tier 1) (>= i 2)) (break))
        (incf s (* a (vnoise p)))
        (setf p (+ (* p 2.03) 17.1))
        (setf a (* a 0.5)))
      (return (if (> render-tier 1) (* s 1.25) s)))))

(define-glsl-chunk fog-chunk
  (uniform vec3 camera-pos) (uniform vec3 fog-color) (uniform float fog-density)
  (uniform vec4 fog-layer)
  ;; Simpson integration of the clamped exponential height profile along the
  ;; sightline. Three inexpensive samples; unlike endpoint fog this respects
  ;; looking down from a ridge or up through valley mist.
  (defun fog-height ((float y)) float
    (return (exp (* (- (max (.y fog-layer) 0.0)) (max 0.0 (- y (.x fog-layer)))))))
  (defun apply-fog ((vec3 color) (vec3 world)) vec3
    (let ((float dist (distance world camera-pos))
          (float low (exp (* -0.05 (max 0.0 (- (.y world) -2.0)))))
          (float avg (/ (+ (fog-height (.y camera-pos))
                           (* 4.0 (fog-height (* 0.5 (+ (.y camera-pos) (.y world)))))
                           (fog-height (.y world))) 6.0)))
      (let ((float air (clamp (.z fog-layer) 0.0 1.0)))
        (let ((float density (mix (+ 0.35 (* 0.65 low)) (mix avg 1.0 air) (clamp (.w fog-layer) 0.0 1.0))))
          (return (mix color fog-color (- 1.0 (exp (- (* dist (max 0.0 fog-density) density)))))))))))

(define-glsl-chunk restore-chunk
  (uniform vec4 zones 16) (uniform int zone-count)
  ;; 0 = ink-blighted, 1 = restored. Each zone is (x y z current-radius); edges are ragged like ink bleed.
  (defun restoration ((vec3 p)) float
    (when (<= zone-count 0) (return 0.0))
    (let ((float r 0.0) (float ragged (* (- (if (> render-tier 1) (vnoise (* (.xz p) 0.3)) (fbm2 (* (.xz p) 0.3))) 0.5) 7.0)))
      (for (i 0 8)
        (when (>= i zone-count) (break))
        (let ((vec4 z (aref zones i))
              (float d (distance (.xz p) (.xz (aref zones i)))))
          (setf r (max r (* (- 1.0 (smoothstep (- (.w z) 4.0) (+ (.w z) ragged) d))
                            (smoothstep 0.0 1.5 (.w z)))))))
      (return (clamp r 0.0 1.0)))))

(define-glsl-chunk lighting-chunk
  (include fog-chunk)
  (uniform vec3 sun-dir) (uniform vec3 sun-color) (uniform vec3 ambient-color)
  (uniform sampler2d shadow-map) (uniform mat4 light-view-proj) (uniform float shadow-texel)
  (uniform int light-count) (uniform vec4 light-pos 8) (uniform vec4 light-col 8)

  (defun shadow-factor ((vec3 world) (vec3 n)) float
    (let ((vec4 lp (* light-view-proj (vec4 (+ world (* n 0.1)) 1.0))))
      (let ((vec3 sc (+ (* (.xyz lp) 0.5) 0.5)) (float sum 0.0))
        (when (or (< (.z sc) 0.0) (> (.z sc) 1.0) (< (.x sc) 0.0) (> (.x sc) 1.0) (< (.y sc) 0.0) (> (.y sc) 1.0))
          (return 1.0))
        ;; Low-end retains its small shadow map/culling but softens the
        ;; hard single-texel staircase with the same four comparison taps.
        (when (> render-tier 0)
          (for (x 0 2)
            (for (y 0 2)
              (incf sum (if (> (- (.z sc) 0.0016)
                               (.r (texture shadow-map (+ (.xy sc) (* (- (vec2 (float x) (float y)) 0.5) shadow-texel)))))
                            0.0 1.0))))
          (return (mix (* sum 0.25) 1.0 (smoothstep 0.43 0.49 (max (abs (- (.x sc) 0.5)) (abs (- (.y sc) 0.5)))))))
        (for (x -1 2)
          (for (y -1 2)
            (incf sum (if (> (- (.z sc) 0.0012)
                             (.r (texture shadow-map (+ (.xy sc) (* (vec2 (float x) (float y)) shadow-texel)))))
                          0.0 1.0))))
        (return (mix (/ sum 9.0) 1.0 (smoothstep 0.43 0.49 (max (abs (- (.x sc) 0.5)) (abs (- (.y sc) 0.5)))))))))

  (defun blight-colour ((vec3 base) (float corruptible) (float rest-amount)) vec3
    (let ((float lum (dot base (vec3 0.3 0.59 0.11)))
          (float alive (max (- 1.0 corruptible) (smoothstep 0.2 0.6 rest-amount))))
      (return (mix (mix (vec3 (* lum .5)) (vec3 .17 .13 .26) .55) base alive))))

  ;; The painted valley uses a warm key, violet shadows and broad bands
  ;; instead of shiny material relief. Lanterns still provide local light.
  (defun shade-illustration ((vec3 pigment) (vec3 n) (vec3 p)) vec3
    (let ((float ndl (dot n sun-dir))
          (float sh (shadow-factor p n))
          (float light-k (clamp (+ 0.56 (* 0.26 (length sun-color))) 0.66 1.03)))
      (let ((float wash (+ (* 0.33 (smoothstep -0.18 0.05 ndl))
                           (* 0.34 (smoothstep 0.30 0.52 ndl))))
            (vec3 warmth (mix (vec3 0.91 0.92 1.05) (vec3 1.12 1.00 0.81) (saturate (.r sun-color)))))
        (let ((vec3 col (* pigment (mix (vec3 0.52 0.46 0.69) warmth
                                         (+ 0.30 (* wash (+ 0.35 (* 0.65 sh))))) light-k (+ 0.57 (* 0.43 sh)))))
          (for (j 0 8)
            (when (>= j light-count) (break))
            (let ((vec3 d (- (.xyz (aref light-pos j)) p)))
              (let ((float dist (length d)))
                (let ((float a (- 1.0 (smoothstep 0.0 (.w (aref light-pos j)) dist)))
                      (float facing (+ 0.35 (* 0.65 (saturate (dot n (/ d (max dist 0.001))))))))
                  (incf col (* pigment (.rgb (aref light-col j)) 0.52 a a facing))))))
          (return col)))))

  ;; Three-band "cel" shading plus a moonlit rim and up to 8 warm point lights.
  (defun shade-surface ((vec3 albedo) (vec3 n) (vec3 world) (vec3 view-dir)) vec3
    (let ((float ndl (dot n sun-dir))
          (float sh (shadow-factor world n)))
      (let ((float lit (* ndl sh)))
        (let ((float diffuse (+ (* 0.55 (smoothstep 0.0 0.07 lit)) (* 0.3 (smoothstep 0.55 0.65 lit))))
              (float rim (* (pow (- 1.0 (saturate (dot n view-dir))) 3.0)
                            (+ 0.25 (* 0.75 (smoothstep -0.2 0.3 ndl)))))
              (vec3 col (vec3 0.0)))
          (setf col (* albedo (+ ambient-color (* sun-color diffuse))))
          (incf col (* sun-color rim 0.28))
          (for (i 0 8)
            (when (>= i light-count) (break))
            (let ((vec3 d (- (.xyz (aref light-pos i)) world)))
              (let ((float dist (length d)))
                (let ((float att (- 1.0 (smoothstep 0.0 (.w (aref light-pos i)) dist)))
                      (float nl (max 0.0 (dot n (/ d (max dist 0.001))))))
                  (incf col (* albedo (.rgb (aref light-col i)) att att (+ 0.25 (* 0.75 (smoothstep 0.1 0.3 nl)))))))))
          (return col))))))

(define-glsl-chunk sky-chunk
  (uniform vec3 horizon-color) (uniform vec3 zenith-color)
  (defun sky-gradient ((vec3 dir)) vec3
    (let ((float height (clamp (.y dir) 0.0 1.0)))
      (return (mix (mix horizon-color (* horizon-color 0.35) (clamp (* -3.0 (.y dir)) 0.0 1.0))
                   zenith-color (pow height 0.45))))))

(define-glsl-chunk instanced-inputs
  (in 0 vec3 a-pos) (in 1 vec3 a-normal) (in 2 vec2 a-uv)
  (in 3 vec4 a-m0) (in 4 vec4 a-m1) (in 5 vec4 a-m2) (in 6 vec4 a-m3)
  (in 7 vec4 a-color) (in 8 vec4 a-params) (in 9 vec4 a-vcolor))

(define-glsl-chunk sway-chunk
  (uniform float time)
  ;; Wind: tips (large local y) move more. SWAY is a per-instance amount.
  (defun apply-sway ((vec4 wp) (float height) (float sway)) vec4
    (let ((vec4 r wp))
      (incf (.x r) (* sway height (sin (+ (* time 1.6) (* (.z wp) 0.5) (* (.x wp) 0.3))) 0.12))
      (incf (.z r) (* sway height (cos (+ (* time 1.3) (* (.x wp) 0.4))) 0.08))
      (return r))))

;;; The identity chunk is also the literal marker used to generate optional
;;; skinned variants, keeping all fragment stages identical across both paths.
(define-glsl-chunk skinning-identity
  (defun skin-position ((vec3 p)) vec3 (return p))
  (defun skin-normal ((vec3 n)) vec3 (return n)))
(define-glsl-chunk skinning-active
  (in 10 vec4 a-bone-joints) (in 11 vec4 a-bone-weights)
  (uniform int skin-active) (uniform float skin-blend) (uniform vec4 skin-palette 128)
  (defun skin-vector ((vec3 v) (int normal-offset) (float homogeneous)) vec3
    (let ((vec3 result (vec3 0.0)))
      (for (i 0 4)
        (when (> (aref a-bone-weights i) 0.0)
          (let ((int base (+ (* 8 (int (aref a-bone-joints i))) normal-offset)))
            (let ((mat4 joint (mat4 (aref skin-palette base)
                                    (aref skin-palette (+ base 1))
                                    (aref skin-palette (+ base 2))
                                    (aref skin-palette (+ base 3)))))
              (incf result (* (aref a-bone-weights i) (.xyz (* joint (vec4 v homogeneous)))))))))
      (return result)))
  (defun skin-position ((vec3 p)) vec3
    (return (if (== skin-active 0) p
                (+ p (* skin-blend (- (skin-vector p 0 1.0) p))))))
  (defun skin-normal ((vec3 n)) vec3
    (return (if (== skin-active 0) n
                (normalize (+ n (* skin-blend (- (normalize (skin-vector n 4 0.0)) n))))))))

(defun skinning-shader-spec (spec)
  "Substitute a generated vertex chunk; no duplicated material/lighting code."
  (let* ((identity (glsl-program-source '((include skinning-identity))))
         (active (glsl-program-source '((include skinning-active))))
         (identity (subseq identity (1+ (position #\Newline identity))))
         (active (subseq active (1+ (position #\Newline active))))
         (source (shader-spec-vertex spec))
         (offset (search identity source)))
    (when offset
      (shader-spec-with spec :vertex
        (concatenate 'string (subseq source 0 offset) active
                     (subseq source (+ offset (length identity))))))))

(define-glsl-chunk instanced-vertex
  (include instanced-inputs sway-chunk skinning-identity)
  (uniform mat4 view-proj)
  (out vec3 v-world) (out vec3 v-normal) (out vec4 v-color) (out vec4 v-params) (out vec2 v-uv) (out vec3 v-local) (out vec3 v-mapnormal)
  (defun main () void
    (let ((mat4 model (mat4 a-m0 a-m1 a-m2 a-m3)) (vec3 pos (skin-position a-pos)) (vec3 normal (skin-normal a-normal)))
      (let ((vec4 wp (apply-sway (* model (vec4 pos 1.0)) (.y pos) (.z a-params))))
        (let ((vec3 dims (max (vec3 .0001) (vec3 (length (.xyz a-m0)) (length (.xyz a-m1)) (length (.xyz a-m2))))))
          (setf v-local (* pos dims))
          (setf v-mapnormal (normalize (/ normal dims))))
        (setf v-world (.xyz wp))
        (setf v-normal (normalize (* (transpose (inverse (mat3 model))) normal)))
        (setf v-color (* a-color a-vcolor))
        (setf v-params a-params)
        (setf v-uv a-uv)
        (setf gl-position (* view-proj wp))))))

(define-glsl-chunk fullscreen-vertex
  (out vec2 v-uv)
  (defun main () void
    (let ((float x (- (* 4.0 (float (== gl-vertex-id 1))) 1.0))
          (float y (- (* 4.0 (float (== gl-vertex-id 2))) 1.0)))
      (setf v-uv (* (+ (vec2 x y) 1.0) 0.5))
      (setf gl-position (vec4 x y 0.0 1.0)))))


(define-glsl-chunk noise3-chunk
  (defun hash13 ((vec3 p)) float
    (let ((vec3 q (fract (* p 0.1031))))
      (incf q (dot q (+ (.zyx q) 31.32)))
      (return (fract (* (+ (.x q) (.y q)) (.z q))))))
  (defun vnoise3 ((vec3 p)) float
    (let ((vec3 i (floor p)) (vec3 f (fract p)))
      (setf f (* f f (- 3.0 (* 2.0 f))))
      (return (mix (mix (mix (hash13 i) (hash13 (+ i (vec3 1.0 0.0 0.0))) (.x f))
                        (mix (hash13 (+ i (vec3 0.0 1.0 0.0))) (hash13 (+ i (vec3 1.0 1.0 0.0))) (.x f)) (.y f))
                   (mix (mix (hash13 (+ i (vec3 0.0 0.0 1.0))) (hash13 (+ i (vec3 1.0 0.0 1.0))) (.x f))
                        (mix (hash13 (+ i (vec3 0.0 1.0 1.0))) (hash13 (+ i (vec3 1.0 1.0 1.0))) (.x f)) (.y f))
                   (.z f)))))
  (defun fbm3 ((vec3 p)) float
    (let ((float s 0.0) (float a 0.5))
      (for (i 0 4)
        (when (and (> render-tier 1) (>= i 2)) (break))
        (incf s (* a (vnoise3 p)))
        (setf p (+ (* p 2.03) 17.1))
        (setf a (* a 0.5)))
      (return (if (> render-tier 1) (* s 1.25) s))))
  ;; distance to the nearest of a scatter of points: 0 at a point, about 1 between them
  (defun worley3 ((vec3 p)) float
    (let ((vec3 i (floor p)) (vec3 f (fract p)) (float best 8.0))
      (for (x -1 2)
        (for (y -1 2)
          (for (z -1 2)
            (let ((vec3 g (vec3 (float x) (float y) (float z))))
              (let ((vec3 o (vec3 (hash13 (+ i g)) (hash13 (+ i g 17.0)) (hash13 (+ i g 41.0)))))
                (let ((vec3 d (- (+ g o) f)))
                  (setf best (min best (dot d d)))))))))
      (return (min 1.0 (sqrt best))))))

;; The skin: patterns in the object's own space, bump and normal mapping from screen-space derivatives, and the full material lighting.
(define-glsl-chunk material-chunk
  (uniform vec4 surf-a) (uniform vec4 surf-b) (uniform vec4 surf-p) (uniform vec4 surf-c) (uniform vec4 surf-m) (uniform vec4 surf-o)
  (uniform sampler2d map-albedo) (uniform sampler2d map-normal) (uniform sampler2d map-orm)

  ;; 0..1 coverage of pattern ID at the object-space point P, PATTERN-SCALE repeats per unit
  (defun surface-pattern ((int id) (vec3 p) (float scale)) float
    (let ((vec3 q (* p scale)))
      (when (== id 1) (return (smoothstep 0.35 0.65 (fbm3 q))))
      (when (== id 2) (return (smoothstep 0.35 0.65 (+ 0.5 (* 0.5 (sin (* 6.2832 (+ (.y q) (* 0.3 (vnoise3 (* q 2.0)))))))))))
      (when (== id 3) (return (- 1.0 (smoothstep 0.22 0.34 (if (> render-tier 1) (vnoise3 q) (worley3 q))))))
      (when (== id 4) (return (smoothstep 0.35 0.85 (if (> render-tier 1) (vnoise3 q) (worley3 q)))))
      (when (== id 5)
        (let ((float r (+ (length (.xz q)) (* 0.6 (fbm3 (* q (vec3 0.6 0.15 0.6)))))))
          (return (smoothstep 0.25 0.75 (+ 0.5 (* 0.5 (sin (* 6.2832 r))))))))
      (when (== id 6)
        (return (* 0.5 (+ (* (abs (sin (* 3.1416 (.x q)))) (abs (sin (* 3.1416 (.y q)))))
                          (* (abs (sin (* 3.1416 (.y q)))) (abs (sin (* 3.1416 (.z q)))))))))
      (when (== id 7)
        (let ((float row (floor (* (.y q) 2.0))))
          (let ((vec2 f (fract (vec2 (+ (.x q) (.z q) (* 0.5 (mod row 2.0))) (* (.y q) 2.0)))))
            (return (max (- 1.0 (smoothstep 0.0 0.1 (.y f))) (- 1.0 (smoothstep 0.0 0.06 (.x f))))))))
      (when (== id 8)
        (return (smoothstep 0.82 1.0 (- 1.0 (abs (sin (+ (* 3.0 (.x q)) (* 4.0 (fbm3 (* q 0.7))))))))))
      (when (== id 9)
        (return (smoothstep 0.3 0.7 (mix (vnoise3 (* q (vec3 2.0 0.4 2.0))) (vnoise3 (* q (vec3 5.0 1.0 5.0))) 0.5))))
      (when (== id 10)
        (return (mod (+ (floor (.x q)) (floor (.y q)) (floor (.z q))) 2.0)))
      (when (== id 11)
        (return (smoothstep 0.4 0.8 (+ (* 0.65 (vnoise3 (* q 3.0))) (* 0.35 (vnoise3 (* q 7.0)))))))
      (when (== id 13)
        (let ((float r (length (.xz p))) (float a (atan (.z p) (.x p))))
          (let ((float outer (- 1.0 (smoothstep 0.012 0.025 (abs (- r 0.9)))))
                (float inner (- 1.0 (smoothstep 0.008 0.022 (abs (- r 0.60)))))
                (float centre (- 1.0 (smoothstep 0.009 0.020 (abs (- r 0.20)))))
                (float ticks (* (- 1.0 (smoothstep 0.78 0.91 r))
                                (smoothstep 0.62 0.70 r)
                                (smoothstep 0.935 0.995 (abs (cos (* a 12.0)))))))
            (return (max (max outer inner) (max ticks centre))))))
      (when (== id 12)
        (return (smoothstep 0.55 0.65 (+ 0.5 (* 0.5 (sin (+ (* 9.4248 (+ (.x q) (.y q) (.z q))) (* 2.0 (vnoise3 q)))))))))
      (return 0.0)))

  ;; bend the normal N by the slope of the height H (Mikkelsen's unparametrised bump mapping)
  (defun perturb-normal ((vec3 n) (vec3 pos) (float h) (float amount)) vec3
    (let ((vec3 dpdx (|dFdx| pos)) (vec3 dpdy (|dFdy| pos)) (float dhdx (|dFdx| h)) (float dhdy (|dFdy| h)))
      (let ((vec3 r1 (cross dpdy n)) (vec3 r2 (cross n dpdx)))
        (let ((float det (dot dpdx r1)))
          (return (normalize (- (* (abs det) n) (* amount (sign det) (+ (* dhdx r1) (* dhdy r2))))))))))

  ;; the tangent frame of a surface from the way its texture coordinates run across the screen (for normal maps)
  (defun cotangent-frame ((vec3 n) (vec3 p) (vec2 uv)) mat3
    (let ((vec3 dp1 (|dFdx| p)) (vec3 dp2 (|dFdy| p)) (vec2 duv1 (|dFdx| uv)) (vec2 duv2 (|dFdy| uv)))
      (let ((vec3 dp2perp (cross dp2 n)) (vec3 dp1perp (cross n dp1)))
        (let ((vec3 tangent (+ (* dp2perp (.x duv1)) (* dp1perp (.x duv2))))
              (vec3 bitangent (+ (* dp2perp (.y duv1)) (* dp1perp (.y duv2)))))
          (let ((float invmax (inversesqrt (max (max (dot tangent tangent) (dot bitangent bitangent)) 0.000001))))
            (return (mat3 (* tangent invmax) (* bitangent invmax) n)))))))

  ;; Toon or smooth diffuse, GGX highlight (banded for toon), metals, sky reflection, rim, fuzz, translucency and up to 8 warm lights.
  (defun shade-material ((vec3 albedo) (vec3 n) (vec3 world) (vec3 view-dir) (float rough) (float metal) (float occ)) vec3
    (let ((float ndl (dot n sun-dir))
          (float sh (shadow-factor world n))
          (float nv (saturate (dot n view-dir)))
          (vec3 h (normalize (+ sun-dir view-dir)))
          (float a (max 0.045 (* rough rough)))
          (float smooth-style (.y surf-b))
          (vec3 spec-colour (mix (vec3 1.0) albedo metal))
          (vec3 diffuse-colour (* albedo (- 1.0 metal)))
          (vec3 col (vec3 0.0)))
      (when (or (> render-tier 1) (> smooth-style 1.5)) (return (shade-illustration albedo n world)))
      (let ((float lit (* ndl sh))
            (float nh (saturate (dot n h)))
            (float vh (saturate (dot view-dir h))))
        (let ((float q (+ (* nh nh (- (* a a) 1.0)) 1.0))
              (float fres (pow (- 1.0 vh) 5.0))
              (float toon-d (+ (* 0.55 (smoothstep 0.0 0.07 lit)) (* 0.3 (smoothstep 0.55 0.65 lit))))
              (float soft-d (* 0.85 (smoothstep -0.1 1.0 ndl) (+ 0.2 (* 0.8 sh)))))
          (let ((float diffuse (mix toon-d soft-d smooth-style))
                (float dn (/ (* a a a a) (* q q)))
                (float ggx (/ (* a a) (* 3.14159 q q))))
            (let ((float shape (mix (smoothstep 0.30 0.38 dn) (min (* ggx 0.25) 4.0) smooth-style)))
              (setf col (* diffuse-colour (+ (* ambient-color occ) (* sun-color diffuse))))
              ;; highlight of the moon
              (incf col (* sun-color spec-colour shape (.z surf-a) (+ 0.6 (* 2.0 fres)) sh (saturate (* ndl 4.0))))
              ;; moonlit rim
              (incf col (* sun-color (pow (- 1.0 nv) 3.0) (+ 0.25 (* 0.75 (smoothstep -0.2 0.3 ndl))) 0.28 (.w surf-a)))
              ;; the sky in the surface
              (let ((vec3 r (reflect (- view-dir) n)))
                (let ((vec3 env (+ (mix (* ambient-color 1.4) (* (sky-gradient r) 1.5) (smoothstep -0.25 0.1 (.y r)))
                                   (* sun-color (pow (max (dot r sun-dir) 0.0) (mix 90.0 14.0 rough)) 2.2)))
                      (float env-k (* (mix (.w surf-b) 1.0 metal) (+ 0.3 (* 0.7 (pow (- 1.0 nv) 4.0))) (- 1.0 (* 0.5 rough)))))
                  (incf col (* env spec-colour env-k occ))
                  (incf col (* albedo ambient-color metal 0.45 occ))))
              ;; fuzz: a soft sheen at grazing angles
              (incf col (* (mix albedo (vec3 1.0) 0.3) (+ ambient-color (* sun-color (+ 0.2 (* 0.8 (saturate (+ ndl 0.3))))))
                           (.x surf-b) (pow (- 1.0 nv) 2.2) 0.6))
              ;; translucency: moonlight shining through from behind
              (incf col (* albedo sun-color (saturate (dot (- n) sun-dir)) (.z surf-b) 0.7 (+ 0.4 (* 0.6 sh))))
              (for (i 0 8)
                (when (>= i light-count) (break))
                (let ((vec3 d (- (.xyz (aref light-pos i)) world)))
                  (let ((float dist (length d)))
                    (let ((float att (- 1.0 (smoothstep 0.0 (.w (aref light-pos i)) dist)))
                          (vec3 ld (/ d (max dist 0.001))))
                      (let ((float nl (max 0.0 (dot n ld)))
                            (float ls (pow (saturate (dot n (normalize (+ ld view-dir)))) (mix 120.0 10.0 rough))))
                        (incf col (* (.rgb (aref light-col i)) att att
                                     (+ (* diffuse-colour (+ 0.25 (* 0.75 (smoothstep 0.1 0.3 nl))))
                                        (* spec-colour ls (.z surf-a) (- 1.0 rough) 0.6)))))))))
              (return col))))))))

;;; ===== Scene shaders ==================================================================================

;;; ===== Effect materials ===============================================================================
;;;
;;; Two additive materials for effect geometry (see leaf/fxgeo.lisp). They read the instance PARAMS as (glow melt seed aux):
;;;   glow  brightness multiplier        melt  0..1, how far the noisy dissolve has eaten the shape        seed  any number, varies the noise
;;;   aux   :ENERGY - half-width of the ribbon in world units       :SHELL - how strongly the rim shines (0 flat, 1 hollow glass)

(define-glsl-chunk shell-vertex
  ;; Like the plain instanced vertex stage, minus the wind (a seed is not a sway amount).
  (include instanced-inputs)
  (uniform mat4 view-proj)
  (out vec3 v-world) (out vec3 v-normal) (out vec4 v-color) (out vec4 v-params) (out vec2 v-uv)
  (defun main () void
    (let ((mat4 model (mat4 a-m0 a-m1 a-m2 a-m3)))
      (let ((vec4 wp (* model (vec4 a-pos 1.0))))
        (setf v-world (.xyz wp))
        (setf v-normal (normalize (* (transpose (inverse (mat3 model))) a-normal)))
        (setf v-color (* a-color a-vcolor))
        (setf v-params a-params)
        (setf v-uv a-uv)
        (setf gl-position (* view-proj wp))))))

(define-glsl-chunk ribbon-vertex
  ;; A ribbon's two vertices sit on its centre line; the normal is the line's direction. Push them apart across the view.
  (include instanced-inputs)
  (uniform mat4 view-proj) (uniform vec3 camera-pos)
  (out vec3 v-world) (out vec4 v-color) (out vec4 v-params) (out vec2 v-uv)
  (defun main () void
    (let ((mat4 model (mat4 a-m0 a-m1 a-m2 a-m3)))
      (let ((vec3 centre (.xyz (* model (vec4 a-pos 1.0))))
            (vec3 tangent (normalize (* (mat3 model) a-normal))))
        (let ((vec3 side (cross tangent (- camera-pos centre))))
          (let ((vec3 across (/ side (max (length side) 0.0001)))
                (float reach (* (- (* 2.0 (.y a-uv)) 1.0) (.w a-params) (.w a-vcolor))))
            (setf v-world (+ centre (* across reach)))
            (setf v-color (* a-color (vec4 (.rgb a-vcolor) 1.0)))
            (setf v-params a-params)
            (setf v-uv a-uv)
            (setf gl-position (* view-proj (vec4 v-world 1.0)))))))))

(define-shader shadow-shader
  (:vertex (include instanced-inputs skinning-identity) (uniform mat4 view-proj)
           (defun main () void
             (setf gl-position (* view-proj (* (mat4 a-m0 a-m1 a-m2 a-m3) (vec4 (skin-position a-pos) 1.0))))))
  (:fragment (defun main () void)))

(define-shader toon-shader
  (:vertex (include instanced-vertex))
  (:fragment
   (include noise-chunk noise3-chunk restore-chunk lighting-chunk sky-chunk material-chunk)
   (uniform vec4 season) (uniform float season-leaf)
   (in vec3 v-world) (in vec3 v-normal) (in vec4 v-color) (in vec4 v-params) (in vec2 v-uv) (in vec3 v-local)
   (in vec3 v-mapnormal)
   (out vec4 frag-color)
   (defun painted-map ((vec3 p) (vec3 n)) vec3
     (let ((vec3 w (pow (abs (normalize n)) (vec3 5.0))))
       (setf w (/ w (max (+ (.x w) (.y w) (.z w)) .0001)))
       (return (+ (* (.x w) (.rgb (texture map-albedo (.zy p))))
                  (* (.y w) (.rgb (texture map-albedo (.xz p))))
                  (* (.z w) (.rgb (texture map-albedo (.xy p))))))))
   (defun main () void
     (let ((vec3 n (normalize v-normal))
           (vec3 view-dir (normalize (- camera-pos v-world)))
           (float rest-amount (restoration v-world))
           (vec3 albedo (.rgb v-color))
           (float rough (.x surf-a)) (float metal (.y surf-a)) (float occ 1.0)
           (vec2 map-uv (* v-uv (.x surf-m))))
       ;; texture maps
       (when (> (.z surf-m) 0.5)
         (let ((vec3 paint (if (> (.y surf-o) .5)
                              (painted-map (* v-local (.x surf-m)) v-mapnormal)
                              (.rgb (texture map-albedo map-uv)))))
           (setf albedo (* albedo (mix (vec3 1.0) paint (clamp (.z surf-o) 0.0 1.0))))))
       (when (and (< render-tier 2) (> (.x surf-o) 0.5))
         (let ((vec3 orm (.rgb (texture map-orm map-uv))))
           (setf occ (.r orm)) (setf rough (* rough (.g orm))) (setf metal (* metal (.b orm)))))
       (when (and (< render-tier 2) (> (.w surf-m) 0.5) (< (.y surf-o) .5))
         (let ((vec3 tn (- (* (.rgb (texture map-normal map-uv)) 2.0) 1.0)))
           (setf n (normalize (* (cotangent-frame n v-world map-uv) (vec3 (* (.xy tn) (.y surf-m)) (.z tn)))))))
       ;; the procedural pattern: its colour, and its relief
       (when (> (.x surf-p) 0.5)
         (let ((float h (surface-pattern (int (+ (.x surf-p) 0.5)) v-local (.y surf-p))))
           (setf albedo (mix albedo (.rgb surf-c) (* (.z surf-p) h)))
           (when (and (< render-tier 2) (!= (.w surf-p) 0.0))
             (setf n (perturb-normal n v-world h (/ (* 0.5 (.w surf-p)) (max (.y surf-p) 0.01)))))))
       (when (> season-leaf .01)
         (setf albedo (mix albedo (* albedo (vec3 1.19 1.10 .78)) (* season-leaf (.y season) .5)))
         (setf albedo (mix albedo (mix (vec3 .68 .25 .075) (vec3 .91 .62 .19) (vnoise3 (* v-local 3.0))) (* season-leaf (.z season) .70)))
         (setf albedo (mix albedo (vec3 .72 .80 .86) (* season-leaf (.w season) (+ .32 (* .62 (smoothstep .10 .8 (.y n))))))))
       (let ((vec3 base (blight-colour albedo (.y v-params) rest-amount)))
         (let ((vec3 col (shade-material base n v-world view-dir rough metal occ)))
           (incf col (* (.rgb v-color) (.x v-params) 1.5))
           (setf frag-color (vec4 (apply-fog col v-world) (.a v-color)))))))))

(define-shader outline-shader
  (:vertex
   (include instanced-inputs sway-chunk skinning-identity)
   (uniform mat4 view-proj) (uniform vec2 viewport) (uniform float outline-px)
   (out vec3 v-world)
   (defun main () void
     (let ((mat4 model (mat4 a-m0 a-m1 a-m2 a-m3)) (vec3 pos (skin-position a-pos)) (vec3 normal (skin-normal a-normal)))
       (let ((vec4 wp (apply-sway (* model (vec4 pos 1.0)) (.y pos) (.z a-params)))
             (vec3 nw (normalize (* (transpose (inverse (mat3 model))) normal))))
         (let ((vec4 cp (* view-proj wp)) (vec4 cn (* view-proj (vec4 nw 0.0))))
           (let ((vec2 dir (normalize (+ (.xy cn) 0.00001))))
             (incf (.xy cp) (* dir (/ (* outline-px 2.0) viewport) (.w cp)))
             (setf v-world (.xyz wp))
             (setf gl-position cp))))))) 
  (:fragment
   (include fog-chunk)
   (in vec3 v-world) (out vec4 frag-color)
   (defun main () void
     (setf frag-color (vec4 (apply-fog (vec3 0.045 0.03 0.08) v-world) 1.0)))))

(define-shader terrain-shader
  (:vertex (include instanced-vertex))
  (:fragment
   (include noise-chunk restore-chunk lighting-chunk)
   (uniform vec4 season)
   (in vec3 v-world) (in vec3 v-normal) (in vec4 v-color) (in vec4 v-params) (in vec2 v-uv)
   (out vec4 frag-color)
   (defun main () void
     (let ((vec3 n (normalize v-normal)) (vec3 p v-world)
           (float rest-amount (restoration v-world))
           (float blotch (fbm2 (* (.xz v-world) 0.10))))
       ;; Soil/grass relief: world-space gradients, blended out at distance.
       ;; Lighting follows this fine relief instead of painting dark speckles.
       (let ((vec2 q (* (.xz p) 4.0))
             (float near-detail (- 1.0 (smoothstep 18.0 68.0 (distance p camera-pos)))))
         (let ((float dx (- (vnoise (+ q (vec2 .19 0.0))) (vnoise (- q (vec2 .19 0.0)))))
               (float dz (- (vnoise (+ q (vec2 0.0 .19))) (vnoise (- q (vec2 0.0 .19))))))
           (setf n (normalize (+ n (* (vec3 (- dx) 0.0 (- dz)) near-detail .72))))))
       ;; Broad irregular washes, with separate pigments for each biome.
       (let ((vec3 meadow (mix (vec3 0.085 0.20 0.085) (vec3 0.38 0.55 0.16) blotch))
             (vec3 sand (mix (vec3 0.48 0.24 0.12) (vec3 0.80 0.53 0.26) blotch))
             (vec3 marsh (mix (vec3 0.055 0.22 0.18) (vec3 0.25 0.46 0.30) blotch))
             (vec3 frost (mix (vec3 0.39 0.57 0.67) (vec3 0.81 0.89 0.90) blotch)))
         (let ((vec3 paint (mix (mix meadow sand (.x v-uv)) (mix marsh frost (.x v-uv)) (.y v-uv)))
               (float wet (* (.y v-uv) (- 1.0 (.x v-uv))))
               (float slope (- 1.0 (.y n))))
           (let ((vec3 living (mix paint (vec3 0.45 0.39 0.37) (* 0.8 (smoothstep 0.30 0.65 slope))))
                 (vec3 shore (mix (vec3 0.81 0.62 0.39) (vec3 0.24 0.32 0.23) wet))
                 (vec2 cell (floor (* (.xz p) 1.45)))
                 (vec2 loc (fract (* (.xz p) 1.45))))
             (let ((float earth (vnoise (* (.xz p) 1.8)))
                   (float grit (vnoise (* (.xz p) 8.0)))
                   (float fade (- 1.0 (smoothstep 22.0 65.0 (distance p camera-pos)))))
               (setf living (mix living (* living (mix .72 1.14 earth)) .67))
               (setf living (* living (mix 1.0 (mix .84 1.11 grit) fade))))
             (setf living (mix living (mix (vec3 .36 .22 .09) (vec3 .74 .46 .13) blotch) (* (.z season) .70 (- 1.0 slope) (- 1.0 (* .65 wet)))))
             (setf living (mix living (* living (vec3 1.22 1.10 .76)) (* (.y season) .52)))
             (setf living (mix living (mix (vec3 .48 .59 .72) (vec3 .89 .92 .94) blotch)
                                  (* (.w season) (mix .18 1.0 (max (* (.x v-uv) (.y v-uv)) (smoothstep 14.0 55.0 (.y p)))) (smoothstep .10 .72 (+ blotch .22)) (- 1.0 (* .55 slope)))))
             (setf living (mix living shore (* 0.47 (- 1.0 (smoothstep -1.35 0.0 (.y p))))))
             ;; Short ink marks, not repeating full-width zebra stripes.
             (let ((float r (hash12 cell))
                   (vec2 mark (- loc (vec2 (+ 0.20 (* 0.60 (hash12 (+ cell 4.3))))
                                          (+ 0.20 (* 0.60 (hash12 (+ cell 9.1))))))))
               (let ((float dash (* (- 1.0 (smoothstep 0.015 0.045 (abs (+ (.y mark) (* 0.46 (.x mark))))))
                                    (- 1.0 (smoothstep 0.10 0.21 (abs (.x mark))))))
                     (float pollen (* (step 0.83 r) (- 1.0 (smoothstep 0.017 0.058 (length mark))))))
                 (setf living (mix living (vec3 0.17 0.31 0.18) (* 0.19 dash (step 0.24 r) (- 1.0 (smoothstep 25.0 75.0 (distance p camera-pos))))))
                 (setf living (mix living (mix (vec3 0.96 0.64 0.46) (vec3 0.95 0.87 0.58) (step 0.9 r))
                                   (* pollen 0.24 (smoothstep 0.38 0.73 rest-amount))))
                 ;; Blighted pigments have been erased. Restoration returns each biome's actual color.
                 (let ((vec3 blight (mix (vec3 (* .45 (dot living (vec3 .30 .59 .11)))) (vec3 .15 .11 .23) .55))
                       (float ink (smoothstep 0.48 0.82 (fbm2 (* (.xz p) 0.22))))
                       (float hatch (abs (sin (* 7.0 (+ (* (.x p) .9) (* (.z p) .55) (* 4.0 blotch)))))))
                   (setf blight (mix blight (vec3 .29 .27 .39) (* (.w season) .40)))
                   ;; Broken nib marks rather than uninterrupted contour stripes.
                   (setf blight (* blight (- 1.0 (* .32 (smoothstep .88 .96 hatch) (smoothstep .25 .60 blotch) (- 1.0 (* .55 r))))))
                   (setf blight (mix blight (vec3 .03 .02 .06) (* .45 ink)))
                   (setf blight (mix blight (vec3 .08 .05 .13) (* dash (step 0.24 r) 0.18)))
                   (let ((vec3 pigment (mix blight living (smoothstep 0.25 0.63 rest-amount)))
                         (float edge (* (smoothstep 0.27 0.49 rest-amount)
                                        (- 1.0 (smoothstep 0.49 0.74 rest-amount)))))
                     ;; Red/green vertex channels encode independent worn-earth
                     ;; and courtyard masks. White means ordinary biome ground.
                     ;; Brush noise softens their transitions at fragment resolution.
                     (let ((float grain (fbm2 (* (.xz p) 1.3)))
                           (float path (* (- 1.0 (smoothstep .13 .70 (.r v-color)))
                                          (smoothstep -1.45 -.65 (.y p))))
                           (float court (- 1.0 (smoothstep .20 .80 (.g v-color)))))
                       (let ((vec3 clay (mix (vec3 .25 .20 .23) (vec3 .59 .43 .30)
                                             (+ .12 (* .55 rest-amount) (* .22 grain))))
                             (vec3 gravel (mix (vec3 .28 .25 .28) (vec3 .56 .52 .44)
                                               (+ .23 (* .40 rest-amount) (* .25 grain)))))
                         (setf pigment (mix pigment clay (* path (+ .21 (* .14 grain)))))
                         (setf pigment (mix pigment gravel (* court (+ .39 (* .18 grain)))))))
                     (setf pigment (mix (mix blight (vec3 (* .5 (dot pigment (vec3 .30 .59 .11)) )) .15) pigment (smoothstep .15 .65 rest-amount)))
                     (let ((vec3 col (shade-illustration pigment n p)))
                       (incf col (* (vec3 1.0 .70 .28) edge .55))
                       (setf frag-color (vec4 (apply-fog col p) 1.0))))))))))))))

(define-shader glow-shader
  (:vertex (include instanced-vertex))
  (:fragment
   (include fog-chunk)
   (in vec3 v-world) (in vec3 v-normal) (in vec4 v-color) (in vec4 v-params) (in vec2 v-uv)
   (out vec4 frag-color)
   (defun main () void
     (let ((vec3 n (normalize v-normal)) (vec3 view-dir (normalize (- camera-pos v-world))))
       (let ((float edge (pow (- 1.0 (abs (dot n view-dir))) 1.5))
             (float fade (exp (* -0.7 fog-density (distance v-world camera-pos)))))
         (setf frag-color (vec4 (* (.rgb v-color) (.x v-params) (mix 1.0 0.45 edge) fade) (.a v-color)))))))) 

(define-shader energy-shader
  (:vertex (include ribbon-vertex))
  (:fragment
   (include fog-chunk noise-chunk)
   (uniform float time)
   (in vec3 v-world) (in vec4 v-color) (in vec4 v-params) (in vec2 v-uv)
   (out vec4 frag-color)
   (defun main () void
     (let ((float along (.x v-uv)) (float across (abs (- (* 2.0 (.y v-uv)) 1.0)))
           (float glow (.x v-params)) (float melt (.y v-params)) (float seed (.z v-params)))
       (let ((float body (saturate (- 1.0 across)))
             (float flow (fbm2 (vec2 (- (* along 6.0) (* time 3.5)) (+ (* across 1.5) (* seed 3.7)))))
             (float grain (fbm2 (+ (* (vec2 along across) (vec2 9.0 3.0)) (vec2 (* seed 13.0) 5.0))))
             (float fade (exp (* -0.7 fog-density (distance v-world camera-pos)))))
         (let ((float cut (- (* melt 1.15) 0.1)))
           (let ((float alive (smoothstep cut (+ cut 0.1) grain))
                 (float hot (pow (saturate body) 6.5)))
             ;; a white-hot core inside a coloured glow that falls away to nothing at the edges, with light flowing along it
             (let ((vec3 colour (* (mix (.rgb v-color) (vec3 1.0 0.95 0.78) (* 0.55 hot)) (+ 0.14 (* 1.10 (smoothstep 0.08 0.68 body))) (+ 0.65 (* 0.55 flow)))))
               (setf frag-color (vec4 (* colour (/ glow (+ 1.0 (* 0.68 (max 0.0 (- glow 0.6))))) fade alive) (* (.a v-color) (smoothstep 0.0 (max .08 (fwidth across)) body))))))))))))

(define-shader shell-shader
  (:vertex (include shell-vertex))
  (:fragment
   (include fog-chunk noise-chunk)
   (uniform float time)
   (in vec3 v-world) (in vec3 v-normal) (in vec4 v-color) (in vec4 v-params) (in vec2 v-uv)
   (out vec4 frag-color)
   (defun main () void
     (let ((float glow (.x v-params)) (float melt (.y v-params)) (float seed (.z v-params)) (float rim-amount (.w v-params)))
       (let ((vec3 n (normalize v-normal)) (vec3 view-dir (normalize (- camera-pos v-world))))
         (let ((float rim (pow (saturate (- 1.0 (abs (dot n view-dir)))) 2.5))
               (float flow (fbm2 (+ (* v-uv (vec2 9.0 5.0)) (vec2 (* time 0.6) (* time -1.1)) (* seed 7.0))))
               (float grain (fbm2 (+ (* v-uv (vec2 8.0 5.0)) (* seed 13.0))))
               (float fade (exp (* -0.7 fog-density (distance v-world camera-pos)))))
           (let ((float cut (- (* melt 1.15) 0.1)))
             (let ((float alive (smoothstep cut (+ cut 0.1) grain))
                   (float front (* (- 1.0 (smoothstep (+ cut 0.02) (+ cut 0.16) grain)) (smoothstep 0.0 0.02 melt)))
                   (float shell (mix 1.0 (+ 0.2 (* 1.8 rim)) rim-amount)))
               ;; a rim that shines, light that drifts over the surface, and a bright seam where the dissolve is eating in
               (let ((vec3 colour (+ (* (.rgb v-color) shell (+ 0.76 (* 0.28 flow)))
                                     (* (mix (.rgb v-color) (vec3 1.0 0.94 0.73) 0.20) front 0.58))))
                 (setf frag-color (vec4 (* colour (/ glow (+ 1.0 (* 0.68 (max 0.0 (- glow 0.6))))) fade alive) (.a v-color))))))))))))

(define-shader water-shader
  (:vertex (include instanced-vertex))
  (:fragment
   (include noise-chunk restore-chunk lighting-chunk sky-chunk)
   (uniform vec3 water-color) (uniform float time) (uniform vec4 water-motion)
   (in vec3 v-world) (in vec3 v-normal) (in vec4 v-color) (in vec4 v-params) (in vec2 v-uv)
   (out vec4 frag-color)
   (defun ripple ((vec2 uv)) vec2
     (let ((float e 0.04) (float c (vnoise uv)))
       (return (vec2 (- (vnoise (+ uv (vec2 e 0.0))) c) (- (vnoise (+ uv (vec2 0.0 e))) c)))))
   (defun main () void
     (let ((vec3 p v-world)
           (vec2 wind (/ (+ (.xy water-motion) (vec2 .001 .001)) (max .001 (length (+ (.xy water-motion) (vec2 .001 .001))))))
           (float phase (* time (max 0.0 (.w water-motion))))
           (float detail (- 1.0 (smoothstep 35.0 100.0 (distance v-world camera-pos)))))
       (let ((vec2 crosswind (vec2 (- (.y wind)) (.x wind))))
         (let ((float a (+ (* (dot (.xz p) wind) 1.7) (* phase -1.25)))
               (float b (+ (* (dot (.xz p) (+ (* wind .55) (* crosswind .83))) 3.1) (* phase -.8))))
           (let ((vec2 slope (* (max 0.0 (.z water-motion)) (mix .10 1.0 detail) (+ (* .16 wind (cos a)) (* .085 crosswind (cos b))))))
             (when (< render-tier 2)
               (incf slope (* detail .6 (ripple (+ (* (.xz p) 1.6) (* wind phase -.03))))))
       (let ((vec3 n (normalize (vec3 (- (.x slope)) 1.0 (- (.y slope)))))
             (vec3 view-dir (normalize (- camera-pos p))))
         (let ((float fres (+ 0.08 (* 0.85 (pow (- 1.0 (saturate (dot n view-dir))) 4.0))))
               (vec3 refl (reflect (- view-dir) n)))
           (let ((vec3 sky (sky-gradient (vec3 (.x refl) (abs (.y refl)) (.z refl))))
                 (float spec (* 1.25 (pow (saturate (dot refl sun-dir)) 135.0))))
             (let ((vec3 col (+ (mix water-color sky fres) (* sun-color spec)))
                   (float stroke (smoothstep 0.66 0.84 (fbm2 (+ (* (.xz p) (vec2 0.18 1.8)) (* (vec2 0.015 0.035) time))))))
               (let ((float ripple-a (sin (+ (* (.x p) 1.4) (* (.z p) 2.0) (* time .75) (* 2.0 stroke))))
                     (float ripple-b (sin (+ (* (.x p) -.72) (* (.z p) 3.1) (* time -.55)))))
                 (let ((float caustic (* (smoothstep .90 .99 (abs (+ (* .62 ripple-a) (* .38 ripple-b))))
                                          (smoothstep .20 .8 stroke))))
                   (setf col (mix col (vec3 0.48 0.68 0.74) (* stroke .20)))
                   (incf col (* caustic detail (vec3 .19 .30 .34) (+ .25 (* .75 fres))))))
               (setf col (mix (mix (vec3 (* .5 (dot col (vec3 .30 .59 .11)))) (vec3 .13 .10 .23) .50) col (smoothstep .10 .65 (restoration p))))
               (setf frag-color (vec4 (apply-fog col p) (mix 0.74 0.96 fres))))))))))))))

(define-shader sky-shader
  (:vertex
   (out vec2 v-ndc)
   (defun main () void
     (let ((float x (- (* 4.0 (float (== gl-vertex-id 1))) 1.0))
           (float y (- (* 4.0 (float (== gl-vertex-id 2))) 1.0)))
       (setf v-ndc (vec2 x y))
       (setf gl-position (vec4 x y 0.999 1.0)))))
  (:fragment
   (include noise-chunk sky-chunk)
   (uniform mat4 inv-view-proj) (uniform vec3 camera-pos) (uniform float time)
   (uniform vec3 sun-dir) (uniform vec3 sun-color) (uniform float moon-size) (uniform float stars) (uniform vec4 clouds)
   (in vec2 v-ndc) (out vec4 frag-color)
   (defun main () void
     (let ((vec4 w (* inv-view-proj (vec4 v-ndc 1.0 1.0))))
       (let ((vec3 dir (normalize (- (/ (.xyz w) (.w w)) camera-pos))))
         (let ((vec3 col (sky-gradient dir))
               (float ang (acos (clamp (dot dir sun-dir) -1.0 1.0)))
               (float horizon-fade (smoothstep 0.0 0.3 (+ (.y dir) 0.05))))
           ;; ink-wash cloud wisps lit from the moon
           (let ((float wisps (smoothstep 0.55 0.85 (fbm2 (+ (* (/ (.xz dir) (+ (.y dir) 0.45)) 1.4) (* time 0.01)))))
                 (float halo (exp (/ (- (* ang ang)) (* moon-size moon-size 70.0)))))
             (setf col (mix col (* (+ horizon-color 0.08) 1.2) (* wisps 0.38 (- 1.0 (clamp (* (.y dir) 1.4) 0.0 1.0)))))
             (incf col (* sun-color halo 0.55))
             ;; stars: one jittered round dot per angular cell
             (let ((vec3 g (floor (* dir 240.0))) (vec3 f (fract (* dir 240.0))))
               (let ((float h (hash12 (+ (.xy g) (* (.z g) 17.0)))))
                 (let ((float dot-shape (- 1.0 (smoothstep 0.0 (+ 0.12 (* 0.2 (fract (* h 91.0)))) (distance (.xy f) (vec2 0.5)))))
                       (float twinkle (+ 0.6 (* 0.4 (sin (+ (* time 2.0) (* h 100.0)))))))
                   (incf col (* (vec3 0.9 0.95 1.0) (step 0.9965 h) dot-shape twinkle stars horizon-fade 1.6 (- 1.0 (clamp (* halo 3.0) 0.0 1.0)))))))
             ;; the moon: disc with crater shading
             (let ((vec3 tx (normalize (cross (if (> (abs (.y sun-dir)) .95) (vec3 0.0 0.0 1.0) (vec3 0.0 1.0 0.0)) sun-dir))))
               (let ((vec2 muv (/ (vec2 (dot dir tx) (dot dir (cross sun-dir tx))) moon-size))
                     (float disc (- 1.0 (smoothstep (* moon-size 0.97) moon-size ang))))
                 (let ((float cr (fbm2 (+ (* muv 2.4) 7.0))))
                   (let ((vec3 moon-col (mix (vec3 1.0 0.91 0.73) (vec3 0.72 0.69 0.74) (smoothstep 0.38 0.72 cr))))
                     (setf col (mix col (* moon-col 1.65) disc))))))
             ;; Finite-height procedural cloud deck. It scrolls with world position
             ;; and time, not the screen, and masks celestial light behind it.
             (when (and (> (.y dir) .02) (> (.x clouds) .001) (> (.y clouds) .001))
               (let ((vec2 p (* (+ (.xz camera-pos) (* (.xz dir) (/ (max 20.0 (- 110.0 (.y camera-pos))) (max .08 (.y dir))))
                                 (* (vec2 .8 .35) time (.w clouds))) (max .001 (.z clouds)))))
                 (let ((float n (fbm2 (* p (vec2 .62 1.4))))
                       (float edge (- 1.0 (* .65 (clamp (.x clouds) 0.0 1.0)))))
                   (let ((float cover (* (smoothstep (- edge .18) (+ edge .08) n) (smoothstep .025 .19 (.y dir)) (clamp (.y clouds) 0.0 1.0)))
                         (float rim (smoothstep .12 .86 (dot dir sun-dir))))
                     (let ((vec3 cloud-col (mix (* horizon-color .65) (* (+ horizon-color (* sun-color .35)) 1.05) (+ (* .55 rim) (* .35 n)))))
                       (setf col (mix col cloud-col cover)))))))
             (setf frag-color (vec4 col 1.0)))))))))

;;; ===== Particles: every particle is a pure function of (emitter, time, index) ==================================

(defmacro define-particle-programs (&body clauses)
  "Compile the original particle program and an optional GPU-dispatch
   variant from the same DSL body. No separate effect formulas to drift."
  (let* ((vertex (cdr (assoc :vertex clauses)))
         (fragment (cdr (assoc :fragment clauses)))
         (fields '(kind origin start duration radius size speed gravity color-a color-b seed))
         (vm (find 'main vertex :key #'second))
         (fm (find 'main fragment :key #'second))
         (v-decls (remove-if (lambda (f) (or (eq f vm)
                                (and (eq (first f) 'uniform) (member (third f) fields)))) vertex))
         (f-decls (remove-if (lambda (f) (or (eq f fm)
                               (and (eq (first f) 'uniform) (eq (third f) 'kind)))) fragment)))
    `(progn
       (define-shader particle-shader ,@clauses)
       (define-shader particle-batch-shader
         (:vertex ,@v-decls
           (uniform vec4 particle-records 80) (uniform int emitter-total)
           (flat-out int particle-kind)
           (defun main () void
             (let ((int lo 0) (int hi emitter-total))
               ;; Prefix lower-bound search: at most five tests for 16
               ;; descriptors instead of a divergent scan of every emitter.
               (for (j 0 5)
                 (when (>= lo hi) (break))
                 (let ((int mid (/ (+ lo hi) 2)))
                   (if (< gl-instance-id (int (.x (aref particle-records (* mid 5)))))
                       (setf hi mid)
                       (setf lo (+ mid 1)))))
               (let ((int base (* lo 5))
                     (int local-particle-id (- gl-instance-id
                           (if (> lo 0) (int (.x (aref particle-records (* (- lo 1) 5)))) 0))))
                 (let ((vec4 ctl (aref particle-records base))
                       (vec4 place (aref particle-records (+ base 1)))
                       (vec4 motion (aref particle-records (+ base 2)))
                       (vec4 color-a (aref particle-records (+ base 3)))
                       (vec4 color-b (aref particle-records (+ base 4))))
                   (let ((int kind (int (.y ctl))) (float start (.z ctl)) (float duration (.w ctl))
                         (vec3 origin (.xyz place)) (float radius (.w place))
                         (float size (.x motion)) (float speed (.y motion))
                         (float gravity (.z motion)) (float seed (.w motion)))
                     (setf particle-kind kind)
                     ,@(subst 'local-particle-id 'gl-instance-id (cddddr vm))))))))
         (:fragment ,@f-decls (flat-in int particle-kind)
           (defun main () void ,@(subst 'particle-kind 'kind (cddddr fm))))))))

(define-particle-programs
  (:vertex
   (include noise-chunk)
   (uniform mat4 view-proj) (uniform vec3 cam-right) (uniform vec3 cam-up) (uniform float time)
   (uniform int kind) (uniform vec3 origin) (uniform float start) (uniform float duration)
   (uniform float radius) (uniform float size) (uniform float speed) (uniform float gravity)
   (uniform vec4 color-a) (uniform vec4 color-b) (uniform float seed)
   (out vec2 v-corner) (out vec4 v-color) (out float v-aux)
   (defun main () void
     (let ((float id (float gl-instance-id))
           (vec2 corner (vec2 (- (* 2.0 (float (or (== gl-vertex-id 1) (== gl-vertex-id 3)))) 1.0)
                              (- (* 2.0 (float (>= gl-vertex-id 2))) 1.0)))
           (float age (- time start)))
       (let ((vec4 r (vec4 (hash11 (+ id seed)) (hash11 (+ (* id 1.7) seed 3.1))
                           (hash11 (+ (* id 2.3) seed 7.7)) (hash11 (+ (* id 3.1) seed 11.3))))
             (float f (if (> duration 0.0) (/ age duration) (fract (+ (/ age (if (or (== kind 6) (== kind 8)) (max gravity 1.6) (if (or (== kind 11) (== kind 12)) (max gravity 0.5) 1.6))) (hash11 (+ id seed))))))
             (vec3 pos origin) (float alpha 1.0) (float scale 1.0)
             (vec3 axis (vec3 0.0 1.0 0.0)) (float stretch 0.0) (float aux 0.0))
         (let ((vec4 col (mix color-a color-b (.z r)))
               (float u (clamp f 0.0 1.0)))
           (if (== kind 0)                         ; firefly: lazy wandering lights
               (progn
                 (setf pos (+ origin (* radius (+ 0.3 (* 0.7 (.w r)))
                                        (vec3 (sin (+ (* time (+ 0.2 (* 0.3 (.x r)))) (* 6.28 (.y r))))
                                              (* 0.4 (sin (+ (* time (+ 0.25 (* 0.3 (.y r)))) (* 6.28 (.z r)))))
                                              (cos (+ (* time (+ 0.22 (* 0.3 (.z r)))) (* 6.28 (.w r))))))))
                 (setf alpha (+ 0.15 (* 0.85 (smoothstep 0.2 1.0 (sin (+ (* time (+ 1.2 (* 2.0 (.x r)))) (* 6.28 (.y r)))))))))
               (if (== kind 1)                     ; spark: ballistic burst
                   (progn
                     (let ((vec3 dir (normalize (- (* (vec3 (.x r) (+ 0.25 (* 0.9 (.y r))) (.z r)) 2.0) (vec3 1.0 0.0 1.0))))
                           (float a (* u (max duration 1.6))))
                       (setf pos (+ origin (* dir speed a) (vec3 0.0 (* 0.5 gravity a a) 0.0))))
                     (setf alpha (- 1.0 f))
                     (setf scale (- 1.0 (* 0.5 f))))
                   (if (== kind 2)                 ; bloom: petals spiralling upward
                       (progn
                         (let ((float ang (+ (* 6.28 (.x r)) (* age 0.9)))
                               (float rad (* radius (+ 0.15 (* 0.85 (.y r))) (smoothstep 0.0 0.3 f))))
                           (setf pos (+ origin (vec3 (* (cos ang) rad) (+ (* u speed (+ 0.4 (.z r))) (* 0.12 (sin (+ (* age 3.0) (* 6.0 (.w r)))))) (* (sin ang) rad)))))
                         (setf alpha (sin (* 3.14159 u))))
                       (if (== kind 3)             ; curse: drifting "(" glyphs of the Open Bracket
                           (progn
                             (setf pos (+ origin (vec3 (* (- (.y r) 0.5) 2.0 radius) (* f speed) (* (- (.z r) 0.5) 2.0 radius))
                                          (vec3 (* 0.4 (sin (+ (* age 0.7) (* 6.0 (.w r))))) 0.0 0.0)))
                             (setf alpha (* 0.85 (sin (* 3.14159 f))))
                             (setf aux 8.0)
                             (setf scale (+ 0.7 (* 0.6 (.w r)))))
                           (when (== kind 4)       ; leaf: falling, swaying leaves
                             (setf pos (+ origin (vec3 (* (- (.x r) 0.5) 2.0 radius) (- (* speed (- 1.0 f))) (* (- (.y r) 0.5) 2.0 radius))
                                          (vec3 (* 0.6 (sin (+ (* age 1.3) (* 9.0 (.z r))))) 0.0 (* 0.6 (cos (+ (* age 1.1) (* 9.0 (.w r))))))))
                             (setf alpha (sin (* 3.14159 f))))))))
           (when (== kind 5)                       ; ember: flickering sparks that rise on the heat, hot at first, cooling as they go
             (setf pos (+ origin (vec3 (* (- (.x r) 0.5) 2.0 radius (+ 0.4 u)) (* speed u (+ 0.5 (.y r))) (* (- (.z r) 0.5) 2.0 radius (+ 0.4 u)))
                          (vec3 (* 0.35 (sin (+ (* age 3.0) (* 40.0 (.w r))))) 0.0 (* 0.35 (cos (+ (* age 2.6) (* 30.0 (.w r))))))))
             (setf alpha (* (smoothstep 0.0 0.1 u) (- 1.0 u) (+ 0.65 (* 0.35 (sin (+ (* age 30.0) (* 50.0 (.x r))))))))
             (setf scale (- 1.0 (* 0.6 u)))
             (setf col (mix color-a color-b u)))
           (when (== kind 6)                       ; smoke: soft puffs that climb, spread and thin out
             (setf pos (+ origin (vec3 (* (- (.x r) 0.5) radius) (* speed u (+ 0.4 (.y r))) (* (- (.z r) 0.5) radius))
                          (vec3 (* 0.3 u (sin (+ (* age 0.8) (* 20.0 (.w r))))) 0.0 0.0)))
             (setf alpha (* (smoothstep 0.0 0.15 u) (- 1.0 u) 0.7))
             (setf scale (+ 0.6 (* 2.2 u)))
             (setf col (mix color-a color-b u)))
           (when (== kind 7)                       ; streak: a spark drawn as the line it travels along
             (let ((vec3 dir (normalize (- (* (vec3 (.x r) (+ 0.25 (* 0.9 (.y r))) (.z r)) 2.0) (vec3 1.0 0.0 1.0))))
                   (float a (* u (max duration 1.6))))
               (let ((vec3 vel (+ (* dir speed) (vec3 0.0 (* gravity a) 0.0))))
                 (setf pos (+ origin (* dir speed a) (vec3 0.0 (* 0.5 gravity a a) 0.0)))
                 (setf axis (normalize vel))
                 (setf stretch (* size (+ 1.5 (* 0.8 (length vel)))))))
             (setf alpha (- 1.0 u))
             (setf scale (- 1.0 (* 0.4 u)))
             (setf col (mix color-a color-b u)))
           (when (== kind 8)                       ; petal: tumbling, swaying down (or up, with negative speed) on the wind
             (setf pos (+ origin (vec3 (+ (* (- (.x r) 0.5) 2.0 radius) (* 0.7 (sin (+ (* age 1.4) (* 9.0 (.z r))))))
                                       (* speed (- 1.0 u))
                                       (+ (* (- (.y r) 0.5) 2.0 radius) (* 0.7 (cos (+ (* age 1.1) (* 9.0 (.w r)))))))))
             (setf alpha (* (smoothstep 0.0 0.1 u) (- 1.0 (smoothstep 0.9 1.0 u))))
             (setf aux (+ (* age (+ 1.5 (.x r))) (* 6.28 (.w r)))))
           (when (== kind 9)                       ; star: a little four-pointed twinkle that blinks in and out
             (setf pos (+ origin (vec3 (* (- (.x r) 0.5) 2.0 radius) (* (- (.y r) 0.3) 1.6 radius) (* (- (.z r) 0.5) 2.0 radius))))
             (setf alpha (* (pow (max 0.0 (sin (+ (* age (+ 1.5 (* 2.0 (.x r)))) (* 6.28 (.y r))))) 2.0) (if (> duration 0.0) (sin (* 3.14159 u)) 1.0)))
             (setf scale (+ 0.6 (* 0.8 (.w r)))))
           (when (== kind 10)                      ; glyph: magic punctuation that drifts up and fades
             (setf pos (+ origin (vec3 (* (- (.x r) 0.5) 2.0 radius) (* u speed (+ 0.5 (.y r))) (* (- (.z r) 0.5) 2.0 radius))
                          (vec3 (* 0.3 (sin (+ (* age 0.9) (* 20.0 (.w r))))) 0.0 0.0)))
             (setf alpha (* 0.9 (sin (* 3.14159 u))))
             (setf scale (+ 0.7 (* 0.5 (.w r))))
             (let ((float k (floor (* (.w r) 8.0))))
               (setf aux (if (== k 0.0) 8.0 (if (== k 1.0) 9.0 (if (== k 2.0) 59.0 (if (== k 3.0) 61.0 (if (== k 4.0) 91.0 (if (== k 5.0) 93.0 (if (== k 6.0) 10.0 6.0))))))))))
           (when (== kind 11)                      ; rain: thin fast streaks falling through a column of sky (SPEED is the height, GRAVITY the seconds a drop takes)
             (setf pos (+ origin (vec3 (* (- (.x r) 0.5) 2.0 radius) (* speed (- 1.0 u)) (* (- (.z r) 0.5) 2.0 radius))))
             (setf axis (normalize (vec3 0.12 1.0 0.04)))
             (setf stretch (* size 7.0))
             (setf alpha (* 0.5 (smoothstep 0.0 0.05 u) (- 1.0 (smoothstep 0.95 1.0 u)))))
           (when (== kind 12)                      ; snow: slow flakes that wander down
             (setf pos (+ origin (vec3 (+ (* (- (.x r) 0.5) 2.0 radius) (* 0.8 (sin (+ (* age 0.7) (* 30.0 (.w r))))))
                                       (* speed (- 1.0 u))
                                       (+ (* (- (.z r) 0.5) 2.0 radius) (* 0.8 (cos (+ (* age 0.6) (* 20.0 (.w r)))))))))
             (setf alpha (* 0.9 (smoothstep 0.0 0.05 u) (- 1.0 (smoothstep 0.95 1.0 u))))
             (setf scale (+ 0.6 (* 0.6 (.w r)))))
           (when (== kind 13) ;; coloured water droplets, with ballistic arcs
             (let ((float a (* 6.28318 (.x r))) (float t0 (* u (max duration 0.5))))
               (setf pos (+ origin (vec3 (* (cos a) (+ (* radius (.z r) .35) (* speed t0)))
                                         (- (* speed t0 (+ .45 (.y r))) (* .5 (abs gravity) t0 t0))
                                         (* (sin a) (+ (* radius (.z r) .35) (* speed t0)))))))
             (setf alpha (* (smoothstep 0.0 .08 u) (- 1.0 (smoothstep .68 1.0 u))))
             (setf scale (+ .5 (* .65 (.w r))))
             (setf col (mix color-a color-b (* .6 u))))
           (when (== kind 14) ;; tumbling six-sided snow crystal
             (let ((float a (+ (* 6.28318 (.x r)) (* age 1.7))))
               (setf pos (+ origin (vec3 (* (cos a) radius (+ .2 u))
                                         (+ (* speed u (+ .15 (.y r))) (* -.5 u u))
                                         (* (sin a) radius (+ .2 u))))))
             (setf alpha (* (smoothstep 0.0 .08 u) (- 1.0 u)))
             (setf aux (+ (* age 2.7) (* 6.28 (.z r))))
             (setf scale (+ .65 (* .6 (.w r))))
             (setf col (mix color-a color-b (* .45 u))))
           (when (== kind 15) ;; curled flame, hot core cooling toward the tip
             (let ((float pulse (sin (+ (* age 8.0) (* 6.28 (.w r))))))
               (setf pos (+ origin (vec3 (+ (* (- (.x r) .5) 2.0 radius) (* .20 pulse u))
                                         (* speed u (+ .5 (.y r)))
                                         (* (- (.z r) .5) 2.0 radius)))))
             (setf alpha (* (smoothstep 0.0 .07 u) (- 1.0 u)))
             (setf scale (+ .6 (* .5 (.w r))))
             (setf aux (* .3 (sin (+ (* age 5.0) (* (.x r) 6.28)))))
             (setf col (mix color-a color-b u)))
           (when (or (== kind 16) (== kind 17))
             ;; Small actual ink droplets and rising diamond-shaped rune motes.
             (let ((float a (+ (* 6.28318 (.x r)) (* age (if (== kind 17) 1.7 .2))))
                   (float d (+ (* radius (.z r) .45) (* speed u (+ .35 (.y r))))))
               (setf pos (+ origin (vec3 (* (cos a) d)
                                         (+ (* speed u (+ .25 (.w r))) (* gravity u u .30))
                                         (* (sin a) d)))))
             (setf alpha (* (smoothstep .0 .08 u) (- 1.0 (smoothstep .65 1.0 u))))
             (setf aux (+ (* 6.28318 (.y r)) (* age 2.0)))
             (setf scale (* (+ .4 (* .6 (.z r))) (- 1.0 (* .45 u))))
             (setf col (mix color-a color-b (* .5 u))))
           (when (or (< f 0.0) (> f 1.0))
             (when (> duration 0.0) (setf alpha 0.0)))
           (let ((vec3 world (+ pos (* (+ (* cam-right (.x corner)) (* cam-up (.y corner))) size scale))))
             (when (> stretch 0.0)
               (let ((vec3 across (normalize (cross axis (cross cam-right cam-up)))))
                 (setf world (+ pos (* axis (.y corner) stretch scale) (* across (.x corner) size 0.35 scale)))))
             (setf v-corner corner)
             (setf v-aux aux)
             (let ((vec4 clip (* view-proj (vec4 world 1.0))))
               ;; weather falls all round the camera: drops that pass right by it fade out instead of filling the screen
               (setf v-color (vec4 (.rgb col) (* (.a col) alpha (if (or (== kind 11) (== kind 12)) (smoothstep 1.5 6.0 (.w clip)) 1.0))))
               (setf gl-position clip))))))))
  (:fragment
   (include noise-chunk)
   (uniform int kind) (uniform sampler2d font-atlas)
   (in vec2 v-corner) (in vec4 v-color) (in float v-aux) (out vec4 frag-color)
   (defun main () void
     (when (== kind 16)
       (let ((vec2 p v-corner) (float d (length v-corner)))
         (let ((float rough (vnoise (+ (* p 4.0) v-aux)))
               (float a0 (- 1.0 (smoothstep .68 1.0 (+ d (* .30 (vnoise (+ (* p 8.0) v-aux))))))))
           (setf frag-color (vec4 (* (.rgb v-color) (+ .28 (* .30 rough))) (* (.a v-color) a0)))))
       (return))
     (when (== kind 17)
       (let ((float cs (cos v-aux)) (float sn (sin v-aux)))
         (let ((vec2 p (vec2 (+ (* cs (.x v-corner)) (* sn (.y v-corner)))
                              (- (* cs (.y v-corner)) (* sn (.x v-corner))))))
           (let ((float d (+ (abs (.x p)) (* .68 (abs (.y p))))))
             (let ((float a0 (- 1.0 (smoothstep .72 .92 d)))
                   (float edge (exp (* -55.0 (pow (- d .58) 2.0))))
                   (float core (exp (* -10.0 (dot p p)))))
               (setf frag-color (vec4 (+ (* (.rgb v-color) (+ .60 (* 1.0 edge))) (* (vec3 .75 .80 .92) core .40)) (* (.a v-color) a0)))))))
       (return))
     (if (== kind 13)
         (let ((vec2 p v-corner))
           (let ((float width (mix .68 .20 (smoothstep -.28 .86 (.y p))))
                 (float d (length (vec2 (/ (.x p) width) (* (.y p) 1.05)))))
             (let ((float a (- 1.0 (smoothstep .65 1.0 d)))
                   (float gleam (exp (* -17.0 (dot (+ p (vec2 .22 -.12)) (+ p (vec2 .22 -.12)))))))
               (setf frag-color (vec4 (mix (.rgb v-color) (vec3 .90 1.0 1.0) (* .65 gleam)) (* (.a v-color) a))))))
         (if (== kind 14)
             (let ((float a0 (- (atan (.y v-corner) (.x v-corner)) v-aux))
                   (float r (length v-corner)))
               (let ((float arms (- 1.0 (smoothstep .05 .38 (abs (sin (* 3.0 a0)))))))
                 (let ((float a (* (- 1.0 (smoothstep .78 1.0 r)) (max arms (- 1.0 (smoothstep .10 .23 r))))))
                   (setf frag-color (vec4 (.rgb v-color) (* (.a v-color) a))))))
             (if (== kind 15)
                 (let ((float y (.y v-corner)) (float x (- (.x v-corner) (* v-aux (+ .2 (.y v-corner))))))
                   (let ((float width (* .7 (- 1.0 (smoothstep -.25 1.0 y))))
                         (float edge (- 1.0 (smoothstep .68 1.0 (abs y)))))
                     (let ((float a (* edge (- 1.0 (smoothstep (* width .32) (max .03 width) (abs x)))))
                           (float core (- 1.0 (smoothstep .03 .25 (abs x)))))
                       (setf frag-color (vec4 (mix (.rgb v-color) (vec3 1.0 .72 .19) (* .45 core)) (* (.a v-color) a))))))
     (if (or (== kind 3) (== kind 10))
         (let ((vec2 uv (+ (* v-corner 0.5) 0.5))
               (float gcol (mod v-aux 16.0)) (float grow (floor (/ v-aux 16.0))))
           (let ((float a (.r (texture font-atlas (vec2 (/ (+ (* gcol 8.0) (* 8.0 (.x uv))) 128.0) (/ (+ (* grow 8.0) (* 8.0 (- 1.0 (.y uv)))) 128.0))))))
             (setf frag-color (vec4 (* (.rgb v-color) (if (== kind 10) 1.6 1.0)) (* (.a v-color) a)))))
         (if (== kind 6)
             (let ((float d (length v-corner)))
               (let ((float a (* (pow (max 0.0 (- 1.0 d)) 1.6) (+ 0.7 (* 0.5 (vnoise (+ (* v-corner 3.0) (* v-aux 1.0))))))))
                 (setf frag-color (vec4 (.rgb v-color) (* (.a v-color) a)))))
             (if (or (== kind 7) (== kind 11))
                 (let ((float a (* (- 1.0 (smoothstep 0.0 1.0 (abs (.x v-corner)))) (- 1.0 (smoothstep 0.55 1.0 (abs (.y v-corner)))))))
                   (setf frag-color (vec4 (* (.rgb v-color) (+ 0.6 (* 1.4 a))) (* (.a v-color) a))))
                 (if (== kind 8)
                     (let ((float cs (cos v-aux)) (float sn (sin v-aux)))
                       (let ((vec2 p (vec2 (+ (* cs (.x v-corner)) (* sn (.y v-corner))) (- (* cs (.y v-corner)) (* sn (.x v-corner))))))
                         (let ((float d (length (vec2 (* (.x p) 0.75) (* (.y p) 1.7)))))
                           (let ((float a (- 1.0 (smoothstep 0.55 1.0 d))))
                             (setf frag-color (vec4 (* (.rgb v-color) (+ 0.8 (* 0.5 (.y p)))) (* (.a v-color) a)))))))
                     (if (== kind 9)
                         (let ((float ax (abs (.x v-corner))) (float ay (abs (.y v-corner))))
                           (let ((float star (- 1.0 (smoothstep 0.0 1.0 (+ (sqrt ax) (sqrt ay)))))
                                 (float core (exp (* -7.0 (dot v-corner v-corner)))))
                             (let ((float a (clamp (+ (* 1.4 star) core) 0.0 1.0)))
                               (setf frag-color (vec4 (* (.rgb v-color) (+ 0.5 (* 0.82 a))) (* (.a v-color) a))))))
                         (let ((float a (- 1.0 (smoothstep 0.25 1.0 (length v-corner)))))
                           (setf frag-color (vec4 (* (.rgb v-color) (+ 0.4 (* 0.88 a))) (* (.a v-color) a)))))))))))))))

;;; ===== Post-processing ====================================================================================

(define-shader bright-shader
  (:vertex (include fullscreen-vertex))
  (:fragment
   (in vec2 v-uv) (out vec4 frag-color) (uniform sampler2d source) (uniform float threshold)
   (defun main () void
     (let ((vec3 c (.rgb (texture source v-uv))))
       (let ((float lum (dot c (vec3 0.2126 0.7152 0.0722))))
         (setf frag-color (vec4 (* c (smoothstep threshold (+ threshold 0.9) lum)) 1.0)))))))

(define-shader blur-shader
  (:vertex (include fullscreen-vertex))
  (:fragment
   (in vec2 v-uv) (out vec4 frag-color) (uniform sampler2d source) (uniform vec2 step-dir)
   (defun main () void
     (let ((vec3 sum (* (.rgb (texture source v-uv)) 0.2270270270)))
       (incf sum (* (+ (.rgb (texture source (+ v-uv (* step-dir 1.3846153846))))
                       (.rgb (texture source (- v-uv (* step-dir 1.3846153846))))) 0.3162162162))
       (incf sum (* (+ (.rgb (texture source (+ v-uv (* step-dir 3.2307692308))))
                       (.rgb (texture source (- v-uv (* step-dir 3.2307692308))))) 0.0702702703))
       (setf frag-color (vec4 sum 1.0))))))

(define-shader composite-shader
  (:vertex (include fullscreen-vertex))
  (:fragment
   (include noise-chunk)
   (in vec2 v-uv) (out vec4 frag-color)
   (uniform sampler2d scene) (uniform sampler2d bloom-near) (uniform sampler2d bloom-far)
   (uniform float exposure) (uniform float bloom-amount) (uniform float vignette) (uniform float grain)
   (uniform float saturation) (uniform vec3 tint) (uniform float moon-time) (uniform float time)
   (uniform float contrast) (uniform vec4 shadow-tint) (uniform vec4 highlight-tint)
   (uniform vec2 viewport) (uniform vec2 scene-texel) (uniform float aa-strength)
   (uniform float aberration) (uniform float radial) (uniform vec2 focus) (uniform vec4 shock) (uniform float flash)
   (defun aces ((vec3 x)) vec3
     (return (clamp (/ (* x (+ (* 2.51 x) 0.03)) (+ (* x (+ (* 2.43 x) 0.59)) 0.14)) 0.0 1.0)))
   (defun warped ((vec2 uv)) vec2
     (when (< (abs (.w shock)) 0.0001) (return uv))
     ;; a shock wave pushes the picture outward along a thin ring: shock = (centre-x centre-y radius strength)
     (let ((vec2 d (* (- uv (.xy shock)) (vec2 (/ (.x viewport) (.y viewport)) 1.0))))
       (let ((float dist (max (length d) 0.0001)))
         (let ((float ring (exp (* -1.0 (pow (/ (- dist (.z shock)) 0.06) 2.0)))))
           (return (+ uv (* (/ d dist) ring (.w shock) (vec2 (/ (.y viewport) (.x viewport)) 1.0))))))))
   ;; Contrast-aware directional anti-aliasing performed in the existing
   ;; composite pass. Texel offsets follow the actual internal scene size,
   ;; not the window size. Flat areas bypass directional re-sampling, and
   ;; full MSAA Quality leaves this filter disabled.
   (defun scene-luma ((vec3 colour)) float
     (let ((float l (max 0.0 (dot colour (vec3 .2126 .7152 .0722)))))
       (return (/ l (+ 1.0 l)))))
   (defun clean-scene ((vec2 uv)) vec3
     (let ((vec3 center (.rgb (texture scene uv))))
       (when (< aa-strength .001) (return center))
       (let ((float c (scene-luma center))
             (float nw (scene-luma (.rgb (texture scene (+ uv (* scene-texel (vec2 -1.0 1.0)))))))
             (float ne (scene-luma (.rgb (texture scene (+ uv (* scene-texel (vec2 1.0 1.0)))))))
             (float sw (scene-luma (.rgb (texture scene (+ uv (* scene-texel (vec2 -1.0 -1.0)))))))
             (float se (scene-luma (.rgb (texture scene (+ uv (* scene-texel (vec2 1.0 -1.0))))))))
         (let ((float hi (max c (max (max nw ne) (max sw se))))
               (float lo (min c (min (min nw ne) (min sw se)))))
           (when (< (- hi lo) (max .024 (* .115 hi))) (return center))
           (let ((vec2 dir (vec2 (- (+ sw se) (+ nw ne)) (- (+ nw sw) (+ ne se))))
                 (float reduce (max .0078125 (* (+ nw ne sw se) .03125))))
             (let ((float norm (/ 1.0 (+ (min (abs (.x dir)) (abs (.y dir))) reduce))))
               (setf dir (* (clamp (* dir norm) (vec2 -5.0) (vec2 5.0)) scene-texel))
               (let ((vec3 a (* .5 (+ (.rgb (texture scene (+ uv (* dir -.1666667))))
                                      (.rgb (texture scene (+ uv (* dir .1666667))))))))
                 (let ((vec3 b (+ (* .5 a) (* .25 (+ (.rgb (texture scene (+ uv (* dir -.5))))
                                                     (.rgb (texture scene (+ uv (* dir .5)))))))))
                   (let ((float lb (scene-luma b)))
                     (return (mix center (if (or (< lb lo) (> lb hi)) a b) aa-strength)))))))))))
   (defun sample-scene ((vec2 uv0)) vec3
     ;; chromatic aberration and radial blur both pull the sample toward FOCUS; either may be zero
     (let ((vec2 uv (warped uv0)) (vec3 result (vec3 0.0)))
       (if (and (< radial 0.0001) (< aberration 0.0001))
           (setf result (clean-scene uv))
           (let ((vec2 dir (- uv focus)) (vec3 sum (vec3 0.0)))
             (for (i 0 6)
               (let ((vec2 p (- uv (* dir radial (/ (float i) 6.0)))))
                 (incf sum (vec3 (.r (texture scene (+ p (* dir aberration))))
                                 (.g (texture scene p))
                                 (.b (texture scene (- p (* dir aberration))))))))
             (setf result (/ sum 6.0))))
       (return result)))
   (defun main () void
     (let ((vec2 uv (warped v-uv)))
       (let ((vec3 col (sample-scene v-uv))
             (vec3 glow (+ (.rgb (texture bloom-near uv)) (* 1.3 (.rgb (texture bloom-far uv))))))
         (setf col (+ col (* glow bloom-amount)))
         (setf col (aces (* col exposure)))
         (setf col (pow col (vec3 0.4545)))
         (let ((float lum (dot col (vec3 0.2126 0.7152 0.0722))))
           (setf col (mix (vec3 lum) col saturation))
           (setf col (mix col (* (vec3 lum) (vec3 0.78 0.9 1.25)) (* moon-time 0.4)))
           ;; Exposure/tonemap remain scene-linear; contrast and split tone act on
           ;; display values before UI. Neutral controls reproduce the old grade.
           (setf col (clamp (+ (* (- col .5) (max 0.0 contrast)) .5) 0.0 1.0))
           (setf col (* col (mix (vec3 1.0) (.rgb shadow-tint) (* (clamp (.a shadow-tint) 0.0 1.0) (- 1.0 (smoothstep .12 .65 lum))))))
           (setf col (* col (mix (vec3 1.0) (.rgb highlight-tint) (* (clamp (.a highlight-tint) 0.0 1.0) (smoothstep .35 .95 lum)))))
           (setf col (* col tint))
           (incf col (* flash (vec3 1.0 0.95 0.85)))
           (let ((float vig (smoothstep 0.35 1.15 (length (* (- v-uv 0.5) (vec2 (/ (.x viewport) (.y viewport)) 1.0) 1.15))))
                 (float paper (vnoise (* v-uv viewport 0.45))))
             (setf col (* col (- 1.0 (* vignette vig))))
             (setf col (* col (+ 0.986 (* 0.014 paper))))
             (incf col (* (- (hash12 (+ (* v-uv viewport) (* time 61.0))) 0.5) grain))
             (setf frag-color (vec4 col 1.0)))))))))

(define-shader ui-shader
  (:vertex
   (in 0 vec2 a-pos) (in 1 vec2 a-uv) (in 2 vec4 a-color)
   (uniform vec4 xform)
   (out vec2 v-uv) (out vec4 v-color)
   (defun main () void
     (setf v-uv a-uv) (setf v-color a-color)
     (setf gl-position (vec4 (+ (* (.x a-pos) (.x xform)) (.z xform)) (+ (* (.y a-pos) (.y xform)) (.w xform)) 0.0 1.0))))
  (:fragment
   (in vec2 v-uv) (in vec4 v-color) (out vec4 frag-color) (uniform sampler2d font-atlas)
   (defun main () void
     (setf frag-color (vec4 (.rgb v-color) (* (.a v-color) (.r (texture font-atlas v-uv))))))))

(defun all-shaders ()
  "PURE: shader name -> SHADER-SPEC for every program the renderer needs."
  (pmap-from-alist (list (cons :shadow (shadow-shader)) (cons :toon (toon-shader)) (cons :outline (outline-shader))
                         (cons :terrain (terrain-shader)) (cons :glow (glow-shader)) (cons :water (water-shader))
                         (cons :energy (energy-shader)) (cons :shell (shell-shader))
                         (cons :ink-seal (ink-seal-shader)) (cons :spell-coat (spell-coat-shader))
                         (cons :vortex (vortex-shader)) (cons :spell-volume (spell-volume-shader))
                         (cons :sky (sky-shader)) (cons :particle (particle-shader)) (cons :bright (bright-shader))
                         (cons :blur (blur-shader)) (cons :composite (composite-shader)) (cons :ui (ui-shader)))))
