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

(defun vortex-layer (o r h yaw tint strength age seed arcane &optional element ringp plume)
  (list :inst (if ringp :weather-ring-funnel :weather-funnel) :vortex
        (make-draw-inst :matrix (mat4-trs o (spin-about-y yaw) (scaling r h r))
                        :color tint :params (v4 strength age seed (+ (if plume 10.0 0.0) (case element (:fire 2.0) (:water 3.0) ((:ice :cold) 4.0) ((:charge :conductive) 5.0) (:steam 6.0) (otherwise (if arcane 1.0 0.0))))))))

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

(defun vortex-art-items (o r h age fade arcane element &key compact ringp (accent-scale 1f0))
  "Shared Mandala/Loom storm art: animated tapered shells, independently lifted
elemental geometry, and wind-driven debris. Compact fields keep the same
silhouette with fewer accents so three simultaneous fields remain bounded.
No world, lifetime, collision, ink, or damage changes are made here."
  (let* ((tint (if compact
                   (case element
                     (:fire (v4 .95 .29 .055 1))
                     (:water (v4 .085 .35 .70 1))
                     ((:cold :ice) (v4 .39 .61 .80 1))
                     ((:charge :conductive) (v4 .47 .27 .77 1))
                     (:steam (v4 .65 .64 .61 1))
                     (otherwise (if arcane (v4 .32 .23 .47 1) (v4 .35 .38 .42 1))))
                   (or (dose-color element) (if arcane (v4 .67 .45 .88 1) (v4 .54 .54 .51 1)))))
         (core (or (and (eq element :fire) (v4 .43 .075 .025 1))
                   (if compact (v4 (* .62 (v4-x tint)) (* .62 (v4-y tint)) (* .62 (v4-z tint)) 1)
                       (or (dose-color element) (if arcane (v4 .53 .30 .76 1) (v4 .45 .45 .44 1)))))))
      (append
       (list (vortex-layer o (* r (if ringp .96 (if compact .80 .72))) h (* age -1.4) core (* (if compact 1.25 .85) fade) age 1.1 arcane element ringp compact)
             (vortex-layer o r h (* age .8) tint (* (if compact 1.35 1.0) fade) age 4.9 arcane element ringp compact))
       ;; Swept, thick 3D ribbons trace the helical envelope, with separate
       ;; water, flame, ice and charge profiles moving along the same field.
       (loop for i below (if ringp 0 (if compact 3 (if (member element '(:fire :water)) 2 3))) for a = (+ (* i (/ +tau+ 3)) (* age 2.3))
             collect (volume-item (if compact :weather-spiral-wisp :fx-volume-wind)
                                  o (scaling (* r (if compact 1.07 .91)) (* h .96) (* r (if compact 1.07 .91)))
                                  (art-yaw a) (if compact (case element
                                                            (:fire (rgb 1 .66 .21))
                                                            (:water (rgb .32 .68 .94))
                                                            ((:cold :ice) (rgb .68 .85 .98))
                                                            ((:charge :conductive) (rgb .63 .52 .96))
                                                            (otherwise (rgb .50 .49 .59)))
                                                  (if element tint (rgb .72 .75 .75)))
                                  (* fade (if compact .88 (case element (:fire .30) (:water .44) (otherwise (if element .68 .32))))) age i (or element :steam)))
       (when (eq element :fire)
         (loop with count = (if compact 7 12) for i below count for t0 = (mod (+ (/ i (float count 1f0)) (* age .24)) 1.0)
               for a = (+ (* i 2.39996) (* age 4.8))
               for rad = (* r (vortex-profile-radius t0 ringp))
               for p = (v3+ o (v3 (* rad (cos a)) (* h t0) (* rad (sin a))))
               collect (volume-item (flame-volume-key i) p (scaling (* accent-scale .55) (* accent-scale (+ .75 (* t0 .82))) (* accent-scale .44))
                                    (quat-mul (art-yaw a) (quat-axis-angle (v3 0 0 1) .45))
                                    (rgb 1 .38 .10) (* .88 fade) age i :fire)))
       (when (member element '(:water :ice :cold :charge :conductive))
         (loop with count = (if compact 5 8) for i below count for t0 = (mod (+ (/ i (float count 1f0)) (* age .25)) 1.0)
               for a = (+ (* i 2.39996) (* age 4.5))
               for rad = (* r (vortex-profile-radius t0 ringp))
               for p = (v3+ o (v3 (* rad (cos a)) (* h t0) (* rad (sin a))))
               collect (volume-item (case element (:water :fx-volume-droplet) ((:ice :cold) :fx-volume-ice)
                                      (otherwise (volume-bolt-key i age)))
                                    p (scaling (* accent-scale .26) (* accent-scale .60) (* accent-scale .26)) (if (eq element :water) (quat-mul (art-yaw a) (quat-axis-angle (v3 0 0 1) .75)) (art-yaw a)) tint (* .82 fade) age i element)))
       ;; Sparse wind-driven stones/leaf scraps: non-luminous geometry gives
       ;; the rotation a real-world reference. Spiral upward with the wind.
       (loop with count = (if compact 8 (if arcane 34 26)) for i below count for t0 = (/ i (if compact (float count 1f0) 34.0))
             for height = (* h (mod (+ t0 (* .28 age)) 1.0))
             for a = (+ (* i 2.39996) (* age (+ 4.5 (* .2 i))))
             for rad = (* r (vortex-profile-radius (/ height h) ringp))
             for p = (v3+ o (v3 (* rad (cos a)) height (* rad (sin a))))
             collect (cond ((eq element :fire)
                              (shell-inst :fx-ico (at-scale p .035 .10 .035) (v4 1.0 .38 .05 1) (* .75 fade) :seed (float i 1.0)))
                             (arcane
                         (shell-inst :fx-ico (at-scale p .10 .16 .10) (hue-rgb :storm :a) (* .72 fade) :seed (float i 1.0)))
                             (t (item-inst :fx-ico :toon (mat4-trs p (spin-about-y a) (scaling .085 .055 .15))
                                    (rgb .39 .33 .25) 0.0))))
       (unless ringp (list (item-spray (make-emitter :kind :smoke :origin (v3+ o (v3 0 .25 0)) :count (if compact 12 40)
                                       :radius (* .48 r) :size (* accent-scale .95) :speed 2.7 :gravity -1.3
                                       :color-a (v4 .52 .48 .42 (* fade .35)) :color-b (v4 .52 .48 .42 0)
                                       :seed 17.0))
             (item-spray (make-emitter :kind :smoke :origin (v3+ o (v3 0 (* h .9) 0)) :count (if compact 8 26)
                                       :radius (* .78 r) :size (* accent-scale 1.35) :speed 1.4 :gravity .2
                                       :color-a (v4 .55 .58 .62 (* fade .30)) :color-b (v4 .55 .58 .62 0)
                                       :seed 29.0)))))))

(defun air-vortex-items (w lens)
  "An atmospheric storm keeps the original Mandala art, size and animation."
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
