;;;; regions.lisp — travelling the world: the moon overhead, the sky each region brings with it, the banner when the
;;;; tanuki arrives somewhere new, and the compass that points at the next objective. Everything here is a pure
;;;; function of the registry's regions, the world and a position; the game and the HUD only ask.

(in-package :tanuki)

;;; --- The moon -----------------------------------------------------------------------------------------------------

(defparameter +moon-month+ 640.0 "Seconds of live play from one full moon to the next.")

(defparameter +moon-names+
  #("Full moon" "Waning gibbous" "Last quarter" "Waning crescent" "New moon" "Waxing crescent" "First quarter" "Waxing gibbous"))

(defun moon-light (clock)
  "How much of the moon is lit at CLOCK: 1 at the full moon, 0 at the new."
  (* 0.5 (+ 1.0 (cos (* +tau+ (/ clock +moon-month+))))))

(defun moon-phase (clock)
  "The moon's phase at CLOCK as a number 0..7: 0 full, 2 last quarter, 4 new, 6 first quarter."
  (mod (floor (+ 0.5 (* 8.0 (/ clock +moon-month+)))) 8))

(defun moon-name (clock) (svref +moon-names+ (moon-phase clock)))

(defun moon-ink-factor (clock)
  "Ink flows more freely under a bright moon: 1 at the full moon, 0.7 at the new."
  (+ 0.7 (* 0.3 (moon-light clock))))

;;; --- The sky over a place -------------------------------------------------------------------------------------------

(defun v4-mix (a b s)
  (v4 (lerpf (v4-x a) (v4-x b) s) (lerpf (v4-y a) (v4-y b) s) (lerpf (v4-z a) (v4-z b) s) 1.0))

(defun v4-gain (c k) (v4 (* k (v4-x c)) (* k (v4-y c)) (* k (v4-z c)) (v4-w c)))

(defun region-tint (region) (destructuring-bind (r g b) (region-fog region) (v4 (float r 1.0) (float g 1.0) (float b 1.0) 1.0)))

(defun atmosphere-at (regions x z clock)
  "PURE: the sky and light above (X, Z) at CLOCK. The moon's phase decides how bright the night is; every region
whose heart is near colours the fog, the horizon and the water with its own tint and thickens or thins the haze."
  (let* ((lit (moon-light clock)) (base (make-atmosphere :sun-color (v4 1.0 0.86 0.69 1.0)
                                     :ambient (v4 0.39 0.38 0.47 1.0)
                                     :fog-color (v4 0.14 0.11 0.22 1.0)
                                     :horizon (v4 0.57 0.39 0.48 1.0)
                                     :zenith (v4 0.085 0.095 0.22 1.0)
                                     :water-color (v4 0.13 0.29 0.35 1.0)))
         (fog (atmosphere-fog-color base)) (horizon (atmosphere-horizon base)) (zenith (atmosphere-zenith base))
         (water (atmosphere-water-color base)) (haze 1.0))
    (dolist (r regions)
      (let ((w (region-weight r x z)))
        (when (and (> w 0.0) (region-fog r))
          (let ((tint (region-tint r)))
            (setf fog (v4-mix fog (v4-gain tint 0.55) (* 0.74 w)) horizon (v4-mix horizon (v4-gain tint 1.7) (* 0.8 w))
                  zenith (v4-mix zenith (v4-gain tint 0.4) (* 0.5 w)) water (v4-mix water (v4-gain tint 0.5) (* 0.6 w))))
          (incf haze (* w (- (region-haze r) 1.0))))))
    (make-atmosphere :sun-color (v4-gain (atmosphere-sun-color base) (+ 0.55 (* 0.45 lit)))
                     :ambient (v4-gain (atmosphere-ambient base) (+ 0.7 (* 0.3 lit)))
                     :fog-color fog :fog-density (* 0.0065 (max 0.3 haze)) :horizon horizon :zenith zenith :water-color water
                     :stars (+ 0.8 (* 0.7 (- 1.0 lit))) :moon-size (+ 0.03 (* 0.02 lit))
                     :water-level (float *water-level* 1.0))))

(defun region-emitters (region pos)
  "PURE: the specks of colour that drift around the tanuki at POS while it is in REGION (a list of emitters)."
  (let ((m (and region (region-motes region))))
    (when m
      (list (make-emitter :kind (getf m :kind :leaf) :origin (v3 (v3-x pos) (+ (v3-y pos) (getf m :height 1.5)) (v3-z pos))
                          :count (getf m :count 40) :radius (float (getf m :radius 14.0) 1.0) :size (float (getf m :size 0.1) 1.0)
                          :speed (float (getf m :speed 0.6) 1.0) :gravity (float (getf m :gravity 0.0) 1.0)
                          :color-a (apply #'v4 (getf m :a '(1.0 1.0 1.0 1.0))) :color-b (apply #'v4 (getf m :b '(1.0 1.0 1.0 0.0)))
                          :seed (float (getf m :seed 3.0) 1.0))))))

;;; --- Arriving ---------------------------------------------------------------------------------------------------------

(defun enter-region (registry world x z)
  "PURE: (values world banner). Call every step with the tanuki's position. When it has crossed into a region it was not
standing in, the world remembers it (the flag :region) and BANNER says where it is: the first visit also tells the
region's blurb and pays a point of praise. The Hollow's first visit is silent and pays nothing (the story has just told you where you are)."
  (let* ((region (region-at (registry-regions registry) x z)) (id (and region (region-id region))))
    (cond ((eql id (world-flag world :region)) (values world nil))
          ((null region) (values (world-set-flag world :region nil) nil))
          ((world-flag world (list :visited id)) (values (world-set-flag world :region id) (region-title region)))
          ((eq id :hollow)                      ; home: remembered, but neither announced nor rewarded
           (values (apply-effects registry (world-set-flag world :region id) (list (list :flag (list :visited id) t))) nil))
          (t (let ((world (apply-effects registry (world-set-flag world :region id)
                                         (list (list :flag (list :visited id) t) (list :praise-once (list :region id) 1)))))
               (values world (format nil "~A: ~A" (region-title region) (region-blurb region))))))))

(defun valley-regions (registry)
  "The regions of the map: everything but the side regions."
  (remove-if (lambda (r) (member (region-id r) +side-region-ids+)) (registry-regions registry)))

(defun regions-visited (registry world)
  (count-if (lambda (r) (world-flag world (list :visited (region-id r)))) (valley-regions registry)))

;;; --- The compass --------------------------------------------------------------------------------------------------------

(defun quest-target (quest world)
  "(x z) where QUEST wants the tanuki to go, or NIL."
  (let ((at (quest-at quest))) (if (functionp at) (funcall at world) at)))

(defun bearing-of (yaw dx dz)
  "The angle, in radians and clockwise from straight ahead, of the direction (DX, DZ) for a camera turned by YAW."
  (atan (+ (* dx (cos yaw)) (* dz (- (sin yaw)))) (+ (* dx (- (sin yaw))) (* dz (- (cos yaw))))))

(defun compass-marks (yaw)
  "PURE: the four points of the compass as (letter bearing), for a camera turned by YAW. North is +z."
  (list (list "N" (bearing-of yaw 0.0 1.0)) (list "E" (bearing-of yaw 1.0 0.0))
        (list "S" (bearing-of yaw 0.0 -1.0)) (list "W" (bearing-of yaw -1.0 0.0))))
