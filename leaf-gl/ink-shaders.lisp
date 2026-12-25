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

;;; Alpha-over storm cloud material: no additive white rings. UV angle is
;;; periodic, height advects the noise upward. Two tapered shells are
;;; independently animated and depth-tested against the game world.
(define-shader vortex-shader
  (:vertex (include shell-vertex))
  (:fragment
   (include noise-chunk fog-chunk)
   (in vec3 v-world) (in vec3 v-normal) (in vec4 v-color) (in vec4 v-params) (in vec2 v-uv)
   (out vec4 frag-color)
   (defun main () void
     (let ((float h (.y v-uv)) (float a (* 6.2831853 (.x v-uv)))
           (float age (.y v-params)) (float strength (.x v-params))
           (float seed (.z v-params)) (float plume (step 9.5 (.w v-params)))
           (float arcane (mod (.w v-params) 10.0)))
       (let ((float turn (+ a (* -3.2 age) (* h 5.3) seed))
             (float vertical (- (* h 11.0) (* age 2.6))))
         (let ((vec2 flow (+ (* (vec2 (cos turn) (sin turn)) 3.8) (vec2 vertical (* .7 vertical)))))
           (let ((float billow (fbm2 flow))
                 (float grain (vnoise (+ (* flow 3.1) (vec2 (* seed 5.0) (* -1.8 age)))))
                 (float spiral (+ (* (mix 4.0 2.0 plume) a) (* (mix -24.0 -32.0 plume) h)
                                 (* 9.0 age) (* 3.0 (fbm2 (* flow .65))))))
             (let ((float belt (smoothstep -.28 .84 (sin spiral)))
                   (float streak (smoothstep .22 .94 (sin (+ (* 9.0 a) (* -47.0 h) (* 18.0 age) (* 5.0 grain)))))
                   (float edges (* (smoothstep 0.0 (mix .075 .04 plume) h) (- 1.0 (smoothstep (mix .82 .85 plume) 1.0 h))))
                   (float side (pow (- 1.0 (abs (dot (normalize v-normal) (normalize (- camera-pos v-world))))) 1.5)))
               (let ((float density (smoothstep .10 .78 (+ (* .65 billow) (* .35 belt)))))
                 (let ((vec3 cloud (* (.rgb v-color) (+ .51 (* .70 density) (* .22 grain))))
                       (vec3 wind-line (if (> arcane 5.5) (vec3 .96 .96 .90)
                                           (if (> arcane 4.5) (vec3 .90 .68 1.0)
                                               (if (> arcane 3.5) (vec3 .79 .96 1.0)
                                                   (if (> arcane 2.5) (vec3 .50 .83 .98)
                                                       (if (> arcane 1.5) (vec3 1.0 .38 .055)
                                                           (mix (vec3 .90 .90 .84) (vec3 .69 .46 .98) (min 1.0 arcane))))))))
                       (float band (* streak (+ .18 (* .35 density)))))
                   (let ((vec3 colour (mix cloud wind-line (saturate (* band (+ .50 (* .45 arcane)))))))
                     ;; Stronger arcane creation retains luminous violet filaments;
                     ;; natural wind is grey pigment with bright passing wisps.
                     (if (and (> arcane 1.5) (< arcane 2.5))
                         (let ((float flame (smoothstep .44 .87 (+ (* .74 billow) (* .26 belt)))))
                           (setf colour (mix (vec3 .26 .075 .035) (vec3 .93 .22 .022) flame))
                           (setf colour (mix colour (vec3 1.0 .52 .055) (* .70 streak flame)))))
                     ;; Taller Loom plumes have dense atmospheric bodies and
                     ;; broad clear spiral bands, readable in bright daylight.
                     (if (> plume .5)
                       (let ((float roll (smoothstep -.42 .86 (sin spiral)))
                             (float wisps (smoothstep .27 .75 (+ (* .74 grain) (* .26 streak)))))
                         (setf colour (mix (* colour .72) (mix colour wind-line (if (> arcane 1.5) .63 .42))
                                           (saturate (+ (* .70 roll) (* .23 wisps)))))
                         (setf density (saturate (+ .30 (* .58 density) (* .28 roll))))))
                     (setf frag-color (vec4 (if (and (> arcane 1.5) (< arcane 2.5))
                                               (mix colour (apply-fog colour v-world) .36)
                                               (apply-fog colour v-world))
                                            (saturate (* strength edges (.a v-color)
                                                         (+ .10 (* .45 density) (* .17 band) (* .16 side)
                                                            (* plume (+ .15 (* .13 belt)))))))))))))))))))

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
     (let ((vec3 n (normalize v-normal)) (vec3 eye (normalize (- camera-pos v-world)))
           (float alpha (saturate (.x v-params))) (float family (.w v-params))
           (float phase (.y v-params)) (float seed (.z v-params)))
       (let ((float h (.y v-uv))
             (float rim (pow (- 1.0 (abs (dot n eye))) 2.0))
             (float light (saturate (+ .55 (* .45 (dot n (normalize (vec3 -.48 .82 .36))))))))
         (let ((float a (* 6.2831853 (.x v-uv)))
               (float billow (fbm2 (+ (* v-uv (vec2 7.0 4.0)) (vec2 seed (* -1.9 phase))))))
           (let ((float pigment (smoothstep .22 .73 billow))
                 (float bands (smoothstep .55 .94 (sin (+ (* 4.0 a) (* -18.0 h) (* 5.0 phase) (* 4.0 billow)))))
                 (vec3 colour (* (.rgb v-color) (+ .50 (* .50 light)))) )
             ;; Fire: hot interior, orange/red surface; no additive whiteout.
             (if (== (int (+ family .5)) 3)
                 (progn
                   (let ((float heat (smoothstep .15 .86 (+ (* .74 pigment) (* .22 (- 1.0 h)))))
                         (float hot-core (smoothstep .72 .97 (.g v-color)))
                         (float edge (smoothstep .15 .90 rim)))
                     (setf colour (mix (vec3 .65 .025 .008) (vec3 .97 .26 .020) heat))
                     (setf colour (mix colour (mix (vec3 .96 .32 .028) (vec3 1.0 .78 .16) heat) hot-core))
                     (setf colour (mix colour (vec3 .78 .085 .016) (* .32 edge (- 1.0 hot-core))))
                     (setf alpha (* alpha (+ .49 (* .48 pigment)) (- 1.0 (* .38 edge))
                                    (- 1.0 (* .68 (smoothstep .75 1.0 h)))))))
                 (if (== (int (+ family .5)) 1)
                     (progn
                       (let ((float highlight (pow (max 0.0 (dot n (normalize (+ eye (normalize (vec3 -.48 .82 .36)))))) 16.0))
                             (float glint (pow rim 3.2)))
                         (setf colour (* (.rgb v-color) (+ .32 (* .56 light))))
                         (setf colour (mix colour (vec3 .56 .90 .99) (saturate (+ (* .78 highlight) (* .16 glint) (* .07 bands)))))
                         (setf alpha (* alpha (+ .62 (* .19 rim) (* .19 highlight))))))
                     (if (== (int (+ family .5)) 2)
                         (setf colour (mix (* (.rgb v-color) (+ .4 (* .65 light))) (vec3 .83 .96 1.0) (* .62 rim)))
                         (if (== (int (+ family .5)) 4)
                             (setf colour (mix colour (vec3 .95 .85 1.0) (+ .4 (* .5 bands))))
                             (progn
                               (setf colour (mix colour (* (.rgb v-color) 1.30) (* .65 pigment)))
                               (setf alpha (* alpha (+ .22 (* .68 pigment) (* .1 rim)))))))))
             (setf frag-color (vec4 (if (== (int (+ family .5)) 3)
                                            (mix colour (apply-fog colour v-world) .34)
                                            (apply-fog colour v-world))
                                        (saturate (* alpha (.a v-color))))))))))))
