;;;; New procedural VFX materials. Both consume regular packed instances:
;;;; params = (intensity, normalized age, seed, element family).
;;;; No texture assets, no extra render targets, OpenGL 3.3, renderer owns blending.
(in-package :leaf-gl)

(define-glsl-chunk ink-line-chunk
  (defun ink-line ((float d) (float width)) float
    ;; Derivative-aware antialiasing keeps tiny strokes legible at distance.
    (let ((float aa (max 0.002 (* 1.1 (fwidth d)))))
      (return (- 1.0 (smoothstep (max 0.0 (- width aa)) (+ width aa) (abs d))))))
  (defun ink-life ((float age)) float
    (return (* (smoothstep 0.0 0.10 (+ age 0.035)) (- 1.0 (smoothstep 0.50 1.0 age)))))
  (defun ink-light ((vec3 world)) float
    (return (exp (* -0.60 fog-density (distance world camera-pos))))))

(define-shader ink-seal-shader
  (:vertex (include shell-vertex))
  (:fragment
   (include noise-chunk fog-chunk ink-line-chunk)
   (uniform float time)
   (in vec3 v-world) (in vec3 v-normal) (in vec4 v-color) (in vec4 v-params) (in vec2 v-uv)
   (out vec4 frag-color)
   (defun main () void
     ;; Circle meshes have polar UVs; angle 0..1, radius 0..1.
     (let ((float r (.y v-uv)) (float a (* 6.2831853 (.x v-uv)))
           (float age (saturate (.y v-params))) (float seed (.z v-params))
           (int family (int (+ .5 (.w v-params)))))
       (let ((vec2 p (* r (vec2 (cos a) (sin a))))
             (float turn (+ a (* time .55) (* seed .13)))
             (float fade (* (ink-life age) (ink-light v-world) (.a v-color)))
             (float reveal (smoothstep .0 .30 (+ age .09))))
         (let ((float grain (vnoise (+ (* p 29.0) seed)))
               (float ring (max (ink-line (- r .82) .012) (ink-line (- r .67) .008)))
               (float ticks (* (ink-line (sin (* 12.0 turn)) .20)
                               (smoothstep .69 .72 r) (- 1.0 (smoothstep .78 .81 r))))
               (float motif 0.0) (float trace 0.0))
           ;; Every family has its own moving silhouette, not merely a recolour.
           (if (== family 1) ; water — spiral and ripple crests
               (progn (setf motif (ink-line (- r (+ .40 (* .09 (sin (+ (* 3.0 turn) (* time 1.5)))))) .017))
                      (setf trace (ink-line (sin (- (* 29.0 r) (* time 5.0))) .15)))
               (if (== family 2) ; frost — six pointed etched branches
                   (progn (setf motif (* (ink-line (sin (* 3.0 a)) .085) (- 1.0 (smoothstep .49 .56 r))))
                          (setf trace (* (ink-line (sin (+ (* 3.0 a) (* 13.0 r))) .12)
                                         (smoothstep .20 .26 r))))
                   (if (== family 3) ; fire — flame petals
                       (progn (setf motif (ink-line (- r (+ .34 (* .18 (cos (- (* 5.0 turn) (* time .9)))))) .020))
                              (setf trace (ink-line (sin (+ (* 21.0 r) (* 5.0 a) (* -4.0 time))) .13)))
                       (if (== family 4) ; storm — angular electric crown
                           (progn (setf motif (ink-line (- r (+ .25 (* .26 (abs (sin (* 3.0 turn)))))) .022))
                                  (setf trace (* (ink-line (sin (+ (* 7.0 a) (* 18.0 r) (* -7.0 time))) .11)
                                                 (step .45 grain))))
                           (if (== family 5) ; restoration — botanical rosette
                               (progn (setf motif (ink-line (- r (+ .30 (* .19 (cos (* 4.0 turn))))) .018))
                                      (setf trace (* (ink-line (sin (* 4.0 a)) .11) (smoothstep .13 .24 r))))
                               (if (== family 6) ; ward — paired hexagonal protection
                                   (progn (setf motif (ink-line (- (* r (cos (- (mod (+ a .5235988) 1.0471976) .5235988))) .42) .018))
                                          (setf trace (ink-line (- r .51) .009)))
                                   (progn (setf motif (max (ink-line (- r .38) .016)
                                                           (* (ink-line (sin (* 4.0 turn)) .09) (- 1.0 (smoothstep .52 .57 r)))))
                                          (setf trace (ink-line (- r (+ .18 (* .06 (sin (* 8.0 turn))))) .012)))))))))
           (let ((float arc (- 1.0 (smoothstep reveal (+ reveal .035) (fract (+ (.x v-uv) (* seed .071))))))
                 (float inner (- 1.0 (smoothstep .51 .66 r)))
                 (float paper (+ .75 (* .25 grain))))
             (let ((float lines (* arc paper (max ring (max ticks (* inner (max motif (* .36 trace)))))))
                   (float wash (* (- 1.0 (smoothstep .68 .88 r)) (+ .22 (* .35 grain))))
                   (float edge (max (ink-line (- r .82) .028) (ink-line (- r .67) .020))))
               (let ((float alpha (saturate (* fade (.x v-params) (+ (* .86 lines) (* .20 wash) (* .20 edge)))))
                     (vec3 pigment (mix (* (.rgb v-color) .14) (* (.rgb v-color) (+ 1.2 (* .6 lines))) (smoothstep .10 .80 lines))))
                 (setf frag-color (vec4 pigment alpha)))))))))))

