;;;; Native gameplay capture. Usage: sbcl --script bin/cultures-capture.lisp RGB-PIPE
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
    (:village (cond ((< frame 13) (list #\w)) ((< frame 22) nil) ((< frame 39) (list 263)) (t nil)))
    (:talk (if (= frame 21) (list 257) nil))
    (:magic (if (= frame 0) (list #\1) nil))
    (:still nil)))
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

(defun go-talk (g scenery nid)
  "Position the camera for this demonstration, then use the ordinary interact key."
  (let* ((e (find nid (world-of-kind (game-world g) :frontier-folk) :key (lambda (e) (entity-prop e :npc))))
         (p (entity-pos e))
         (g (arrive-for-capture g scenery (v3-x p) (+ (v3-z p) 1.3))))
    (let ((talk (tap g *capture-keys* 257)))
      (assert (eq (getf (game-scene talk) :npc) nid) () "Expected ~S, got ~S" nid (getf (game-scene talk) :npc))
      talk)))

(defun end-conversation (g)
  (if (eq (game-mode g) :talk) (tap g *capture-keys* 256) g))

(let* ((g (new-game :intro nil :cells 256 :settings (make-settings :dialogue-speed :instant))) (scenery (game-scenery g))
       (path (second sb-ext:*posix-argv*)))
  (with-open-file (out path :direction :output :if-exists :overwrite :element-type '(unsigned-byte 8))
    (leaf-gl::with-headless-renderer (renderer :width *capture-width* :height *capture-height* :samples 1)
      ;; 0..10s: four distinct cultures/settlements, using live input and schedules.
      (loop for (id title x z theme) in +frontier-villages+
            do (setf g (arrive-for-capture g scenery x (+ z 12.0)))
               (multiple-value-setq (g renderer) (capture-range g renderer out :village 40)))
      ;; 10..13s: interact with a wary human. The second line explains their fear.
      (setf g (go-talk g scenery :sunreed-keeper))
      (assert (eq (game-mode g) :talk))
      (multiple-value-setq (g renderer) (capture-range g renderer out :talk 60))
      (setf g (end-conversation g))
      ;; 13..15s: real Glyphcraft quick-cast, a harmless speaking spell.
      (setf g (game-with g :mode :explore :scene '()
                          :world (book-put (game-world g) 1 '(:open :say 7 :close))))
      (multiple-value-setq (g renderer) (capture-range g renderer out :magic 30))
      (format t "Sunreed after greeting and public spell: ~D~%" (village-reputation (game-world g) :sunreed))
      ;; Earn trust honestly: pick up their lost lore, tell the courier, and
      ;; introduce Poko to the forager. These are the real conversation effects.
      (let ((f (find :sunreed-tale (world-of-kind (game-world g) :fragment) :key (lambda (e) (entity-prop e :frag)))))
        (when f (let ((p (entity-pos f)))
                  (setf g (idle (arrive-for-capture g scenery (v3-x p) (v3-z p)) *capture-keys* 0.17 0.016)))))
      (dolist (id '(:sunreed-courier :sunreed-forager))
        (setf g (end-conversation (go-talk g scenery id)))
        (when (eq (game-mode g) :shop) (setf g (tap g *capture-keys* 256))))
      (format t "Sunreed after returned lore and introductions: ~D~%" (village-reputation (game-world g) :sunreed))
      ;; 15..17s: the actual merchant now opens the shop at the earned standing.
      (setf g (end-conversation (go-talk g scenery :sunreed-keeper)))
      (assert (eq (game-mode g) :shop))
      (multiple-value-setq (g renderer) (capture-range g renderer out :still 30))
      ;; 17..20s: reputation panel, displaying all four independently.
      (setf g (tap g *capture-keys* 256))
      (setf g (tap g *capture-keys* #\j))
      (setf g (tap g *capture-keys* 263))
      (assert (= (game-tab g) 5))
      (multiple-value-setq (g renderer) (capture-range g renderer out :still 40)))))
(format t "Done: ~D frames~%" *capture-count*)
