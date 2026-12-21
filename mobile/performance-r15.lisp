;;;; R15 mobile hot paths: frequency-tiered background simulation and render
;;;; submission. Normal world physics/combat and native resolution are retained.
(in-package :tanuki)
(defun r15-budgeted-frontier (g dt)
  "Alternate wildlife/events and resident steering. Both retain their
   original 15 Hz budget and elapsed time, but no longer spike together."
  ;; The old portable bytecode has the two-argument frontier function.
  ;; Only the new native runtime owns the optional phased entry point.
  (unless (and (fboundp 'leaf-gl::r19-native-submit)
               (or (and (boundp 'leaf-mobile::*r12-native-active*) leaf-mobile::*r12-native-active*)
                   (uiop:getenv "R12_NATIVE")))
    (let* ((w (game-world g)) (now (world-clock w))
           (previous (world-flag w :mobile-frontier-at))
           (elapsed (if (and previous (<= previous now)) (- now previous) dt)))
      (return-from r15-budgeted-frontier
        (if (and previous (< (+ elapsed .0001f0) (/ 1f0 15f0))) g
            (frontier-step (game-with g :world (world-set-flag w :mobile-frontier-at now))
                           (min .20f0 elapsed))))))
  (let* ((w (game-world g)) (now (world-clock w))
         (phase (world-flag w :mobile-frontier-phase :wildlife))
         (key (if (eq phase :wildlife) :mobile-frontier-wildlife-at :mobile-frontier-residents-at))
         (last (world-flag w key))
         (elapsed (if (and last (<= last now)) (- now last) dt))
         (next (if (eq phase :wildlife) :residents :wildlife)))
    (setf w (world-set-flag (world-set-flag w key now) :mobile-frontier-phase next))
    (r22-mark-stage phase)
    (frontier-step (game-with g :world w) (min .20f0 elapsed) phase)))
(defvar *r15-sim-costs* (make-hash-table :test #'eq))
(defvar *r22-progress-hook* nil)
(defun r22-mark-stage (phase)
  (when *r22-progress-hook* (funcall *r22-progress-hook* phase)))
(defmacro r15-sim-timed (category form)
  (let ((start (gensym "START")))
    `(let ((,start (get-internal-real-time)))
       (r22-mark-stage ,category)
       (prog1 ,form (incf (gethash ,category *r15-sim-costs* 0)
                         (- (get-internal-real-time) ,start))))))
(defun r15-sim-ms (tag)
  (/ (* 1000f0 (gethash tag *r15-sim-costs* 0)) internal-time-units-per-second))

(in-package :leaf-gl)
(unless (fboundp 'gl-tex-image-3d)
  (define-gl-functions
    (gl-tex-image-3d "glTexImage3D" :void (target :uint) (level :int) (internal :int) (w :int) (h :int) (d :int) (border :int) (format :uint) (type :uint) (data :pointer))))
(unless (fboundp 'gl-get-integer-v)
  (define-gl-functions
    (gl-get-integer-v "glGetIntegerv" :void (name :uint) (value :pointer))))
(defvar *r15-noise-pixels* nil)
(defun r15-noise-pixels ()
  "A deterministic tileable lattice for the original two-scale painterly
   terrain noise. Texture interpolation replaces four hash evaluations."
  (or *r15-noise-pixels*
      (let ((data (make-array (* 256 256 4) :element-type '(unsigned-byte 8))))
        (dotimes (z 256)
          (dotimes (x 256)
            (let* ((h (logand #xffffffff (+ (* x #x1f123bb5) (* z #x5f356495) #x243f6a88)))
                   (h (logand #xffffffff (* (logxor h (ash h -16)) #x45d9f3b)))
                   (h (logand #xffffffff (* (logxor h (ash h -16)) #x45d9f3b)))
                   (v (logand (logxor h (ash h -16)) 255))
                   (i (* 4 (+ x (* z 256)))))
              (setf (aref data i) v (aref data (+ i 1)) v (aref data (+ i 2)) v (aref data (+ i 3)) 255))))
        (setf *r15-noise-pixels* data))))
(defun r15-ensure-noise (renderer)
  (if (or (not *gles*) (pmap-get (renderer-textures renderer) :r15-terrain-noise))
      renderer
      (renderer-with renderer :textures
        (pmap-put (renderer-textures renderer) :r15-terrain-noise
                  (make-image-texture 256 256 (r15-noise-pixels))))))

(defvar *r15-foliage-cache* (make-hash-table :test #'equal))
(defun r15-rim-batch-p (batch camera)
  "Keep geometry outlines on nearby people and props; shade distant/scenery
   silhouettes with the same purple ink in one pass."
  (let* ((key (batch-key batch))
         (static (and (consp key) (eq (first key) :visible-tiles) (eq (third key) :static))))
    (when static
      (or (let ((mesh-key (mesh-data-key (batch-mesh batch))))
            (multiple-value-bind (value found) (gethash mesh-key *r15-foliage-cache*)
              (if found value
                  (let ((name (string-upcase (princ-to-string mesh-key))))
                    (setf (gethash mesh-key *r15-foliage-cache*)
                          (not (null (some (lambda (term) (search term name))
                                           '("TUFT" "BLADE" "GRASS" "LEAF" "BUSH" "FOLIAGE")))))))))

          (let* ((bounds (packed-batch-bounds batch)) (c (car bounds)) (e (cdr bounds))
                 (p (camera-target camera))
                 (dx (max 0f0 (- (abs (- (v3-x c) (v3-x p))) (v3-x e))))
                 (dz (max 0f0 (- (abs (- (v3-z c) (v3-z p))) (v3-z e)))))
            (> (+ (* dx dx) (* dz dz)) 144f0))))))

;;;; Baked colour grading, not a lower-resolution framebuffer. The LUT samples
;;;; the original mathematical colour transform at 32^3 points.
(defvar *r15-grade-pixels* nil)
(defun r15-tone-channel (value)
  (declare (type single-float value))
  (let ((x (* value .84f0)))
    (sqrt (max 0f0 (min 1f0 (/ (* x (+ (* 2.51f0 x) .03f0))
                              (+ (* x (+ (* 2.43f0 x) .59f0)) .14f0)))))))
(defun r15-grade-pixels ()
  (or *r15-grade-pixels*
      (let ((data (make-array (* 32 32 32 4) :element-type 'single-float)))
        (declare (type (simple-array single-float (*)) data))
        (labels ((grade (c lum shade highlight shadow-tint highlight-tint)
                   (declare (type single-float c lum shade highlight shadow-tint highlight-tint))
                   (* (max 0f0 (min 1f0 (+ (* (- (+ (* lum -.18f0) (* c 1.18f0)) .5f0) 1.17f0) .5f0)))
                      (+ 1f0 (* shade (- shadow-tint 1f0)))
                      (+ 1f0 (* highlight (- highlight-tint 1f0))))))
          (dotimes (z 32)
            (dotimes (y 32)
              (dotimes (x 32)
                (let* ((a (r15-tone-channel (/ (float x 1f0) 31f0)))
                       (b (r15-tone-channel (/ (float y 1f0) 31f0)))
                       (c (r15-tone-channel (/ (float z 1f0) 31f0)))
                       (lum (+ (* a .2126f0) (* b .7152f0) (* c .0722f0)))
                       (shade (* .28f0 (- 1f0 (smoothstep .12f0 .65f0 lum))))
                       (highlight (* .20f0 (smoothstep .35f0 .95f0 lum)))
                       (off (* 4 (+ x (* 32 (+ y (* 32 z)))))))
                  (setf (aref data off) (grade a lum shade highlight .91f0 1.04f0)
                        (aref data (+ off 1)) (grade b lum shade highlight .92f0 1.01f0)
                        (aref data (+ off 2)) (grade c lum shade highlight 1.05f0 .94f0)
                        (aref data (+ off 3)) 1f0))))))
        (setf *r15-grade-pixels* data))))
(defun r15-default-grade-p (fx)
  ;; Dynamic cutscene/cast colour grading retains the full original shader.
  (and (< (abs (- (postfx-exposure fx) .84f0)) .0005f0)
       (< (abs (- (postfx-saturation fx) 1.18f0)) .0005f0)
       (< (abs (- (postfx-contrast fx) 1.17f0)) .0005f0)
       (< (abs (postfx-moon-time fx)) .0005f0)
       (equalp (postfx-shadow-tint fx) (v4 .91 .92 1.05 .28))
       (equalp (postfx-highlight-tint fx) (v4 1.04 1.01 .94 .20))))
(defun r15-ensure-grade (renderer)
  (if (or (not *gles*) (pmap-get (renderer-textures renderer) :r15-grade-lut))
      renderer
      (let ((id (gen-id #'gl-gen-textures)) (target #x806f) (data (r15-grade-pixels)))
        (gl-bind-texture target id)
        (cffi:with-pointer-to-vector-data (p data)
          (gl-tex-image-3d target 0 +rgba16f+ 32 32 32 0 +rgba+ +gl-float+ p))
        (gl-tex-parameter-i target +texture-min-filter+ +linear+)
        (gl-tex-parameter-i target +texture-mag-filter+ +linear+)
        (gl-tex-parameter-i target +texture-wrap-s+ +clamp-to-edge+)
        (gl-tex-parameter-i target +texture-wrap-t+ +clamp-to-edge+)
        (gl-tex-parameter-i target #x8072 +clamp-to-edge+)
        (renderer-with renderer :textures (pmap-put (renderer-textures renderer) :r15-grade-lut id)))))

;;;; Retained view neighborhood: broad-phase query at 5 Hz, exact current
;;;; entity values each frame. This bounds model construction to nearby
;;;; entities even as the civilization simulation grows to thousands.
(in-package :tanuki)
(defvar *r15-view-neighborhood* nil)
(defvar *r15-view-entities* nil)
(defun r15-view-entities (g)
  (let* ((w (game-world g)) (map (world-entities w))
         (now (game-time g)) (p (player-pos (game-player g)))
         (prior *r15-view-neighborhood*)
         (active (and (eq (settings-graphics (game-settings g)) :low-end)
                      (eq (game-mode g) :explore) (null (game-casts g))
                      (not (intro-active-p g)))))
    (unless active
      (setf *r15-view-neighborhood* nil)
      (return-from r15-view-entities (world-entity-list w)))
    (unless (and prior (eq (game-registry g) (first prior))
                 (eq (game-terrain g) (second prior))
                 (= (world-next-id w) (third prior))
                 (= (pmap-count map) (fourth prior))
                 (<= (fifth prior) now) (< (- now (fifth prior)) .20f0)
                 (< (xz-distance p (sixth prior)) 5f0))
      (setf prior
            (list (game-registry g) (game-terrain g) (world-next-id w) (pmap-count map) now p
                  (loop for e in (world-entity-list w)
                        ;; 20m conservative skirt beyond maximum drawing distance.
                        ;; Projectiles/temporary effects are always retained.
                        when (or (< (xz-distance p (entity-pos e)) 120f0)
                                 (member (entity-kind e) '(:blob :moon-shot :drop :world-body)))
                          collect (entity-id e)))
            *r15-view-neighborhood* prior))
    (loop for id in (seventh prior) for e = (world-entity w id) when e collect e)))

;;;; Exact small-footprint terrain plane specialization. Most foot/tail parts
;;;; are smaller than one authored 10 m triangle cell. In that case cache its
;;;; four heights once rather than repeatedly decoding the mesh for every
;;;; rendered vertex. Slopes, roads and ruins retain exact original support.
(defun r15-terrain-cell (terrain cx cz rx rz)
  (let* ((verts (mesh-data-vertices (terrain-mesh terrain)))
         (stride (isqrt (floor (length verts) +vertex-floats+)))
         (cells (1- stride)) (size (terrain-size terrain))
         (half (* .5f0 size)) (scale (/ (float cells 1f0) size)) (end (float cells 1f0))
         (lo-x (clampf (* (+ (- cx rx .001f0) half) scale) 0f0 end))
         (hi-x (clampf (* (+ (+ cx rx .001f0) half) scale) 0f0 end))
         (lo-z (clampf (* (+ (- cz rz .001f0) half) scale) 0f0 end))
         (hi-z (clampf (* (+ (+ cz rz .001f0) half) scale) 0f0 end))
         (i (min (1- cells) (floor lo-x))) (j (min (1- cells) (floor lo-z))))
    (when (and (> (- cx rx .001f0) (- half)) (< (+ cx rx .001f0) half)
               (> (- cz rz .001f0) (- half)) (< (+ cz rz .001f0) half)
               (= i (min (1- cells) (floor hi-x)))
               (= j (min (1- cells) (floor hi-z))))
      (let* ((a (* +vertex-floats+ (+ i (* j stride))))
             (b (+ a +vertex-floats+)) (c (+ a (* stride +vertex-floats+)))
             (d (+ c +vertex-floats+))
             (first-triangle (<= (+ (- hi-x i) (- hi-z j)) 1f0))
             (second-triangle (>= (+ (- lo-x i) (- lo-z j)) 1f0)))
        (list (float i 1f0) (float j 1f0) half scale end
              (aref verts (1+ a)) (aref verts (1+ b)) (aref verts (1+ c)) (aref verts (1+ d))
              (cond (first-triangle :first) (second-triangle :second) (t nil)))))))

(defun r15-contact-base (terrain cx cz rx rz &optional (cell (r15-terrain-cell terrain cx cz rx rz)))
  (let ((cell cell))
    (if (not cell) (terrain-visual-height-fn terrain)
        (destructuring-bind (i j half scale end ha hb hc hd triangle) cell
          (declare (ignore triangle) (type single-float i j half scale end ha hb hc hd))
          (lambda (x z)
            (declare (type single-float x z))
            (let ((u (- (max 0f0 (min end (* (+ x half) scale))) i))
                  (v (- (max 0f0 (min end (* (+ z half) scale))) j)))
              (declare (type single-float u v))
              (if (<= (+ u v) 1f0)
                  (+ ha (* u (- hb ha)) (* v (- hc ha)))
                  (+ hd (* (- 1f0 u) (- hc hd)) (* (- 1f0 v) (- hb hd))))))))))
(defun r23-cell-plane (terrain cx cz cell)
  (destructuring-bind (i j half scale end ha hb hc hd triangle) cell
    (declare (ignore i j half end))
    (list (terrain-visual-height terrain cx cz)
          (* scale (if (eq triangle :first) (- hb ha) (- hd hc)))
          (* scale (if (eq triangle :first) (- hc ha) (- hd hb))))))

(defun r15-contact-plane (terrain cx cz rx rz)
  (when (and *mobile-stream* (stream-terrain-p terrain *mobile-stream*))
    (let ((cell (r15-terrain-cell terrain cx cz rx rz)))
      (when (and cell (tenth cell)
                 (not (r14-ruin-overlap-p (- cx rx .001f0) (- cz rz .001f0) (+ cx rx .001f0) (+ cz rz .001f0)))
                 (not (r14-contact-roads (or (terrain-road-grid terrain) (roadbed-grid))
                           (- cx rx .001f0) (- cz rz .001f0) (+ cx rx .001f0) (+ cz rz .001f0))))
        (r23-cell-plane terrain cx cz cell)))))
(defun r15-plane-depth (verts mat near plane &optional (stride +vertex-floats+))
  "A linear height plane turns the exact penetration scan into a dot product."
  (declare (type (simple-array single-float (*)) verts mat) (type single-float near) (type fixnum stride))
  (destructuring-bind (base sx sz) plane
    (declare (type single-float base sx sz))
    (let* ((cy (aref mat 13)) (mx (aref mat 1)) (my (aref mat 5)) (mz (aref mat 9))
           (a (- (+ (* sx (aref mat 0)) (* sz (aref mat 2))) mx))
           (b (- (+ (* sx (aref mat 4)) (* sz (aref mat 6))) my))
           (c (- (+ (* sx (aref mat 8)) (* sz (aref mat 10))) mz))
           (bias (- base cy)) (limit (+ near .04f0)) (deep 0f0))
      (declare (type single-float cy mx my mz a b c bias limit deep))
      (loop for i fixnum from 0 below (length verts) by stride
            for x single-float = (aref verts i) for y single-float = (aref verts (+ i 1))
            for z single-float = (aref verts (+ i 2))
            for wy single-float = (+ cy (* x mx) (* y my) (* z mz))
            when (< wy limit) do (setf deep (max deep (+ bias (* x a) (* y b) (* z c)))))
      deep)))
(defun r15-fast-support-depth (terrain verts mat near flat cx cz rx rz &optional sampler known-plane plane-ready (stride +vertex-floats+))
  (let ((plane (and (not flat) (if plane-ready known-plane (r15-contact-plane terrain cx cz rx rz)))))
    (if plane (r15-plane-depth verts mat near plane stride)
        (r14-support-vertex-depth verts mat near flat (or sampler (r14-contact-height terrain cx cz rx rz)) stride))))

(in-package :leaf-gl)
;;;; Direct native-resolution tile framebuffer path. On devices with a 24-bit
;;;; window depth buffer, opaque shading uses the same grade before writing
;;;; pixels and the extra full-screen render target is avoided. Transparent
;;;; effects retain their native blending. The existing scene FBO is fallback.
(defvar *r15-direct-active* nil)
(defun r15-direct-available-p (renderer)
  ;; Host pbuffer fixtures can opt in; Android tries only compatible surfaces.
  (and *gles* (not (renderer-offscreen renderer))
       (or (member :android *features*) (uiop:getenv "LEAF_DIRECT_TEST"))
       (not (uiop:getenv "LEAF_DISABLE_DIRECT"))
       (progn (gl-bind-framebuffer +framebuffer+ 0)
              (cffi:with-foreign-object (depth :int)
                (gl-get-integer-v #x0d56 depth)
                (>= (cffi:mem-ref depth :int) 24)))))
(defun r15-direct-shader (shader)
  "Wrap the generated fragment main; opaque colours use the same LUT/grade."
  (let* ((src (shader-spec-fragment shader))
         (at (search "void main(" src)))
    (unless (and at (search "frag_color" src)) (return-from r15-direct-shader shader))
    (make-shader-spec :name (shader-spec-name shader) :vertex (shader-spec-vertex shader)
      :fragment
      (concatenate 'string (subseq src 0 at) "void leaf_original_main(" (subseq src (+ at 10))
      "
uniform highp sampler3D leaf_grade_lut;
uniform int leaf_use_lut;
uniform vec2 leaf_screen;
uniform float leaf_exposure;
uniform float leaf_saturation;
uniform float leaf_contrast;
uniform float leaf_moon;
uniform vec4 leaf_shadow_tint;
uniform vec4 leaf_highlight_tint;
uniform vec3 leaf_tint;
uniform float leaf_vignette;
uniform float leaf_flash;
void main() {
    leaf_original_main();
    vec3 raw = clamp(frag_color.rgb, 0.0, 1.0);
    vec3 col;
    if (leaf_use_lut == 1) {
        col = texture(leaf_grade_lut, (raw * 31.0 + 0.5)/32.0).rgb;
    } else {
        vec3 x = raw * leaf_exposure;
        col = sqrt(clamp((x * (2.51*x + 0.03))/(x*(2.43*x + 0.59) + 0.14), 0.0, 1.0));
        float lum = dot(col, vec3(0.2126,0.7152,0.0722));
        col = mix(vec3(lum),col,leaf_saturation);
        col = mix(col,vec3(lum)*vec3(0.78,0.9,1.25),leaf_moon*0.4);
        col = clamp((col-0.5)*leaf_contrast+0.5,0.0,1.0);
        col *= mix(vec3(1.0),leaf_shadow_tint.rgb,leaf_shadow_tint.a*(1.0-smoothstep(0.12,0.65,lum)));
        col *= mix(vec3(1.0),leaf_highlight_tint.rgb,leaf_highlight_tint.a*smoothstep(0.35,0.95,lum));
    }
    vec2 edge = gl_FragCoord.xy / leaf_screen - 0.5;
    col *= leaf_tint * (1.0 - leaf_vignette*dot(edge,edge));
    col += leaf_flash * vec3(1.0,0.95,0.85);
    frag_color.rgb = clamp(col, 0.0, 1.0);
}
"))))
(defun r15-grade-uniforms (renderer frame)
  (let ((fx (frame-postfx frame)))
    (list :leaf-grade-lut 7 :leaf-use-lut (if (r15-default-grade-p fx) 1 0)
          :leaf-screen (v2 (renderer-width renderer) (renderer-height renderer))
          :leaf-exposure (postfx-exposure fx) :leaf-saturation (postfx-saturation fx)
          :leaf-contrast (postfx-contrast fx) :leaf-moon (postfx-moon-time fx)
          :leaf-shadow-tint (postfx-shadow-tint fx) :leaf-highlight-tint (postfx-highlight-tint fx)
          :leaf-tint (rgb3 (postfx-tint fx)) :leaf-vignette (postfx-vignette fx)
          :leaf-flash (postfx-flash fx))))
