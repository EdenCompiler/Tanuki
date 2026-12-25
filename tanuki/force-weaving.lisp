;;;; Open Weaving — shapes, forces, sources and material are independent data.
;;;; A field is a finite local simulation, not a named attack or locked target.
(in-package :tanuki)

(defparameter +weave-modes+ '(:attract :repel :orbit :jet :updraft))
(defparameter +weave-shapes+ '(:disc :ring :beam))
(defconstant +weave-limit+ 3)

(defun active-weaves (w)
  (remove-if-not (lambda (f) (> (getf f :until) (world-clock w))) (world-flag w :weaves)))
(defun weave-by-id (w id) (find id (active-weaves w) :key (lambda (f) (getf f :id))))
(defun weave-position (f) (v3 (getf f :x) 0 (getf f :z)))
(defun weave-element (w f) (active-dose (getf f :dose) (world-clock w)))
(defun weave-arcane-p (f) (eq (getf f :source) :ink))

(defun weave-integer (name value lo hi)
  (unless (and (integerp value) (<= lo value hi))
    (glyph-fail :law "Field ~A must be a whole number from ~D to ~D." name lo hi))
  value)

(defun weave-power (ctx source requested)
  ;; Available atmosphere limits natural effects. A brush may still guide
  ;; calm air, but a windy or prepared cell supplies significantly more.
  (if (eq source :ink) requested
      (let* ((w (spell-ctx-world ctx))
             (a (air-state (spell-ctx-registry ctx) w (spell-ctx-caster-pos ctx))))
        (min requested (max 1 (min 4 (+ 1 (floor (getf a :wind-shear) 4))))))))

(defun weave-price (source size power seconds)
  "Pure ink supplies the entire field energy, while natural force redirects air."
  (if (eq source :ink)
      (+ 4 (ceiling (+ size power seconds) 5))
      (if (<= (+ size seconds power) 4) 1 (+ 1 (ceiling (+ size seconds power) 9)))))

(defun weave-created (ctx source mode shape distance size power seconds &optional (speed 0) height)
  (let* ((w (spell-ctx-world ctx)) (rank (if (magic-balanced-p w) (progression-school-rank w :margin) 5))
         (arcane (eq source :ink)) (clock (world-clock w))
         (fields (active-weaves w)) (p (spell-ctx-caster-pos ctx)) (yaw (spell-ctx-caster-yaw ctx)))
    (require-glyph ctx (if arcane :manifest-field :borrow-field))
    (unless (member mode +weave-modes+) (glyph-fail :type "Choose ATTRACT, REPEL, ORBIT, JET or UPDRAFT."))
    (unless (member shape +weave-shapes+) (glyph-fail :type "Choose DISC, RING or BEAM."))
    (when (and (< rank 3) (member shape '(:beam :ring)))
      (glyph-fail :locked "BEAM and RING are rank 3 field shapes."))
    (weave-integer "distance" distance 0 (if arcane (min 8 (+ rank 3)) (min 6 (+ rank 1))))
    (weave-integer "size" size 1 (if arcane (min 6 (+ rank 1)) (min 5 (+ rank 1))))
    (weave-integer "power" power 1 (if arcane (case rank (3 3) (4 5) (otherwise 8)) (min 4 rank)))
    (weave-integer "duration" seconds 1 (if arcane (min 5 rank) (min 4 (max 1 rank))))
    (when (> (+ distance size) (if (magic-balanced-p w) (magic-reach w) 14.0))
      (glyph-fail :range "The complete field must fit within your brush's reach."))
    (when (>= (length fields) +weave-limit+) (glyph-fail :limit "Only three woven fields may coexist. Release one or let it expire."))
    (weave-integer "speed" speed 0 (if arcane 16 (min 12 (+ 7 rank))))
    (when height (weave-integer "height" height 1 (min 6 (+ rank 1))))
    (let* ((cost (+ (weave-price source size power seconds) (if (> speed (if arcane 12 8)) 1 0) (if height (max 0 (ceiling (- height 2) 2)) 0)))
           (id (1+ (or (world-flag w :weave-id) 0)))
           (f (list :id id :source source :mode mode :shape shape
                    :x (+ (v3-x p) (* distance (sin yaw))) :z (+ (v3-z p) (* distance (cos yaw)))
                    :yaw yaw :height height :size (float size 1f0) :power (float (weave-power ctx source power) 1f0)
                    :rank rank :speed (float (if (eq (spell-ctx-discipline ctx) :kinetic)
                                  (min (if arcane 16 (+ 7 rank)) (* speed (+ 1.0 (* .067 (mastery-context-rank ctx))))) speed) 1f0)
                    :hits nil :born clock :until (+ clock (float (* seconds (if (eq (spell-ctx-discipline ctx) :architect)
                      (+ 1.0 (* .1 (mastery-context-rank ctx))) 1.0)) 1f0)) :next-hit (+ clock (if (plusp speed) 0.0 .45)))))
      (ink-cost ctx (if arcane "MANIFEST-FIELD" "BORROW-FIELD") cost)
      (values id (list (list :spend-ink cost) (list :flag :weave-id id)
                       (list :flag :weaves (cons f fields))
                       (list :school-witness id (v3-x p) (v3-z p))
                       (list :vfx :text (getf f :x) (getf f :z) :lift 2.2 :size 1.0 :life 1.1
                             :hue (if arcane :moon :leaf) :text (format nil "~A ~A" (if arcane "INK" "BORROWED") mode))
                       (list :note (format nil "Field ~D: ~A ~A, ~,1F force, ~D ink." id source shape (getf f :power) cost)))))))

(defun weave-replace (w f)
  (world-set-flag w :weaves (cons f (remove (getf f :id) (active-weaves w) :key (lambda (other) (getf other :id))))))

(defun weave-require-field (ctx id)
  (let ((f (and (integerp id) (weave-by-id (spell-ctx-world ctx) id))))
    (unless f (glyph-fail :target "No active field with that ID. Use NEAREST-FIELD or retain the returned ID."))
    (when (> (xz-distance (weave-position f) (spell-ctx-caster-pos ctx)) 14.0)
      (glyph-fail :range "The field is outside brush reach."))
    f))

(defun weave-contains-p (f p)
  (when (and (getf f :height) (not (<= 0 (v3-y p) (getf f :height))))
    (return-from weave-contains-p nil))
  (let* ((dx (- (v3-x p) (getf f :x))) (dz (- (v3-z p) (getf f :z)))
         (size (getf f :size)) (d2 (+ (* dx dx) (* dz dz))))
    (case (getf f :shape)
      (:disc (<= d2 (* size size)))
      (:ring (<= (* .42 size .42 size) d2 (* size size)))
      (:beam (let* ((a (getf f :yaw)) (forward (+ (* dx (sin a)) (* dz (cos a))))
                    (side (- (* dx (cos a)) (* dz (sin a)))))
               (and (<= (- size) forward size) (<= (abs side) (max .65 (* size .24)))))))))

(defun weave-vector (f p)
  "The same geometry used for interception, force, elemental contact and art."
  (unless (weave-contains-p f p) (return-from weave-vector (values 0.0 0.0)))
  (let* ((dx (- (v3-x p) (getf f :x))) (dz (- (v3-z p) (getf f :z)))
         (d (sqrt (+ (* dx dx) (* dz dz)))) (yaw (getf f :yaw))
         (ux (if (< d .08) (sin yaw) (/ dx d))) (uz (if (< d .08) (cos yaw) (/ dz d)))
         (scale (* 3.2 (getf f :power) (if (eq (getf f :shape) :beam) .9 (max .22 (- 1.0 (* .65 (/ d (getf f :size)))))))))
    (when (and (< d .08) (not (eq (getf f :mode) :jet))) (return-from weave-vector (values 0.0 0.0)))
    (case (getf f :mode)
      (:updraft (values 0.0 0.0))
      (:attract (values (* (- scale) ux) (* (- scale) uz)))
      (:repel (values (* scale ux) (* scale uz)))
      (:orbit (values (* scale (- uz (* .36 ux))) (* scale (- (- ux) (* .36 uz)))))
      (:jet (values (* scale (sin yaw)) (* scale (cos yaw)))))))

(defun weave-deposit (w id element &optional until)
  (let ((f (weave-by-id w id)))
    (if (null f) w
        (let* ((f (copy-list f)) (clock (world-clock w))
               (dose (element-mix (getf f :dose) element clock 3.5)))
          (setf (getf dose :until) (min (getf f :until) (getf dose :until) (or until (getf f :until)))
                (getf f :dose) dose)
          (weave-replace w f)))))

(defun weave-feed (ctx id element arcane)
  (let* ((w (spell-ctx-world ctx)) (f (weave-require-field ctx id)) (clock (world-clock w))
         (spec (assoc element +element-doses+)))
    (unless spec (glyph-fail :type "Choose FIRE, WATER, COLD or CHARGE."))
    (require-glyph ctx element)
    (if arcane
        (let ((cost (+ 1 (third spec))))
          (ink-cost ctx "INK-FIELD" cost)
          (values id (list (list :spend-ink cost) (list :weave-dose id element nil))))
        (let ((patch (find-if (lambda (p) (and (eq (active-dose (getf p :dose) clock) element)
                                               (weave-contains-p f (getf p :pos)))) (ground-doses w)))
              (body (find-if (lambda (e) (and (eq (entity-dose e clock) element)
                                              (weave-contains-p f (entity-pos e)))) (bodies-of w))))
          (unless (or patch body) (glyph-fail :material "No existing ~A dose inside this field. Throw or lay it, or use INK-FIELD." element))
          (ink-cost ctx "FEED-FIELD" 1)
          (values id (list (list :spend-ink 1)
                           (if patch (list :flag :ground-doses (remove patch (ground-doses w) :test #'equal))
                               (list :set-prop (entity-id body) :matter-dose nil))
                           (list :weave-dose id element (getf (if patch (getf patch :dose) (entity-prop body :matter-dose)) :until))))))))

(defun weave-redirect (ctx id angle)
  (let* ((w (spell-ctx-world ctx)) (f (copy-list (weave-require-field ctx id))))
    (weave-integer "angle" angle -180 180)
    (ink-cost ctx "TURN-FIELD" 1)
    (setf (getf f :yaw) (+ (spell-ctx-caster-yaw ctx) (* angle (/ +pi+ 180.0))))
    (values id (list '(:spend-ink 1) (list :weave-update f)))))

(defun weave-reposition (ctx id distance angle)
  (let* ((w (spell-ctx-world ctx)) (f (copy-list (weave-require-field ctx id)))
         (p (spell-ctx-caster-pos ctx)) (arcane (weave-arcane-p f)))
    (weave-integer "distance" distance 0 (if arcane 8 6))
    (weave-integer "angle" angle -180 180)
    (when (> (+ distance (getf f :size)) (if (magic-balanced-p w) (magic-reach w) 14.0))
      (glyph-fail :range "The moved field must fit within your brush reach."))
    (let ((a (+ (spell-ctx-caster-yaw ctx) (* angle (/ +pi+ 180.0)))) (cost (if arcane 2 1)))
      (ink-cost ctx "MOVE-FIELD" cost)
      (setf (getf f :x) (+ (v3-x p) (* distance (sin a))) (getf f :z) (+ (v3-z p) (* distance (cos a))))
      (values id (list (list :spend-ink cost) (list :weave-update f))))))
(defun weave-send (ctx source mode shape size power seconds speed)
  (unless (member source '(:natural :pure-ink)) (glyph-fail :type "Use NATURAL or PURE-INK as the source."))
  (weave-integer "size" size 1 6)
  (weave-integer "speed" speed 1 16)
  ;; Emit ahead of the caster as one atomic paid word; no homing or locked target.
  (weave-created ctx (if (eq source :pure-ink) :ink :nature) mode shape (min 2 size) size power seconds speed))

(defun weave-launch (ctx id speed angle)
  (let* ((f (copy-list (weave-require-field ctx id))) (arcane (weave-arcane-p f))
         (w (spell-ctx-world ctx)))
    (weave-integer "speed" speed 0 (if arcane 16 (min 12 (+ 7 (getf f :rank)))))
    (weave-integer "angle" angle -180 180)
    (let ((cost (if arcane 2 1)))
      (ink-cost ctx "LAUNCH-FIELD" cost)
      (setf (getf f :speed) (float speed 1f0)
            (getf f :yaw) (+ (spell-ctx-caster-yaw ctx) (* angle (/ +pi+ 180.0)))
            (getf f :next-hit) (world-clock w))
      (values id (list (list :spend-ink cost) (list :weave-update f))))))

(defun weave-travel (f dt terrain colliders)
  "Advance a launched field on the actual ground. Dissipate on wall contact;
   no tunnelling, teleporting or renewal of the original lifetime."
  (let ((speed (getf f :speed 0.0)))
    (when (plusp speed)
      (let* ((p (weave-position f)) (a (getf f :yaw))
             (q (v3+ p (v3 (* speed dt (sin a)) 0 (* speed dt (cos a))))))
        (when (and terrain (or (< (terrain-height terrain (v3-x q) (v3-z q)) *wade-limit*)
                               (> (xz-distance q (v3 0 0 0)) (- (world-radius terrain) .3))))
          (return-from weave-travel nil))
        (when colliders
          (loop for i in (segment-circle-candidates colliders p q .16)
                when (projectile-circle-entry p q (v3 (aref colliders i) 0 (aref colliders (+ i 1))) (+ .16 (aref colliders (+ i 2))))
                do (return-from weave-travel nil)))
        (setf (getf f :x) (v3-x q) (getf f :z) (v3-z q)))))
  f)

(defun weave-release (ctx id)
  (weave-require-field ctx id)
  (values id (list (list :flag :weaves (remove id (active-weaves (spell-ctx-world ctx)) :key (lambda (f) (getf f :id)))))))

(defun weave-shot-entry (p q f)
  ;; Small segment samples; existing circle/wall sweep still determines which
  ;; collider is reached first. Range and shape are exactly the same field.
  (loop for i from 0 to 10 for u = (/ i 10.0) when (weave-contains-p f (v3-lerp p q u)) return u))

(defun weave-step (registry w player-pos dt &optional terrain colliders)
  (unless (world-flag w :weaves) (return-from weave-step w))
  (let ((clock (world-clock w)) (next w) (fields nil))
    (dolist (raw (active-weaves w))
      (let ((moving (weave-travel (copy-list raw) dt terrain colliders)))
        (unless moving
          (when (plusp (getf raw :speed 0f0))
            (let* ((p (weave-position raw)) (a (getf raw :yaw)) (speed (getf raw :speed))
                   (q (v3+ p (v3 (* speed dt (sin a)) 0 (* speed dt (cos a))))))
              (multiple-value-bind (target u) (civic-projectile-target next p q)
                (when (and target (or (null colliders)
                          (notany (lambda (i)
                                    (let ((other (projectile-circle-entry p q (v3 (aref colliders i) 0 (aref colliders (+ i 1))) (+ .16 (aref colliders (+ i 2))))))
                                      (and other (< other (- u .01)))))
                                  (segment-circle-candidates colliders p q .16))))
                  (setf next (if (military-soldier-p target) (military-damage next target (if (weave-arcane-p raw) 5 2)) (civic-damage next target (if (weave-arcane-p raw) 5 2) :player))))))))
       (when moving
      (let* ((f moving) (center (weave-position f)) (element (weave-element next f))
             (hit (>= clock (getf f :next-hit))) (moving-p (plusp (getf f :speed 0)))
             (damage (if (weave-arcane-p f) (min 3 (max 1 (ceiling (getf f :power) 3))) (if moving-p 1 0))))
        (multiple-value-setq (next f) (school-witness-field next f))
        ;; Foes, players and bodies use their existing momentum/drag/colliders.
        (multiple-value-bind (fx fz) (weave-vector f (if (and terrain (getf f :height)) (v3 (v3-x player-pos) (max 0 (- (v3-y player-pos) (terrain-height terrain (v3-x player-pos) (v3-z player-pos)))) (v3-z player-pos)) player-pos))
          (when (> (+ (* fx fx) (* fz fz)) .01)
            (let* ((old (physics-momentum-of next nil)) (x (+ (or (first old) 0.0) (* dt fx)))
                   (z (+ (or (second old) 0.0) (* dt fz))) (cap (max 1.0 (/ (sqrt (+ (* x x) (* z z))) 8.0))))
              (setf next (world-set-flag next :kinetic-momentum (list (/ x cap) (/ z cap)))))))
        (dolist (b (bodies-of next))
          (when (and (eq (getf f :mode) :updraft) (weave-contains-p f (entity-pos b)))
            ;; A vertical impulse integrated with the existing mass and gravity.
            (setf next (world-update next (entity-id b)
                              (lambda (e) (entity-with-prop e :body-vy
                                (clampf (+ (entity-prop e :body-vy 0.0)
                                           (/ (* 12.0 (getf f :power) dt) (body-mass next e))) -8.0 7.0))))))
          (multiple-value-bind (fx fz) (weave-vector f (entity-pos b))
            (let ((mag (sqrt (+ (* fx fx) (* fz fz)))))
              (when (> mag .01) (setf next (body-push next b (/ fx mag) (/ fz mag) (* dt mag)))))))
        (dolist (e (living-foes registry next))
          (when (weave-contains-p f (entity-pos e))
            (when (physics-ordinary-foe-p e)
              (multiple-value-bind (fx fz) (weave-vector f (entity-pos e))
                (let ((mag (sqrt (+ (* fx fx) (* fz fz)))))
                  (when (> mag .01) (setf next (physics-foe-push next e (/ fx mag) (/ fz mag) (* dt mag)))))))
            (when (and (plusp damage) (if moving-p (not (member (entity-id e) (getf f :hits))) hit))
              (setf next (apply-effect registry next (list :damage (entity-id e) damage (v3-x center) (v3-z center) :max-dealt damage)))
              (when moving-p (setf (getf f :hits) (cons (entity-id e) (getf f :hits)))))
            (when (and hit element (physics-ordinary-foe-p e) (foe-alive-p (world-entity next (entity-id e))))
              (setf next (apply-effects registry next (remove nil (element-contact-effects (world-entity next (entity-id e))
                                                 element clock (v3-x center) (v3-z center) :damage (if (weave-arcane-p f) 2 1))))))))
        (when hit
          (when (or (weave-arcane-p f) (eq element :fire) moving-p)
            (setf next (civic-field-damage next f (max damage (if (eq element :fire) 3 1))))
            (when (or (eq element :fire) (and (weave-arcane-p f) (>= (getf f :power) 4)))
              (setf next (civic-scar next center (max 1f0 (min 6f0 (getf f :size 3f0)))))))
          (setf (getf f :next-hit) (+ clock 1.25)))
        (push f fields)))))
    (world-set-flag next :weaves (nreverse fields))))

(defun weave-art-height (f)
  ;; Legacy fields had no cap. Their short original visual height remains,
  ;; whereas authored Loom programs have an explicit paid height of 1–6.
  (float (or (getf f :height) 2.4f0) 1f0))

(defun weave-element-item (p scale angle tint fade age i element)
  "Reuse the real Mandala spell-volume families, not a tinted generic orb."
  (case element
    (:fire (volume-item (flame-volume-key i) p (scaling (* scale .52) (* scale .98) (* scale .42))
                        (art-yaw angle) tint (* .9 fade) age i :fire))
    (:water (volume-item :fx-volume-droplet p (scaling (* scale .20) (* scale .46) (* scale .20))
                         (quat-mul (art-yaw angle) (quat-axis-angle (v3 0 0 1) .65))
                         tint (* .96 fade) age i :water))
    ((:ice :cold) (volume-item :fx-volume-ice p (scaling (* scale .25) (* scale .75) (* scale .25))
                                (art-yaw angle) tint (* .95 fade) age i :cold))
    ((:charge :conductive) (volume-item (volume-bolt-key i age) p (scaling (* scale .33) (* scale .84) (* scale .33))
                                        (art-yaw angle) tint (* .96 fade) age i :charge))
    (:steam (volume-item :fx-volume-vapor p (scaling (* scale .38) (* scale .62) (* scale .38))
                         (art-yaw angle) tint (* .62 fade) age i :steam))
    (otherwise (volume-item :fx-volume-vapor p
                            (scaling (* scale .18) (* scale .50) (* scale .18))
                            (art-yaw angle) tint (* .56 fade) age i :steam))))

(defun weave-art-footprint (f o tint fade age)
  ;; Actual radial/annular/beam footprint, independently of the art above it.
  (let ((size (getf f :size)) (a (getf f :yaw)))
    (if (eq (getf f :shape) :beam)
        ;; Thin directional capsule, with width and half length matching
        ;; WEAVE-CONTAINS-P. It is a visual guide, not an added force.
        (list (shell-inst :fx-orb
                          (mat4-trs (v3+ o (v3 0 .08 0)) (art-yaw a)
                                    (scaling (max .65 (* size .24)) .09 size))
                          tint (* .5 fade) :rim .7 :seed age))
        (append (list (shell-inst :fx-ring-thin (at-scale o size 1.0 size)
                                  tint (* fade (if (weave-arcane-p f) 2.1 .85)) :seed age))
                (when (eq (getf f :shape) :ring)
                  (list (shell-inst :fx-ring-thin (at-scale o (* .42 size) 1.0 (* .42 size))
                                    tint (* 1.2 fade) :seed age)))))))

(defun weave-flow-items (f o height tint fade age element)
  "The non-tornado forms remain honest to their force vector: radial streams
converge or diverge, a jet translates in the aimed direction, and a pure
updraft rises straight. Beams stay narrow even in orbit mode."
  (let* ((size (getf f :size)) (a (getf f :yaw)) (mode (getf f :mode))
         (beam (eq (getf f :shape) :beam)) (ringp (eq (getf f :shape) :ring))
         (rate (+ .55 (* .17 (getf f :power)))) (scale (min 1.0 (* .30 size) (* .37 height)))
         (count 10))
    (loop for i below count
          for phase = (mod (+ (/ i (float count 1f0)) (* age rate)) 1.0)
          for angle = (* i 2.39996)
          for inner = (if ringp .46 .12)
          for rad = (* size (case mode
                               (:attract (+ inner (* (- .91 inner) (- 1.0 phase))))
                               (:repel (+ inner (* (- .91 inner) phase)))
                               (otherwise (+ inner (* (- .90 inner) (/ (mod i 5) 4.0))))))
          for along = (* .94 size (- (* 2 (if (eq mode :updraft)
                                                 (/ i (float count 1f0)) phase)) 1))
          for side = (* (max .65 (* size .24)) (* .66 (sin angle)))
          for shift = (if (and (eq mode :jet) (not ringp)) (* size .38 (- (* 2 phase) 1)) 0.0)
          for lift = (if (eq mode :updraft) (* height (+ .05 (* .85 phase)))
                         (* height (+ .10 (* .15 (mod (+ phase (* i .21)) 1.0)))))
          for dx = (if beam (+ (* (sin a) along) (* (cos a) side))
                       (+ (* rad (cos angle)) (* (sin a) shift)))
          for dz = (if beam (- (* (cos a) along) (* (sin a) side))
                       (+ (* rad (sin angle)) (* (cos a) shift)))
          for clip = (if (and (not beam) (not ringp) (> (+ (* dx dx) (* dz dz)) (* .91 size size)))
                         (/ (* .95 size) (sqrt (+ (* dx dx) (* dz dz)))) 1.0)
          for p = (v3+ o (v3 (* dx clip) lift (* dz clip)))
          collect (weave-element-item p (max .13 scale)
                                      (if (or beam (eq mode :jet)) a angle)
                                      tint (* fade (if (weave-arcane-p f) .98 .75))
                                      age i element)
          into surfaces
          finally
             (return
               (append surfaces
                       (when (and (eq mode :updraft) (not beam) (not ringp))
                         (list (item-spray
                                 (make-emitter :kind (case element (:fire :ember) (:water :droplet)
                                                         ((:cold :ice) :iceflake) (otherwise :smoke))
                                   :origin (v3+ o (v3 0 .08 0)) :count 22
                                   :radius (* size .56) :size (if element .045 .18)
                                   :speed (max .4 (* height .56)) :gravity 1.45
                                   :color-a (v4 (v4-x tint) (v4-y tint) (v4-z tint) (* .55 fade))
                                   :color-b (v4 (v4-x tint) (v4-y tint) (v4-z tint) 0.0) :seed 81.0)))))))))

(defun weave-items (w lens)
  (loop for f in (active-weaves w)
        for age = (- (world-clock w) (getf f :born))
        for fade = (* (smoothstep 0.0 .22 age) (smoothstep 0.0 .35 (- (getf f :until) (world-clock w))))
        for o = (lens-point lens (getf f :x) (getf f :z) .035)
        for size = (getf f :size) for height = (weave-art-height f)
        for arcane = (weave-arcane-p f) for elem = (weave-element w f)
        for tint = (or (dose-color elem) (if arcane (rgb .66 .38 .98) (rgb .58 .75 .72)))
        for ringp = (eq (getf f :shape) :ring)
        for tornado = (and (eq (getf f :mode) :orbit) (member (getf f :shape) '(:disc :ring)))
        append
        (append
         (weave-art-footprint f o tint fade age)
         (if tornado
             ;; The actual radius stays marked by the footprint below.
             ;; The rising atmospheric tracer has a tall readable silhouette.
             (let* ((plume-radius (* size (if ringp 1.0 .62)))
                    ;; Wind-borne dust and vapour lift into a visible column
                    ;; above the paid force volume. This atmospheric art is
                    ;; cosmetic; collision, lifetime, reach and ink stay exact.
                    (plume-height (if ringp (max height 3.4)
                                       (max height (+ 2.5 (* .55 size))))))
               (vortex-art-items o plume-radius plume-height
                                 (* age (+ .65 (* .10 (getf f :power)))) fade arcane elem
                                 :compact t :ringp ringp
                                 :accent-scale (max .25 (min 1.2 (* .40 size) (* .40 plume-height)))))
             (weave-flow-items f o height tint fade age elem)))))

(defun weave-installers ()
  (compose-installers
   (append (loop for value in (append +weave-modes+ +weave-shapes+ '(:natural :pure-ink)) collect
                 (let ((v value)) (add-noun v "Composable force or geometric shape for fields." (lambda (ctx) (declare (ignore ctx)) v))))
           (list
            (add-word :weave-grid 9 "Internal compiler target for spatial weaving."
                      (word-lambda (ctx source mode shape distance size height power seconds speed)
                        (weave-created ctx (if (eq source :pure-ink) :ink :nature) mode shape distance size power seconds speed height)))
            (add-word :borrow-field 6 "(BORROW-FIELD attract disc 3 3 2 3): mode, shape, aim distance, size, power, seconds. Redirect local air; rank 1+."
                      (word-lambda (ctx mode shape distance size power seconds) (weave-created ctx :nature mode shape distance size power seconds)))
            (add-word :manifest-field 6 "(MANIFEST-FIELD jet beam 4 4 6 3): same parameters. Pure ink, stronger, costly, rank 3+."
                      (word-lambda (ctx mode shape distance size power seconds) (weave-created ctx :ink mode shape distance size power seconds)))
            (add-word :send-field 7 "(SEND-FIELD natural jet disc 1 1 1 8) sends an aimed moving field. Source, mode, shape, size, power, seconds, speed." (word-lambda (ctx source mode shape size power seconds speed) (weave-send ctx source mode shape size power seconds speed)))
            (add-word :launch-field 3 "(LAUNCH-FIELD id speed angle) gives a field velocity, without extending its life." (word-lambda (ctx id speed angle) (weave-launch ctx id speed angle)))
            (add-noun :nearest-field "Nearest active field's numeric ID (0 if absent)." (lambda (ctx)
                        (let ((f (first (sort (copy-list (active-weaves (spell-ctx-world ctx))) #'< :key (lambda (f) (xz-distance (spell-ctx-caster-pos ctx) (weave-position f))))))) (if f (getf f :id) 0))))
            (add-word :feed-field 2 "(FEED-FIELD id fire) consumes an existing dose in the field. 1 ink." (word-lambda (ctx id element) (weave-feed ctx id element nil)))
            (add-word :ink-field 2 "(INK-FIELD id fire) creates a paid elemental dose directly in a field." (word-lambda (ctx id element) (weave-feed ctx id element t)))
            (add-word :turn-field 2 "(TURN-FIELD id 90) rotates its direction relative to your current aim. 1 ink." (word-lambda (ctx id angle) (weave-redirect ctx id angle)))
            (add-word :move-field 3 "(MOVE-FIELD id distance angle) moves an existing field relative to aim, without extending its life." (word-lambda (ctx id distance angle) (weave-reposition ctx id distance angle)))
            (add-word :release-field 1 "(RELEASE-FIELD id) ends one field early; no ink refund." (word-lambda (ctx id) (weave-release ctx id)))
            (add-word :field-state 1 "(FIELD-STATE id) returns (power size seconds-left material-code); pure read."
                      (word-lambda (ctx id) (let ((f (weave-require-field ctx id)) (w (spell-ctx-world ctx)))
                                              (reply (list (getf f :power) (getf f :size) (max 0 (- (getf f :until) (world-clock w))) (element-code (weave-element w f)))))))
            (add-effect :school-witness #'school-witness-created)
            (add-effect :weave-dose (lambda (w fx) (destructuring-bind (tag id element until) fx (declare (ignore tag)) (weave-deposit w id element until))))
            (add-effect :weave-update (lambda (w fx) (if (weave-by-id w (getf (second fx) :id)) (weave-replace w (second fx)) w)))))))


(defun weave-hud-info (g tokens)
  (when (and (fboundp 'loom-source-p) (loom-source-p tokens))
    (multiple-value-bind (form blot spec) (compile-loom-source tokens)
      (declare (ignore form))
      (when (and spec (not blot))
        (let* ((w (game-world g)) (source (if (eq (getf spec :source) :pure-ink) :ink :nature))
               (ctx (make-spell-ctx :world w :registry (game-registry g) :discipline (mastery-for-tokens w tokens)))
               (cost (mastery-ink-cost ctx (+ (weave-price source (getf spec :size) (getf spec :power) (getf spec :seconds))
                                               (if (> (getf spec :speed) (if (eq source :ink) 12 8)) 1 0)
                                               (max 0 (ceiling (- (getf spec :height) 2) 2)))))
               (rank (if (magic-balanced-p w) (progression-school-rank w :margin) 5))
               (state (cond ((not (arena-fight-p g)) :waiting)
                            ((or (and (eq source :ink) (< rank 3)) (> (getf spec :height) (+ rank 1))
                                 (and (< rank 3) (member (getf spec :shape) '(:ring :beam)))) :locked)
                            ((not (magic-ready-p w)) :recovering)
                            ((>= (length (active-weaves w)) +weave-limit+) :limit)
                            ((and (not (creative-infinite-ink-p w)) (< (hero-ink (world-hero w)) cost)) :ink)
                            (t :ready))))
          (return-from weave-hud-info (list (format nil "~A ~A" (if (eq source :ink) "Ink" "Wind")
                                        (string-capitalize (symbol-name (getf spec :mode))))
                                           cost (if (eq source :ink) :moon :leaf) state "Grid"))))))
  (let* ((form (and tokens (spell-form tokens))) (verb (and (consp form) (first form)))
         (w (game-world g)))
    (when (and (member verb '(:borrow-field :manifest-field :send-field))
               (every (lambda (x) (or (keywordp x) (integerp x))) (rest form)))
      (let* ((send (eq verb :send-field))
             (source (if (or (eq verb :manifest-field) (and send (eq (second form) :pure-ink))) :ink :nature))
             (mode (nth (if send 2 1) form)) (shape (nth (if send 3 2) form))
             (size (fourth (rest form))) (power (fifth (rest form))) (seconds (sixth (rest form)))
             (speed (if send (seventh (rest form)) 0)))
        (when (and (member mode +weave-modes+) (member shape +weave-shapes+)
                   (integerp size) (integerp power) (integerp seconds) (integerp speed)
                   (<= 1 size 6) (<= 1 power 8) (<= 1 seconds 5) (<= 0 speed 16))
          (let* ((ctx (make-spell-ctx :world w :registry (game-registry g) :discipline (mastery-for-tokens w tokens)))
                 (cost (mastery-ink-cost ctx (+ (weave-price source size power seconds)
                                               (if (> speed (if (eq source :ink) 12 8)) 1 0))))
                 (state (cond ((not (arena-fight-p g)) :waiting)
                              ((not (funcall (game-glyph-permit g) verb)) :locked)
                              ((and (eq source :ink) (magic-balanced-p w) (< (progression-school-rank w :margin) 3)) :locked)
                              ((not (magic-ready-p w)) :recovering)
                              ((>= (length (active-weaves w)) +weave-limit+) :limit)
                              ((and (not (creative-infinite-ink-p w)) (< (hero-ink (world-hero w)) cost)) :ink)
                              (t :ready))))
            (list (format nil "~A ~A" (if (eq source :ink) "Ink" "Wind") (string-capitalize (symbol-name mode)))
                  cost (if (eq source :ink) :moon :leaf) state (if send "Moving" "Field"))))))))