(define-shader spell-coat-shader
  (:vertex (include shell-vertex))
  (:fragment
   (include noise-chunk fog-chunk ink-line-chunk)
   (uniform float time)
   (in vec3 v-world) (in vec3 v-normal) (in vec4 v-color) (in vec4 v-params) (in vec2 v-uv)
   (out vec4 frag-color)
   (defun main () void
     (let ((float age (saturate (.y v-params))) (float seed (.z v-params))
           (int family (int (+ .5 (.w v-params)))) (vec3 n (normalize v-normal))
           (vec3 view-dir (normalize (- camera-pos v-world))))
       (let ((float rim (pow (- 1.0 (abs (dot n view-dir))) 2.0))
             (float wave (vnoise (+ (* v-uv (vec2 8.0 5.0)) (vec2 seed (* time -1.5)))))
             (float life (* (ink-life age) (ink-light v-world) (.a v-color)))
             (float line 0.0) (float ink 0.0))
         (if (== family 1) ; surging water ribbons and caustic streaks
             (progn (setf line (ink-line (sin (+ (* 34.0 (.y v-uv)) (* 6.0 wave) (* -5.0 time))) .15))
                    (setf ink (* .25 wave)))
             (if (== family 2) ; faceted ice striations
                 (progn (setf line (max (ink-line (sin (+ (* 16.0 (.x v-uv)) (* 7.0 (.y v-uv)))) .09)
                                        (ink-line (sin (- (* 18.0 (.y v-uv)) (* 9.0 (.x v-uv)))) .07)))
                        (setf ink (* .65 (step .52 wave))))
                 (if (== family 3) ; rising flame tongues
                     (progn (setf line (smoothstep .43 .86 (vnoise (+ (* v-uv (vec2 9.0 4.0)) (vec2 seed (* -3.5 time))))))
                            (setf ink (* .55 (smoothstep .25 .96 (.y v-uv)))))
                     (if (== family 4) ; crackling arc strands
                         (progn (setf line (ink-line (sin (+ (* 25.0 (.x v-uv)) (* 10.0 wave) (* 5.0 time))) .12))
                                (setf ink (* .52 (step .55 wave))))
                         (progn (setf line (max (ink-line (sin (+ (* 18.0 (.y v-uv)) (* 3.0 wave) (* -1.6 time))) .08)
                                                (ink-line (sin (* 19.0 (.x v-uv))) .055)))
                                (setf ink (* .30 wave)))))))
         (let ((float strength (saturate (.x v-params)))
               (vec3 colour (mix (* (.rgb v-color) (- .66 (* .35 ink)))
                                 (mix (* (.rgb v-color) 1.55) (vec3 1.0 .96 .88) .35)
                                 (saturate (+ (* .75 line) (* .65 rim))))))
           (setf frag-color (vec4 colour (* life strength (min .86 (+ .075 (* .60 rim) (* .47 line))))))))))))

