;;;; context.lisp — getting a GL context: an interactive GLFW window, or a headless EGL one.
;;;;
;;;; A GL-CONTEXT is an immutable description of "where we draw". The functions that act on
;;;; it are the impure shell of the program (they open windows, poll devices); the data they
;;;; return is passed on as ordinary values.

(in-package :leaf-gl)

(define-record gl-context (:export t)
  (kind :window) (handle nil) (display nil) (width 1280 :type fixnum) (height 720 :type fixnum))

(defun ints->foreign (values)
  (let ((p (cffi:foreign-alloc :int :count (length values))))
    (loop for v in values for i from 0 do (setf (cffi:mem-aref p :int i) v))
    p))

;;; --- Interactive window (GLFW) ---------------------------------------------------------------
(cffi:defcstruct glfw-image
  (width :int) (height :int) (pixels :pointer))

(defun set-context-window-icon (window icon)
  "ICON is (width height immutable RGBA8 vector); GLFW copies the pixels."
  (destructuring-bind (w h bytes) icon
    (when (and (plusp w) (plusp h) (= (length bytes) (* w h 4)))
      (cffi:with-foreign-object (image '(:struct glfw-image))
        (cffi:with-pointer-to-vector-data (pixels bytes)
          (setf (cffi:foreign-slot-value image '(:struct glfw-image) 'width) w
                (cffi:foreign-slot-value image '(:struct glfw-image) 'height) h
                (cffi:foreign-slot-value image '(:struct glfw-image) 'pixels) pixels)
          (glfw-set-window-icon window 1 image))))))

(defun open-window (title width height &key (samples 0) (vsync t) icon)
  "Open a GLFW window with an OpenGL 3.3 core context, current on this thread."
  (cffi:load-foreign-library 'libgl) (cffi:load-foreign-library 'libglfw)
  (unless (= 1 (glfw-init)) (error "glfwInit failed (is a display available?)"))
  (glfw-window-hint #x00022002 3) (glfw-window-hint #x00022003 3)          ; version 3.3
  (glfw-window-hint #x00022008 #x00032001)                                  ; core profile
  (glfw-window-hint #x00022006 1)                                           ; forward compatible (macOS)
  (glfw-window-hint #x0002100D samples)
  (let ((window (glfw-create-window width height title (cffi:null-pointer) (cffi:null-pointer))))
    (when (cffi:null-pointer-p window) (glfw-terminate) (error "glfwCreateWindow failed: OpenGL 3.3 core unavailable?"))
    (when icon (ignore-errors (set-context-window-icon window icon)))
    (glfw-make-context-current window)
    (glfw-swap-interval (if vsync 1 0))
    (make-gl-context :kind :window :handle window :width width :height height)))

;;; --- Headless (EGL, no display needed): CI, screenshots, servers ---------------------------------
(defun open-headless (&optional (width 1280) (height 720))
  "A surfaceless OpenGL 3.3 core context via EGL. Render into FBOs and read pixels back."
  (cffi:load-foreign-library 'libgl) (cffi:load-foreign-library 'libegl)
  (let ((display (egl-get-platform-display #x31DD (cffi:null-pointer) (cffi:null-pointer)))) ; EGL_PLATFORM_SURFACELESS_MESA
    (when (cffi:null-pointer-p display) (error "EGL surfaceless display unavailable (error 0x~X)" (egl-get-error)))
    (cffi:with-foreign-objects ((major :int) (minor :int) (config :pointer) (count :int))
      (unless (= 1 (egl-initialize display major minor)) (error "eglInitialize failed"))
      (egl-bind-api #x30A2)                                                   ; EGL_OPENGL_API
      (egl-choose-config display (ints->foreign '(#x3033 1 #x3038)) config 1 count)
      (let ((context (egl-create-context display (cffi:mem-ref config :pointer) (cffi:null-pointer)
                                         (ints->foreign '(#x3098 3 #x30FB 3 #x30FD 1 #x3038)))))
        (when (cffi:null-pointer-p context) (error "eglCreateContext failed (error 0x~X)" (egl-get-error)))
        (egl-make-current display (cffi:null-pointer) (cffi:null-pointer) context)
        (make-gl-context :kind :headless :handle context :display display :width width :height height)))))

(defun close-context (context)
  (ecase (gl-context-kind context)
    (:window (glfw-destroy-window (gl-context-handle context)) (glfw-terminate))
    (:headless (egl-make-current (gl-context-display context) (cffi:null-pointer) (cffi:null-pointer) (cffi:null-pointer))
     (egl-destroy-context (gl-context-display context) (gl-context-handle context))
     (egl-terminate (gl-context-display context)))))

(defun context-swap (context)
  (when (eq (gl-context-kind context) :window) (glfw-swap-buffers (gl-context-handle context))))

(defun context-should-close-p (context)
  (and (eq (gl-context-kind context) :window) (= 1 (glfw-window-should-close (gl-context-handle context)))))

(defun context-size (context)
  "Framebuffer size in pixels: (values width height)."
  (if (eq (gl-context-kind context) :window)
      (cffi:with-foreign-objects ((w :int) (h :int))
        (glfw-get-framebuffer-size (gl-context-handle context) w h)
        (values (cffi:mem-ref w :int) (cffi:mem-ref h :int)))
      (values (gl-context-width context) (gl-context-height context))))

(defun virtual-pointer (x y width height)
  "Invert UI-TRANSFORM in logical window points, including letterboxing and HiDPI."
  (let ((scale (max 0.0001 (min (/ width 1280.0) (/ height 720.0)))))
    (values (float (/ (- x (* 0.5 (- width (* 1280 scale)))) scale) 1f0)
            (float (/ (- y (* 0.5 (- height (* 720 scale)))) scale) 1f0))))

(defun context-poll (context key-codes &key (capture-mouse t))
  "Pump events; an ordinary cursor uses virtual UI coordinates. Captured mouse
   remains in native cursor coordinates for camera deltas."
  (let ((window (gl-context-handle context)))
    (glfw-poll-events)
    (glfw-set-input-mode window #x00033001 (if capture-mouse #x00034003 #x00034001))
    (cffi:with-foreign-objects ((x :double) (y :double) (w :int) (h :int))
      (glfw-get-cursor-pos window x y)
      (glfw-get-window-size window w h)
      (multiple-value-bind (cx cy)
          (if capture-mouse
              (values (float (cffi:mem-ref x :double) 1f0) (float (cffi:mem-ref y :double) 1f0))
              (virtual-pointer (cffi:mem-ref x :double) (cffi:mem-ref y :double)
                               (cffi:mem-ref w :int) (cffi:mem-ref h :int)))
        (make-raw-input
         :keys (remove-if-not (lambda (code)
                                (if (>= code +mouse-base+)
                                    (and (not capture-mouse) (= 1 (glfw-get-mouse-button window (- code +mouse-base+))))
                                    (= 1 (glfw-get-key window code)))) key-codes)
         :cursor-x cx :cursor-y cy)))))


(defun clipboard-text (&optional (limit 8192))
  "Read the current window's clipboard, capped before copying foreign bytes."
  (let* ((window (glfw-current-context))
         (ptr (unless (cffi:null-pointer-p window) (glfw-get-clipboard window))))
    (when (and ptr (not (cffi:null-pointer-p ptr)))
      (let ((n (loop for i from 0 to limit
                     when (zerop (cffi:mem-aref ptr :unsigned-char i)) return i)))
        (when n (cffi:foreign-string-to-lisp ptr :count n :encoding :utf-8))))))

(defun set-clipboard-text (text)
  (let ((window (glfw-current-context)))
    (when (cffi:null-pointer-p window) (error "No interactive window."))
    (glfw-set-clipboard window text))
  text)
