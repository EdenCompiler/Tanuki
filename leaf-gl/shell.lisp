;;;; shell.lisp — the thin imperative shell: open a window and run the game loop, or render
;;;; frames headlessly to PNG files. Everything the game does arrives as function arguments.

(in-package :leaf-gl)

(defun capture-window (path width height)
  "Write what has just been drawn to the window (before the buffers swap) to PATH as a PNG. A picture that cannot be written is
skipped: losing a photograph must never stop the game."
  (handler-case (write-png path (read-framebuffer-rgb 0 width height) width height)
    (error () nil)))

(defun run-windowed (&key init step view keymap (title "Leaf") (width 1280) (height 720) (hz 60) icon
                          (done-p (constantly nil)) (capture-mouse t) (profile (constantly :balanced)) (performance-meter (constantly nil)))
  "Open a window and run Leaf's generic loop with the OpenGL renderer as `present`.
INIT: () -> state   STEP: (state input dt) -> state   VIEW: (state) -> frame"
  (with-gl-float-traps-masked
    (let* ((context (open-window title width height :icon icon))
           (renderer (multiple-value-bind (w h) (context-size context) (make-gl-renderer w h :profile :balanced)))
           (key-codes (pmap-keys (keymap-keys keymap)))
           (captured nil) (current nil) (last-capture nil) (meter-start (glfw-get-time)) (meter-frames 0) (meter-fps 0.0))
      (unwind-protect
           (run-loop :hz hz :max-steps (max 5 (ceiling (* hz .25))) :init (lambda () (setf current (funcall init))) :step (lambda (state input dt) (setf current (funcall step state input dt))) :view view
                     :poll (lambda (previous)
                             (let* ((capture (if (functionp capture-mouse) (funcall capture-mouse current) capture-mouse))
                                    (next (input-step (or previous (initial-input keymap))
                                                      (context-poll context key-codes :capture-mouse capture) keymap))
                                    (clean (or (not capture) (not (eq capture last-capture)))))
                               (setf last-capture capture)
                               (if clean (input-with next :mouse-dx 0f0 :mouse-dy 0f0) next)))
                     :present (lambda (frame)
                                (multiple-value-bind (w h) (context-size context)
                                  (setf renderer (renderer-resize renderer w h)))
                                (setf renderer (renderer-set-profile renderer (if (functionp profile) (funcall profile current) profile)))
                                (let ((elapsed (- (glfw-get-time) meter-start)))
                                  (when (>= elapsed .5d0)
                                    (setf meter-fps (/ meter-frames elapsed) meter-frames 0 meter-start (glfw-get-time))))
                                (when (and (if (functionp performance-meter) (funcall performance-meter current) performance-meter) (> meter-fps 0))
                                  (setf frame (frame-with frame :ui
                                                         (append (frame-ui frame)
                                                                 (list (ui-round 1002 94 266 68 6 (v4 .12 .09 .16 .85))
                                                                       (ui-text 1020 100 1.6 (format nil "~,1F fps | ~,1F ms" meter-fps (/ 1000 meter-fps)) (v4 1 .91 .72 1))
                                                                       (ui-text 1011 119 1.2 (format nil "~D inst | ~D KiB upload" (getf (renderer-stats renderer) :visible-instances 0) (floor (getf (renderer-stats renderer) :upload-bytes 0) 1024)) (v4 .82 .81 .68 1))
                                                                       (ui-text 1011 134 1.1 (format nil "~DK tris | ~D culled" (floor (getf (renderer-stats renderer) :scene-triangles 0) 1000) (getf (renderer-stats renderer) :culled-opaque 0)) (v4 .82 .81 .68 1))
                                                                       (ui-text 1011 147 1.0 (format nil "CPU ~,1F ms submit" (getf (renderer-stats renderer) :cpu-submit-ms 0f0)) (v4 .82 .81 .68 1)))))))
                                (setf renderer (draw-frame renderer frame))
                                (incf meter-frames)
                                (let ((path (frame-capture frame)))
                                  (when (and path (not (equal path captured)))    ; a frame may ask for the same picture for many frames: take it once
                                    (setf captured path)
                                    (multiple-value-bind (w h) (context-size context) (capture-window path w h))))
                                (context-swap context))
                     :done-p (lambda (state) (or (context-should-close-p context) (funcall done-p state)))
                     :now #'glfw-get-time)
        (close-context context)))))

(defmacro with-headless-renderer ((var &key (width 1280) (height 720) (profile :quality) (samples nil)) &body body)
  "Run BODY with VAR bound to an offscreen renderer (no display needed)."
  `(with-gl-float-traps-masked
     (let* ((context (open-headless ,width ,height))
            (,var (make-gl-renderer ,width ,height :profile ,profile :samples (or ,samples (profile-samples ,profile)) :offscreen t)))
       (unwind-protect (progn ,@body) (close-context context)))))

(defun render-frame-to-png (path frame &key (width 1280) (height 720))
  "Render one FRAME in a headless context and write it to PATH as a PNG."
  (with-headless-renderer (renderer :width width :height height)
    (setf renderer (draw-frame renderer frame))
    (gl-finish)
    (write-png path (read-framebuffer-rgb (renderer-final-fbo renderer) width height) width height)))