;;; Animated irregular atmospheric shells. The vertex path turns the
;;; static mesh into a turbulent flared fluid silhouette; the fragment path
;;; paints deep ink shadows, white foam edges and layered upward strokes.
;;; No screen capture/refraction or extra framebuffer is required.
(define-glsl-chunk fluid-vortex-vertex
  (include instanced-inputs)
  (uniform mat4 view-proj)
  (out vec3 v-world) (out vec3 v-normal) (out vec4 v-color)
  (out vec4 v-params) (out vec2 v-uv)
  (defun main () void
    (let ((mat4 model (mat4 a-m0 a-m1 a-m2 a-m3))
          (float h (.y a-uv)) (float a (* 6.2831853 (.x a-uv)))
          (float age (.y a-params)) (float seed (.z a-params))
          (float ring (step 19.5 (.w a-params)))
          (vec3 p a-pos))
      (let ((float t0 (+ a (* -3.25 age) (* 4.8 h) seed))
            (float crest (smoothstep .69 1.0 h))
            (float foot (- 1.0 (smoothstep .01 .19 h))))
        (let ((float fold (+ (* .085 (sin (+ (* 5.0 t0) (* -21.0 h))))
                             (* .055 (sin (+ (* 9.0 t0) (* 17.0 h))))
                             (* .035 (cos (+ (* 14.0 t0) (* -35.0 h))))))
              (float crown (* crest (+ (* .078 (sin (+ (* 3.0 t0) seed)))
                                      (* .034 (cos (* 7.0 t0))))))
              (float ground (* foot .075 (sin (+ (* 6.0 t0) (* 12.0 age))))))
          (setf (.xz p) (* (.xz p) (+ 1.0 (* (mix 1.0 .28 ring) (+ fold crown ground)))))
          (incf (.x p) (* (mix .11 .015 ring) h h (sin (+ (* h 5.0) (* age 2.0) seed))))
          (incf (.z p) (* (mix .09 .015 ring) h h (cos (+ (* h 6.0) (* age -1.6)))))
          (incf (.y p) (* crest (+ (* .032 (sin (+ (* 3.0 t0) (* age 3.0))))
                                  (* .012 (sin (* 8.0 t0))))))
          (incf (.y p) (* .012 (sin (* 3.14159265 h)) (sin (+ (* 6.0 t0) (* age 4.0)))))
          (let ((vec4 wp (* model (vec4 p 1.0))))
            (setf v-world (.xyz wp))
            (setf v-normal (normalize (* (transpose (inverse (mat3 model))) a-normal)))
            (setf v-color (* a-color a-vcolor))
            (setf v-params a-params)
            (setf v-uv a-uv)
            (setf gl-position (* view-proj wp))))))))

