;;;; magic-art.lisp — illustrated elemental silhouettes, pure time-based VFX.
;;;; Rendered by Leaf's existing instanced surface/energy/particle passes.
;;;; No spell rules, timings, damage or collision live here.
(in-package :tanuki)

(defun art-ground (v lens &optional (lift .07))
  (lens-point lens (vfx-x v) (vfx-z v) lift))
(defun art-progress (v age) (saturate (/ age (max .01 (vfx-life v)))))
(defun art-fade (e) (- 1.0 (smoothstep .25 1.0 e)))
(defun art-yaw (angle) (spin-about-y angle))
(defun art-circle (pos radius hue brightness angle &optional (melt 0.0))
  (let ((r (max .025 radius)))
    (shell-inst :fx-brush-circle (mat4-trs pos (art-yaw angle) (scaling r 1.0 r))
                (hue-rgb hue :a) brightness :melt melt :seed .4)))
(defun art-stroke (key pos scale yaw hue glow width seed &optional (tilt 0.0))
  (ribbon-inst key (mat4-trs pos (quat-mul (art-yaw yaw) (quat-axis-angle (v3 0 0 1) tilt)) scale)
               (hue-rgb hue :a) glow width :seed seed))

(defun volume-family (element)
  (case element ((:water :tide) 1) ((:ice :cold :frost) 2) (:fire 3)
    ((:charge :conductive :storm :bolt) 4) (otherwise 0)))
(defun volume-item (mesh pos scale turn tint opacity phase seed element)
  "A true surface with world-space thickness. The same descriptor is used by
spell artists, the physical material system and mod-created effects."
  (list :inst mesh :spell-volume
    (make-draw-inst :matrix (mat4-trs pos turn scale) :color tint
                    :params (v4 (clampf opacity 0.0 1.0) (float phase 1.0)
                               (float seed 1.0) (float (volume-family element) 1.0)))))
(defun volume-part (mesh root pos scale turn tint opacity phase seed element)
  (let ((item (volume-item mesh pos scale turn tint opacity phase seed element)))
    (make-model-part :mesh mesh :material :spell-volume
       :inst (make-draw-inst :matrix (mat4-mul root (draw-inst-matrix (fourth item)))
                             :color tint :params (draw-inst-params (fourth item))))))
