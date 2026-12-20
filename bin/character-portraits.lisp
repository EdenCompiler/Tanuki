;;;; Native model previews: sbcl --script bin/character-portraits.lisp output-directory/
(require :asdf)
(load (merge-pathnames "../load.lisp" *load-truename*))
(handler-bind ((style-warning #'muffle-warning)) (asdf:load-system :tanuki/play))
(in-package :tanuki)
(let ((dir (uiop:ensure-directory-pathname (second sb-ext:*posix-argv*))))
 (ensure-directories-exist (merge-pathnames "x" dir))
 (loop for (name turn pitch pose) in '(("front" 0.0 .08 :idle) ("three-quarter" .65 .13 :idle) ("side" 1.57 .1 :idle) ("cast" .65 .12 :cast) ("trot" .83 .15 :trot) ("hurt" .50 .12 :hurt) ("sit" 0.4 .15 :sit))
       do (leaf-gl:render-frame-to-png
           (merge-pathnames (format nil "~a.png" name) dir)
           (gallery-frame :names (list pose) :columns 1 :distance 3.35 :gap 2.0 :pitch pitch :turn turn :look-y .62)
           :width 900 :height 720))
 (screenshot (new-game :intro nil) (merge-pathnames "gameplay.png" dir)))
