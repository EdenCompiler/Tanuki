;;;; ffi.lisp — raw CFFI bindings. Nothing clever lives here: one line per C function.
;;;;
;;;; DEFINE-GL-FUNCTIONS is the little DSL that keeps each binding to a single line:
;;;;   (lisp-name "cName" return-type (arg type) ...)

(in-package :leaf-gl)

(defmacro define-c-functions (&body specs)
  "Plain bindings: the C library exports the symbol, CFFI looks it up by name (GLFW, EGL)."
  `(progn ,@(loop for (lisp-name c-name result . args) in specs
                  collect `(cffi:defcfun (,c-name ,lisp-name) ,result ,@args))))

;;; OpenGL itself is bound by DEFINE-GL-FUNCTIONS. On Linux the GL library exports every function by
;;; name, so it is the same one-line CFFI binding as above. On Windows opengl32.dll only exports
;;; OpenGL 1.1: everything newer must be asked of the driver once a context exists. So on Windows (or
;;; whenever the feature :LEAF-GL-PROC-LOADER is present, which is how Linux can test this path) each
;;; binding looks its function up through glfwGetProcAddress on first use and keeps the address in its
;;; own closure. GLsizeiptr is 64 bits on both platforms, hence :int64 and not :long (32 bits on Win64).
(defmacro define-gl-functions (&body specs)
  #-(or win32 windows leaf-gl-proc-loader)
  `(define-c-functions ,@specs)
  #+(or win32 windows leaf-gl-proc-loader)
  `(progn
     ,@(loop for (lisp-name c-name result . args) in specs
             collect `(let ((address nil))
                        (defun ,lisp-name ,(mapcar #'first args)
                          (cffi:foreign-funcall-pointer
                           (or address (setf address (gl-proc-address ,c-name))) ()
                           ,@(loop for (name type) in args append (list type name))
                           ,result))))))

(defvar *gles* nil)
(cffi:define-foreign-library libgl (:android "libGLESv3.so") (:unix (:or "libOpenGL.so.0" "libGL.so.1")) (:darwin (:framework "OpenGL")) (:windows "opengl32.dll"))
(cffi:define-foreign-library libglfw (:unix (:or "libglfw.so.3" "libglfw.so")) (:darwin "libglfw.3.dylib") (:windows "glfw3.dll"))
(cffi:define-foreign-library libegl (:android "libEGL.so") (:unix (:or "libEGL.so.1" "libEGL.so")))

(defmacro with-gl-float-traps-masked (&body body)
  "Mesa and GLFW routinely raise harmless FP exceptions that SBCL would turn into errors."
  #+sbcl `(sb-int:with-float-traps-masked (:invalid :divide-by-zero :overflow :inexact) ,@body)
  #-sbcl `(progn ,@body))

;;; --- OpenGL 3.3 core ---------------------------------------------------------------------
(define-gl-functions
  (gl-get-error "glGetError" :uint)
  (gl-get-string "glGetString" :pointer (name :uint))
  (gl-clear "glClear" :void (mask :uint))
  (gl-clear-color "glClearColor" :void (r :float) (g :float) (b :float) (a :float))
  (gl-enable "glEnable" :void (cap :uint))
  (gl-disable "glDisable" :void (cap :uint))
  (gl-blend-func "glBlendFunc" :void (src :uint) (dst :uint))
  (gl-depth-func "glDepthFunc" :void (func :uint))
  (gl-depth-mask "glDepthMask" :void (flag :uint8))
  (gl-cull-face "glCullFace" :void (mode :uint))
  (gl-viewport "glViewport" :void (x :int) (y :int) (w :int) (h :int))
  (gl-polygon-offset "glPolygonOffset" :void (factor :float) (units :float))
  (gl-gen-vertex-arrays "glGenVertexArrays" :void (n :int) (arrays :pointer))
  (gl-bind-vertex-array "glBindVertexArray" :void (array :uint))
  (gl-gen-buffers "glGenBuffers" :void (n :int) (buffers :pointer))
  (gl-bind-buffer "glBindBuffer" :void (target :uint) (buffer :uint))
  (gl-buffer-data "glBufferData" :void (target :uint) (size :int64) (data :pointer) (usage :uint))
  (gl-buffer-sub-data "glBufferSubData" :void (target :uint) (offset :int64) (size :int64) (data :pointer))
  (gl-enable-vertex-attrib-array "glEnableVertexAttribArray" :void (index :uint))
  (gl-vertex-attrib-pointer "glVertexAttribPointer" :void (index :uint) (size :int) (type :uint) (normalized :uint8) (stride :int) (offset :pointer))
  (gl-vertex-attrib-divisor "glVertexAttribDivisor" :void (index :uint) (divisor :uint))
  (gl-draw-elements-instanced "glDrawElementsInstanced" :void (mode :uint) (count :int) (type :uint) (indices :pointer) (instances :int))
  (gl-draw-arrays "glDrawArrays" :void (mode :uint) (first :int) (count :int))
  (gl-draw-arrays-instanced "glDrawArraysInstanced" :void (mode :uint) (first :int) (count :int) (instances :int))
  (gl-create-shader "glCreateShader" :uint (type :uint))
  (gl-shader-source "glShaderSource" :void (shader :uint) (count :int) (strings :pointer) (lengths :pointer))
  (gl-compile-shader "glCompileShader" :void (shader :uint))
  (gl-get-shader-iv "glGetShaderiv" :void (shader :uint) (pname :uint) (params :pointer))
  (gl-get-shader-info-log "glGetShaderInfoLog" :void (shader :uint) (max :int) (length :pointer) (log :pointer))
  (gl-delete-shader "glDeleteShader" :void (shader :uint))
  (gl-create-program "glCreateProgram" :uint)
  (gl-delete-program "glDeleteProgram" :void (program :uint))
  (gl-attach-shader "glAttachShader" :void (program :uint) (shader :uint))
  (gl-link-program "glLinkProgram" :void (program :uint))
  (gl-get-program-iv "glGetProgramiv" :void (program :uint) (pname :uint) (params :pointer))
  (gl-get-program-info-log "glGetProgramInfoLog" :void (program :uint) (max :int) (length :pointer) (log :pointer))
  (gl-use-program "glUseProgram" :void (program :uint))
  (gl-get-uniform-location "glGetUniformLocation" :int (program :uint) (name :string))
  (gl-uniform-1i "glUniform1i" :void (location :int) (v :int))
  (gl-uniform-1f "glUniform1f" :void (location :int) (v :float))
  (gl-uniform-2f "glUniform2f" :void (location :int) (a :float) (b :float))
  (gl-uniform-3f "glUniform3f" :void (location :int) (a :float) (b :float) (c :float))
  (gl-uniform-4f "glUniform4f" :void (location :int) (a :float) (b :float) (c :float) (d :float))
  (gl-uniform-4fv "glUniform4fv" :void (location :int) (count :int) (values :pointer))
  (gl-uniform-matrix-4fv "glUniformMatrix4fv" :void (location :int) (count :int) (transpose :uint8) (values :pointer))
  (gl-gen-textures "glGenTextures" :void (n :int) (textures :pointer))
  (gl-bind-texture "glBindTexture" :void (target :uint) (texture :uint))
  (gl-tex-image-2d "glTexImage2D" :void (target :uint) (level :int) (internal :int) (w :int) (h :int) (border :int) (format :uint) (type :uint) (data :pointer))
  (gl-tex-image-3d "glTexImage3D" :void (target :uint) (level :int) (internal :int) (w :int) (h :int) (d :int) (border :int) (format :uint) (type :uint) (data :pointer))
  (gl-tex-parameter-i "glTexParameteri" :void (target :uint) (pname :uint) (param :int))
  (gl-active-texture "glActiveTexture" :void (unit :uint))
  (gl-generate-mipmap "glGenerateMipmap" :void (target :uint))
  (gl-pixel-store-i "glPixelStorei" :void (pname :uint) (param :int))
  (gl-gen-framebuffers "glGenFramebuffers" :void (n :int) (ids :pointer))
  (gl-bind-framebuffer "glBindFramebuffer" :void (target :uint) (framebuffer :uint))
  (gl-get-integer-v "glGetIntegerv" :void (name :uint) (value :pointer))
  (gl-invalidate-framebuffer "glInvalidateFramebuffer" :void (target :uint) (count :int) (attachments :pointer))
  (gl-framebuffer-texture-2d "glFramebufferTexture2D" :void (target :uint) (attachment :uint) (textarget :uint) (texture :uint) (level :int))
  (gl-framebuffer-renderbuffer "glFramebufferRenderbuffer" :void (target :uint) (attachment :uint) (rbtarget :uint) (renderbuffer :uint))
  (gl-check-framebuffer-status "glCheckFramebufferStatus" :uint (target :uint))
  (gl-gen-renderbuffers "glGenRenderbuffers" :void (n :int) (ids :pointer))
  (gl-bind-renderbuffer "glBindRenderbuffer" :void (target :uint) (renderbuffer :uint))
  (gl-renderbuffer-storage "glRenderbufferStorage" :void (target :uint) (internal :uint) (w :int) (h :int))
  (gl-renderbuffer-storage-multisample "glRenderbufferStorageMultisample" :void (target :uint) (samples :int) (internal :uint) (w :int) (h :int))
  (gl-blit-framebuffer "glBlitFramebuffer" :void (sx0 :int) (sy0 :int) (sx1 :int) (sy1 :int) (dx0 :int) (dy0 :int) (dx1 :int) (dy1 :int) (mask :uint) (filter :uint))
  (gl-draw-buffer "glDrawBuffer" :void (mode :uint))
  (gl-draw-buffers "glDrawBuffers" :void (count :int) (modes :pointer))
  (gl-read-buffer "glReadBuffer" :void (mode :uint))
  (gl-read-pixels "glReadPixels" :void (x :int) (y :int) (w :int) (h :int) (format :uint) (type :uint) (data :pointer))
  (gl-delete-textures "glDeleteTextures" :void (n :int) (ids :pointer))
  (gl-delete-framebuffers "glDeleteFramebuffers" :void (n :int) (ids :pointer))
  (gl-delete-renderbuffers "glDeleteRenderbuffers" :void (n :int) (ids :pointer))
  (gl-delete-buffers "glDeleteBuffers" :void (n :int) (ids :pointer))
  (gl-delete-vertex-arrays "glDeleteVertexArrays" :void (n :int) (ids :pointer))
  (gl-finish "glFinish" :void))

;;; --- GLFW ----------------------------------------------------------------------------------
(define-c-functions
  (glfw-init "glfwInit" :int)
  (glfw-current-context "glfwGetCurrentContext" :pointer)
  (glfw-get-clipboard "glfwGetClipboardString" :pointer (window :pointer))
  (glfw-set-clipboard "glfwSetClipboardString" :void (window :pointer) (text :string))
  (glfw-terminate "glfwTerminate" :void)
  (glfw-window-hint "glfwWindowHint" :void (hint :int) (value :int))
  (glfw-create-window "glfwCreateWindow" :pointer (w :int) (h :int) (title :string) (monitor :pointer) (share :pointer))
  (glfw-make-context-current "glfwMakeContextCurrent" :void (window :pointer))
  (glfw-swap-interval "glfwSwapInterval" :void (interval :int))
  (glfw-window-should-close "glfwWindowShouldClose" :int (window :pointer))
  (glfw-set-window-should-close "glfwSetWindowShouldClose" :void (window :pointer) (value :int))
  (glfw-poll-events "glfwPollEvents" :void)
  (glfw-swap-buffers "glfwSwapBuffers" :void (window :pointer))
  (glfw-get-key "glfwGetKey" :int (window :pointer) (key :int))
  (glfw-get-mouse-button "glfwGetMouseButton" :int (window :pointer) (button :int))
  (glfw-get-cursor-pos "glfwGetCursorPos" :void (window :pointer) (x :pointer) (y :pointer))
  (glfw-set-input-mode "glfwSetInputMode" :void (window :pointer) (mode :int) (value :int))
  (glfw-get-window-size "glfwGetWindowSize" :void (window :pointer) (width :pointer) (height :pointer))
  (glfw-get-framebuffer-size "glfwGetFramebufferSize" :void (window :pointer) (w :pointer) (h :pointer))
  (glfw-destroy-window "glfwDestroyWindow" :void (window :pointer))
  (glfw-get-time "glfwGetTime" :double)
  (glfw-set-window-title "glfwSetWindowTitle" :void (window :pointer) (title :string))
  (glfw-set-window-icon "glfwSetWindowIcon" :void (window :pointer) (count :int) (images :pointer))
  (glfw-get-proc-address "glfwGetProcAddress" :pointer (name :string)))

#+(or win32 windows leaf-gl-proc-loader)
(defun gl-proc-address (name)
  "The driver's address for the OpenGL function NAME. Needs a current context (see OPEN-WINDOW)."
  (let ((address (glfw-get-proc-address name)))
    (when (cffi:null-pointer-p address) (error "The OpenGL driver does not provide ~A (OpenGL 3.3 needed)" name))
    address))

;;; --- EGL (headless contexts) -------------------------------------------------------------------
(define-c-functions
  (egl-get-platform-display "eglGetPlatformDisplay" :pointer (platform :uint) (native :pointer) (attribs :pointer))
  (egl-initialize "eglInitialize" :uint (display :pointer) (major :pointer) (minor :pointer))
  (egl-bind-api "eglBindAPI" :uint (api :uint))
  (egl-choose-config "eglChooseConfig" :uint (display :pointer) (attribs :pointer) (configs :pointer) (size :int) (count :pointer))
  (egl-create-context "eglCreateContext" :pointer (display :pointer) (config :pointer) (share :pointer) (attribs :pointer))
  (egl-make-current "eglMakeCurrent" :uint (display :pointer) (draw :pointer) (read :pointer) (context :pointer))
  (egl-destroy-context "eglDestroyContext" :uint (display :pointer) (context :pointer))
  (egl-terminate "eglTerminate" :uint (display :pointer))
  (egl-get-error "eglGetError" :int))

;;; --- The GL constants we use (named after their C spelling) ---------------------------------------
(defmacro define-gl-constants (&body pairs)
  `(progn ,@(loop for (name value) on pairs by #'cddr collect `(defconstant ,name ,value))))

(define-gl-constants
  +color-buffer-bit+ #x4000 +depth-buffer-bit+ #x100
  +depth-test+ #xB71 +cull-face+ #xB44 +blend+ #xBE2 +polygon-offset-fill+ #x8037 +multisample+ #x809D
  +front+ #x404 +back+ #x405 +lequal+ #x203 +less+ #x201
  +src-alpha+ #x302 +one-minus-src-alpha+ #x303 +one+ 1
  +array-buffer+ #x8892 +element-array-buffer+ #x8893 +static-draw+ #x88E4 +dynamic-draw+ #x88E8
  +gl-float+ #x1406 +unsigned-int+ #x1405 +unsigned-byte+ #x1401 +triangles+ 4 +triangle-strip+ 5
  +vertex-shader+ #x8B31 +fragment-shader+ #x8B30 +compile-status+ #x8B81 +link-status+ #x8B82
  +info-log-length+ #x8B84
  +texture-2d+ #xDE1 +texture0+ #x84C0 +texture-min-filter+ #x2801 +texture-mag-filter+ #x2800
  +texture-wrap-s+ #x2802 +texture-wrap-t+ #x2803 +linear+ #x2601 +nearest+ #x2600 +clamp-to-edge+ #x812F
  +repeat+ #x2901 +linear-mipmap-linear+ #x2703
  +rgba+ #x1908 +rgb+ #x1907 +red+ #x1903 +r8+ #x8229 +rgba8+ #x8058 +rgba16f+ #x881A
  +depth-component+ #x1902 +depth-component24+ #x81A6 +gl-none+ 0
  +framebuffer+ #x8D40 +read-framebuffer+ #x8CA8 +draw-framebuffer+ #x8CA9 +renderbuffer+ #x8D41
  +color-attachment0+ #x8CE0 +depth-attachment+ #x8D00 +framebuffer-complete+ #x8CD5
  +unpack-alignment+ #xCF5 +pack-alignment+ #xD05 +version+ #x1F02 +renderer-string+ #x1F01)

(defun gl-string (name)
  (let ((p (gl-get-string name))) (if (cffi:null-pointer-p p) "?" (cffi:foreign-string-to-lisp p))))

(defmacro check-gl-errors (label)
  "Development aid: signal if the GL error flag is set."
  `(let ((e (gl-get-error))) (unless (zerop e) (error "OpenGL error 0x~X at ~A" e ,label))))
