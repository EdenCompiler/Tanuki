;;;; Packages.
;;;;   :tanuki       the game itself (uses :leaf)
;;;;   :tanuki-api   what a mod may see (defined in modapi.lisp, after the game exists)
;;;;   :tanuki-mod   the package mod files are read into

(defpackage :tanuki
  (:use :cl :leaf)
  (:export #:play #:executable-main #:screenshot #:new-game #:game-step #:game-frame #:default-keymap #:load-mods
           #:game-with-mods #:perform-requests #:default-save-directory #:read-settings-file #:scan-saves
           #:snapshot-game #:restore-game #:write-text #:read-text #:write-text-file))
