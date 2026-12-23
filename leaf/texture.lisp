;;;; texture.lisp — LAYER 3: textures made of functions.
;;;;
;;;; A FIELD is a pure function  (u v) -> number  over the texture square, and the whole texture language is functions that build
;;;; and combine fields. Every noise-based field takes a PERIOD (cells across the square) and wraps, so a texture tiles without a seam.
;;;;
;;;;   making     FIELD-NOISE  FIELD-FBM  FIELD-CELLS (voronoi)  FIELD-STRIPES  FIELD-WAVE  FIELD-CHECKER  FIELD-BRICKS  FIELD-GRADIENT  FIELD-CONSTANT
;;;;   shaping    FIELD-INVERT  FIELD-CONTRAST  FIELD-SMOOTH  FIELD-REMAP  FIELD-RIDGED  FIELD-WARP  FIELD-SHIFT  FIELD-TILE
;;;;   combining  FIELD-ADD  FIELD-MUL  FIELD-MIX  FIELD-MAX  FIELD-MIN  FIELD-MAP (any function of fields)
;;;;   colouring  TEX-SOLID  TEX-RAMP (a field through colour stops)  TEX-MIX  TEX-TINT  TEX-OVER   — a colour field is (u v) -> (values r g b a)
;;;;
;;;; A TEXTURE-SPEC says what to bake: a key, a size, and the fields. RENDER-TEXTURE-SPEC turns it into RGBA bytes (a pure function), and
;;;; the renderer does that once per key, the first time a surface asks for the texture. Three kinds:
;;;;   TEXTURE-COLOUR  a colour field            (albedo / base colour map)
;;;;   TEXTURE-NORMAL  a HEIGHT field            (normal map: the slope of the height, tangent space)
;;;;   TEXTURE-ORM     occlusion, roughness, metalness fields or numbers, packed into R G B
;;;;
;;;;   (texture-colour :bark 128
;;;;     (tex-ramp (field-fbm 4 :octaves 4) '((0 #.(rgb .18 .12 .08)) (1 #.(rgb .42 .3 .2)))))
;;;;   (texture-normal :bark-bump 128 (field-fbm 4 :octaves 4) :strength 2.5)

(in-package :leaf)

(export-api texture-spec texture-spec-p make-texture-spec texture-spec-key texture-spec-width texture-spec-height texture-spec-kind
            texture-spec-source texture-spec-strength render-texture-spec texture-colour texture-normal texture-orm
            field-constant field-noise field-fbm field-cells field-stripes field-wave field-checker field-bricks field-gradient field-sawtooth
            field-invert field-contrast field-smooth field-remap field-ridged field-warp field-shift field-tile
            field-add field-mul field-mix field-max field-min field-map
            tex-solid tex-ramp tex-mix tex-tint tex-over)

;;; --- Fields ---------------------------------------------------------------------------------------------------------------------

(defun f32 (x) (float x 1f0))
(defun unit (x) (max 0f0 (min 1f0 x)))
(defun fraction (x) (- x (ffloor x)))
(defun smoothstep3 (lo hi x) (let ((s (unit (/ (- x lo) (if (= lo hi) 1f0 (- hi lo)))))) (* s s (- 3f0 (* 2f0 s)))))

(defun field-constant (value) "A field that is VALUE everywhere." (let ((value (f32 value))) (lambda (u v) (declare (ignore u v)) value)))

(defun field-noise (period &key (seed 0))
  "Smooth value noise, 0..1, PERIOD cells across."
  (lambda (u v) (+ 0.5f0 (* 0.5f0 (tile-noise (f32 u) (f32 v) period seed)))))

(defun field-fbm (period &key (octaves 4) (seed 0))
  "Noise in OCTAVES layers, each twice as fine and half as strong as the one before: clouds, bark, stone. 0..1."
  (lambda (u v) (unit (+ 0.5f0 (* 0.55f0 (tile-fbm (f32 u) (f32 v) period :octaves octaves :seed seed))))))

(defun field-cells (period &key (seed 0))
  "Distance to the nearest of a scatter of points, PERIOD across: 0 at each point and about 1 between them (cobbles, scales, leather)."
  (lambda (u v) (unit (tile-worley (f32 u) (f32 v) period seed))))

(defun field-sawtooth (nu nv) "A ramp 0 to 1 that repeats NU times along u and NV times along v (whole numbers, so it tiles)."
  (lambda (u v) (fraction (+ (* nu u) (* nv v)))))

(defun field-stripes (nu nv &key (duty 0.5f0) (softness 0.04f0))
  "Bands: 1 for DUTY of each period and 0 for the rest, with soft edges. NU and NV count the repeats along each axis (stripes along v are (1 0))."
  (lambda (u v) (let ((s (fraction (+ (* nu u) (* nv v)))))
                  (* (smoothstep3 0f0 softness s) (- 1f0 (smoothstep3 duty (+ duty softness) s))))))

(defun field-wave (nu nv) "A smooth ripple 0..1, NU by NV periods." (lambda (u v) (+ 0.5f0 (* 0.5f0 (sin (* +tau+ (+ (* nu u) (* nv v))))))))

(defun field-checker (nu nv) "0 and 1 squares, NU across and NV down." (lambda (u v) (if (evenp (+ (floor (* nu u)) (floor (* nv v)))) 1f0 0f0)))

(defun field-gradient (axis) "u (axis :u) or v (axis :v) itself; it does not tile." (ecase axis (:u (lambda (u v) (declare (ignore v)) (f32 u))) (:v (lambda (u v) (declare (ignore u)) (f32 v)))))

(defun field-bricks (columns rows &key (mortar 0.07f0) (stagger 0.5f0) (seed 0) (variation 0.45f0))
  "Running-bond bricks, COLUMNS by ROWS (ROWS even, so it tiles): 0 in the mortar lines, and in each brick a shade that varies by VARIATION."
  (lambda (u v)
    (let* ((row (floor (* rows v))) (x (+ (* columns u) (if (oddp row) stagger 0f0))) (column (floor x))
           (fx (fraction x)) (fy (fraction (* rows v))) (edge (min fx (- 1f0 fx) (* 1.6f0 fy) (* 1.6f0 (- 1f0 fy))))
           (shade (unit-float (hash-u32 (+ (* 7919 (mod column columns)) (* 104729 (mod row rows)) seed)))))
      (* (smoothstep3 mortar (* 2f0 mortar) edge) (- 1f0 (* variation shade))))))

;;; --- Shaping and combining -----------------------------------------------------------------------------------------------

(defun field-map (fn &rest fields)
  "The field whose value is (FN a b ...), where a b ... are the values of FIELDS."
  (lambda (u v) (apply fn (mapcar (lambda (f) (funcall f u v)) fields))))

(defun as-field (x) "X itself if it is a field, otherwise the constant field of that number." (if (functionp x) x (field-constant x)))
(defun field-add (a b) "Sum of two fields (either may be a plain number)." (let ((a (as-field a)) (b (as-field b))) (lambda (u v) (+ (funcall a u v) (funcall b u v)))))
(defun field-mul (a b) "Product of two fields (either may be a plain number)." (let ((a (as-field a)) (b (as-field b))) (lambda (u v) (* (funcall a u v) (funcall b u v)))))
(defun field-max (a b) (let ((a (as-field a)) (b (as-field b))) (lambda (u v) (max (funcall a u v) (funcall b u v)))))
(defun field-min (a b) (let ((a (as-field a)) (b (as-field b))) (lambda (u v) (min (funcall a u v) (funcall b u v)))))
(defun field-mix (a b weight) "A where WEIGHT (a field or a number) is 0, B where it is 1."
  (let ((a (as-field a)) (b (as-field b)) (w (as-field weight)))
    (lambda (u v) (let ((s (funcall w u v)) (x (funcall a u v)) (y (funcall b u v))) (+ x (* s (- y x)))))))
(defun field-invert (f) (lambda (u v) (- 1f0 (funcall f u v))))
(defun field-contrast (f amount) "Push values away from (AMOUNT > 1) or toward (< 1) the middle grey." (lambda (u v) (unit (+ 0.5f0 (* amount (- (funcall f u v) 0.5f0))))))
(defun field-smooth (f lo hi) "F eased from 0 at LO to 1 at HI: a soft threshold." (lambda (u v) (smoothstep3 lo hi (funcall f u v))))
(defun field-remap (f lo hi) "F (0..1) stretched to run from LO to HI." (lambda (u v) (+ lo (* (- hi lo) (funcall f u v)))))
(defun field-ridged (f) "Creases where F crosses the middle: veins, cracks, ridged mountains." (lambda (u v) (- 1f0 (abs (- (* 2f0 (funcall f u v)) 1f0)))))
(defun field-shift (f du dv) (lambda (u v) (funcall f (+ u du) (+ v dv))))
(defun field-tile (f nu nv) "F repeated NU by NV times across the square." (lambda (u v) (funcall f (* nu u) (* nv v))))
(defun field-warp (f warp amount)
  "F looked up at points pushed about by the field WARP (scaled by AMOUNT): swirls, marble, wood grain, melted stripes."
  (lambda (u v) (funcall f (+ u (* amount (- (funcall warp u v) 0.5f0))) (+ v (* amount (- (funcall warp (+ v 0.37f0) (+ u 0.61f0)) 0.5f0))))))

;;; --- Colour fields ---------------------------------------------------------------------------------------------------------------

(defun tex-solid (colour) "A colour field of one V4 colour."
  (let ((r (v4-x colour)) (g (v4-y colour)) (b (v4-z colour)) (a (v4-w colour))) (lambda (u v) (declare (ignore u v)) (values r g b a))))

(defun tex-ramp (field stops)
  "FIELD (0..1) sent through colour STOPS, a list of (value colour) in ascending value, blending between them."
  (lambda (u v)
    (let ((s (funcall field u v)))
      (cond ((<= s (first (first stops))) (let ((c (second (first stops)))) (values (v4-x c) (v4-y c) (v4-z c) (v4-w c))))
            ((>= s (first (car (last stops)))) (let ((c (second (car (last stops))))) (values (v4-x c) (v4-y c) (v4-z c) (v4-w c))))
            (t (loop for ((s0 c0) (s1 c1)) on stops while c1
                     when (<= s0 s s1)
                       return (let ((k (/ (- s s0) (max 1f-6 (- s1 s0)))))
                                (values (lerpf (v4-x c0) (v4-x c1) k) (lerpf (v4-y c0) (v4-y c1) k) (lerpf (v4-z c0) (v4-z c1) k) (lerpf (v4-w c0) (v4-w c1) k)))))))))

(defun tex-mix (a b weight)
  "Colour field A where WEIGHT (a field) is 0 and B where it is 1."
  (lambda (u v) (let ((s (funcall weight u v)))
                  (multiple-value-bind (r0 g0 b0 a0) (funcall a u v)
                    (multiple-value-bind (r1 g1 b1 a1) (funcall b u v)
                      (values (lerpf r0 r1 s) (lerpf g0 g1 s) (lerpf b0 b1 s) (lerpf a0 a1 s)))))))

(defun tex-tint (texture shade) "The colour field TEXTURE multiplied by the scalar field SHADE: light and dark across a flat colour."
  (lambda (u v) (let ((s (funcall shade u v))) (multiple-value-bind (r g b a) (funcall texture u v) (values (* r s) (* g s) (* b s) a)))))

(defun tex-over (base layer coverage)
  "LAYER laid over BASE where COVERAGE (a field, 0..1) says: paint on a wall, moss on a rock."
  (tex-mix base layer coverage))

;;; --- Baking ---------------------------------------------------------------------------------------------------------------------------

(define-record texture-spec (:export t)
  "A texture to bake: KIND is :colour, :normal or :orm; SOURCE is the colour field, the height field, or a list of three fields (o r m)."
  (key nil) (width 64 :type fixnum) (height 64 :type fixnum) (kind :colour) (source nil) (strength 1f0))

(defun size-pair (size) (if (consp size) (values (first size) (second size)) (values size size)))

(defun texture-colour (key size colour-field)
  (multiple-value-bind (w h) (size-pair size) (make-texture-spec :key key :width w :height h :kind :colour :source colour-field)))
(defun texture-normal (key size height-field &key (strength 1f0))
  (multiple-value-bind (w h) (size-pair size) (make-texture-spec :key key :width w :height h :kind :normal :source height-field :strength (f32 strength))))
(defun texture-orm (key size &key (occlusion 1f0) (roughness 0.6f0) (metalness 0f0))
  (multiple-value-bind (w h) (size-pair size)
    (flet ((field (x) (if (functionp x) x (field-constant x))))
      (make-texture-spec :key key :width w :height h :kind :orm :source (list (field occlusion) (field roughness) (field metalness))))))

(defun to-byte (x) (max 0 (min 255 (round (* 255f0 x)))))

(defun bake (width height pixel-fn)
  "RGBA bytes of a WIDTH x HEIGHT image; (PIXEL-FN u v) -> (values r g b a) at each pixel centre. Row 0 is v = 0."
  (let ((bytes (make-array (* width height 4) :element-type '(unsigned-byte 8))) (o 0))
    (dotimes (j height bytes)
      (dotimes (i width)
        (multiple-value-bind (r g b a) (funcall pixel-fn (/ (+ i 0.5f0) width) (/ (+ j 0.5f0) height))
          (setf (aref bytes o) (to-byte r) (aref bytes (+ o 1)) (to-byte g) (aref bytes (+ o 2)) (to-byte b) (aref bytes (+ o 3)) (to-byte (or a 1f0)))
          (incf o 4))))))

(defun height->normal (height du dv strength)
  "A pixel function giving the tangent-space normal (packed 0..1) of the HEIGHT field, from how much it changes over a pixel (DU by DV).
STRENGTH 1 is a gentle relief; 3 is a deep one."
  (lambda (u v)
    (let* ((dx (- (funcall height (+ u du) v) (funcall height (- u du) v)))
           (dy (- (funcall height u (+ v dv)) (funcall height u (- v dv))))
           (nx (* -4f0 strength dx)) (ny (* -4f0 strength dy)) (len (sqrt (+ (* nx nx) (* ny ny) 1f0))))
      (values (+ 0.5f0 (/ (* 0.5f0 nx) len)) (+ 0.5f0 (/ (* 0.5f0 ny) len)) (+ 0.5f0 (/ 0.5f0 len)) 1f0))))

(defun render-texture-spec (spec)
  "PURE. The RGBA bytes (a (unsigned-byte 8) vector, width x height x 4, row 0 at v = 0) of the texture SPEC describes."
  (let ((w (texture-spec-width spec)) (h (texture-spec-height spec)) (source (texture-spec-source spec)))
    (ecase (texture-spec-kind spec)
      (:colour (bake w h source))
      (:normal (bake w h (height->normal source (/ 1f0 w) (/ 1f0 h) (texture-spec-strength spec))))
      (:orm (destructuring-bind (o r m) source
              (bake w h (lambda (u v) (values (funcall o u v) (funcall r u v) (funcall m u v) 1f0))))))))


;;; CPU bytecode asset output is exact; a bounded cache survives a GL
;;; context recreation without retaining any GL object. Separate spec objects
;;; never share pixels merely because their textual keys happen to match.
(defvar *compiled-texture-cache* (make-hash-table :test #'eq))
(defvar *compiled-texture-order* nil)
(defvar *compiled-texture-bytes* 0)
(defvar *compiled-texture-hits* 0)
(defvar *compiled-texture-budget* (if (member :leaf-mobile-build *features*) (* 4 1024 1024) (* 16 1024 1024)))

(defun clear-compiled-texture-cache ()
  (clrhash *compiled-texture-cache*)
  (setf *compiled-texture-order* nil *compiled-texture-bytes* 0 *compiled-texture-hits* 0))

(defun cached-render-texture-spec (spec)
  "Renderer-owned immutable pixel payload cache. Direct public render-texture-spec
   calls still evaluate their recipe and return a fresh writable vector."
  (if (uiop:getenv "LEAF_DISABLE_ASSET_CACHE")
      (render-texture-spec spec)
      (or (let ((pixels (gethash spec *compiled-texture-cache*)))
            (when pixels
              (incf *compiled-texture-hits*)
              (setf *compiled-texture-order* (cons spec (remove spec *compiled-texture-order* :test #'eq)))
              pixels))
          (let* ((pixels (render-texture-spec spec)) (n (length pixels)))
            (when (<= n *compiled-texture-budget*)
              (loop while (and *compiled-texture-order*
                               (> (+ *compiled-texture-bytes* n) *compiled-texture-budget*))
                    for victim = (car (last *compiled-texture-order*))
                    do (decf *compiled-texture-bytes* (length (gethash victim *compiled-texture-cache*)))
                       (remhash victim *compiled-texture-cache*)
                       (setf *compiled-texture-order* (butlast *compiled-texture-order*)))
              (setf (gethash spec *compiled-texture-cache*) pixels)
              (push spec *compiled-texture-order*)
              (incf *compiled-texture-bytes* n))
            pixels))))


(export-api field-antialias)
(defun field-antialias (field texel-width &optional (samples 4))
  "Box-filter a scalar procedural field over one texel using a small
stratified grid. Useful for sharp brick seams, stripes and tiny patterns."
  (unless (and (integerp samples) (<= 1 samples 8) (> texel-width 0))
    (error "Field antialias expects a positive texel size and 1..8 samples."))
  (lambda (u v)
    (let ((sum 0f0))
      (dotimes (y samples)
        (dotimes (x samples)
          (incf sum (float (funcall field (+ u (* texel-width (- (/ (+ x .5f0) samples) .5f0)))
                                          (+ v (* texel-width (- (/ (+ y .5f0) samples) .5f0)))) 1f0))))
      (/ sum (* samples samples)))))
