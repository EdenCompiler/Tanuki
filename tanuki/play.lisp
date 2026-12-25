;;;; play.lisp — the only game file that knows about the renderer: wires the game's pure
;;;; functions into leaf-gl's window loop, and renders screenshots headlessly.

(in-package :tanuki)

(defparameter *default-mods-directory*
  (merge-pathnames "mods/" (asdf:system-source-directory :tanuki)))

(defun report-mod-problems (problems)
  (dolist (p problems) (format *error-output* "~&[mods] skipped ~A: ~A~%" (car p) (cdr p))))

(defun game-window-icon (directory)
  ;; Generated from assets/tanuki-icon.svg. Missing assets or a compositor
  ;; that does not support custom window icons cannot prevent game startup.
  (ignore-errors
    (with-open-file (in (merge-pathnames "assets/tanuki-icon.rgba" directory)
                       :element-type '(unsigned-byte 8))
      (let ((pixels (make-array (* 64 64 4) :element-type '(unsigned-byte 8))))
        (when (= (read-sequence pixels in) (length pixels))
          (list 64 64 pixels))))))

(defun play (&key (mods-directory *default-mods-directory*) (save-directory (default-save-directory))
                  (width 1280) (height 720) capture-mouse graphics
                  (asset-root (asdf:system-source-directory :tanuki)))
  "Open a window and play, starting at the title screen. Mods in MODS-DIRECTORY are loaded first; saves and
settings live in SAVE-DIRECTORY. Mouse look is off by default (arrow keys turn the camera); pass
:capture-mouse t to steer with the mouse.

This is where the pure game meets the disk: after every step the requests the game left in its outbox
(save, load, remember the settings) are carried out by PERFORM-REQUESTS, and the game says when to quit."
  (multiple-value-bind (mods problems) (if mods-directory (load-mods mods-directory) (values '() '()))
    (report-mod-problems problems)
    (let ((*game-audio* nil)
          (*spell-clipboard-read* #'leaf-gl:clipboard-text)
          (*spell-clipboard-write* #'leaf-gl:set-clipboard-text))
      (unwind-protect
          (leaf-gl:run-windowed :init (lambda ()
                                  (perform-requests (game-request (new-game :mods mods :title t :settings (let ((s (read-settings-file save-directory)))
                                                                    (if graphics (settings-with s :graphics graphics) s)))
                                                                  '(:scan))
                                                    save-directory :mods-directory mods-directory))
                          :step (lambda (game input dt)
                                  (game-audio-sync game (perform-requests (game-step game input dt) save-directory :mods-directory mods-directory)))
                          :done-p #'game-quit
                          :view #'game-frame :profile (lambda (g) (settings-graphics (game-settings g)))
                          :performance-meter (lambda (g) (settings-performance-meter (game-settings g))) :keymap (default-keymap)
                          :title (public-game-label) :width width :height height
                          :icon (game-window-icon asset-root)
                          :capture-mouse (lambda (g) (and capture-mouse (eq (game-mode g) :explore))))
        (r32-stop-streaming)
        (game-audio-close)))))

;;; --- Standalone builds -------------------------------------------------------------------------------------------------

(defun executable-directory ()
  "The folder the running executable lives in (where its mods/ folder is expected)."
  (uiop:pathname-directory-pathname (sb-ext:native-pathname sb-ext:*runtime-pathname*)))

(defun parse-executable-arguments (args)
  "PURE: command-line ARGS -> mods directory, help, saves directory, graphics, version.
Unknown arguments are an error."
  (let ((mods :default) (help nil) (saves :default) (graphics nil) (version nil))
    (loop while args
          do (let ((arg (pop args)))
               (cond ((member arg '("--help" "-h") :test #'string=) (setf help t))
                     ((string= arg "--version") (setf version t))
                     ((string= arg "--no-mods") (setf mods nil))
                     ((string= arg "--low-end") (setf graphics :low-end))
                     ((string= arg "--mods")
                      (unless args (error "--mods needs a folder"))
                      (setf mods (uiop:ensure-directory-pathname (pop args))))
                     ((string= arg "--saves")
                      (unless args (error "--saves needs a folder"))
                      (setf saves (uiop:ensure-directory-pathname (pop args))))
                     (t (error "unknown argument ~S (try --help)" arg)))))
    (values mods help saves graphics version)))

(defparameter +executable-usage+
  (format nil "~A~%  tanuki [--mods FOLDER] [--no-mods] [--saves FOLDER] [--low-end] [--help] [--version]~%Mods are read from the mods folder next to the program unless told otherwise.~%Saves and settings are kept in your user data folder unless --saves says otherwise.~%--low-end starts at 960x540 with the Low-end graphics preset.~%--version prints the public release version without opening a window."
          (public-game-label)))

(defun executable-main ()
  "The entry point of a standalone build (see build-linux.lisp and build-windows.lisp): read the
command line, play, and turn any error into a message and a failing exit code."
  (sb-ext:disable-debugger)
  (let ((native (merge-pathnames "libleaf_kernels.so" (executable-directory))))
    (when (probe-file native) (leaf-gl::enable-native-kernels native)))
  (handler-case
      (multiple-value-bind (mods help saves graphics version) (parse-executable-arguments (rest sb-ext:*posix-argv*))
        (cond (help (write-line +executable-usage+))
              (version (write-line (public-game-label)))
              (t (play :mods-directory (if (eq mods :default) (merge-pathnames "mods/" (executable-directory)) mods)
                       :save-directory (if (eq saves :default) (default-save-directory) saves)
                       :graphics graphics :asset-root (executable-directory) :width (if graphics 960 1280) :height (if graphics 540 720))))
        (finish-output)
        (sb-ext:exit :code 0))
    (error (condition)
      (format *error-output* "~&tanuki: ~A~%" condition)
      (finish-output *error-output*)
      (sb-ext:exit :code 1 :abort t))))

(defun screenshot (game path &key (width 1280) (height 720))
  "Render one game state to a PNG."
  (leaf-gl:render-frame-to-png path (game-frame game) :width width :height height))
