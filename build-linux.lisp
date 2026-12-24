;;;; build-linux.lisp — build the game as a standalone Linux executable.
;;;;
;;;;     sbcl --script build-linux.lisp [uncompressed] [clean]
;;;;
;;;; Run it on Linux (x86-64) with SBCL and CFFI installed. It writes dist/linux/:
;;;;     tanuki          the game (SBCL's runtime and the compiled game in one file, about 50 MB;
;;;;                     "compression enabled by default when supported)
;;;;     mods/           loaded at start-up; add your own folders here (see README.md)
;;;;     README.md
;;;; The executable needs no Lisp, but it uses the system's libglfw.so.3 and an OpenGL 3.3 driver
;;;; (Mesa or the vendor's). On Debian/Ubuntu: apt install libglfw3 libgl1.

(load (merge-pathnames "build-common.lisp" *load-truename*))

(build-game :platform :linux
            :root (directory-of *load-truename*)
            :executable-name "tanuki"
            :compress (unless (member "uncompressed" (rest sb-ext:*posix-argv*) :test #'string=) 19)
            :clean (member "clean" (rest sb-ext:*posix-argv*) :test #'string=)
            :notes '("Run it with ./dist/linux/tanuki  (--help lists the options)."
                     "It needs libglfw.so.3 and an OpenGL 3.3 driver installed on the machine."))
