;;;; leaf-gl.asd — the OpenGL backend for Leaf. This is the only system that touches CFFI.
;;;; It consumes immutable FRAMEs (see leaf/frame.lisp) and nothing else from the engine.

(asdf:defsystem :leaf-gl
  :description "Leaf renderer: OpenGL 3.3 core via CFFI, GLFW window or headless EGL"
  :author "Tanuki project"
  :license "MIT"
  :version "0.7.0"
  :depends-on (:leaf :cffi)
  :serial t
  :pathname "leaf-gl/"
  :components ((:file "package")
               (:file "ffi")
               (:file "native-kernels")        ; raw bindings: GL, GLFW, EGL
               (:file "context")    ; windows (GLFW) and headless contexts (EGL)
               (:file "png")        ; PNG writer + framebuffer readback
               (:file "font-data") (:file "font")       ; native antialiased generated atlas
               (:file "shaders")    ; base shader DSL
               (:file "ink-shaders") ; procedural seal and translucent magic materials
               (:file "gpu")        ; programs, uniforms, textures, render targets
               (:file "visibility") (:file "renderer")   ; DRAW-FRAME
               (:file "shell")))    ; run-windowed / render-to-png
