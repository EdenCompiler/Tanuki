;;;; Element transport: shared material states, independently of shape/carrier.
;;;; A dose has an expiry and cannot multiply or extend the carrier's lifetime.
(in-package :tanuki)

(defparameter +element-doses+
  '((:fire 2 2 :fire) (:water 2 2 :tide) (:cold 4 2 :frost) (:charge 4 3 :storm)))
(defun element-code (element) (or (position element '(nil :fire :water :cold :charge :steam :ice :conductive)) 0))
(defun dose-hue (element) (or (fourth (assoc element +element-doses+))
                              (case element (:steam :steam) (:ice :frost) (:conductive :storm) (otherwise :moon))))
(defun active-dose (dose clock)
  (when (and dose (< clock (getf dose :until 0))) (getf dose :element)))
(defun element-mix (old incoming clock &optional (duration 3.0))
  "Symmetric material rules. Same rule for moving solids and moving air.
No recursive spawning, free energy, or permanent effects."
  (let* ((a (active-dose old clock))
         (pair (list a incoming))
         (result (cond ((and (member :fire pair) (some (lambda (x) (member x pair)) '(:water :ice :cold))) :steam)
                       ((and (member :water pair) (member :cold pair)) :ice)
                       ((and (member :water pair) (member :charge pair)) :conductive)
                       ((and (eq a :ice) (eq incoming :water)) :ice)
                       (t incoming))))
    (list :element result :until (+ clock (if (eq result :steam) (min duration 1.8) duration)))))
(defun entity-dose (e clock) (and e (active-dose (entity-prop e :matter-dose) clock)))
(defun vortex-dose (v clock) (active-dose (getf v :matter-dose) clock))

(defun element-deposit (w fx)
  "Apply to the live carrier, after swept contact, not a stale snapshot."
  (destructuring-bind (carrier element) (rest fx)
    (let ((clock (world-clock w)))
      (cond ((and (consp carrier) (eq (first carrier) :weave)) (weave-deposit w (second carrier) element))
            ((eq carrier :air)
             (if (not (air-vortex-active-p w)) w
                 (let* ((v (copy-list (world-flag w :air-vortex)))
                        (dose (element-mix (getf v :matter-dose) element clock)))
                   (setf (getf dose :until) (min (getf dose :until) (getf v :until))
                         (getf v :matter-dose) dose)
                   (world-flourish (world-set-flag w :air-vortex v) :text (getf v :x) (getf v :z)
                                  :lift 2.0 :size 1.15 :hue (dose-hue (getf dose :element)) :life 1.1
                                  :text (format nil "~A WIND" (getf dose :element))))))
            (t (let ((e (world-entity w carrier)))
                 (if (not (world-body-p e)) w
                     (world-update w carrier
                       (lambda (b) (entity-with-prop b :matter-dose
                                      (element-mix (entity-prop b :matter-dose) element clock 5.0)))))))))))

(defun element-contact-effects (e element clock x z &key (damage 1))
  "The same material contact works for shot, object or atmosphere. Avoid
unbounded stun, mark amplification and free repeated burn refresh."
  (let ((id (entity-id e)))
    (case element
      (:fire (if (wet-p e clock)
                 (list (list :patch id (list :wet-until -1.0 :burn-until -1.0))
                       (list :damage id damage x z :element :fire :max-dealt damage :dot t)
                       (foe-show :steam-cloud e :steam :size 1.2 :life .65))
                 (list (list :damage id damage x z :element :fire :max-dealt damage :dot t))))
      ((:water :steam)
       (list (list :patch id (list :burn-until -1.0 :wet-until (+ clock (if (eq element :steam) 2.0 5.0))))
             (when (eq element :steam) (list :damage id damage x z :max-dealt damage :dot t))))
      ((:cold :ice)
       (if (wet-p e clock)
           (list (list :patch id (list :wet-until -1.0 :frozen-until (+ clock .8)))
                 (list :damage id 0 x z :stun .8 :max-dealt 0))
           (list (list :damage id 0 x z :stun .35 :max-dealt 0))))
      ((:charge :conductive)
       (list (list :damage id (if (wet-p e clock) (min 2 (1+ damage)) damage) x z
                   :max-dealt (if (wet-p e clock) (min 2 (1+ damage)) damage) :element :storm)
             (list :patch id (list :wet-until -1.0))))
      (otherwise nil))))

(defun launch-material (ctx element ground)
  (let ((spec (assoc element +element-doses+)))
    (unless spec (glyph-fail :type "Choose FIRE, WATER, COLD or CHARGE."))
    (require-glyph ctx element)
    (ink-cost ctx (if ground "LAY" "THROW") (third spec))
    (let* ((p (spell-ctx-caster-pos ctx)) (yaw (spell-ctx-caster-yaw ctx))
           (ux (sin yaw)) (uz (cos yaw)))
      (values element (list (list :spend-ink (third spec))
                            (list :spawn :moon-shot (+ (v3-x p) (* .45 ux)) (+ (v3-z p) (* .45 uz))
                                  (list :vx (* 13.5 ux) :vz (* 13.5 uz) :yaw yaw :dmg 1
                                        :ground-shot ground :matter-element element :born (world-clock (spell-ctx-world ctx)))))))))
(defun throw-element-word ()
  (add-word :throw 1 "(THROW fire) aims an elemental bolt. Fire/water 2 ink; cold 2, charge 3. Hits air, matter or creatures."
    (word-lambda (ctx element) (launch-material ctx element nil))))
(defun lay-element-word ()
  (add-word :lay 1 "(LAY water) sends a short dose into the nearby ground, forming a temporary reactive patch. Same elemental costs."
    (word-lambda (ctx element) (launch-material ctx element t))))

(defun element-shot-model (e root time)
  "One sculpted silhouette per physical element, oriented along its actual
projectile heading. Short secondary volumes move with it rather than an
identical line of eggs for every spell."
  (let* ((element (entity-prop e :matter-element))
         (turn-forward (quat-axis-angle (v3 1 0 0) +half-pi+))
         (turn-back (quat-axis-angle (v3 1 0 0) (- +half-pi+)))
         (phase (* time 2.3))
         (roll (quat-axis-angle (v3 0 0 1) (* time 3.4))))
    (flet ((part (mesh x y z sx sy sz turn tint opacity seed family)
             (volume-part mesh root (v3 x y z) (scaling sx sy sz) turn tint opacity phase seed family)))
      (case element
        (:fire
         ;; Leading body of fire, pointed wind-swept tail, shorter hot core.
         (list (part :fx-volume-flame-a 0 .92 .38 .80 1.27 .72 turn-back (rgb 1 .38 .10) .96 1 :fire)
               (part :fx-volume-flame-b -.13 .92 .08 .52 .95 .47 (quat-mul (quat-axis-angle (v3 0 0 1) (* .2 (sin phase))) turn-back) (rgb 1 .40 .08) .85 2 :fire)
               (part :fx-volume-flame-b .05 .92 .29 .48 .66 .44 turn-back (rgb 1 .98 .30) .94 3 :fire)))
        (:water
         ;; Bulb faces travel direction and tapers towards the wake. No
         ;; ribbon orbit: separated tiny drops break off of the tail.
         (list (part :fx-volume-droplet 0 .92 .49 1.02 1.14 1.00 turn-back (rgb .10 .46 .84) .95 1 :water)
               (part :fx-volume-droplet -.12 .96 -.49 .35 .47 .33 turn-back (rgb .19 .58 .91) .80 2 :water)
               (part :fx-volume-droplet .14 .86 -.69 .22 .35 .22 turn-back (rgb .20 .56 .9) .69 3 :water)))
        (:cold
         (list (part :fx-volume-ice 0 .92 -.32 .52 1.05 .52 (quat-mul roll turn-forward) (rgb .62 .89 1) .97 1 :ice)
               (part :fx-volume-droplet -.12 1.02 -.47 .31 .40 .31 turn-forward (rgb .83 .95 1) .8 2 :cold)))
        (:charge
         (list (part (volume-bolt-key 3 time) 0 .92 -.62 .92 1.15 .92 (quat-mul roll turn-forward)
                     (rgb .68 .40 1) .99 3 :charge)
               (part (volume-bolt-key 9 time) 0 .92 -.5 .7 .94 .7 (quat-mul (quat-axis-angle (v3 0 0 1) (- phase)) turn-forward)
                     (rgb .96 .81 1) .86 4 :charge)))
        (otherwise
         (list (part :fx-volume-comet 0 .92 .30 .70 1.18 .70 turn-back (rgb .38 .78 1) .92 1 :water)
               (part :fx-volume-droplet 0 .92 -.14 .40 .52 .40 turn-forward (rgb 1 .92 .62) .94 2 :water)
               (part :fx-volume-wind 0 .92 .06 .40 .82 .40 (quat-mul roll turn-back) (rgb .68 .90 1) .62 3 :steam)))))))
(defun dose-color (element)
  (case element (:fire (v4 1.0 .29 .055 1)) (:water (v4 .10 .46 .81 1))
    ((:ice :cold) (v4 .65 .87 .98 1)) (:steam (v4 .88 .88 .83 1))
    ((:charge :conductive) (v4 .75 .55 1.0 1)) (otherwise nil)))

(defun element-noun-installers ()
  (compose-installers
    (loop for spec in +element-doses+ collect
      (let ((element (first spec)))
        (add-noun element "Physical material for THROW; reacts on contact." (lambda (ctx) (declare (ignore ctx)) element))))))

(defun body-material-friction (w e)
  (case (entity-dose e (world-clock w)) (:ice .25) (:water .55) (otherwise 1.0)))

(defun body-exchange-dose (w a b)
  "On a real moving-solid collision, transport one dose to the other body.
The old deadline is retained even when materials combine."
  (let* ((now (world-clock w)) (da (entity-dose a now)) (db (entity-dose b now)))
    (when (and (null da) db) (rotatef a b) (rotatef da db))
    (if (or (null da) (eq da db)) w
        (let* ((source (entity-prop a :matter-dose))
               (receiver (entity-prop b :matter-dose))
               (mix (element-mix receiver da now)))
          (setf (getf mix :until) (min (getf source :until) (getf mix :until)))
          (world-update (world-update w (entity-id a) (lambda (e) (entity-with-prop e :matter-dose nil)))
                        (entity-id b) (lambda (e) (entity-with-prop e :matter-dose mix)))))))

;;; Sparse ground material: one finite paid dose per patch, no global grid.
(defun ground-doses (w)
  (remove-if-not (lambda (p) (active-dose (getf p :dose) (world-clock w)))
                 (world-flag w :ground-doses)))
(defun ground-deposit (w fx)
  (destructuring-bind (x z element water-ground) (rest fx)
    (let* ((now (world-clock w)) (p (v3 x 0 z)) (patches (ground-doses w))
           (old (find-if (lambda (a) (< (xz-distance p (getf a :pos)) 1.7)) patches))
           (temp (when (and water-ground (not old)) (element-mix nil :water now)))
           (dose (element-mix (or (getf old :dose) temp) element now 4.0))
           (next (cons (list :pos p :dose dose :next now)
                       (remove old patches :test #'eq))))
      (world-flourish (world-set-flag w :ground-doses (subseq next 0 (min 6 (length next))))
                      :ring x z :lift .09 :size 1.5 :hue (dose-hue (getf dose :element)) :life .65))))
(defun nearby-ground-dose (w pos)
  (find-if (lambda (a) (< (xz-distance pos (getf a :pos)) 1.5)) (ground-doses w)))
(defun ground-friction-factor (w p)
  (case (active-dose (getf (nearby-ground-dose w p) :dose) (world-clock w))
    (:ice .30) (:water .65) (otherwise 1.0)))
(defun ground-material-step (registry w)
  (unless (world-flag w :ground-doses) (return-from ground-material-step w))
  (let ((now (world-clock w)) (patches nil))
    (dolist (patch (ground-doses w))
      (let* ((p (getf patch :pos)) (dose (getf patch :dose)) (element (active-dose dose now))
             (v (and (air-vortex-active-p w) (world-flag w :air-vortex))))
        (cond
          ;; One dose is consumed into the moving air, not copied forever.
          ((and v (< (xz-distance p (v3 (getf v :x) 0 (getf v :z))) (* .72 (getf v :radius))))
           (let* ((v (copy-list v)) (mix (element-mix (getf v :matter-dose) element now)))
             (setf (getf mix :until) (min (getf dose :until) (getf v :until) (getf mix :until))
                   (getf v :matter-dose) mix w (world-set-flag w :air-vortex v))))
          ((>= now (getf patch :next))
           (dolist (e (living-foes registry w))
             (when (and (physics-ordinary-foe-p e) (< (xz-distance p (entity-pos e)) 1.5))
               (setf w (apply-effects registry w (remove nil (element-contact-effects e element now (v3-x p) (v3-z p)))))))
           (dolist (b (bodies-of w))
             (when (and (< (xz-distance p (entity-pos b)) 1.5) (< (v3-y (entity-pos b)) .3)
                        (not (entity-dose b now)))
               (setf w (world-update w (entity-id b) (lambda (e) (entity-with-prop e :matter-dose (copy-list dose)))))))
           (let ((next (copy-list patch))) (setf (getf next :next) (+ now 1.25)) (push next patches)))
          (t (push patch patches)))))
    (world-set-flag w :ground-doses (nreverse patches))))
(defun ground-dose-items (w lens)
  "Material patches now occupy a real irregular ground surface and emit
the appropriate solid geometry. Only the harmless surface visual changes."
  (let ((clock (world-clock w)))
    (loop for patch in (ground-doses w) for p = (getf patch :pos)
          for dose = (getf patch :dose) for element = (active-dose dose clock)
          for origin = (lens-point lens (v3-x p) (v3-z p) .095)
          for tint = (dose-color element) for fade = (clampf (/ (- (getf dose :until) clock) .4) 0.0 1.0)
          append
          (append
           (case element
             (:fire (append (list (volume-item :fx-volume-pool origin (scaling 1.45 .48 1.45) (art-yaw .3)
                                                (rgb .62 .16 .04) (* .63 fade) clock 1 :fire))
                             (volume-flames origin .72 .75 clock fade 7)))
             ((:water :ice :cold)
              (append (list (volume-item :fx-volume-pool origin (scaling 1.45 .75 1.45) (art-yaw .3)
                                         tint (* .86 fade) clock 1 element))
                      (if (member element '(:ice :cold))
                          (loop for k below 5 for a = (* 2.39996 k)
                                for q = (v3+ origin (v3 (* .9 (sin a)) .025 (* .9 (cos a))))
                                collect (volume-item :fx-volume-ice q (scaling .34 .34 .34) (art-yaw a)
                                                     (rgb .70 .92 1) fade clock k :ice))
                          nil)))
             ((:charge :conductive)
              (append (list (volume-item :fx-volume-pool origin (scaling 1.4 .4 1.4) (art-yaw .3)
                                         (rgb .45 .27 .82) (* .48 fade) clock 1 :charge))
                      (loop for k below 3 for a = (+ (* k 2.1) clock)
                            for q = (v3+ origin (v3 (* 1.2 (cos a)) .12 (* 1.2 (sin a))))
                            collect (volume-bolt-item origin q :storm fade clock k))))
             (t (loop for k below 4 for a = (+ (* k 1.6) clock)
                      for q = (v3+ origin (v3 (* .68 (cos a)) .22 (* .68 (sin a))))
                      collect (volume-item :fx-volume-vapor q (scaling .65 .95 .65) (art-yaw a)
                                           tint (* .58 fade) clock k :steam))))
           (unless (eq element :water)
             (list (item-spray (make-emitter :kind (if (eq element :fire) :ember :smoke) :origin origin :count 12
                                            :radius 1.15 :size (if (eq element :fire) .09 .19)
                                            :speed .65 :gravity -.35 :color-a tint :color-b (v4 (v4-x tint) (v4-y tint) (v4-z tint) 0)
                                            :seed 21.0))))))))
