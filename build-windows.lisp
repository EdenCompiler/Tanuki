;;;; build-windows.lisp — build the game as a standalone Windows executable.
;;;;
;;;;     sbcl --script build-windows.lisp [compress] [clean]
;;;;
;;;; Run it on Windows (64-bit SBCL with CFFI available, for example through Quicklisp). It writes
;;;; dist\windows\:
;;;;     tanuki.exe      the game (SBCL's runtime and the compiled game in one file)
;;;;     glfw3.dll       copied from the project folder, .\libs\ or .\libs\windows\ if it is there
;;;;     mods\           loaded at start-up; add your own folders here (see README.md)
;;;;     README.md
;;;; glfw3.dll is the 64-bit GLFW 3.3+ library (lib-vc2022 or lib-mingw-w64 from https://www.glfw.org/).
;;;; OpenGL itself comes from the graphics driver. Newer OpenGL functions are found through GLFW at
;;;; run time (see leaf-gl/ffi.lisp), since Windows' opengl32.dll only exports OpenGL 1.1.

(load (merge-pathnames "build-common.lisp" *load-truename*))

(build-game :platform :windows
            :root (directory-of *load-truename*)
            :executable-name "tanuki.exe"
            :libraries '("glfw3.dll")
            :compress (member "compress" (rest sb-ext:*posix-argv*) :test #'string=)
            :clean (member "clean" (rest sb-ext:*posix-argv*) :test #'string=)
            :notes '("Run it with dist\\windows\\tanuki.exe  (--help lists the options)."
                     "glfw3.dll must sit next to tanuki.exe, and the graphics driver must support OpenGL 3.3."))
