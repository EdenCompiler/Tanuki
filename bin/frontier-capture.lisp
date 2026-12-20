;;;; Native gameplay capture. Usage: sbcl --script bin/frontier-capture.lisp RGB-PIPE
;;;; Emits 854x480 RGB frames at 20 fps into the supplied file or FIFO.
(require :asdf)
(load (merge-pathnames "../load.lisp" *load-truename*))
(handler-bind ((style-warning #'muffle-warning)) (asdf:load-system :tanuki/play))
(in-package :tanuki)

(defparameter *capture-width* 854)
(defparameter *capture-height* 480)
(defparameter *capture-fps* 20)
(defparameter *capture-keys* (default-keymap))
(defparameter *capture-count* 0)

(defun local-scenery (scenery x z)
  "Keep native scenery chunks surrounding the shot; simulation colliders are unchanged."
  (scenery-with scenery :chunks
    (remove-if-not (lambda (chunk)
                     (destructuring-bind (cx cz) (car chunk)
                       (< (+ (expt (- (* (+ 0.5 cx) 48.0) x) 2) (expt (- (* (+ 0.5 cz) 48.0) z) 2))
                          (* 94.0 94.0)))) (scenery-chunks scenery))))

(defun arrive-for-capture (g scenery x z &optional (yaw 0.0))
  (let* ((g (teleport g x z)) (p (player-pos (game-player g))))
    (game-with g :mode :explore :scene '() :scenery (local-scenery scenery x z)
               :player (player-with (game-player g) :yaw (+ yaw 3.14159) :vel (v3 0.0 0.0 0.0) :action :none)
               :rig (make-rig :yaw yaw :pitch 0.44 :focus (v3 x (+ (v3-y p) 1.5) z)))))

(defun capture-input (scene frame g)
  (declare (ignore g))
  (case scene
    (:village (cond ((< frame 22) (list #\w)) ((< frame 34) nil)
                    ((< frame 55) (list 263)) (t nil)))
    (:wildlife (cond ((< frame 11) nil) ((< frame 35) (list #\w)) ((< frame 53) (list 262)) (t nil)))
    (:event (cond ((<= 22 frame 23) (list #\c #\d)) ((<= 42 frame 43) (list #\v))
                  ((and (> frame 50) (zerop (mod frame 8))) (list #\f))
                  ((and (> frame 65) (< frame 78)) (list #\w)) (t nil)))
    (:map (if (= frame 0) (list #\m) nil))))

(defun capture-range (g renderer stream scene frames)
  (let ((previous (initial-input *capture-keys*)))
    (dotimes (frame frames)
      (let ((keys (capture-input scene frame g)))
        (dotimes (sub 3)
          (setf previous (input-step previous (make-raw-input :keys (mapcar #'key-code keys)) *capture-keys*))
          (setf g (game-step g previous (/ 1.0 (* 3 *capture-fps*))))))
      (setf renderer (leaf-gl::draw-frame renderer (game-frame g)))
      (leaf-gl::gl-finish)
      (write-sequence (leaf-gl::read-framebuffer-rgb (leaf-gl::renderer-final-fbo renderer) *capture-width* *capture-height*) stream)
      (incf *capture-count*)
      (when (zerop (mod *capture-count* 20))
        (finish-output stream)
        (format t "~A frame ~D hp ~D~%" scene *capture-count* (hero-hp (game-hero g))) (finish-output)))
    (values g renderer)))

(let* ((g (new-game :intro nil :cells 256))
       (scenery (game-scenery g))
       (path (second sb-ext:*posix-argv*)))
  (with-open-file (out path :direction :output :if-exists :overwrite :element-type '(unsigned-byte 8))
    (leaf-gl::with-headless-renderer (renderer :width *capture-width* :height *capture-height* :samples 1)
      (loop for (id title x z theme) in +frontier-villages+
            do (setf g (arrive-for-capture g scenery x (+ z 12.0)))
               (multiple-value-setq (g renderer) (capture-range g renderer out :village 60)))
      ;; approach a hare at the western orchard's edge; its flee behavior is live.
      (setf g (arrive-for-capture g scenery -285.0 -95.0 1.5708))
      (multiple-value-setq (g renderer) (capture-range g renderer out :wildlife 60))
      ;; The local ink event begins when Poko enters the beacon's radius.
      (setf g (arrive-for-capture g scenery -286.0 -107.5 0.0))
      (multiple-value-setq (g renderer) (capture-range g renderer out :event 100))
      (multiple-value-setq (g renderer) (capture-range g renderer out :map 40)))))
(format t "Done: ~D frames~%" *capture-count*)