(defun flame-volume-key (i) (if (evenp i) :fx-volume-flame-a :fx-volume-flame-b))
(defun volume-bolt-key (seed age)
  (nth (mod (+ (round seed) (floor (* age 16.0))) 3)
       '(:fx-volume-bolt-0 :fx-volume-bolt-1 :fx-volume-bolt-2)))
(defun volume-bolt-item (a b hue opacity age seed)
  (let* ((d (v3- b a)) (len (max .025 (v3-len d))) (side (min len (+ 1.2 (* .26 len)))))
    (volume-item (volume-bolt-key seed age) a (scaling side len side)
                 (aim-rotation (v3* d (/ 1.0 len))) (hue-rgb hue :a) opacity age seed :charge)))
(defun volume-flames (center radius height phase fade count)
  "Anchored fire: flames rise from fixed points and curl independently.
Only their tips flutter; the base does not rotate around the victim."
  (append
    (loop for i below count
          for a = (* i 2.39996)
          for rad = (if (zerop i) 0.0 (* radius (+ .64 (* .32 (unit-float (hash2 i 17))))))
          for pulse = (+ .68 (* .25 (sin (+ (* phase 8.0) (* i 2.1)))))
          for h = (* height (if (zerop i) 1.16 (+ .32 pulse)))
          for p = (v3+ center (v3 (* rad (cos a)) 0 (* rad (sin a))))
          collect (volume-item (flame-volume-key i) p
                                (scaling (max .025 (* .62 height)) (max .025 h) (max .025 (* .51 height)))
                                (quat-mul (art-yaw a) (quat-axis-angle (v3 0 0 1) (* .10 (sin (+ a phase)))))
                                (rgb 1 .38 .13) (* .94 fade) phase i :fire))
    ;; Shorter, almost yellow interior tongue gives the base its hot core.
    (list (volume-item :fx-volume-flame-b (v3+ center (v3 .015 .02 0))
                       (scaling (max .025 (* .35 height)) (max .025 (* .74 height)) (max .025 (* .30 height)))
                       (art-yaw .5) (rgb 1 .98 .35) (* .94 fade) phase 8 :fire))))
(defun volume-water-drops (center radius size phase fade count)
  "Ballistic droplets: spread outwards with an initial upward impulse, then
drop under gravity. Orient each tear along velocity, not a spinning orbit."
  (loop for i below count for a = (* i 2.39996)
        for delay = (* .08 (unit-float (hash2 i 31)))
        for u = (clampf (/ (- phase delay) (- 1.0 delay)) 0.0 1.0)
        for travel = (* radius (+ .79 (* 1.12 u)))
        for h = (* size (max .015 (* (+ .53 (* .25 (unit-float (hash2 i 15)))) 4.0 u (- 1.0 u))))
        for p = (v3+ center (v3 (* travel (cos a)) h (* travel (sin a))))
        for k = (* size (+ .105 (* .055 (unit-float (hash2 i 11)))))
        for velocity = (v3-norm (v3 (* .95 (cos a)) (* 2.5 (- .5 u)) (* .95 (sin a))))
        collect (volume-item :fx-volume-droplet p (scaling k (* k (+ 1.3 (abs (- .5 u)))) k)
                              (aim-rotation (v3* velocity -1.0))
                              (rgb .14 .48 .8) (* .92 fade (smoothstep .0 .10 u)) phase i :water)))

(defun art-water (v age lens)
  "One coherent scalloped liquid sheet, a shallow spreading puddle and
ballistic droplets. The crown rises and collapses, never revolves like rope."
  (let* ((e (art-progress v age)) (fade (art-fade e)) (s (min 4.5 (vfx-size v)))
         (g (art-ground v lens .08)) (r (* s (+ .22 (* .82 (ease-out e)))))
         (rise (* s (+ .035 (* .87 (sin (* +pi+ (expt e .68)))))))
         (seed (vfx-seed v)) (grow (smoothstep 0.0 .13 e)))
    (append
      (list (volume-item :fx-volume-pool g (scaling r .55 r) (art-yaw .2)
                         (rgb .075 .34 .61) (* .74 fade grow) age seed :water)
            (volume-item :fx-volume-wave (v3+ g (v3 0 .04 0))
                         (scaling r (max .025 rise) r) (art-yaw (* .14 seed))
                         (rgb .12 .49 .84) (* .98 fade grow) age seed :water)
            (volume-item :fx-water-foam (v3+ g (v3 0 .04 0))
                         (scaling r (max .025 rise) r) (art-yaw (* .14 seed))
                         (rgb .77 .91 1) (* .88 fade grow) age seed :water)
            (spray :droplet v (v3+ g (v3 0 .20 0)) :count 36 :radius (* .68 r) :size .047
                   :speed (+ 1.2 (* .38 s)) :gravity -6.0 :hue :tide :alpha .72))
      (volume-water-drops g (* 1.15 r) (* .72 s) e fade 11))))

(defun art-steam (v age lens)
  "Steam has a low warm ripple and twisting grey-white vapor, never a white orb."
  (let* ((e (art-progress v age)) (fade (art-fade e)) (s (min 3.0 (vfx-size v)))
         (ground (art-ground v lens .12)) (r (* s (+ .18 (* .82 (ease-out e))))))
    (append (list (art-circle ground r :steam (* 1.15 fade) age (* .55 e))
                  (art-circle (v3+ ground (v3 0 .08 0)) (* .65 r) :fire (* .6 fade) (- age) (* .6 e))
                  (spray :smoke v (v3+ ground (v3 0 .5 0)) :count 16 :radius (* .8 s) :size .25 :speed 2.3 :hue :steam :alpha .38)
                  (spray :droplet v (v3+ ground (v3 0 .4 0)) :count 9 :radius .5 :size .07 :speed 1.2 :gravity -3.5 :hue :tide)
                  (spray :ember v ground :count 10 :radius .5 :size .075 :speed 1.6 :hue :fire))
            (loop for k below 4 for a = (+ (* k 2.39996) (* age 1.8))
                  for h = (* s (+ .10 (* .85 e) (* .10 k)))
                  for p = (v3+ ground (v3 (* .38 r (cos a)) h (* .38 r (sin a))))
                  for sz = (* s (+ .22 (* .23 e)))
                  collect (volume-item :fx-volume-vapor p (scaling sz (* 1.7 sz) sz)
                                       (art-yaw a) (rgb .76 .81 .83) (* .61 fade) age k :steam))
            (loop for k below 3
                  collect (art-stroke :fx-vortex-stroke (v3+ ground (v3 0 (* e 1.3) 0))
                                      (scaling (* .6 r) (+ .5 e) (* .6 r)) (+ (* age 2.0) (* k (/ +tau+ 3)))
                                      :steam (* .63 fade) .065 (+ (vfx-seed v) k))))))

(defun art-ice (v age lens)
  "Frost branches etched in the ground and solid blue ice prisms growing around the victim."
  (let* ((e (art-progress v age)) (fade (art-fade e)) (s (min 2.5 (vfx-size v)))
         (ground (art-ground v lens)) (grow (max .04 (smoothstep 0.0 .26 e)))
         (r (* s (+ .25 (* .53 grow)))) (seed (vfx-seed v)))
    (append (list (art-circle ground (* 1.2 r) :frost (* 1.25 fade) (* .3 age))
                  (art-stroke :fx-snow-sigil (v3+ ground (v3 0 .03 0))
                              (scaling r 1.0 r) (* .4 age) :frost (* 1.35 fade) .035 seed)
                  (spray :iceflake v (v3+ ground (v3 0 .9 0)) :count 28 :radius r :size .14 :speed 1.4 :hue :frost))
            (loop for k below 4 for a = (+ (* k (/ +tau+ 4)) (* .2 seed))
                  for h = (* s grow (+ .45 (* .45 (unit-float (hash2 k 13))))) 
                  for p = (v3+ ground (v3 (* .78 r (cos a)) 0 (* .78 r (sin a))))
                  collect (item-inst :fx-volume-ice :toon
                             (mat4-trs p (quat-mul (art-yaw a) (quat-axis-angle (v3 0 0 1) .18))
                                       (scaling (max .015 (* .52 s fade)) (max .025 (* h (+ .35 (* .65 fade)))) (max .015 (* .52 s fade))))
                             (rgb .36 .75 .95) .10)))))

(defun art-fracture (v age lens)
  "Exploding faceted ice, flying away along actual ballistic arcs rather than a recolored freeze."
  (let* ((e (art-progress v age)) (fade (art-fade e)) (s (min 2.5 (vfx-size v)))
         (o (vfx-origin v lens)) (ground (art-ground v lens)))
    (append (list (art-circle ground (* s (+ .3 (* 1.0 (ease-out e)))) :frost (* 1.6 fade) age (* .68 e))
                  (spray :iceflake v o :count 36 :radius (* .8 s) :size .16 :speed 2.2 :hue :frost)
                  (spray :streak v o :count 14 :radius .7 :size .05 :speed 3.0 :gravity -5.0 :hue :frost))
            (loop for k below 4 for a = (+ (* k 1.63) (vfx-seed v))
                  for distance = (* s (+ .25 (* 1.2 e)))
                  for p = (v3+ ground (v3 (* distance (cos a)) (* s (sin (* +pi+ e))) (* distance (sin a))))
                  collect (volume-item :fx-volume-ice p (scaling (* .17 s (max .03 fade)) (* .36 s (max .03 fade)) (* .17 s (max .03 fade)))
                                       (quat-mul (art-yaw a) (quat-axis-angle (v3 1 0 0) (* age 6.0)))
                                       (rgb .42 .8 1.0) fade age k :ice))
            (loop for k below 9 for a = (+ (* k 2.39996) (vfx-seed v))
                  for distance = (* s (+ .2 (* 1.2 e)))
                  for y = (* s (+ .1 (* (+ .55 (* .45 (unit-float (hash2 k 82)))) (sin (* +pi+ e)))))
                  for p = (v3+ ground (v3 (* distance (cos a)) y (* distance (sin a))))
                  collect (item-inst :fx-octa :toon
                                     (mat4-trs p (quat-mul (art-yaw (+ a (* 4.5 age))) (quat-axis-angle (v3 1 0 0) (* age 5.0)))
                                               (scaling (max .015 (* .16 s fade)) (max .02 (* .38 s fade)) (max .015 (* .16 s fade))))
                                     (rgb .43 .79 .94) .25)))))

(defun art-tempest (v age lens)
  "A violet cloud crest, an overhead lightning strike and ink-like cyclonic strokes."
  (let* ((e (art-progress v age)) (fade (art-fade e)) (s (min 3.2 (vfx-size v)))
         (ground (art-ground v lens)) (top (v3+ ground (v3 0 (+ 2.7 (* .45 s)) 0)))
         (seed (vfx-seed v)) (r (* s (+ .3 (* .65 (ease-out e)))))
         (bolt (flicker +bolt-meshes+ seed age 20.0))
         (m (strand-matrix top (vfx-origin v lens))))
    (append (list (volume-bolt-item top (vfx-origin v lens) :storm fade age seed)
                  (art-circle ground r :storm (* 1.25 fade) (* 1.5 age) (* .5 e))
                  (ribbon-inst bolt m (rgb .34 .16 .9) (* 1.5 fade) .18 :melt (* .7 e) :seed seed)
                  (ribbon-inst bolt m (rgb .75 .89 1.0) (* 1.0 fade) .045 :melt (* .7 e) :seed seed)
                  (spray :smoke v top :count 16 :radius (* .55 s) :size .35 :speed .6 :hue :ink :alpha .5)
                  (spray :streak v (vfx-origin v lens) :count 25 :radius .9 :size .06 :speed 3.4 :gravity -3.5 :hue :storm))
            (loop for k below 4
                  collect (art-stroke :fx-vortex-stroke (v3+ top (v3 0 (* -.1 k) 0))
                                      (scaling (* .7 r) .45 (* .7 r)) (+ (* age 3.0) (* k (/ +tau+ 4)))
                                      :storm (* fade .85) .075 (+ seed k))))))

(defun art-fire (v age lens)
  "A rising, flickering flame cluster. Darker orange exterior, hot compact
core, embers and wispy smoke. No orbiting rings, bubbles or glowing ribbons."
  (let* ((e (art-progress v age)) (fade (art-fade e)) (s (min 3.0 (vfx-size v)))
         (g (art-ground v lens .065))
         (height (* s (+ .22 (* .95 (smoothstep 0.0 .16 e))) (- 1.0 (* .44 (smoothstep .48 1.0 e))))))
    (append
     (volume-flames g (* .44 s) height (* 1.7 age) fade 5)
     (list (spray :flame v (v3+ g (v3 0 .12 0)) :count 6 :radius (* .33 s) :size .10
                  :speed (* .95 s) :hue :fire :alpha .47)
           (spray :ember v (v3+ g (v3 0 .24 0)) :count 25 :radius (* .40 s) :size .029 :speed (* 1.7 s))
           (smoke-spray v (v3+ g (v3 0 (* height .71) 0)) :count 12 :radius (* .28 s)
                        :size .19 :speed 1.3 :alpha .26)))))

(defun magic-form-hue (form)
  "The visible seal follows the outermost meaningful spell glyph, or first nested glyph."
  (labels ((find-hue (x)
             (cond ((symbolp x)
                    (case x ((:drench :monsoon :tidewalk :wetness :water) :tide) ((:rime :shatter :frost-state :fracture :cold) :frost)
                      ((:surge :chain :tempest :conduction :charge) :storm) ((:kindle :flare :heat :fire) :fire)
                      ((:mend :leech :bloom :windstep :growth :mending) :leaf) ((:quake :gust) :earth)
                      ((:ward :mirror :protection :reflection) :mirror) ((:seal :strike :mark :light :lance :burst :radiance :impulse :pulse :vigor :signature) :gold)
                      ((:snare :rooting :harmony) :moon)))
                   ((consp x) (some #'find-hue x)))))
    (or (find-hue form) :gold)))

(defun persistent-water-marks (e clock time lens)
  ;; Wetness reads as water running down the sides of a creature, not a
  ;; glowing seal around its feet. Drops are time-based, small and sparse.
  (let* ((g (ground-pos lens e .08)) (seed (float (entity-id e) 1.0))
         (fade (min 1.0 (/ (- (entity-prop e :wet-until) clock) .7))))
    (append
      (list (volume-item :fx-volume-pool g (scaling .72 .30 .72) (art-yaw .4)
                         (rgb .07 .30 .56) (* .50 fade) time seed :water))
      (loop for i below 4 for a = (+ (* i 1.57) seed)
            for u = (mod (+ (* .90 time) (* i .23)) 1.0)
            for p = (v3+ g (v3 (* .40 (cos a)) (* (entity-height e) (- 1.0 u)) (* .40 (sin a))))
            collect (volume-item :fx-volume-droplet p (scaling .15 .24 .15) (quat-axis-angle (v3 1 0 0) +pi+)
                                 (rgb .20 .54 .86) (* fade .76) time i :water)))))
(defun persistent-ice-marks (e clock time lens)
  (let* ((g (ground-pos lens e .08)) (seed (float (entity-id e) 1.0))
         (fade (min 1.0 (/ (- (entity-prop e :frozen-until) clock) .45))))
    (append (list (art-stroke :fx-snow-sigil g (scaling .9 1.0 .9) 0.0 :frost (* 1.1 fade) .03 seed))
            (loop for k below 4 for a = (+ (* k (/ +tau+ 4)) seed)
                  collect (item-inst :fx-volume-ice :toon
                                     (mat4-trs (v3+ g (v3 (* .6 (cos a)) 0 (* .6 (sin a)))) (art-yaw a)
                                               (scaling .42 (+ .55 (* .16 (sin (+ k time)))) .42))
                                     (rgb .28 .68 .86) .08)))))

;;;; R47 field calligraphy. Glyphs are not invented spell mechanics; these
;;;; are repeated visual emblems representing the actual source tokens.
;;;; Every mark uses one existing shared strip mesh, with varying pressure.
(defun calligraphy-code (token)
  (case token
    ((:drench :monsoon :tidewalk :wetness :water) #\W)
    ((:rime :shatter :cold :frost :fracture) #\I)
    ((:surge :chain :tempest :conduction :charge :bolt) #\S)
    ((:kindle :flare :heat :fire) #\F)
    ((:mend :leech :bloom :windstep :growth :mending) #\L)
    ((:quake :gust :earth :impulse :force :wind :repel :attract :updraft) #\E)
    ((:ward :mirror :protection :reflection) #\P)
    ((:light :lance :burst :radiance :seal :mark :strike :pulse :vigor) #\R)
    ((:borrow-field :manifest-field :send-field :feed-field :ink-field :turn-field
      :move-field :launch-field :release-field :field-state :nearest-field
      :warp :thread :form :flow :hold :bind :weave-grid) #\M)
    ((:rewrite :if :when :let :loop :repeat :do :progn :defword :snare :rooting) #\C)
    (otherwise nil)))

(defun calligraphy-codes (tokens)
  ;; Bounded, ordered sequence of meaningful source operations, not random
  ;; ornaments. A custom word gets the common clause sign when unresolved.
  (let ((codes (loop for token in tokens for glyph = (and (symbolp token) (calligraphy-code token))
                     when glyph collect glyph into result
                     when (>= (length result) 6) return result
                     finally (return result))))
    (coerce (or codes (list #\C)) 'string)))

(defun calligraphy-glyph-segments (code)
  "Original game glyph emblems. Each (x z x z pressure) is a brush mark
   in local normalized space; the order is the order it is traced."
  (case code
    (#\W '((-.7 .45 -.35 .05 .95) (-.35 .05 .05 .37 .75) (.05 .37 .6 -.28 .9) (-.48 -.39 .45 -.39 .65)))
    (#\I '((0 -.78 0 .75 .85) (-.7 -.4 .7 .4 .67) (-.7 .4 .7 -.4 .67)))
    (#\S '((-.1 .78 -.58 .10 .9) (-.58 .10 .40 .12 1.0) (.40 .12 -.19 -.78 .75)))
    (#\F '((-.62 -.58 -.34 .16 .78) (-.34 .16 0 .83 .92) (0 .83 .65 -.51 .85) (.65 -.51 .14 -.17 .65)))
    (#\L '((0 -.70 0 .75 .93) (0 .02 -.68 .39 .67) (-.68 .39 0 .62 .78) (0 .30 .66 .57 .69)))
    (#\E '((-.72 .33 .72 .33 1.0) (-.55 -.18 .55 -.18 .85) (-.34 -.63 .34 -.63 .65)))
    (#\P '((-.60 -.53 -.60 .43 .8) (-.60 .43 0 .76 .74) (0 .76 .60 .43 .96) (.60 .43 .60 -.53 .74) (-.60 -.53 .60 -.53 .85)))
    (#\R '((0 .83 0 -.72 1.0) (-.65 .07 .65 .07 .82) (-.40 -.38 .40 .49 .68) (.40 -.38 -.40 .49 .68)))
    (#\M '((-.67 -.67 -.67 .67 .9) (-.67 .67 .67 .67 .74) (.67 .67 .67 -.67 .92) (.67 -.67 -.67 -.67 .75) (-.67 -.67 .67 .67 .65)))
    (otherwise '((-.65 .48 .20 .68 .8) (.20 .68 .65 .02 .95) (.65 .02 -.20 -.68 .78) (-.20 -.68 -.65 -.15 .66)))))

(defun calligraphy-hue (code fallback)
  (case code (#\W :tide) (#\I :frost) (#\S :storm) (#\F :fire) (#\L :leaf)
    (#\E :earth) (#\P :mirror) (#\R :gold) (#\M :ink) (otherwise fallback)))

(defun calligraphy-point (lens x z &optional (lift .115f0))
  (lens-point lens x z lift))
(defun calligraphy-segment (a b pressure hue glow seed)
  ;; The shared low-poly lane faces upwards. Follow the actual local slope
  ;; instead of flattening a circle into cliffs or floating it above grass.
  (let* ((d (v3- b a)) (h (sqrt (+ (* (v3-x d) (v3-x d)) (* (v3-z d) (v3-z d)))))
         (len (max .008f0 (v3-len d)))
         (turn (quat-mul (art-yaw (atan (v3-x d) (v3-z d)))
                         (quat-axis-angle (v3 1 0 0) (- (atan (v3-y d) (max .001f0 h)))))))
    (shell-inst :fx-calligraphy-stroke (mat4-trs a turn (scaling pressure 1f0 len))
                (hue-rgb hue :a) glow :seed seed)))

(defun calligraphy-inscription (lens x z radius codes hue progress strength &key square)
  "Bounded terrain-conforming arc/square and ordered semantic glyph strokes.
   The final segment grows to the exact reveal fraction; its visible tip is
   the ink front, not a random emitter."
  (let* ((n (length codes)) (steps (if square 8 16)) (r (max .12f0 radius))
         (visible (* (clampf progress 0f0 1f0) (+ steps (* 3 n)))) (items nil))
    (labels ((on-ring (angle)
               (let* ((cx (cos angle)) (sz (sin angle))
                      (scale (if square (/ r (max .01f0 (abs cx) (abs sz))) r)))
                 (calligraphy-point lens (+ x (* scale cx)) (+ z (* scale sz)))))
             (point (cx cz a px pz)
               (let ((s (* r .15f0)) (co (cos a)) (si (sin a)))
                 (calligraphy-point lens (+ cx (* s (- (* px co) (* pz si))))
                                     (+ cz (* s (+ (* px si) (* pz co)))) .15f0)))
             (brush-trace (a b frac width color seed)
               (when (> frac .015f0)
                 (push (calligraphy-segment a (v3-lerp a b (min 1f0 frac)) width color strength seed) items))))
      (dotimes (i steps)
        (let* ((angle (* +tau+ (/ i steps))) (next (* +tau+ (/ (1+ i) steps)))
               (frac (clampf (- visible i) 0f0 1f0))
               (width (* r (+ .013f0 (* .009f0 (sin (+ (* 3 angle) .4f0)))))))
          (brush-trace (on-ring angle) (on-ring next) frac width hue (float i 1f0))))
      (loop for code across codes for i from 0
            for angle = (+ (/ +pi+ 2f0) (* +tau+ (/ i (max 1 n))))
            for cx = (+ x (* r .69f0 (cos angle))) for cz = (+ z (* r .69f0 (sin angle)))
            for local-progress = (clampf (/ (- visible steps (* i 3)) 3f0) 0f0 1f0)
            for segments = (calligraphy-glyph-segments code)
            do (loop for (ax az bx bz pressure) in segments for j from 0
                     for frac = (clampf (- (* local-progress (length segments)) j) 0f0 1f0)
                     do (brush-trace (point cx cz angle ax az) (point cx cz angle bx bz)
                               frac (* r .024f0 pressure) (calligraphy-hue code hue)
                               (float (+ (* i 5) j 17) 1f0)))))
    (nreverse items)))

(defun calligraphy-live-items (g)
  "Actual active drawing/casting only; no world mutations or emitter swarm.
   Cast timing is read from the same release deadline/VM as the spell."
  (when (member (game-mode g) '(:draw :cast))
    (let* ((cast (and (eq (game-mode g) :cast) (main-cast g)))
           (tokens (if cast (cast-tokens cast) (editor-tokens (game-editor g))))
           (codes (calligraphy-codes tokens))
           (codes (if (eq (settings-graphics (game-settings g)) :low-end) (subseq codes 0 (min 4 (length codes))) codes))
           (loom (margin-apparatus-p g))
           (hue (if loom :ink (magic-form-hue (if cast (cast-form cast) (preview-form (game-editor g))))))
           (pp (player-pos (game-player g))) (time (game-time g))
           (steps (if cast (vm-steps (cast-vm cast)) 0))
           (progress (if cast
                         (if (< time (cast-release-at cast))
                             (clampf (- .95f0 (/ (- (cast-release-at cast) time)
                                                 (max .10f0 (magic-windup (game-world g))))) .1f0 .95f0)
                             (min 1f0 (+ .87f0 (* .04f0 steps))))
                         1f0))
           (strength (if cast (+ .65f0 (* .42f0 progress)) .48f0)))
      (calligraphy-inscription (game-lens g) (v3-x pp) (v3-z pp)
                               (if cast 2.1f0 1.82f0) codes hue progress strength :square loom))))

(defun calligraphy-release-world (world cast)
  "One inscription bloom on the first actual spell effects (called by the
   casting pipeline); the temporary world VFX is data, never extra magic."
  (let* ((p (cast-pos cast)) (tokens (cast-tokens cast))
         (loom (margin-spell-p tokens world))
         (codes (calligraphy-codes tokens))
         (text (concatenate 'string (if loom "M:" "C:") codes)))
    (world-flourish world :calligraphy-release (v3-x p) (v3-z p)
                     :lift .12f0 :hue (if loom :ink (magic-form-hue (cast-form cast)))
                     :size 2.25f0 :life 1.05f0 :text text)))

(defun art-calligraphy-release (v age lens)
  (let* ((u (art-progress v age)) (fade (art-fade u)) (s (min 3f0 (vfx-size v)))
         (text (vfx-text v)) (square (and (> (length text) 1) (char= (char text 0) #\M)))
         (codes (if (> (length text) 2) (subseq text 2 (min (length text) 8)) "C"))
         (ground (art-ground v lens .15f0))
         (radius (* s (+ .66f0 (* .45f0 (ease-out u))))))
    (append (calligraphy-inscription lens (vfx-x v) (vfx-z v) radius codes (vfx-hue v)
                                    (min 1f0 (+ .42f0 (* 3.2f0 u))) (* 1.30f0 fade) :square square)
            (list (spray :ink-fleck v ground :count 9 :radius (* .55f0 radius) :size .065f0
                         :speed 1.65f0 :gravity -2.5f0 :hue (vfx-hue v) :alpha .68f0)))))
