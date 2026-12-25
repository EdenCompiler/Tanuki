;;;; Borrowed Storms — sparse local air cells over the deterministic climate.
;;;; A deliberately reduced-order game model, not a weather forecast: pressure
;;;; gradient, moisture, surface temperature and shear supply vortex energy.
(in-package :tanuki)

(defparameter +air-cell-width+ 24.0)
(defparameter +vortex-origin-profiles+
  '((:natural :cap .65 :radius 4.7 :life 4.5 :damage 1 :ink 0)
    (:arcane :cap 1.0 :radius 5.7 :life 5.5 :damage 2 :ink 6)))
(defun vortex-origin-profile (type) (cdr (assoc type +vortex-origin-profiles+)))
(defparameter +air-fields+ '(:pressure :humidity :temperature :wind-shear))
(defparameter +air-ambient-fields+
  '((:ambient-pressure . :pressure) (:ambient-humidity . :humidity)
    (:ambient-temperature . :temperature) (:ambient-shear . :wind-shear)))

(defun air-cell-key (pos)
  (list (floor (v3-x pos) +air-cell-width+) (floor (v3-z pos) +air-cell-width+)))

(defun air-baseline (registry w pos)
  "Local climatology is gameplay state, independent of the visual weather toggle."
  (when (creative-climate-air w) (return-from air-baseline (copy-list (creative-climate-air w))))
  (let* ((r (region-at (registry-regions registry) (v3-x pos) (v3-z pos)))
         (id (if r (region-id r) :hollow)))
    (multiple-value-bind (weather strength) (weather-at id (world-clock w))
      (let* ((dry (member id '(:amber-steppe :ellipsis-dunes :asterisk-barrens)))
             (cold (member id '(:footnote-peaks :whitepine-tundra)))
             (wet (member id '(:comma-marsh :lotus-fen)))
             (h (+ (cond (dry 35) (wet 75) (cold 55) (t 60))
                   (round (* strength (case weather (:rain 18) (:mist 10) (:snow 5) (:dust -8) (otherwise 0))))))
             (temp (+ (cond (dry 30) (cold 2) (wet 21) (t 18))
                      (round (* 3 (cos (* +tau+ (/ (world-clock w) 640.0)))))))
             (pressure (- 1012 (round (* strength (if (member weather '(:rain :snow :mist)) 8 2)))))
             (shear (+ 6 (round (* strength (if (member weather '(:rain :dust :snow)) 8 3))))))
        (list :pressure pressure :humidity (max 25 (min 92 h)) :temperature temp :wind-shear shear)))))

(defun air-cell (w pos) (cdr (assoc (air-cell-key pos) (world-flag w :air-cells) :test #'equal)))
(defun air-cell-live-p (cell clock)
  (and cell (< (- clock (getf cell :at 0.0)) 30.0)))

(defun air-state (registry w pos)
  "Edited offsets gradually relax toward the surrounding atmosphere."
  (let* ((base (air-baseline registry w pos)) (cell (air-cell w pos)) (clock (world-clock w)))
    (if (air-cell-live-p cell clock)
        (let* ((decay (exp (* -.045 (max 0.0 (- clock (getf cell :at))))))
               (offsets (getf cell :offsets)))
          (loop for field in +air-fields+ append
                (list field (+ (getf base field) (round (* decay (getf offsets field 0)))))))
        base)))

(defun air-energy (base state)
  "Dimensionless instability score. Pressure deficits and shear must both
exist. Humidity/thermal excess scale the available convective energy."
  (let ((drop (- (getf base :pressure) (getf state :pressure)))
        (humidity (getf state :humidity))
        (heat (- (getf state :temperature) (getf base :temperature)))
        (shear (getf state :wind-shear)))
    (if (and (>= drop 12) (>= humidity 55) (>= shear 12))
        (clampf (* (/ drop 20.0) (min 1.3 (/ humidity 70.0))
                   (clampf (/ (+ heat 6.0) 10.0) .05 1.3) (/ shear 15.0)) 0.0 1.0)
        0.0)))

(defun air-field-read (ctx name)
  (let* ((w (spell-ctx-world ctx)) (r (spell-ctx-registry ctx))
         (p (spell-ctx-caster-pos ctx)) (base (air-baseline r w p))
         (state (air-state r w p)))
    (cond ((eq name :vorticity) (round (* 100 (air-energy base state))))
          ((eq name :vortex-active) (if (air-vortex-active-p w) 1 0))
          ((assoc name +air-ambient-fields+) (getf base (cdr (assoc name +air-ambient-fields+))))
          (t (getf state name)))))

(defun air-field-bounds (field ambient)
  (case field
    (:pressure (values (max 980 (- ambient 24)) (min 1035 (+ ambient 16))))
    (:humidity (values (max 10 (- ambient 25)) (min 95 (+ ambient 20))))
    (:temperature (values (- ambient 6) (+ ambient 6)))
    (:wind-shear (values 0 (min 20 (+ ambient 8))))
    (otherwise (glyph-fail :readonly "That atmospheric clause is read-only."))))

(defun air-validate-write (ctx name value)
  (let ((base (air-baseline (spell-ctx-registry ctx) (spell-ctx-world ctx) (spell-ctx-caster-pos ctx))))
    (multiple-value-bind (lo hi) (air-field-bounds name (getf base name))
      (unless (and (integerp value) (<= lo value hi))
        (glyph-fail :law "~A in this air cell accepts whole values ~D to ~D." name lo hi)))))

(defun air-vortex-active-p (w)
  (let ((v (world-flag w :air-vortex))) (and v (> (getf v :until) (world-clock w)))))
(defun air-vortex-ready-p (w)
  (and (not (air-vortex-active-p w)) (or (creative-world-p w) (>= (world-clock w) (world-flag w :air-vortex-ready -1.0)))))

(defun new-air-vortex (ctx type strength)
  "Storm uses the existing air just ahead of the brush, not a locked target."
  (let* ((p (spell-ctx-caster-pos ctx)) (a (spell-ctx-caster-yaw ctx))
         (clock (world-clock (spell-ctx-world ctx)))
         (profile (vortex-origin-profile type)))
    (list :kind type :x (+ (v3-x p) (* 4.0 (sin a)))
          :z (+ (v3-z p) (* 4.0 (cos a))) :angle (+ a .7)
          :strength (min strength (getf profile :cap)) :born clock :until (+ clock (getf profile :life))
          :radius (getf profile :radius) :damage (getf profile :damage) :next-hit (+ clock .7))))

(defun air-vortex-effects (v clock)
  (list (list :flag :air-vortex v) (list :flag :air-vortex-ready (+ clock 12.0))
        (list :vfx :shock (getf v :x) (getf v :z) :lift .15 :size 4.0 :hue :tide :life .7)
        (list :vfx :text (getf v :x) (getf v :z) :lift 2.0 :size 1.05 :hue :tide :life 1.5
              :text (if (eq (getf v :kind) :natural) "BORROWED STORM" "ARCANE VORTEX"))))

(defun air-script-effects (ctx target name before after)
  "Just one ink alters a local physical condition, never creates a vortex
directly. Adequate combined conditions release their stored instability."
  (air-validate-write ctx name after)
  (when (= before after) (return-from air-script-effects (values target nil :air-change nil)))
  (let* ((w (spell-ctx-world ctx)) (r (spell-ctx-registry ctx))
         (p (spell-ctx-caster-pos ctx)) (clock (world-clock w))
         (base (air-baseline r w p)) (state (air-state r w p))
         (key (air-cell-key p)) (cells (remove-if-not (lambda (e) (air-cell-live-p (cdr e) clock))
                                                       (world-flag w :air-cells)))
         (cells (remove key cells :key #'car :test #'equal)))
    (when (< (+ (hero-ink (world-hero w)) .00001) (mastery-ink-cost ctx 1))
      (glyph-fail :ink "Air editing needs one ink."))
    (setf (getf state name) after)
    (let* ((energy (air-energy base state))
           (forms (and (>= energy .40) (air-vortex-ready-p w)))
           ;; Instability is consumed by a vortex; no casting a free repeat
           ;; from the same pressure deficit.
           (offsets (loop for field in +air-fields+ append
                          (list field (if forms 0 (- (getf state field) (getf base field))))))
           (cells (cons (cons key (list :at clock :offsets offsets))
                        (subseq cells 0 (min 11 (length cells))))))
      (values target (append (list '(:spend-ink 1) (list :flag :air-cells cells)
                                  (list :vfx :ring (v3-x p) (v3-z p) :lift .1 :size 2.3 :hue :tide :life .55)
                                  (list :note (format nil "Air ~A: ~D -> ~D; instability ~D%." name before after (round (* energy 100)))))
                            (when forms (air-vortex-effects (new-air-vortex ctx :natural energy) clock))
                            (when forms (list (list :note "A natural vortex formed from the atmospheric conditions."))))
              :air-change nil))))

(defun air-conjure (ctx target)
  "Direct creation supplies all the storm energy. Six ink, higher rank and
the same global recovery as a natural storm; no weather prerequisites."
  (unless (aimed-self-p target) (glyph-fail :wrong-kind "CONJURE-VORTEX needs AIR."))
  (let ((w (spell-ctx-world ctx)))
    (unless (air-vortex-ready-p w) (glyph-fail :recovery "The atmosphere is still recovering from a vortex."))
    (when (< (+ (hero-ink (world-hero w)) .00001) (mastery-ink-cost ctx 6))
      (glyph-fail :ink "An arcane vortex needs six ink."))
    (values target (append (list '(:spend-ink 6))
                           (air-vortex-effects (new-air-vortex ctx :arcane 1.0) (world-clock w))
                           (list (list :note "The brush supplied all the energy for this arcane storm.")))
            :conjure-vortex nil)))

(defun vortex-force (x z v)
  "Tangential acceleration and inward radial inflow. No force outside the
vortex radius; smooth falloff and bounded acceleration near the eye."
  (let* ((dx (- x (getf v :x))) (dz (- z (getf v :z)))
         (d (sqrt (+ (* dx dx) (* dz dz)))) (r (getf v :radius)))
    (if (or (< d .05) (>= d r)) (values 0.0 0.0)
        (let ((a (* (+ 3.0 (* 8.0 (getf v :strength))) (- 1.0 (/ d r))))
              (ux (/ dx d)) (uz (/ dz d)))
          (values (* a (- uz (* .55 ux))) (* a (- (- ux) (* .55 uz))))))))

(defun air-step (registry w player-pos dt terrain &optional colliders)
  "Only the one active vortex is simulated. Weather manipulation never
targets villagers or grants loot. Both the caster and mobile foes feel wind."
  (setf w (weave-step registry w player-pos dt terrain colliders))
  (setf w (ground-material-step registry w))
  (unless (air-vortex-active-p w)
    (return-from air-step (if (world-flag w :air-vortex) (world-set-flag w :air-vortex nil) w)))
  (let* ((v (copy-list (world-flag w :air-vortex))) (clock (world-clock w))
         (p (v3 (getf v :x) 0 (getf v :z))) (radius (getf v :radius))
         (hit (>= clock (getf v :next-hit))) (next w))
    ;; The column drifts slowly with the wind, stays in the world, and cannot
    ;; be used to hit distant targets. Its effects use the same center as VFX.
    (multiple-value-bind (x z) (clamp-to-circle (+ (getf v :x) (* dt .65 (sin (getf v :angle))))
                                              (+ (getf v :z) (* dt .65 (cos (getf v :angle))))
                                              0.0 0.0 (world-radius terrain))
      (setf (getf v :x) x (getf v :z) z p (v3 x 0 z)))
    (multiple-value-bind (fx fz) (vortex-force (v3-x player-pos) (v3-z player-pos) v)
      (when (> (+ (* fx fx) (* fz fz)) .01)
        (let* ((old (physics-momentum-of next nil)) (x (+ (or (first old) 0.0) (* dt fx)))
               (z (+ (or (second old) 0.0) (* dt fz))) (cap (max 1.0 (/ (sqrt (+ (* x x) (* z z))) 8.0))))
          (setf next (world-set-flag next :kinetic-momentum (list (/ x cap) (/ z cap)))))))
    ;; Physical carriers exchange material only at contact, and share the
    ;; original expiry. A transported dose never renews itself.
    (when (not (vortex-dose v clock))
      (let ((source (find-if (lambda (b) (and (entity-dose b clock)
                                        (< (xz-distance p (entity-pos b)) (* radius .72))))
                           (bodies-of next))))
        (when source
          (setf (getf v :matter-dose) (copy-list (entity-prop source :matter-dose)))
          (setf (getf (getf v :matter-dose) :until) (min (getf v :until) (getf (getf v :matter-dose) :until)))
          (setf next (world-update next (entity-id source) (lambda (b) (entity-with-prop b :matter-dose nil)))))))
    ;; Existing elemental inscriptions can feed wind too. This takes one
    ;; finite dose off a wet/burning foe instead of creating a new resource.
    (unless (or (vortex-dose v clock) (getf v :absorbed-status))
      (let* ((source (find-if (lambda (e) (and (physics-ordinary-foe-p e)
                      (< (xz-distance p (entity-pos e)) (* radius .72))
                      (or (burning-p e clock) (wet-p e clock)))) (living-foes registry next))))
        (when source
          (let* ((fire (burning-p source clock)) (key (if fire :burn-until :wet-until))
                 (until (min (getf v :until) (entity-prop source key) (+ clock 3.0))))
            (setf (getf v :matter-dose) (list :element (if fire :fire :water) :until until)
                  (getf v :absorbed-status) t
                  next (world-update next (entity-id source) (lambda (e) (entity-with-prop e key -1.0))))))))
    (dolist (e (living-foes registry w))
      (when (and (physics-ordinary-foe-p e) (< (xz-distance p (entity-pos e)) radius))
        (multiple-value-bind (fx fz) (vortex-force (v3-x (entity-pos e)) (v3-z (entity-pos e)) v)
          (let ((amount (sqrt (+ (* fx fx) (* fz fz)))))
            (when (> amount .01) (setf next (physics-foe-push next e (/ fx amount) (/ fz amount) (* dt amount))))))
        (when (and hit (< (xz-distance p (entity-pos e)) (* radius .72)))
          ;; Contact once per 1.5 seconds; shields and normal phase rules apply.
          (setf next (apply-effect registry next (list :damage (entity-id e) (getf v :damage 1) (v3-x p) (v3-z p) :max-dealt (getf v :damage 1))))
          (when (and (vortex-dose v clock) (foe-alive-p (world-entity next (entity-id e))))
            (setf next (apply-effects registry next (remove nil
                           (element-contact-effects (world-entity next (entity-id e)) (vortex-dose v clock)
                                                    clock (v3-x p) (v3-z p) :damage (getf v :damage 1)))))))))

    (dolist (e (bodies-of next))
      (when (< (xz-distance p (entity-pos e)) radius)
        (multiple-value-bind (fx fz) (vortex-force (v3-x (entity-pos e)) (v3-z (entity-pos e)) v)
          (let ((amount (sqrt (+ (* fx fx) (* fz fz)))))
            (when (> amount .01)
              (setf next (body-push next e (/ fx amount) (/ fz amount) (* dt amount))))))
        (when (and hit (vortex-dose v clock) (not (entity-dose e clock)))
          (setf next (world-update next (entity-id e)
              (lambda (b) (entity-with-prop b :matter-dose (copy-list (getf v :matter-dose)))))))))
    (when hit (setf (getf v :next-hit) (+ clock 1.5)))
    (world-set-flag next :air-vortex v)))

(defun air-weather-override (g)
  "An altered local atmosphere can create condensation/dust before a vortex.
Settings can hide particles, but never change the simulation's conditions."
  (let* ((w (game-world g)) (r (game-registry g)) (p (player-pos (game-player g))))
    (cond ((and (air-vortex-active-p w)
                (< (xz-distance p (v3 (getf (world-flag w :air-vortex) :x) 0 (getf (world-flag w :air-vortex) :z))) 18))
           (values :rain .72))
          ((air-cell-live-p (air-cell w p) (world-clock w))
           (let* ((a (air-state r w p)) (base (air-baseline r w p))
                  (drop (- (getf base :pressure) (getf a :pressure))))
             (cond ((and (> drop 8) (> (getf a :humidity) 70))
                    (values (if (< (getf a :temperature) 1) :snow :mist) .6))
                   ((and (< (getf a :humidity) 45) (> (getf a :wind-shear) 12))
                    (values :dust .5))))))))

(defun vortex-funnel-mesh (&key (key :weather-funnel) ringp)
  "Continuous tapered and slightly bent shell, periodic UVs for the wind
shader. 48 radial segments, 22 height segments. A hollow ring keeps its
inner boundary beyond the field's excluded .42-radius centre."
  (let* ((n 48) (m 22)
         (vertices (make-array 0 :element-type 'single-float :adjustable t :fill-pointer 0))
         (indices (make-array 0 :element-type '(unsigned-byte 32) :adjustable t :fill-pointer 0)))
    (loop for j from 0 to m for h = (/ j (float m 1f0)) do
      (loop for i from 0 to n for u = (/ i (float n 1f0)) for a = (* u +tau+)
            for r = (* (if ringp (+ .48 (* .40 (expt h 1.5))) (+ .10 (* .80 (expt h 1.5))))
                       (+ 1.0 (* (if ringp .04 .065) (sin (+ (* 5 a) (* 8 h))))))
            for x = (+ (* r (cos a)) (* (if ringp .035 .19) h h (sin (* 4 h))))
            for z = (+ (* r (sin a)) (* (if ringp .035 .16) h h (cos (* 5 h))))
            for normal = (v3-norm (v3 (cos a) (- (* (if ringp .60 1.2) (sqrt h))) (sin a)))
            do (dolist (v (list x h z (v3-x normal) (v3-y normal) (v3-z normal) u h 1.0 1.0 1.0 1.0))
                 (vector-push-extend (float v 1f0) vertices))))
    (loop for j below m do
      (loop for i below n for a = (+ (* j (1+ n)) i) for b = (1+ a)
            for d = (+ a (1+ n)) for c = (1+ d)
            do (dolist (index (list a d b b d c)) (vector-push-extend index indices))))
    (make-mesh-data :key key :vertices (coerce vertices '(simple-array single-float (*)))
                    :indices (coerce indices '(simple-array (unsigned-byte 32) (*))))))

(defun vortex-fluid-profile (h ringp)
  "Tapered body with a compact spreading foot and an uneven flared crown.
   The annular variant preserves the empty centre of its Loom field."
  (if ringp (+ .51 (* .34 (expt h 1.6)))
      (+ .155 (* .60 (expt h 1.20))
         (* .20 (- 1.0 (smoothstep 0.015 .19 h)))
         (* .15 (smoothstep .71 1.0 h)))))

(defun vortex-fluid-mesh (&key ringp (key :weather-fluid-funnel))
  "Detailed but bounded continuous atmospheric surface. Real irregular
   crest/foot geometry is refined every frame in the vertex shader, not
   rebuilt/uploaded from the CPU. UVs remain periodic at the seam."
  (let* ((n 48) (m 28)
         (vertices (make-array 0 :element-type 'single-float :adjustable t :fill-pointer 0))
         (indices (make-array 0 :element-type '(unsigned-byte 32) :adjustable t :fill-pointer 0)))
    (loop for j from 0 to m for h = (/ j (float m 1f0)) do
      (loop for i from 0 to n for u = (/ i (float n 1f0)) for a = (* u +tau+)
            for r = (vortex-fluid-profile h ringp)
            for crest = (smoothstep .70 1.0 h)
            for side = (* r (+ 1.0 (* (if ringp .035 .075) (sin (+ (* 5 a) (* 13 h))))))
            for x = (* side (cos a))
            for z = (* side (sin a))
            for y = (* h (- 1.0 (* .026 crest (+ 1.0 (sin (* 3 a))))))
            for normal = (v3-norm (v3 (cos a) (- (* .65 (sqrt h))) (sin a)))
            do (dolist (v (list x y z (v3-x normal) (v3-y normal) (v3-z normal) u h 1.0 1.0 1.0 1.0))
                 (vector-push-extend (float v 1f0) vertices))))
    (loop for j below m do
      (loop for i below n for a = (+ (* j (1+ n)) i) for b = (1+ a)
            for d = (+ a (1+ n)) for c = (1+ d)
            do (dolist (index (list a d b b d c)) (vector-push-extend index indices))))
    (make-mesh-data :key key :vertices (coerce vertices '(simple-array single-float (*)))
                    :indices (coerce indices '(simple-array (unsigned-byte 32) (*))))))

(defun vortex-layer (o r h yaw tint strength age seed arcane &optional element ringp plume)
  (list :inst (if ringp :weather-fluid-ring-funnel :weather-fluid-funnel) :vortex
        (make-draw-inst :matrix (mat4-trs o (spin-about-y yaw) (scaling r h r))
                        :color tint :params (v4 strength age seed (+ (if ringp 20.0 0.0) (if plume 10.0 0.0) (case element (:fire 2.0) (:water 3.0) ((:ice :cold) 4.0) ((:charge :conductive) 5.0) (:steam 6.0) (otherwise (if arcane 1.0 0.0))))))))

(defun vortex-profile-radius (height ringp)
  (if ringp (+ .48 (* .39 (expt height 1.5))) (+ .10 (* .78 (expt height 1.5)))))

(defun vortex-spiral-wisp-mesh ()
  "A continuous flattened two-turn streamer. Radius widens along its
   ascending path so stacked wind bands read as a swirling funnel rather
   than upright strands. The 8x40 sweep stays inexpensive on mobile."
  (leaf:fx-volume-sweep :weather-spiral-wisp
    (lambda (u)
      (let* ((h (+ .025 (* .91 u)))
             (a (* 13.1 u))
             (r (+ .045 (vortex-profile-radius h nil))))
        (v3 (+ (* r (cos a)) (* .19 h h (sin (* 4 h)))) h
            (+ (* r (sin a)) (* .16 h h (cos (* 5 h)))))))
    (lambda (u) (* .071 (expt (max 0.0 (sin (* +pi+ u))) .47)))
    :segments 8 :steps 40 :flatten .52))

(defun vortex-surface-particle-items (o r h age fade element compact ringp)
  "A few moving GPU emitters describe hundreds of inexpensive fine droplets,
   embers and brush-like mist marks, coherently following the turbulent crown.
   No per-particle CPU allocation, collision or light sources."
  (let* ((water (eq element :water))
         (fire (eq element :fire))
         (cold (member element '(:ice :cold)))
         (charge (member element '(:charge :conductive)))
         (kind (cond (water :droplet) (fire :ember) (cold :iceflake)
                     (charge :spark) (t :smoke)))
         (base-col (cond (water (v4 .49 .77 .88 (* .76 fade)))
                         (fire (v4 1 .53 .11 (* .78 fade)))
                         (cold (v4 .79 .93 .99 (* .85 fade)))
                         (charge (v4 .68 .60 .99 (* .78 fade)))
                         (t (v4 .43 .47 .49 (* .32 fade)))))
         (end-col (v4 (v4-x base-col) (v4-y base-col) (v4-z base-col) 0.0)))
      (append
       ;; Uneven rotating crest sprays. Water droplets are tiny; the larger
       ;; illustrated masses stay in the actual shaded mesh beneath them.
       (loop for i below (if compact 4 6) for a = (+ (* i 2.39996) (* age 3.0))
             for ww = (+ .72 (* .12 (sin (+ (* 3 a) (* age 2.8)))))
             for p = (v3+ o (v3 (* r ww (cos a))
                                   (* h (+ .81 (* .055 (sin (+ a (* age 5.0))))))
                                   (* r ww (sin a))))
             collect (item-spray (make-emitter :kind kind :origin p :count (if compact (if water 14 10) 22)
                           :radius (* .23 r) :size (cond (water .045) (fire .034) (cold .047) (charge .025) (t .17))
                           :speed (if water 1.8 (if fire 1.25 .7))
                           :gravity (if water 8.5 1.4) :color-a base-col :color-b end-col
                           :seed (float (+ 41 (* 17 i)) 1f0))))
       ;; Ground splash scatters from the narrow rotating foot without
       ;; making a giant luminous ring. Ring variants skip the excluded centre.
       (loop for i below (if compact 3 4) for a = (+ (* i (/ +tau+ 3)) (* age 2.4))
             for rr = (* r (if ringp .63 .25))
             for p = (v3+ o (v3 (* rr (cos a)) .125 (* rr (sin a))))
             collect (item-spray (make-emitter :kind kind :origin p :count (if compact 10 18)
                          :radius (* .25 r) :size (cond (water .038) (fire .027) (cold .04) (charge .022) (t .14))
                          :speed (if water 1.2 .8) :gravity (if water 6.0 1.0)
                          :color-a base-col :color-b end-col :seed (float (+ 79 (* 11 i)) 1f0))))
       (list (item-spray (make-emitter :kind :smoke :origin (v3+ o (v3 0 .13 0))
                       :count (if compact 16 30) :radius (* r (if ringp .92 .85)) :size (* .20 (min r 2.0))
                       :speed .55 :gravity 1.3
                       :color-a (if water (v4 .78 .88 .92 (* .35 fade)) (v4 .47 .46 .45 (* .28 fade)))
                       :color-b (v4 .63 .64 .66 0) :seed 19.0))
             (item-spray (make-emitter :kind :smoke :origin (v3+ o (v3 0 (* .83 h) 0))
                       :count (if compact 14 28) :radius (* r 1.35) :size (* .19 (min r 2.0))
                       :speed .42 :gravity 1.4
                       :color-a (if water (v4 .77 .88 .94 (* .30 fade)) (v4 .56 .56 .61 (* .20 fade)))
                       :color-b (v4 .69 .70 .74 0) :seed 27.0))))))

(defun vortex-art-items (o r h age fade arcane element &key compact ringp (accent-scale 1f0))
  "Shared illustrated turbulent fluid art. Two independently evolving,
   curved, shaded shells with irregular crowns and localized GPU spray.
   The actual field strength, reach, duration and ink remain untouched."
  (let* ((tint (case element
                 (:fire (v4 .83 .23 .035 1))
                 (:water (v4 .12 .40 .57 1))
                 ((:cold :ice) (v4 .48 .70 .85 1))
                 ((:charge :conductive) (v4 .45 .28 .68 1))
                 (:steam (v4 .57 .62 .62 1))
                 (otherwise (if arcane (v4 .33 .26 .47 1) (v4 .39 .42 .45 1)))))
         (core (v4 (* .61 (v4-x tint)) (* .61 (v4-y tint)) (* .61 (v4-z tint)) 1)))
    (append
     ;; Layered body, not flat helix ribbons. Dense inner body supports the
     ;; translucent sculpted outer water skin and bright painted ridges.
     (list (vortex-layer o (* r (if ringp .97 .80)) (* h .97) (* age -1.13)
                         core (* .90 fade) age 1.1 arcane element ringp compact)
           (vortex-layer o r h (* age .65) tint fade age 4.9 arcane element ringp compact))
     ;; Small distinct elemental geometry provides physical scale and
     ;; swirling detail, without giant generic glow-orbs or wide strips.
     (when element
       (loop with count = (if compact (if (eq element :fire) 6 4) 8)
             for i below count for u = (mod (+ (/ i (float count 1f0)) (* age .24)) 1.0)
             for a = (+ (* i 2.39996) (* age 4.4))
             for rad = (* r (+ (vortex-fluid-profile u ringp) .035))
             for p = (v3+ o (v3 (* rad (cos a)) (* h u) (* rad (sin a))))
             collect (case element
                       (:fire (volume-item (flame-volume-key i) p
                                   (scaling (* accent-scale .30) (* accent-scale .70) (* accent-scale .25))
                                   (quat-mul (art-yaw a) (quat-axis-angle (v3 0 0 1) .44))
                                   (rgb 1 .35 .10) (* .84 fade) age i :fire))
                       (:water (volume-item :fx-volume-droplet p
                                   (scaling (* accent-scale .095) (* accent-scale .22) (* accent-scale .075))
                                   (quat-mul (art-yaw a) (quat-axis-angle (v3 0 0 1) .85))
                                   (rgb .43 .75 .86) (* .75 fade) age i :water))
                       ((:ice :cold) (volume-item :fx-volume-ice p
                                   (scaling (* accent-scale .14) (* accent-scale .34) (* accent-scale .14))
                                   (art-yaw a) tint (* .76 fade) age i :cold))
                       ((:charge :conductive) (volume-item (volume-bolt-key i age) p
                                   (scaling (* accent-scale .18) (* accent-scale .48) (* accent-scale .18))
                                   (art-yaw a) tint (* .83 fade) age i :charge))
                       (otherwise (volume-item :fx-volume-vapor p (scaling (* .20 accent-scale) (* .38 accent-scale) (* .20 accent-scale)) (art-yaw a) tint (* .56 fade) age i :steam)))))
     (vortex-surface-particle-items o r h age fade element compact ringp))))
 
(defun air-vortex-items (w lens)
  "Atmospheric Mandala and Loom share the same turbulent painted storm art."
  (when (air-vortex-active-p w)
    (let* ((v (world-flag w :air-vortex)) (clock (world-clock w))
           (age (- clock (getf v :born)))
           (fade (* (smoothstep 0.0 .35 age) (smoothstep 0.0 .6 (- (getf v :until) clock))))
           (o (lens-point lens (getf v :x) (getf v :z) .035))
           (r (* (getf v :radius) (+ .65 (* .35 fade))))
           (arcane (eq (getf v :kind) :arcane))
           (h (if arcane 7.8 6.7))
           (element (vortex-dose v clock)))
      (vortex-art-items o r h age fade arcane element))))
