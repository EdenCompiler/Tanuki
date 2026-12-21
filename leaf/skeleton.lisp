;;;; skeleton.lisp — immutable hierarchical skeletal poses and clip mixing.
;;;; The skeleton is renderer-independent; skin matrices can bake meshes once
;;;; for instancing or deform a small mesh at runtime. Local TRS stays separate
;;;; from world matrices so blends preserve lengths and shortest-arc rotation.

(in-package :leaf)
(export-api make-skeleton skeleton-p skeleton-size skeleton-joint-index
            skeleton-rest-pose skeleton-world-matrices skeleton-skin-matrices
            skeleton-socket-matrix skeleton-bind-segments skeleton-bind-mesh
            make-animation-clip animation-clip-p animation-clip-duration
            sample-animation-clip blend-skeleton-poses crossfade-animation
            bake-skin-clip)

(define-record joint-pose (:export t)
  (translation (v3 0 0 0) :type v3)
  (rotation (quat-identity) :type quat)
  (scale (v3 1 1 1) :type v3))

(defstruct (skeleton (:constructor %skeleton))
  (names #() :type vector) (parents #() :type vector)
  (rest #() :type vector) (inverse-binds #() :type vector)
  (lookup (make-hash-table :test #'equal)))

(defun skeleton-size (skeleton) (length (skeleton-names skeleton)))
(defun skeleton-joint-index (skeleton name)
  (or (gethash name (skeleton-lookup skeleton))
      (error "Unknown skeleton joint ~S." name)))

(defun valid-joint-pose-p (pose)
  (and (joint-pose-p pose)
       (> (v3-x (joint-pose-scale pose)) 1f-5)
       (> (v3-y (joint-pose-scale pose)) 1f-5)
       (> (v3-z (joint-pose-scale pose)) 1f-5)
       (> (quat-dot (joint-pose-rotation pose) (joint-pose-rotation pose)) 1f-8)))

(defun skeleton-rest-pose (skeleton)
  "Copy the pose vector; records and their vectors are immutable by convention."
  (copy-seq (skeleton-rest skeleton)))

(defun skeleton-world-matrices (skeleton pose &optional (root (mat4-identity)))
  "Resolve local TRS in topological order. ROOT is optional placement for
   sockets/debugging; keep identity when producing skin matrices."
  (unless (= (length pose) (skeleton-size skeleton)) (error "Pose has wrong joint count."))
  (let ((world (make-array (skeleton-size skeleton))))
    (dotimes (i (length world) world)
      (let* ((p (elt pose i)) (parent (aref (skeleton-parents skeleton) i)))
        (unless (valid-joint-pose-p p) (error "Invalid local TRS at joint ~D." i))
        (setf (aref world i)
              (mat4-mul (if (minusp parent) root (aref world parent))
                        (mat4-trs (joint-pose-translation p) (quat-normalize (joint-pose-rotation p))
                                  (joint-pose-scale p))))))))

(defun make-skeleton (joints)
  "JOINTS: ordered (name parent-name local-joint-pose) entries. A root
   has NIL parent; parents must precede children. Multiple roots are valid."
  (unless (and (consp joints) (<= (length joints) 65535)) (error "Skeleton needs 1..65535 joints."))
  (let* ((n (length joints)) (lookup (make-hash-table :test #'equal))
         (names (make-array n)) (parents (make-array n :element-type 'fixnum))
         (rest (make-array n)))
    (loop for (name parent pose) in joints for i from 0 do
      (unless (and name (not (gethash name lookup)) (valid-joint-pose-p pose))
        (error "Invalid or duplicate joint ~S." name))
      (setf (aref parents i) (if parent (or (gethash parent lookup) (error "Parent must precede ~S." name)) -1)
            (aref names i) name (aref rest i) pose (gethash name lookup) i))
    (let* ((s (%skeleton :names names :parents parents :rest rest :lookup lookup))
           (world (skeleton-world-matrices s rest)))
      (setf (skeleton-inverse-binds s) (map 'vector #'mat4-inverse world))
      s)))

(defun skeleton-skin-matrices (skeleton pose)
  "One mesh-space bind-to-pose matrix per joint."
  (map 'vector #'mat4-mul (skeleton-world-matrices skeleton pose) (skeleton-inverse-binds skeleton)))

(defun skeleton-socket-matrix (skeleton pose joint &key (root (mat4-identity)) (offset (mat4-identity)))
  "Attach equipment to any joint. OFFSET is in joint-local coordinates."
  (mat4-mul (aref (skeleton-world-matrices skeleton pose root) (skeleton-joint-index skeleton joint)) offset))

(defun skeleton-bind-segments (skeleton ends)
  "Joint-local endpoint for each joint, in skeleton order. Returns bind-space
   segments suitable for automatic skin weights. Leaves may use short tips."
  (unless (= (length ends) (skeleton-size skeleton)) (error "One segment endpoint per joint required."))
  (let ((world (skeleton-world-matrices skeleton (skeleton-rest-pose skeleton))))
    (loop for m across world for end in (coerce ends 'list)
          collect (list (mat4-position m) (mat4-transform-point m end)))))

(defun skeleton-bind-mesh (skeleton mesh ends &key (influences 4) (falloff 2f0) (softness .05f0))
  (mesh-bind-skin mesh (skeleton-bind-segments skeleton ends) :influences influences
                  :falloff falloff :softness softness))

(defstruct (animation-clip (:constructor %animation-clip))
  skeleton (channels #() :type vector) (duration 0f0 :type single-float) looping)

(defun make-animation-clip (skeleton channels &key duration looping)
  "CHANNELS: (joint-name :translation|:rotation|:scale motion-track).
   Missing channels preserve the rest pose. Independent track lengths
   clamp at their last key; clip time is the sole loop clock."
  (let ((seen (make-hash-table :test #'equal))
        (compiled
          (loop for (name channel track) in channels
                for index = (skeleton-joint-index skeleton name)
                collect (list index channel track))))
    (dolist (c compiled)
      (destructuring-bind (i channel track) c
        (unless (and (motion-track-p track) (not (motion-track-looping track))
                     (case channel (:rotation (eq (motion-track-kind track) :rotation))
                       ((:translation :scale) (eq (motion-track-kind track) :vector))))
          (error "Invalid animation channel ~S." channel))
        (when (gethash (list i channel) seen) (error "Duplicate animation channel."))
        (setf (gethash (list i channel) seen) t)))
    (let* ((longest (loop for c in compiled maximize (motion-track-duration (third c)) into max finally (return (or max 0f0))))
           (end (float (or duration longest) 1f0)))
      (unless (and (>= end longest) (or (not looping) (> end 0f0))) (error "Invalid clip duration."))
      (%animation-clip :skeleton skeleton :channels (coerce compiled 'vector) :duration end :looping looping))))

(defun sample-animation-clip (clip seconds &key (easing :linear))
  (let* ((end (animation-clip-duration clip))
         (time (if (animation-clip-looping clip) (mod (float seconds 1f0) end)
                   (clampf (float seconds 1f0) 0f0 end)))
         (pose (skeleton-rest-pose (animation-clip-skeleton clip))))
    (loop for (i channel track) across (animation-clip-channels clip) do
      (let* ((p (aref pose i)) (value (sample-motion-track track time :easing easing)))
        (setf (aref pose i)
              (ecase channel
                (:translation (joint-pose-with p :translation value))
                (:rotation (joint-pose-with p :rotation value))
                (:scale (joint-pose-with p :scale value))))))
    pose))

(defun blend-skeleton-poses (a b weight &key mask)
  "Mix local-space poses. MASK is an optional per-joint weight vector; a
   zero entry retains pose A, useful for upper-body layers."
  (unless (and (= (length a) (length b)) (or (null mask) (= (length a) (length mask))))
    (error "Pose/mask lengths differ."))
  (let ((out (make-array (length a))))
    (dotimes (i (length a) out)
      (let* ((pa (elt a i)) (pb (elt b i))
             (w (clampf (* weight (if mask (elt mask i) 1f0)) 0f0 1f0)))
        (setf (aref out i)
              (make-joint-pose :translation (v3-lerp (joint-pose-translation pa) (joint-pose-translation pb) w)
                               :rotation (quat-slerp (joint-pose-rotation pa) (joint-pose-rotation pb) w)
                               :scale (v3-lerp (joint-pose-scale pa) (joint-pose-scale pb) w)))))))

(defun crossfade-animation (a time-a b time-b amount &key mask)
  "Stateless mixer; game controls playback clocks, pause and crossfade."
  (unless (eq (animation-clip-skeleton a) (animation-clip-skeleton b))
    (error "Cannot crossfade clips with different skeletons."))
  (blend-skeleton-poses (sample-animation-clip a time-a) (sample-animation-clip b time-b) amount :mask mask))

(defun bake-skin-clip (mesh binding clip samples key-fn)
  "Bake stable shared geometry for low-end hardware. Loop clips omit the
   replicated last frame; nonlooping clips include the exact endpoints."
  (unless (and (integerp samples) (>= samples 2)) (error "Need at least two animation samples."))
  (loop with denominator = (if (animation-clip-looping clip) samples (1- samples))
        for i below samples
        for time = (* (animation-clip-duration clip) (/ (float i 1f0) denominator))
        for pose = (sample-animation-clip clip time)
        collect (mesh-pose-skin mesh binding (skeleton-skin-matrices (animation-clip-skeleton clip) pose) :key (funcall key-fn i))))
