;;;; gpu.lisp — small, boring wrappers over GL objects: programs, uniforms, textures, targets.
;;;; This is the impure edge: every function here talks to the driver.

(in-package :leaf-gl)

(defun gen-id (generator)
  (cffi:with-foreign-object (id :uint)
    (funcall generator 1 id)
    (cffi:mem-ref id :uint)))

(defun delete-id (deleter id)
  (cffi:with-foreign-object (p :uint) (setf (cffi:mem-ref p :uint) id) (funcall deleter 1 p)))

;;; --- Programs ----------------------------------------------------------------------------------

(defun numbered-source (source)
  (with-output-to-string (s)
    (loop for line in (uiop:split-string source :separator '(#\Newline)) for n from 1
          do (format s "~3D| ~A~%" n line))))

(defun gles-source (source)
  "GLSL ES 3 parity for Leaf shaders. Desktop shader definitions remain untouched."
  (let ((newline (position #\Newline source)))
    (format nil "#version 300 es~%precision highp float;~%precision highp int;~%~A" (subseq source (1+ newline)))))

(defun compile-stage (type source label)
  (when *gles* (setf source (gles-source source)))
  (let ((id (gl-create-shader type)))
    (cffi:with-foreign-string (text source)
      (cffi:with-foreign-object (pointer :pointer)
        (setf (cffi:mem-ref pointer :pointer) text)
        (gl-shader-source id 1 pointer (cffi:null-pointer))))
    (gl-compile-shader id)
    (cffi:with-foreign-object (status :int)
      (gl-get-shader-iv id +compile-status+ status)
      (unless (= 1 (cffi:mem-ref status :int))
        (cffi:with-foreign-object (log :char 8192)
          (gl-get-shader-info-log id 8192 (cffi:null-pointer) log)
          (error "~A failed to compile:~%~A~%~A" label (cffi:foreign-string-to-lisp log) (numbered-source source)))))
    id))

(defun link-program (spec)
  "SHADER-SPEC -> GL program id. Compile errors show the GLSL with line numbers."
  (let* ((name (shader-spec-name spec))
         (vs (compile-stage +vertex-shader+ (shader-spec-vertex spec) (format nil "~A vertex shader" name)))
         (fs (compile-stage +fragment-shader+ (shader-spec-fragment spec) (format nil "~A fragment shader" name)))
         (program (gl-create-program)))
    (gl-attach-shader program vs) (gl-attach-shader program fs)
    (gl-link-program program)
    (cffi:with-foreign-object (status :int)
      (gl-get-program-iv program +link-status+ status)
      (unless (= 1 (cffi:mem-ref status :int))
        (cffi:with-foreign-object (log :char 8192)
          (gl-get-program-info-log program 8192 (cffi:null-pointer) log)
          (error "~A failed to link: ~A" name (cffi:foreign-string-to-lisp log)))))
    (gl-delete-shader vs) (gl-delete-shader fs)
    program))

(defun uniform-name (keyword)
  "Same naming rule as the GLSL DSL: :view-proj => \"view_proj\"."
  (substitute #\_ #\- (string-downcase (symbol-name keyword))))

(defvar *uniform-location-cache* nil)

(defun set-uniform (program name value)
  "Set one uniform on the *currently used* PROGRAM. Unused uniforms are silently skipped."
  (let ((location (if *uniform-location-cache*
                     (let ((key (cons program name)))
                       (multiple-value-bind (v found) (gethash key *uniform-location-cache*)
                         (if found v (setf (gethash key *uniform-location-cache*) (gl-get-uniform-location program name)))))
                     (gl-get-uniform-location program name))))
    (unless (minusp location)
      (typecase value
        (single-float (gl-uniform-1f location value))
        (integer (gl-uniform-1i location value))
        (v2 (gl-uniform-2f location (v2-x value) (v2-y value)))
        (v3 (gl-uniform-3f location (v3-x value) (v3-y value) (v3-z value)))
        (v4 (gl-uniform-4f location (v4-x value) (v4-y value) (v4-z value) (v4-w value)))
        (mat4 (cffi:with-pointer-to-vector-data (p value) (gl-uniform-matrix-4fv location 1 0 p)))
        ((simple-array single-float (*))      ; an array of vec4
         (cffi:with-pointer-to-vector-data (p value) (gl-uniform-4fv location (floor (length value) 4) p)))
        (t (error "Cannot set uniform ~A to ~S" name value))))))

(defun set-uniforms (program &rest plist)
  "(set-uniforms id :time 1.5 :view-proj matrix ...) on the program that is in use."
  (loop for (key value) on plist by #'cddr do (set-uniform program (uniform-name key) value)))

(defvar *skin-submit-mode* (if (equal (uiop:getenv "LEAF_CPU_SKINNING") "1") :cpu :auto))
(defvar *bound-leaf-program* nil)
(defun skinned-program-name (name)
  (case name (:toon :skin-toon) (:shadow :skin-shadow) (:outline :skin-outline)))
(defun skin-programs-available-p (programs)
  (and (not (eq *skin-submit-mode* :cpu)) (pmap-has programs :skin-toon)))
(defun attach-skin-accelerator (programs)
  "Only publish the accelerated path if all three passes linked. Fall back
   to original baked geometry when a driver rejects one shader."
  (if (or (eq *skin-submit-mode* :cpu) (pmap-has programs :skin-toon))
      programs
      (let ((new nil) (specs (all-shaders)))
        (handler-case
            (progn
              (dolist (name '(:toon :shadow :outline))
                (let ((spec (skinning-shader-spec (pmap-get specs name))))
                  (unless spec (error "Missing GPU skin chunk"))
                  (push (cons (skinned-program-name name) (link-program spec)) new)))
              (reduce (lambda (p entry) (pmap-put p (car entry) (cdr entry))) new :initial-value programs))
          (error (e)
            (dolist (entry new) (gl-delete-program (cdr entry)))
            (format *error-output* "~&GPU skinning unavailable; retaining baked CPU poses: ~A~%" e)
            programs)))))
(defun use-program (programs name)
  (let ((id (or (and (skin-programs-available-p programs)
                     (skinned-program-name name)
                     (pmap-get programs (skinned-program-name name)))
                (pmap-get programs name))))
    (unless id (error "No such shader program: ~S" name))
    (gl-use-program id)
    (setf *bound-leaf-program* id)
    id))

(defun pack-v4s (v4s count)
  "PURE: list of V4 -> float array padded/truncated to COUNT vec4s (a GLSL vec4[COUNT])."
  (let ((a (make-array (* 4 count) :element-type 'single-float :initial-element 0f0)))
    (loop for v in v4s for i below count do (write-v4! a (* 4 i) v))
    a))

;;; --- Textures and render targets -----------------------------------------------------------------

(defun bind-texture-unit (unit texture)
  (gl-active-texture (+ +texture0+ unit))
  (gl-bind-texture +texture-2d+ texture))

(defun make-texture (width height internal format type &key (filter +linear+) data)
  (let ((texture (gen-id #'gl-gen-textures)))
    (gl-bind-texture +texture-2d+ texture)
    (gl-pixel-store-i +unpack-alignment+ 1)
    (if data
        (cffi:with-pointer-to-vector-data (p data) (gl-tex-image-2d +texture-2d+ 0 internal width height 0 format type p))
        (gl-tex-image-2d +texture-2d+ 0 internal width height 0 format type (cffi:null-pointer)))
    (gl-tex-parameter-i +texture-2d+ +texture-min-filter+ filter)
    (gl-tex-parameter-i +texture-2d+ +texture-mag-filter+ filter)
    (gl-tex-parameter-i +texture-2d+ +texture-wrap-s+ +clamp-to-edge+)
    (gl-tex-parameter-i +texture-2d+ +texture-wrap-t+ +clamp-to-edge+)
    texture))

(defun make-image-texture (width height bytes)
  "An RGBA8 texture from BYTES that repeats at its edges and is mipmapped: what a surface's maps are."
  (let ((texture (gen-id #'gl-gen-textures)))
    (gl-bind-texture +texture-2d+ texture)
    (gl-pixel-store-i +unpack-alignment+ 1)
    (cffi:with-pointer-to-vector-data (p bytes) (gl-tex-image-2d +texture-2d+ 0 +rgba8+ width height 0 +rgba+ +unsigned-byte+ p))
    (gl-generate-mipmap +texture-2d+)
    (gl-tex-parameter-i +texture-2d+ +texture-min-filter+ +linear-mipmap-linear+)
    (gl-tex-parameter-i +texture-2d+ +texture-mag-filter+ +linear+)
    (gl-tex-parameter-i +texture-2d+ +texture-wrap-s+ +repeat+)
    (gl-tex-parameter-i +texture-2d+ +texture-wrap-t+ +repeat+)
    texture))

(defun make-font-texture ()
  ;; Atlas cells are high-resolution antialiased glyph coverage. Generate
  ;; coverage mipmaps for small native HUD text and particles, rather than
  ;; sampling an arbitrary source texel on each window pixel.
  (let ((tex (make-texture +atlas-width+ +atlas-height+ +r8+ +red+ +unsigned-byte+ :filter +linear+ :data (make-font-atlas))))
    (gl-generate-mipmap +texture-2d+)
    (gl-tex-parameter-i +texture-2d+ +texture-min-filter+ +linear-mipmap-linear+)
    tex))

(define-record target
  "A framebuffer with what is attached to it (so it can be deleted again)."
  (fbo 0) (texture 0) (renderbuffers '()) (width 0) (height 0))

(defun verify-framebuffer (label)
  (let ((status (gl-check-framebuffer-status +framebuffer+)))
    (unless (= status +framebuffer-complete+) (error "Framebuffer ~A incomplete (0x~X)" label status))))

(defun make-color-target (width height &key (internal +rgba16f+) (format +rgba+) (type +gl-float+) (label "color"))
  (when (and *gles* (= internal +rgba16f+))
    (setf internal +rgba8+ type +unsigned-byte+))
  (let* ((texture (make-texture width height internal format type))
         (fbo (gen-id #'gl-gen-framebuffers)))
    (gl-bind-framebuffer +framebuffer+ fbo)
    (gl-framebuffer-texture-2d +framebuffer+ +color-attachment0+ +texture-2d+ texture 0)
    (verify-framebuffer label)
    (make-target :fbo fbo :texture texture :width width :height height)))

(defun allocate-renderbuffer (samples format width height)
  ;; A single-sample target must use ordinary storage, not multisample storage
  ;; (some drivers round a one-sample request up to four).
  (if (> samples 1)
      (gl-renderbuffer-storage-multisample +renderbuffer+ samples format width height)
      (gl-renderbuffer-storage +renderbuffer+ format width height)))
(defun make-scene-target (width height samples)
  "One sample renders directly to a sampled HDR texture, avoiding the old
   extra colour copy. Multisample targets keep separate renderbuffers."
  (if (= samples 1)
      (let* ((target (make-color-target width height :label "direct HDR scene"))
             (depth (gen-id #'gl-gen-renderbuffers)))
        (gl-bind-framebuffer +framebuffer+ (target-fbo target))
        (gl-bind-renderbuffer +renderbuffer+ depth)
        (allocate-renderbuffer 1 +depth-component24+ width height)
        (gl-framebuffer-renderbuffer +framebuffer+ +depth-attachment+ +renderbuffer+ depth)
        (verify-framebuffer "direct scene")
        (target-with target :renderbuffers (list depth)))
      (let ((fbo (gen-id #'gl-gen-framebuffers))
            (color (gen-id #'gl-gen-renderbuffers)) (depth (gen-id #'gl-gen-renderbuffers)))
        (gl-bind-framebuffer +framebuffer+ fbo)
        (gl-bind-renderbuffer +renderbuffer+ color)
        (allocate-renderbuffer samples +rgba16f+ width height)
        (gl-framebuffer-renderbuffer +framebuffer+ +color-attachment0+ +renderbuffer+ color)
        (gl-bind-renderbuffer +renderbuffer+ depth)
        (allocate-renderbuffer samples +depth-component24+ width height)
        (gl-framebuffer-renderbuffer +framebuffer+ +depth-attachment+ +renderbuffer+ depth)
        (verify-framebuffer "scene")
        (make-target :fbo fbo :renderbuffers (list color depth) :width width :height height))))

(defun make-interface-target (width height &optional (samples 4))
  "Separate multisampled LDR canvas: composite scene and UI before resolving.
   This anti-aliases vector strokes, circles, triangles and text edges even
   when the 3D scene itself is rendered with one sample."
  (let ((fbo (gen-id #'gl-gen-framebuffers)) (rb (gen-id #'gl-gen-renderbuffers)))
    (gl-bind-framebuffer +framebuffer+ fbo)
    (gl-bind-renderbuffer +renderbuffer+ rb)
    (allocate-renderbuffer samples +rgba8+ width height)
    (gl-framebuffer-renderbuffer +framebuffer+ +color-attachment0+ +renderbuffer+ rb)
    (verify-framebuffer "anti-aliased UI")
    (make-target :fbo fbo :renderbuffers (list rb) :width width :height height)))

(defun make-shadow-target (size)
  (let ((texture (make-texture size size +depth-component24+ +depth-component+ (if *gles* +unsigned-int+ +gl-float+) :filter +nearest+))
        (fbo (gen-id #'gl-gen-framebuffers)))
    (gl-bind-framebuffer +framebuffer+ fbo)
    (gl-framebuffer-texture-2d +framebuffer+ +depth-attachment+ +texture-2d+ texture 0)
    (if *gles*
        (cffi:with-foreign-object (mode :uint)
          (setf (cffi:mem-ref mode :uint) +gl-none+) (gl-draw-buffers 1 mode))
        (gl-draw-buffer +gl-none+))
    (gl-read-buffer +gl-none+)
    (verify-framebuffer "shadow")
    (make-target :fbo fbo :texture texture :width size :height size)))

(defun delete-target (target)
  (when target
    (delete-id #'gl-delete-framebuffers (target-fbo target))
    (unless (zerop (target-texture target)) (delete-id #'gl-delete-textures (target-texture target)))
    (dolist (rb (target-renderbuffers target)) (delete-id #'gl-delete-renderbuffers rb))))

(defun bind-target (target)
  (gl-bind-framebuffer +framebuffer+ (target-fbo target))
  (gl-viewport 0 0 (target-width target) (target-height target)))