(define-shader vortex-shader
  (:vertex (include fluid-vortex-vertex))
  (:fragment
   (include noise-chunk fog-chunk)
   (uniform vec3 sun-dir)
   (in vec3 v-world) (in vec3 v-normal) (in vec4 v-color)
   (in vec4 v-params) (in vec2 v-uv)
   (out vec4 frag-color)
   (defun main () void
     (let ((float h (.y v-uv)) (float a (* 6.2831853 (.x v-uv)))
           (float age (.y v-params)) (float strength (.x v-params))
           (float seed (.z v-params)) (float family (mod (.w v-params) 10.0))
           (vec3 n0 (normalize v-normal))
           (vec3 eye (normalize (- camera-pos v-world))))
       (let ((float turn (+ a (* -3.15 age) (* h 4.6) seed))
             (float rise (- (* h 10.0) (* age 2.85)))
             (vec3 face (normalize (cross (|dFdx| v-world) (|dFdy| v-world))))
             (float crest (smoothstep .70 .995 h))
             (float foot (- 1.0 (smoothstep .0 .19 h))))
         ;; Periodic flow in cylindrical coordinates: no seam and no
         ;; repeating horizontal stripes. Two noise scales deform the strokes.
         (let ((vec2 flow (+ (* (vec2 (cos turn) (sin turn)) 4.7)
                             (vec2 rise (* .73 rise)))))
           (let ((float billow (fbm2 flow))
                 (float grain (vnoise (+ (* flow 4.2) (vec2 (* seed 11.0) (* age -2.95)))))
                 (float warped (vnoise (+ (* flow 2.3) 8.13)))
                 (vec3 n (normalize (mix n0 (* face (if (< (dot face n0) 0.0) -1.0 1.0)) .66))))
             (let ((float curl (sin (+ (* 4.0 a) (* -33.0 h) (* 11.2 age)
                                        (* 6.7 billow) (* 2.2 warped))))
                   (float lace (sin (+ (* 14.0 a) (* -75.0 h) (* 19.0 age)
                                        (* 10.0 grain) (* 5.2 warped))))
                   (float rim (pow (- 1.0 (abs (dot n eye))) 1.65))
                   (float diffuse (saturate (+ .38 (* .62 (dot n (normalize (vec3 -.48 .82 .36)))))))
                   (float glint (pow (max 0.0 (dot n (normalize (+ eye (normalize (vec3 -.48 .82 .36)))))) 13.0)))
               (let ((float density (smoothstep .16 .80 (+ (* .69 billow) (* .20 grain) (* .11 (+ .5 (* .5 curl))))))
                     (float stroke (smoothstep .36 .85 (+ (* .50 billow) (* .40 grain) (* .10 (+ .5 (* .5 lace)))))))
                 ;; Fine irregular paint marks: bright thin crests with
                 ;; breakup, plus an opaque interior where the whorl folds.
                 (let ((float foam (saturate (+ (* (smoothstep .56 .92 (+ (* .54 grain) (* .30 warped) (* .16 (+ .5 (* .5 lace))))) .78)
                                    (* (max crest foot) (smoothstep .12 .72 (+ (* .63 grain) (* .37 warped)))))))
                       (float filament (* (smoothstep .60 .99 lace) (smoothstep .16 .70 grain)))
                       (vec3 colour (* (.rgb v-color) (+ .37 (* .55 diffuse) (* .24 density))))
                       (float alpha (+ .30 (* .44 density) (* .13 rim))))
                   (if (and (> family 2.5) (< family 3.5))
                       ;; Water: saturated shadows, cool pigment, pale foamy
                       ;; boundaries and small glints on curved flowing ridges.
                       (progn
                         (setf colour (mix (* (.rgb v-color) .43)
                                             (vec3 .23 .59 .70)
                                             (saturate (+ (* .34 diffuse) (* .46 density)))))
                         (setf colour (mix colour (vec3 .55 .80 .85) (* .48 rim)))
                         (setf colour (mix colour (vec3 .82 .94 .96)
                                             (saturate (+ (* .88 foam) (* .44 filament) (* .25 glint)))))
                         (setf alpha (+ .53 (* .25 density) (* .10 foam) (* .12 rim))))
                       (if (and (> family 1.5) (< family 2.5))
                           ;; Fire: darker smoke-coloured hollows and broken
                           ;; upward flame tongues, not evenly emissive bands.
                           (let ((float heat (smoothstep .19 .84 (+ (* .66 density) (* .20 stroke) (* .14 (- 1.0 h))))))
                             (setf colour (mix (vec3 .28 .043 .018) (vec3 .99 .28 .035) heat))
                             (setf colour (mix colour (vec3 1.0 .74 .19) (* .63 filament heat)))
                             (setf colour (mix colour (vec3 .95 .38 .055) (* .35 rim)))
                             (setf alpha (+ .38 (* .39 heat) (* .13 rim))))
                           (if (and (> family 3.5) (< family 4.5))
                               (progn
                                 (setf colour (mix (* (.rgb v-color) .64) (vec3 .48 .75 .90) (* .72 density)))
                                 (setf colour (mix colour (vec3 .87 .96 .99) (+ (* .55 foam) (* .20 rim) (* .14 filament)))))
                               (if (> family 4.5)
                                   (progn
                                     (setf colour (mix (* (.rgb v-color) .70) (vec3 .64 .54 .94) (* .78 density)))
                                     (setf colour (mix colour (vec3 .91 .81 .99) (+ (* .44 filament) (* .25 rim)))))
                                   ;; Wind: smoky grey-violet illustrated
                                   ;; curls, lit ridges and deep ink recesses.
                                   (progn
                                     (setf colour (mix (* (.rgb v-color) .45)
                                                         (mix (vec3 .60 .65 .68) (vec3 .60 .54 .76) family)
                                                         (saturate (+ (* .54 density) (* .22 diffuse)))))
                                     (setf colour (mix colour (vec3 .79 .79 .86) (+ (* .43 foam) (* .22 rim) (* .18 filament))))
                                     (setf alpha (+ .41 (* .31 density) (* .14 rim))))))))
                   (let ((float edges (* (smoothstep 0.0 .027 h)
                                         (- 1.0 (smoothstep (+ .91 (* .04 warped)) 1.0 h)))))
                     (setf frag-color (vec4 (mix colour (apply-fog colour v-world) .35)
                                          (saturate (* strength edges (.a v-color) alpha)))))))))))))))

