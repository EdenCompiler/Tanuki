;;;; workshop.lisp — the Model Workshop: a stage where every model and mesh in the game, mods included, can be looked at closely.
;;;;
;;;; Everything here is pure. A WORKSHOP is an immutable record of what is on the stage and how it is lit; WORKSHOP-REPORT turns it into the parts
;;;; to draw and the facts about them; the frame and the HUD (view.lisp, ui.lisp) draw from that. Live reload is a request in the game's outbox,
;;;; like a save: the program around the game reads the mods folder again (see RELOAD-WORKSHOP in save.lisp) and hands back a new workshop,
;;;; which WORKSHOP-RELOADED makes by keeping everything about the stage and swapping what is on offer.

(in-package :tanuki)

(define-record workshop (:export t)
  "What the stage shows. GROUP narrows the choice (:all :models :meshes) and PICK is a position in that list. DRESS is a surface to put on every
part (NIL for the model's own), LIGHT a lighting from +WORKSHOP-LIGHTS+, POSE and OUTFIT how the tanuki stands and what it wears, OVERLAY what to
measure, SPIN whether the stage turns. REGISTRY, MESHES and SURFACES are what is on offer (the game's own, until the mods folder is read
again), PROBLEMS the mods that would not load, STAMP what the folder looked like then and RELOADS how many times it has been read. CLOCK is the
stage's own time, POLLED when the folder was last checked, and AUTO says whether to keep checking."
  (group :all) (pick 0 :type fixnum) (dress nil) (light :studio) (pose 0 :type fixnum) (outfit :worn) (overlay :stats) (spin t) (auto t)
  (registry nil) (meshes nil) (surfaces nil) (problems '()) (stamp nil) (reloads 0 :type fixnum)
  (clock 0.0 :type single-float) (polled 0.0 :type single-float))

(defparameter +workshop-groups+ '((:all "Everything") (:models "Models") (:meshes "Meshes")))
(defparameter +workshop-lights+ '((:studio "Studio") (:day "Daylight") (:dusk "Dusk") (:night "Moonlight")))
(defparameter +workshop-outfits+ '((:worn "As worn") (:bare "Bare") (:all "Everything")))
(defparameter +workshop-overlays+ '((:none "Off") (:stats "Numbers") (:bounds "Numbers and box") (:topology "Mesh topology")))

(defun option-name (options id) (second (assoc id options)))

(defun cycle-in (items item direction)
  "PURE: the element of ITEMS that is DIRECTION (1 or -1) places from ITEM, wrapping round. If ITEM is not there, the first."
  (let ((i (position item items :test #'equal)))
    (if i (nth (mod (+ i direction) (length items)) items) (first items))))

(defun workshop-for (g)
  "PURE: a fresh workshop offering what G's registry has."
  (make-workshop :registry (game-registry g) :meshes (game-meshes g) :surfaces (game-surfaces g)))

(defun workshop-open-p (g)
  (and (eq (game-mode g) :menu) (eq (getf (game-scene g) :screen) :workshop) (game-workshop g) t))

;;; --- What can be put on the stage --------------------------------------------------------------------------------------------------

(defun key-label (key) (string-downcase (symbol-name key)))

(defun sorted-keys (map) (sort (pmap-keys map) #'string< :key #'symbol-name))

(defun workshop-subjects (w)
  "PURE: what the stage can show, as (label kind key): the tanuki, then every model the registry knows (drawn on an entity of its kind), then
every mesh on its own. The workshop's GROUP says which of these are listed."
  (let ((group (workshop-group w)))
    (append (when (member group '(:all :models)) (list (list "tanuki" :tanuki nil) (list "serpent" :serpent nil)))
            (when (member group '(:all :models))
              (mapcar (lambda (key) (list (format nil "~A (model)" (key-label key)) :model key)) (sorted-keys (registry-models (workshop-registry w)))))
            (when (member group '(:all :meshes))
              (mapcar (lambda (key) (list (format nil "~A (mesh)" (key-label key)) :mesh key)) (sorted-keys (workshop-meshes w)))))))

(defun workshop-current (w)
  "PURE: the subject on the stage, (label kind key)."
  (let ((all (workshop-subjects w))) (nth (mod (workshop-pick w) (max 1 (length all))) all)))

(defun workshop-step-pick (w direction)
  "PURE: W with the next (or previous) subject on the stage."
  (workshop-with w :pick (mod (+ (workshop-pick w) direction) (max 1 (length (workshop-subjects w))))))

(defun workshop-set-group (w group) (workshop-with w :group group :pick 0))

(defun workshop-reloaded (w &key registry meshes surfaces problems stamp)
  "PURE: W with what the mods folder holds now. The same subject stays on the stage if it is still there, and so does the surface it is dressed in."
  (let* ((label (first (workshop-current w)))
         (next (workshop-with w :registry registry :meshes meshes :surfaces surfaces :problems problems :stamp stamp :reloads (1+ (workshop-reloads w))
                                :dress (and (workshop-dress w) (pmap-has surfaces (workshop-dress w)) (workshop-dress w))))
         (all (workshop-subjects next)))
    (workshop-with next :pick (or (position label all :key #'first :test #'string=) (min (workshop-pick w) (max 0 (1- (length all))))))))

(defun workshop-surface-choices (w)
  "PURE: NIL (the model's own) and then every surface there is."
  (cons nil (sorted-keys (workshop-surfaces w))))

;;; --- What is on the stage ----------------------------------------------------------------------------------------------------------

(defparameter +workshop-everything+ '(:head :kasa :neck :scarf :hip :lantern)
  "An outfit with something in every place.")

(defun workshop-outfit-of (w worn)
  (ecase (workshop-outfit w) (:worn worn) (:bare '()) (:all +workshop-everything+)))

(defun stage-entity (kind time)
  "A plain entity of KIND at the origin, for a model to be drawn on."
  (entity-with-prop (make-entity :id 1 :kind kind :pos (v3 0.0 0.0 0.0)) :now time))

(defun workshop-parts (w worn root)
  "PURE: (values parts problem): the model parts of the subject, placed by ROOT. PROBLEM is the error message if the model would not draw (a
model written for an entity with props of its own may not), and then PARTS is empty."
  (destructuring-bind (label kind key) (or (workshop-current w) (list "" :mesh :sphere))
    (declare (ignore label))
    (let ((time (workshop-clock w)))
      (ecase kind
        (:tanuki (values (tanuki-model root time (gallery-pose (nth (mod (workshop-pose w) (length +gallery-poses+)) +gallery-poses+))
                                       (workshop-outfit-of w worn))
                         nil))
        (:serpent (values (serpent-model root time (gallery-pose (nth (mod (workshop-pose w) (length +gallery-poses+)) +gallery-poses+))
                                          (workshop-outfit-of w worn)) nil))
        (:mesh (values (list (make-model-part :mesh key :material :toon :inst (make-draw-inst :matrix root :color (v4 0.86 0.80 0.72 1.0)))) nil))
        (:model (handler-case (values (funcall (registry-model (workshop-registry w) key) (stage-entity key time) root time 1.0) nil)
                  (error (c) (values '() (remove #\Newline (princ-to-string c))))))))))

(defun dress-parts (parts surface)
  "PURE: PARTS with every toon-shaded one in SURFACE (if there is one)."
  (if surface
      (mapcar (lambda (part) (if (eq (model-part-material part) :toon) (model-part-with part :surface surface) part)) parts)
      parts))

(defun parts-bounds (meshes parts)
  "PURE: (values lo hi), the corners of the smallest box round PARTS as they are placed; NIL and NIL if there is nothing to measure."
  (let ((lo nil) (hi nil))
    (dolist (part parts)
      (let ((mesh (pmap-get meshes (model-part-mesh part))) (inst (model-part-inst part)))
        (when (and mesh inst)
          (multiple-value-bind (a b) (mesh-bounds mesh)
            (dolist (x (list (v3-x a) (v3-x b)))
              (dolist (y (list (v3-y a) (v3-y b)))
                (dolist (z (list (v3-z a) (v3-z b)))
                  (let ((p (mat4-transform-point (draw-inst-matrix inst) (v3 x y z))))
                    (setf lo (if lo (v3 (min (v3-x lo) (v3-x p)) (min (v3-y lo) (v3-y p)) (min (v3-z lo) (v3-z p))) p)
                          hi (if hi (v3 (max (v3-x hi) (v3-x p)) (max (v3-y hi) (v3-y p)) (max (v3-z hi) (v3-z p))) p))))))))))
    (values lo hi)))

(defun parts-stats (meshes parts)
  "PURE: the facts about PARTS as a plist: how many parts, how many different meshes, triangles and vertices drawn, and the surfaces used."
  (flet ((total (count) (loop for part in parts for mesh = (pmap-get meshes (model-part-mesh part)) when mesh sum (funcall count mesh))))
    (list :parts (length parts) :meshes (length (remove-duplicates (mapcar #'model-part-mesh parts)))
          :triangles (total #'mesh-triangle-count) :vertices (total #'mesh-vertex-count)
          :surfaces (sort (remove-duplicates (remove nil (mapcar #'model-part-surface parts))) #'string< :key #'symbol-name))))

(defvar *workshop-topology-mesh* nil)
(defvar *workshop-topology-report* nil)

(defun workshop-mesh-topology (w)
  "Inspect one selected immutable mesh. Repeated frames reuse the result;
   live mod reload gives a different mesh and triggers a fresh inspection."
  (destructuring-bind (label kind key) (workshop-current w)
    (declare (ignore label))
    (when (and (eq kind :mesh) (eq (workshop-overlay w) :topology))
      (let ((mesh (pmap-get (workshop-meshes w) key)))
        (when mesh
          (unless (eq mesh *workshop-topology-mesh*)
            (setf *workshop-topology-mesh* mesh *workshop-topology-report* (mesh-topology mesh)))
          *workshop-topology-report*)))))

(defun workshop-report (w worn)
  "PURE: the stage as a plist: :parts to draw (standing on the floor), :problem if the model would not draw, :lo and :hi, the box round them, and
:stats (see PARTS-STATS)."
  (let ((meshes (workshop-meshes w)))
    (multiple-value-bind (parts problem) (workshop-parts w worn (mat4-identity))
      (multiple-value-bind (lo hi) (parts-bounds meshes parts)
        (let* ((lift (if (and lo (< (v3-y lo) 0.0)) (- (v3-y lo)) 0.0))
               (parts (if (plusp lift) (workshop-parts w worn (mat4-translation (v3 0.0 lift 0.0))) parts))
               (parts (dress-parts parts (workshop-dress w))))
          (multiple-value-bind (lo hi) (if (plusp lift) (parts-bounds meshes parts) (values lo hi))
            (list :parts parts :problem problem :lo lo :hi hi :stats (parts-stats meshes parts) :topology (workshop-mesh-topology w))))))))

(defun report-size (report)
  "PURE: the box round what is on the stage as (width height depth)."
  (let ((lo (getf report :lo)) (hi (getf report :hi)))
    (if lo (list (- (v3-x hi) (v3-x lo)) (- (v3-y hi) (v3-y lo)) (- (v3-z hi) (v3-z lo))) (list 0.0 0.0 0.0))))

;;; --- Camera and light --------------------------------------------------------------------------------------------------------------

(defun workshop-camera (w report)
  "PURE: the camera for the stage. It stands far enough back for the whole subject to fit, circles it while the stage turns, and aims a little to the
left of it, so that the subject sits in the open space to the right of the panel."
  (let* ((lo (or (getf report :lo) (v3 -1.0 0.0 -1.0))) (hi (or (getf report :hi) (v3 1.0 1.0 1.0)))
         (centre (v3 (* 0.5 (+ (v3-x lo) (v3-x hi))) (* 0.5 (+ (v3-y lo) (v3-y hi))) (* 0.5 (+ (v3-z lo) (v3-z hi)))))
         (radius (max 0.3 (* 0.5 (v3-len (v3- hi lo))))) (fov 0.62)
         (distance (* (if (eq (workshop-overlay w) :topology) (if (> (- (v3-y hi) (v3-y lo)) (* 1.5 (- (v3-x hi) (v3-x lo)))) 1.85 1.55) 1.15) (/ radius (sin (* 0.5 fov)))))
         (yaw (if (workshop-spin w) (* 0.45 (workshop-clock w)) 0.6)) (pitch 0.26)
         (right (v3 (cos yaw) 0.0 (- (sin yaw))))
         (shift (* (if (eq (workshop-overlay w) :topology) 0.42 0.30) distance (tan (* 0.5 fov)) (/ 16.0 9.0)))
         (target (v3+ (v3- centre (v3* right shift)) (v3 0.0 (if (eq (workshop-overlay w) :topology) (* radius 0.45) 0.0) 0.0))))
    (make-camera :eye (v3+ target (v3 (* distance (cos pitch) (sin yaw)) (* distance (sin pitch)) (* distance (cos pitch) (cos yaw))))
                 :target target :fov fov :near 0.05)))

(defun workshop-atmosphere (light)
  "PURE: the sky and the light for LIGHT, one of +WORKSHOP-LIGHTS+. The shadows are drawn close, since the stage is small."
  (ecase light
    (:studio (make-atmosphere :sun-dir (v3-norm (v3 -0.45 0.8 0.55)) :sun-color (v4 1.1 1.05 0.98 1.0) :ambient (v4 0.34 0.35 0.42 1.0)
                              :fog-color (v4 0.5 0.5 0.55 1.0) :fog-density 0.002 :horizon (v4 0.62 0.62 0.68 1.0) :zenith (v4 0.30 0.32 0.40 1.0)
                              :stars 0.0 :moon-size 0.0 :shadow-extent 9.0 :restoration 1.0))
    (:day (make-atmosphere :sun-dir (v3-norm (v3 0.35 0.85 0.3)) :sun-color (v4 1.35 1.25 1.05 1.0) :ambient (v4 0.50 0.56 0.68 1.0)
                           :fog-color (v4 0.72 0.82 0.92 1.0) :fog-density 0.003 :horizon (v4 0.78 0.88 0.96 1.0) :zenith (v4 0.30 0.55 0.88 1.0)
                           :stars 0.0 :moon-size 0.0 :shadow-extent 9.0 :restoration 1.0))
    (:dusk (make-atmosphere :sun-dir (v3-norm (v3 -0.85 0.22 0.45)) :sun-color (v4 1.6 0.85 0.5 1.0) :ambient (v4 0.34 0.28 0.42 1.0)
                            :fog-color (v4 0.7 0.45 0.4 1.0) :fog-density 0.004 :horizon (v4 0.95 0.55 0.4 1.0) :zenith (v4 0.22 0.2 0.45 1.0)
                            :stars 0.25 :moon-size 0.03 :shadow-extent 9.0 :restoration 1.0))
    (:night (make-atmosphere :shadow-extent 9.0 :restoration 1.0 :fog-density 0.004))))

(defun workshop-floor-color (light)
  (ecase light (:studio (rgb 0.46 0.45 0.47)) (:day (rgb 0.66 0.68 0.62)) (:dusk (rgb 0.58 0.46 0.44)) (:night (rgb 0.34 0.32 0.42))))

(defun workshop-lights (report light)
  "PURE: the point lights of the stage: in the studio a warm one in front and a cool one behind, to pick out the edges; none elsewhere."
  (if (eq light :studio)
      (let* ((hi (or (getf report :hi) (v3 1.0 1.0 1.0))) (size (max 1.0 (v3-y hi))))
        (list (make-point-light :position (v3 (* -1.6 size) (* 1.2 size) (* 1.8 size)) :color (v4 1.0 0.88 0.7 1.0) :radius (* 6.0 size))
              (make-point-light :position (v3 (* 1.6 size) (* 1.0 size) (* -1.8 size)) :color (v4 0.6 0.75 1.0 1.0) :radius (* 6.0 size))))
      '()))

;;; --- Watching the mods folder --------------------------------------------------------------------------------------------------------

(defparameter +workshop-poll-seconds+ 1.0 "How often an open Workshop asks whether the mods folder has changed.")

(defun workshop-tick (g dt)
  "PURE: G with the stage's clock advanced by DT and, if the folder is due a look, a (:watch-mods) request in the outbox."
  (let* ((w (game-workshop g)) (clock (+ (workshop-clock w) dt)) (due (and (workshop-auto w) (>= (- clock (workshop-polled w)) +workshop-poll-seconds+)))
         (g (game-with g :workshop (workshop-with w :clock clock :polled (if due clock (workshop-polled w))))))
    (if due (game-request g (list :watch-mods)) g)))
