;;;; architect.lisp — reusable procedural architectural modelling.
;;;; Shape grammar, fit constraints, spatial scopes and closed geometry.
;;;; Pure data and mesh operations; does not depend on the renderer or game.
(in-package :leaf)
(export-api grammar-expand grammar-fit grammar-layout
            make-grammar-module grammar-module-name grammar-module-width grammar-module-min-width grammar-module-max-width
            module-span-name module-span-start module-span-width
            make-arch-scope arch-scope-root arch-scope-width arch-scope-height arch-scope-depth scope-face scope-split
            opening-outline geo-wall-panel geo-opening-frame geo-opening-insert geo-hip-roof geo-staircase)

(defstruct grammar-module
  (name :wall :type symbol) (width 1f0 :type single-float)
  (min-width 0.25f0 :type single-float) (max-width 4f0 :type single-float))
(defstruct module-span
  (name :wall :type symbol) (start 0f0 :type single-float) (width 1f0 :type single-float))

(defun grammar-expand (rule seed)
  "Expand a bounded declarative grammar into module keys. Syntax:
   :module, (:seq rules...), (:pick (positive-weight rule)...),
   (:repeat min max rule), (:maybe probability rule).
   The deterministic seed is local; no global RNG or EVAL. Returns tokens
   and the next seed. Recursion/output are bounded to avoid runaway mods."
  (let ((state (logand seed #xffffffff)) (tokens nil) (count 0))
    (labels ((random01 ()
               (setf state (logand #xffffffff (+ (* 1664525 state) 1013904223)))
               (/ (float (ldb (byte 24 8) state) 1f0) 16777216f0))
             (walk (r depth)
               (when (> depth 32) (error "Grammar nesting exceeds 32."))
               (cond
                 ((keywordp r) (when (>= count 512) (error "Grammar module limit 512."))
                  (incf count) (push r tokens))
                 ((consp r)
                  (case (first r)
                    (:seq (dolist (child (rest r)) (walk child (1+ depth))))
                    (:pick
                     (let ((choices (rest r)))
                       (unless (and choices (every (lambda (c) (and (= (length c) 2) (realp (first c)) (> (first c) 0))) choices))
                         (error "Grammar pick requires positive weighted alternatives."))
                       (let ((roll (* (random01) (reduce #'+ choices :key #'first))))
                         (dolist (c choices)
                           (decf roll (first c))
                           (when (<= roll 0) (walk (second c) (1+ depth)) (return))))))
                    (:repeat (destructuring-bind (lo hi child) (rest r)
                               (unless (and (integerp lo) (integerp hi) (<= 0 lo hi 64)) (error "Bad repeat range."))
                               (dotimes (i (+ lo (floor (* (random01) (+ 1 (- hi lo)))))) (walk child (1+ depth)))))
                    (:maybe (destructuring-bind (p child) (rest r)
                              (unless (and (realp p) (<= 0 p 1)) (error "Bad optional probability."))
                              (when (< (random01) p) (walk child (1+ depth)))))
                    (otherwise (error "Unknown architecture grammar expression: ~S" r))))
                 (t (error "Invalid grammar token ~S." r)))))
      (walk rule 0)
      (values (nreverse tokens) state))))

(defun grammar-fit (tokens modules length)
  "Fit module symbols into LENGTH, respecting min/max dimensions.
   Redistribute stretch/shrink across remaining capacity. Returns ordered
   MODULE-SPANs from start 0; no gaps or clipped fixed-size modules."
  (let* ((specs (mapcar (lambda (name)
                          (or (find name modules :key #'grammar-module-name)
                              (error "Unknown module ~A" name))) tokens))
         (n (length specs)) (target (float length 1f0)))
    (unless (and (plusp n) (> target 0)
                 (every (lambda (m) (<= 0.001 (grammar-module-min-width m) (grammar-module-width m) (grammar-module-max-width m))) specs))
      (error "Invalid grammar module sizes or target."))
    (let* ((lo (map 'vector #'grammar-module-min-width specs))
           (hi (map 'vector #'grammar-module-max-width specs))
           (widths (map 'vector #'grammar-module-width specs))
           (minimum (reduce #'+ lo)) (maximum (reduce #'+ hi)))
      (unless (<= (- minimum 1f-5) target (+ maximum 1f-5))
        (return-from grammar-fit nil))
      (let* ((delta (- target (reduce #'+ widths)))
             (grow (> delta 0))
             (capacity (if grow (map 'vector #'- hi widths) (map 'vector #'- widths lo)))
             (total (reduce #'+ capacity)))
        (when (> total 1f-8)
          (dotimes (i n) (incf (aref widths i) (* delta (/ (aref capacity i) total)))))
        (loop with cursor = 0f0 for name in tokens for w across widths
              collect (make-module-span :name name :start cursor :width w) do (incf cursor w))))))

(defun grammar-layout (rule modules length seed &key (attempts 16))
  "Deterministically select a weighted grammar alternative that fits a scope.
   Returns spans and chosen token list. Reports impossible constraints."
  (unless (and (integerp attempts) (<= 1 attempts 64)) (error "Invalid grammar attempts."))
  (loop repeat attempts
        do (multiple-value-bind (tokens next) (grammar-expand rule seed)
             (setf seed next)
             (let ((spans (and tokens (grammar-fit tokens modules length))))
               (when spans (return-from grammar-layout (values spans tokens))))))
  (error "No grammar alternative fits span ~F." length))

(defstruct arch-scope
  (root (mat4-identity)) (width 1f0 :type single-float)
  (height 1f0 :type single-float) (depth 1f0 :type single-float))

(defun scope-face (scope side)
  "Face scope with its local +Z pointing outward; +X runs along the facade.
   Scope root is at floor center, output origin at facade floor center."
  (let* ((w (arch-scope-width scope)) (h (arch-scope-height scope)) (d (arch-scope-depth scope)))
    (multiple-value-bind (x z a span)
        (ecase side
          (:front (values 0f0 (* 0.5f0 d) 0f0 w))
          (:back (values 0f0 (* -0.5f0 d) +pi+ w))
          (:right (values (* 0.5f0 w) 0f0 (* 0.5f0 +pi+) d))
          (:left (values (* -0.5f0 w) 0f0 (* -0.5f0 +pi+) d)))
      (make-arch-scope :root (mat4-mul-chain (arch-scope-root scope) (mat4-translation (v3 x 0 z))
                                           (mat4-rotation-y a))
                       :width span :height h :depth 0.1f0))))

(defun scope-split (scope axis weights)
  "Partition a scope along :x/:y/:z with relative positive weights.
   Each child retains original orientation, and together they cover it."
  (unless (and weights (every (lambda (w) (and (realp w) (> w 0))) weights)) (error "Positive split weights required."))
  (let* ((w (arch-scope-width scope)) (h (arch-scope-height scope)) (d (arch-scope-depth scope))
         (length (ecase axis (:x w) (:y h) (:z d)))
         (total (reduce #'+ weights)) (cursor (if (eq axis :y) 0f0 (* -0.5f0 length))))
    (loop for weight in weights for span = (float (* length (/ weight total)) 1f0)
          for centre = (+ cursor (* 0.5f0 span))
          collect (make-arch-scope
                   :root (mat4-mul (arch-scope-root scope)
                                   (mat4-translation (ecase axis (:x (v3 centre 0 0)) (:y (v3 0 cursor 0)) (:z (v3 0 0 centre)))))
                   :width (if (eq axis :x) span w) :height (if (eq axis :y) span h)
                   :depth (if (eq axis :z) span d))
          do (incf cursor span))))

(defun opening-outline (kind cx cy width height &key (segments 24))
  "Closed 2D opening centered at CX,CY; width/height are full dimensions."
  (unless (and (> width 0) (> height 0)) (error "Positive opening dimensions required."))
  (shape-move
   (ecase kind
     (:rect (shape-rect width height))
     (:arch (shape-arch width height :bottom (* -0.5f0 height) :segments segments))
     (:round (loop for i below segments for a = (* +tau+ (/ (float i 1f0) segments))
                   collect (list (* 0.5f0 width (cos a)) (* 0.5f0 height (sin a))))))
   cx cy))

(defun geo-wall-panel (width height thickness openings &key (key :wall-panel))
  "A closed facade panel in XY with actual apertures.
   OPENINGS is a list of (kind cx cy width height); non-touching."
  (if openings
      (geo-extrude-holes (shape-rect width height)
                         (mapcar (lambda (o) (apply #'opening-outline o)) openings) thickness :key key)
      (mesh-rekey (geo-box width height thickness) key)))

(defun geo-opening-frame (kind cx cy width height thickness &key (border 0.06f0) (key :opening-frame))
  "Closed trim corresponding to an opening, with a genuine hole."
  (unless (> border 0) (error "Positive trim border required."))
  (geo-extrude-holes (opening-outline kind cx cy (+ width (* 2 border)) (+ height (* 2 border)))
                     (list (opening-outline kind cx cy width height)) thickness :key key))

(defun geo-opening-insert (kind cx cy width height thickness &key (key :opening-insert))
  "Solid door or glazing insert sharing the exact opening profile."
  (mesh-rekey (geo-extrude (opening-outline kind cx cy width height) thickness) key))

(defun geo-hip-roof (width depth height &key (ridge 0.65f0) (key :hip-roof))
  "Closed rectangular roof volume with hip or gable ridge.
   RIDGE is fraction of depth occupied by the ridge (1 gable, 0 pyramid).
   Base centered in XZ at y=0. Each face has a hard seam and usable UVs."
  (unless (and (> width 0) (> depth 0) (> height 0) (<= 0 ridge 1)) (error "Invalid roof dimensions."))
  (let* ((x (* width .5f0)) (z (* depth .5f0))
         (a (v3 (- x) 0 (- z))) (b (v3 x 0 (- z))) (c (v3 x 0 z)) (d (v3 (- x) 0 z))
         (e (v3 0 height (* (- z) ridge))) (f (v3 0 height (* z ridge)))
         (inside (v3 0 (* height 0.18f0) 0)))
    (collect-mesh key
      (lambda (vertex triangle)
        (dolist (face (if (zerop ridge) (list (list a b c d) (list a b e) (list b c e) (list c d e) (list d a e))
                         (list (list a b c d) (list a b e) (list b c f e) (list c d f) (list d a e f))))
          (let* ((normal (v3-norm (v3-cross (v3- (second face) (first face)) (v3- (third face) (first face)))))
                 (out (if (minusp (v3-dot normal (v3- (first face) inside))) (reverse face) face))
                 (n (if (eq face out) normal (v3-neg normal)))
                 (ids (loop for p in out collect (funcall vertex (v3-x p) (v3-y p) (v3-z p) (v3-x n) (v3-y n) (v3-z n)
                                                           (+ 0.5f0 (/ (v3-x p) width)) (+ 0.5f0 (/ (v3-z p) depth))))))
            (loop for (b0 c0) on (rest ids) while c0 do (funcall triangle (first ids) b0 c0))))))))

(defun geo-staircase (width rise run steps &key (key :staircase))
  "Solid stepped stair prism; local +Z climbs from -RUN/2 to +RUN/2."
  (unless (and (> width 0) (> rise 0) (> run 0) (integerp steps) (<= 1 steps 64))
    (error "Invalid stair dimensions."))
  (let ((half (* 0.5f0 run)))
    (mesh-rekey
     (mesh-turn
      (geo-extrude
       (append (list (list (- half) 0f0) (list half 0f0) (list half rise))
               (loop for i from steps downto 1 for x = (- (* run (/ (float (1- i) 1f0) steps)) half)
                     for y = (* rise (/ (float i 1f0) steps))
                     append (if (= i 1) (list (list x y)) (list (list x y) (list x (* rise (/ (float (1- i) 1f0) steps)))))))
       width) 0 (- (/ +pi+ 2)) 0) key)))