;;; Shaded, alpha-over 3D spell geometry. Real normals and depth are used for
;;; cross-section, shadows between lobes and rim; animated UV pigment moves
;;; across the shape without rebuilding mesh buffers.
(define-glsl-chunk spell-shaped-vertex
  (include instanced-inputs)
  (uniform mat4 view-proj)
  (out vec3 v-world) (out vec3 v-normal) (out vec4 v-color) (out vec4 v-params) (out vec2 v-uv)
  (defun main () void
    (let ((mat4 model (mat4 a-m0 a-m1 a-m2 a-m3)) (vec3 p a-pos)
          (float family (.w a-params)) (float phase (.y a-params)) (float seed (.z a-params)))
      (if (== (int (+ family .5)) 3)
          (let ((float h (clamp (.y p) 0.0 1.0)))
            (incf (.x p) (* h h .19 (sin (+ (* phase 8.4) seed (* h 6.0)))))
            (incf (.z p) (* h h .13 (cos (+ (* phase 6.2) (* seed 1.7) (* h 5.0)))))
            (setf (.y p) (* (.y p) (+ .91 (* .13 (sin (+ (* phase 6.3) seed))))))))
      (when (or (< family .5) (and (> family .5) (< family 1.5)))
        (let ((float u (* 6.2831853 (.x a-uv))) (float h (.y a-uv)))
          (let ((float ripple (+ (* .037 (sin (+ (* 5.0 u) (* -10.0 h) (* phase 4.8) seed)))
                                 (* .021 (sin (+ (* 9.0 u) (* 18.0 h) (* phase -6.1)))))))
            (setf p (+ p (* a-normal ripple (sin (* 3.14159265 h))))))))
      (let ((vec4 wp (* model (vec4 p 1.0))))
        (setf v-world (.xyz wp))
        (setf v-normal (normalize (* (transpose (inverse (mat3 model))) a-normal)))
        (setf v-color (* a-color a-vcolor))
        (setf v-params a-params)
        (setf v-uv a-uv)
        (setf gl-position (* view-proj wp))))))

