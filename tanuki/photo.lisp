;;;; photo.lisp — photo mode: the world holds still and the player becomes the photographer.
;;;;
;;;; Everything here is pure. A PHOTO is an immutable record of how the camera is set (where it orbits, how far, how wide a lens),
;;;; what filter is on the picture, which sky to shoot under and how the tanuki poses; PHOTO-STEP turns it by one tick of input;
;;;; PHOTO-CAMERA and PHOTO-POSTFX turn it into what the renderer draws. The shutter is a request in the game's outbox, like a save:
;;;; the program around the game chooses the file, and the frame carries the file name (FRAME-CAPTURE) so the renderer writes it.

(in-package :tanuki)

(define-record photo (:export t)
  "How the camera is set. YAW and PITCH orbit the tanuki, DISTANCE and LIFT (the height of the point looked at) frame it, FOV is the lens
(smaller is longer). FILTER names a look from +PHOTO-FILTERS+, SKY a weather from +PHOTO-SKIES+, POSE how the tanuki stands. HIDE-UI keeps the
interface out of the picture. SHUTTER is when the last photograph was taken, PATH the file it went to and COUNT how many there have been."
  (yaw 0.0 :type single-float) (pitch 0.3 :type single-float) (distance 7.0 :type single-float) (lift 1.0 :type single-float)
  (fov 0.85 :type single-float)
  (filter :natural) (sky :auto) (pose :stand)
  (hide-ui nil) (shutter -10.0 :type single-float) (path nil) (count 0 :type fixnum))

(defparameter +photo-filters+
  `((:natural "Natural"   ())
    (:vivid   "Vivid"     (:saturation 1.4 :exposure 1.06 :bloom 0.7 :vignette 0.3))
    (:ink     "Ink wash"  (:saturation 0.0 :tint ,(v4 1.0 0.96 0.88 1.0) :vignette 0.65 :grain 0.07 :exposure 1.1))
    (:dusk    "Dusk"      (:tint ,(v4 1.12 0.9 0.74 1.0) :saturation 1.15 :vignette 0.5))
    (:moonlit "Moonlit"   (:tint ,(v4 0.78 0.9 1.15 1.0) :saturation 0.85 :vignette 0.55 :bloom 0.8))
    (:dream   "Dream"     (:bloom 1.1 :radial 0.03 :aberration 0.003 :exposure 1.12 :saturation 1.1 :vignette 0.5)))
  "The looks a photograph can have: (id name postfx-fields). The fields replace those of the game's own picture.")

(defparameter +photo-skies+ '(:auto :clear :rain :snow :mist :dust :blossom)
  "The skies photo mode can shoot under. :AUTO is whatever the region has at the moment.")

(defparameter +photo-poses+ '(:stand :cast) "How the tanuki may pose: standing, or with the spell-casting stance.")

(defun photo-filter-name (photo) (second (assoc (photo-filter photo) +photo-filters+)))

(defun photo-sky-name (photo)
  (if (eq (photo-sky photo) :auto) "Auto" (string-capitalize (symbol-name (photo-sky photo)))))

(defun next-in (items item)
  "PURE: the element after ITEM in ITEMS, wrapping round."
  (or (second (member item items)) (first items)))

(defun photo-postfx (postfx photo)
  "PURE: POSTFX with the photo's filter laid over it."
  (apply #'postfx-with postfx (third (assoc (photo-filter photo) +photo-filters+))))

(defun photo-camera (photo rig terrain)
  "PURE: the camera the photo describes, orbiting the point RIG looks at, and never below the ground."
  (let* ((f (rig-focus rig)) (target (v3 (v3-x f) (+ (v3-y f) (photo-lift photo) -1.0) (v3-z f)))
         (pitch (photo-pitch photo)) (dist (photo-distance photo))
         (ex (+ (v3-x target) (* dist (cos pitch) (sin (photo-yaw photo)))))
         (ez (+ (v3-z target) (* dist (cos pitch) (cos (photo-yaw photo)))))
         (ey (+ (v3-y target) (* dist (sin pitch)))))
    (make-camera :eye (v3 ex (max ey (+ 0.6 (terrain-height terrain ex ez))) ez) :target target :fov (photo-fov photo))))

(defun photo-step (photo input dt)
  "PURE: PHOTO after one tick of INPUT. Arrows orbit, W and S zoom, R and F raise and lower the aim, Z and X change the lens (SHIFT for fine
movement); TAB changes the filter, T the sky, V the pose, H hides the interface."
  (flet ((axis (negative positive) (+ (if (input-held-p input negative) -1.0 0.0) (if (input-held-p input positive) 1.0 0.0)))
         (pressed (key) (input-pressed-p input key)))
    (let ((rate (* dt (if (input-held-p input :shift) 0.3 1.0))))
      (photo-with photo
                  :yaw (+ (photo-yaw photo) (* 1.5 rate (axis :left :right)))
                  :pitch (clampf (+ (photo-pitch photo) (* 1.0 rate (axis :down :up))) -0.1 1.45)
                  :distance (clampf (+ (photo-distance photo) (* 9.0 rate (axis :forward :back))) 2.0 86.0)
                  :lift (clampf (+ (photo-lift photo) (* 2.5 rate (axis :letter-f :letter-r))) -0.5 4.5)
                  :fov (clampf (+ (photo-fov photo) (* 0.6 rate (axis :letter-z :letter-x))) 0.3 1.5)
                  :filter (if (pressed :tab) (first (next-in +photo-filters+ (assoc (photo-filter photo) +photo-filters+))) (photo-filter photo))
                  :sky (if (pressed :letter-t) (next-in +photo-skies+ (photo-sky photo)) (photo-sky photo))
                  :pose (if (pressed :letter-v) (next-in +photo-poses+ (photo-pose photo)) (photo-pose photo))
                  :hide-ui (if (pressed :hint) (not (photo-hide-ui photo)) (photo-hide-ui photo))))))

(defun photo-clean-p (photo time)
  "PURE: true while the picture must have no interface in it: when the player has hidden it, and for a moment around the shutter."
  (or (photo-hide-ui photo) (< (- time (photo-shutter photo)) 0.6)))

(defun photo-shutter-flash (photo time)
  "PURE: the white of the shutter, 0..1, fading in the fifth of a second after a photograph is taken."
  (let ((age (- time (photo-shutter photo))))
    (if (< 0.0 age 0.25) (* 0.8 (- 1.0 (/ age 0.25))) 0.0)))

(defun photo-file (directory stamp n)
  "PURE: the file the Nth photograph of a session goes to, in a photos folder under DIRECTORY. STAMP is a time, so that no session
writes over another's pictures."
  (merge-pathnames (format nil "photos/tanuki-~D-~3,'0D.png" stamp n) directory))
