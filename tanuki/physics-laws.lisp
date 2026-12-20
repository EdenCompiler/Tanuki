;;;; Kinetic Codex — temporary changes to the actual kinematic simulation.
;;;; All values are small bounded integers in the spell language. Physics
;;;; stays immutable and uses simulation time, never render-frame time.
(in-package :tanuki)

;; field, minimum, maximum, ink, seconds, pigment
(defparameter +physics-laws+
  '((:gravity 65 140 2 8.0 :moon)
    (:mass 60 160 3 6.0 :earth)
    (:friction 30 160 2 6.0 :tide)
    (:momentum -8 8 3 0.0 :storm)
    (:lift 0 6 3 0.0 :moon)))

(defun physics-law-spec (name) (assoc name +physics-laws+))
(defun physics-ordinary-foe-p (e)
  (and e (not (entity-prop e :poise)) (not (entity-prop e :gapes))
       (not (member (entity-kind e) '(:redactor :head :kakko)))
       (not (member (foe-phase e) '(:dying :gaping)))))

(defun physics-laws-of (w e)
  (if e (entity-prop e :kinetic-laws) (world-flag w :kinetic-laws)))
(defun physics-momentum-of (w e)
  ;; Two horizontal momentum components, in baseline mass * paces/sec.
  (if e (entity-prop e :kinetic-momentum) (world-flag w :kinetic-momentum)))
(defun physics-law-value (w e field)
  (let ((entry (assoc field (physics-laws-of w e))))
    (if (and entry (> (third entry) (world-clock w))) (second entry) 100)))
(defun physics-scale (w e field)
  (* .01 (physics-law-value w e field)))
(defun physics-law-active-p (w e)
  (some (lambda (entry) (> (third entry) (world-clock w))) (physics-laws-of w e)))

(defun physics-axis (ctx e)
  "Relative to the brush: self uses captured aim, foes use the outward radial."
  (if e
      (multiple-value-bind (x z) (direction-to (spell-ctx-caster-pos ctx) (entity-pos e))
        (if (< (+ (* x x) (* z z)) .01)
            (facing-vector (spell-ctx-caster-yaw ctx))
            (values x z)))
      (facing-vector (spell-ctx-caster-yaw ctx))))

(defun physics-script-read (ctx e name)
  (let ((w (spell-ctx-world ctx)))
    (cond ((eq name :lift) (if e (round (* (body-mass w e) (entity-prop e :body-vy 0.0))) 0))
          ((eq name :momentum)
        (let ((p (physics-momentum-of w e)))
          (if p (multiple-value-bind (x z) (physics-axis ctx e)
                  (round (+ (* x (first p)) (* z (second p))))) 0)))
          (t (physics-law-value w e name)))))

(defun physics-valid-write-p (name value)
  (let ((spec (physics-law-spec name)))
    (and spec (integerp value) (<= (second spec) value (third spec)))))

(defun physics-validate-write (name value)
  (unless (physics-valid-write-p name value)
    (let ((spec (physics-law-spec name)))
      (glyph-fail :law "~A accepts whole values ~D to ~D." name (second spec) (third spec)))))

(defun physics-edit-price (e name)
  (let ((base (fourth (physics-law-spec name))))
    (if (and (world-body-p e) (eq (body-origin e) :natural))
        (max 1 (1- base)) base)))

(defun physics-script-effects (ctx target e name before after)
  "No arbitrary state writes: only the typed whitelist and fixed price.
Same-value writes do not charge or extend a timer."
  (physics-validate-write name after)
  (when (= before after) (return-from physics-script-effects (values target nil :physics nil)))
  (let ((cost (mastery-ink-cost ctx (physics-edit-price e name))))
    (when (< (+ (hero-ink (world-hero (spell-ctx-world ctx))) .00001) cost)
      (glyph-fail :ink "~A needs ~,1F ink." name cost)))
  (let* ((w (spell-ctx-world ctx)) (spec (physics-law-spec name))
         (p (if e (entity-pos e) (spell-ctx-caster-pos ctx)))
         (x (v3-x p)) (z (v3-z p)) (hue (sixth spec))
         (change
           (cond ((eq name :lift)
                  (list :patch (entity-id e) (list :body-vy (clampf (/ after (body-mass w e)) 0.0 7.0))))
                 ((eq name :momentum)
               (multiple-value-bind (dx dz) (physics-axis ctx e)
                 (let ((momentum (if (zerop after) nil (list (* dx after) (* dz after)))))
                   (if e (list :patch (entity-id e) (list :kinetic-momentum momentum))
                       (list :flag :kinetic-momentum momentum)))))
                 (t (let ((laws (cons (list name after (+ (world-clock w) (fifth spec)))
                                 (remove name (physics-laws-of w e) :key #'first))))
                 (if e (list :patch (entity-id e) (list :kinetic-laws laws))
                     (list :flag :kinetic-laws laws)))))))
    (values target (list (list :spend-ink (physics-edit-price e name)) change
                         (list :vfx :ring x z :lift .18 :size 2.3 :hue hue :life .7)
                         (list :vfx :burst x z :lift .9 :size 1.25 :hue hue :life .55)
                         (list :vfx :text x z :lift 1.8 :size .85 :hue hue :life 1.2
                               :text (format nil "~A ~D" name after))
                         (list :note (format nil "Physical clause ~A: ~D -> ~D." name before after)))
            :physics nil)))

(defun physics-momentum-step (momentum mass friction dt)
  "Integrate exponential drag. Return external velocity and remaining momentum.
Rate scales with friction/mass, so ice slides and heavy bodies accelerate less."
  (if (null momentum) (values (v3 0 0 0) nil)
      (let* ((px (first momentum)) (pz (second momentum))
             (k (/ (* 3.8 friction) mass))
             (factor (exp (* (- k) dt)))
             ;; Average velocity during the tick is the exact integral of
             ;; exponentially decaying momentum, independent of frame rate.
             (avg (if (> (* k dt) 1e-5) (/ (- 1.0 factor) (* k dt)) 1.0))
             (nx (* px factor)) (nz (* pz factor)))
        (values (v3 (/ (* px avg) mass) 0 (/ (* pz avg) mass))
                (when (> (+ (* nx nx) (* nz nz)) .0121) (list nx nz))))))

(defun physics-clear-player (w)
  (if (or (world-flag w :kinetic-laws) (world-flag w :kinetic-momentum))
      (world-set-flag (world-set-flag w :kinetic-laws nil) :kinetic-momentum nil) w))

(defun physics-player-drift (w dt)
  (multiple-value-bind (v p)
      (physics-momentum-step (physics-momentum-of w nil) (physics-scale w nil :mass)
                             (physics-scale w nil :friction) dt)
    (values v (if (equal p (physics-momentum-of w nil)) w
                  (world-set-flag w :kinetic-momentum p)))))

(defun physics-foe-push (w e ux uz amount)
  "A hit supplies impulse rather than moving a body through a wall. Only
physical-law subjects take this optional path; legacy combat is unchanged."
  (let* ((old (physics-momentum-of w e))
         (px (+ (or (first old) 0.0) (* ux amount)))
         (pz (+ (or (second old) 0.0) (* uz amount)))
         (norm (max 1.0 (/ (sqrt (+ (* px px) (* pz pz))) 10.0))))
    (world-update w (entity-id e)
                  (lambda (body) (entity-with-prop body :kinetic-momentum
                                                    (list (/ px norm) (/ pz norm)))))))

(defun physics-body-step (e def x z dx dz terrain colliders)
  "Move a small body in conservative <=0.30 pace substeps. Preserve the
same collider, water, crag, map and arena constraints as ordinary motion."
  (let* ((steps (max 1 (ceiling (/ (sqrt (+ (* dx dx) (* dz dz))) .30))))
         (sx (/ dx steps)) (sz (/ dz steps)) (blocked nil))
    (dotimes (i steps)
      (multiple-value-bind (nx nz)
          (resolve-circles (float (+ x sx) 1.0) (float (+ z sz) 1.0)
                           (float (foe-radius def) 1.0) colliders)
        (multiple-value-setq (nx nz) (foe-arena-clamp e def nx nz))
        (multiple-value-setq (nx nz) (clamp-to-circle nx nz 0.0 0.0 (world-radius terrain)))
        (let ((h (terrain-height terrain nx nz)) (old (terrain-height terrain x z)))
          (if (or (and (< h *wade-limit*) (<= h old))
                  (and (travel-crag-near-p nx nz) (> (- h old) .24)))
              (setf blocked t)
              (progn (when (> (+ (expt (- nx (+ x sx)) 2) (expt (- nz (+ z sz)) 2)) .0025)
                       (setf blocked t))
                     (setf x nx z nz))))))
    (values x z blocked)))

(defun physics-foe-effects (w e def effects dt terrain colliders)
  "Ordinary AI supplies a target velocity. Only inscribed enemies are
integrated here. Their attacks, HP, boss phases and rules remain untouched."
  (let ((p (physics-momentum-of w e)))
    (unless (and (or p (physics-law-active-p w e)) (physics-ordinary-foe-p e))
      (return-from physics-foe-effects effects))
    (let* ((at (entity-pos e))
           (move (find-if (lambda (fx) (and (eq (first fx) :move) (eql (second fx) (entity-id e)))) effects))
           (dest (if move (third move) at))
           (m (physics-scale w e :mass)) (f (physics-scale w e :friction))
           (rate (/ (* 14.0 f) m))
           (dx (if (> dt 0) (/ (- (v3-x dest) (v3-x at)) dt) 0.0))
           (dz (if (> dt 0) (/ (- (v3-z dest) (v3-z at)) dt) 0.0))
           (vx (damp (entity-prop e :kinetic-drive-x dx) dx rate dt))
           (vz (damp (entity-prop e :kinetic-drive-z dz) dz rate dt)))
      (multiple-value-bind (drift next) (physics-momentum-step p m f dt)
        (multiple-value-bind (nx nz blocked)
            (physics-body-step e def (v3-x at) (v3-z at)
                               (* dt (+ vx (v3-x drift))) (* dt (+ vz (v3-z drift)))
                               terrain colliders)
          (append (remove move effects :test #'eq)
                  (list (list :move (entity-id e) (v3 nx 0 nz))
                        (list :patch (entity-id e)
                              (list :kinetic-drive-x (if blocked 0.0 vx)
                                    :kinetic-drive-z (if blocked 0.0 vz)
                                    :kinetic-momentum (unless blocked next))))))))))

(defun physics-aura-items (w e p time)
  "Small persistent visual cues for active alterations, with a bright
moving spark per law. No effect objects are spawned every simulation tick."
  (let ((i 0))
    (loop for (name value until) in (physics-laws-of w e)
          when (> until (world-clock w))
          append (let* ((hue (sixth (physics-law-spec name)))
                        (r (+ .95 (* .18 i))) (a (+ (* time 2.2) (* i 2.1)))
                        (o (v3+ p (v3 0 (+ .12 (* .09 i)) 0)))
                        (spark (v3+ p (v3 (* r (sin a)) (+ .3 (* .25 (sin (* 2 a)))) (* r (cos a))))))
                   (incf i)
                   (list (shell-inst :fx-ring-thin (at-scale o r 1.0 r) (hue-rgb hue :a) 1.8 :seed (float i 1.0))
                         (shell-inst :fx-octa (at-scale spark .12 .18 .12) (hue-rgb hue :a) 2.5 :seed (float value 1.0)))))))