(define-shader spell-volume-shader
  (:vertex (include spell-shaped-vertex))
  (:fragment
   (include noise-chunk fog-chunk)
   (uniform float time)
   (in vec3 v-world) (in vec3 v-normal) (in vec4 v-color) (in vec4 v-params) (in vec2 v-uv)
   (out vec4 frag-color)
   (defun main () void
     (let ((vec3 n0 (normalize v-normal)) (vec3 eye (normalize (- camera-pos v-world)))
           (float alpha (saturate (.x v-params))) (float family (.w v-params))
           (float phase (.y v-params)) (float seed (.z v-params))
           (float h (.y v-uv)) (float a (* 6.2831853 (.x v-uv)))
           (vec3 face (normalize (cross (|dFdx| v-world) (|dFdy| v-world)))))
       (let ((vec3 n (normalize (mix n0 (* face (if (< (dot face n0) 0.0) -1.0 1.0)) .38)))
             (vec2 flow (+ (* (vec2 (cos a) (sin a)) 3.4)
                             (vec2 (+ (* -2.4 phase) (* h 6.0) seed) (* -.7 phase)))))
         (let ((float rim (pow (- 1.0 (abs (dot n eye))) 1.85))
               (float light (saturate (+ .46 (* .54 (dot n (normalize (vec3 -.48 .82 .36)))))))
               (float pigment (fbm2 flow))
               (float grain (vnoise (+ (* flow 3.4) (vec2 seed (* phase -2.1))))))
           (let ((float wash (smoothstep .17 .78 pigment))
                 (float stroke (* (smoothstep .49 .94 (sin (+ (* 9.0 a) (* -34.0 h) (* 7.4 phase) (* 9.0 pigment))))
                                  (smoothstep .16 .78 grain)))
                 (vec3 colour (* (.rgb v-color) (+ .43 (* .56 light)))))
             ;; All spell volumes now use the same layered painterly marks,
             ;; but each physical material keeps its own shape and colours.
             (if (== (int (+ family .5)) 3)
                 (let ((float heat (smoothstep .16 .86 (+ (* .70 wash) (* .18 (- 1.0 h)) (* .12 grain))))
                       (float hot-core (smoothstep .72 .97 (.g v-color))))
                   (setf colour (mix (vec3 .39 .038 .009) (vec3 .98 .26 .025) heat))
                   (setf colour (mix colour (mix (vec3 .95 .28 .025) (vec3 1.0 .77 .20) heat) hot-core))
                   (setf colour (mix colour (vec3 1.0 .73 .24) (* .51 stroke heat)))
                   (setf alpha (* alpha (+ .56 (* .42 heat)) (- 1.0 (* .23 rim))
                                  (- 1.0 (* .56 (smoothstep .76 1.0 h))))))
                 (if (== (int (+ family .5)) 1)
                     (let ((float highlight (pow (max 0.0 (dot n (normalize (+ eye (normalize (vec3 -.48 .82 .36)))))) 12.0))
                           (float foam (smoothstep .58 .87 (+ (* .63 grain) (* .37 wash))))
                           (float pale (smoothstep .69 .97 (.g v-color))))
                       (setf colour (mix (* (.rgb v-color) .48) (* (.rgb v-color) 1.12)
                                           (saturate (+ (* .52 light) (* .40 wash)))))
                       (setf colour (mix colour (vec3 .56 .80 .88) (* .40 rim)))
                       (setf colour (mix colour (vec3 .82 .94 .96)
                                           (saturate (+ (* .45 foam) (* .35 stroke) (* .28 highlight) (* .34 pale)))))
                       (setf alpha (* alpha (+ .68 (* .18 wash) (* .14 rim)))))
                     (if (== (int (+ family .5)) 2)
                         (progn
                           (setf colour (mix (* colour .72) (vec3 .63 .84 .96) (* .64 wash)))
                           (setf colour (mix colour (vec3 .88 .97 1.0) (+ (* .44 rim) (* .30 stroke)))))
                         (if (== (int (+ family .5)) 4)
                             (progn
                               (setf colour (mix colour (vec3 .76 .65 1.0) (* .55 wash)))
                               (setf colour (mix colour (vec3 .96 .89 1.0) (+ (* .42 stroke) (* .23 rim)))))
                             (progn
                               (setf colour (mix (* colour .70) (* (.rgb v-color) 1.18) (* .77 wash)))
                               (setf colour (mix colour (vec3 .82 .83 .86) (+ (* .37 stroke) (* .15 rim))))
                               (setf alpha (* alpha (+ .30 (* .60 wash) (* .10 rim)))))))))
             (setf frag-color (vec4 (mix colour (apply-fog colour v-world) (if (== (int (+ family .5)) 3) .34 .70))
                                    (saturate (* alpha (.a v-color))))))))))))
