;;;; Generate the exact original loops used by the game, or a short medley.
(require :asdf)
(load (merge-pathnames "../load.lisp" *load-truename*))
(handler-bind ((style-warning #'muffle-warning)) (asdf:load-system :tanuki))
(in-package :tanuki)
(let* ((dir (uiop:ensure-directory-pathname (or (second sb-ext:*posix-argv*) "soundtrack/")))
       (medley-p (member "--medley" sb-ext:*posix-argv* :test #'equal))
       (ids '(:hollow :comma-marsh :ellipsis-dunes :footnote-peaks :quotation-wood :asterisk-barrens :moonpetal-orchard :amber-steppe :whitepine-tundra :lotus-fen)))
  (ensure-directories-exist (merge-pathnames "x" dir))
  (if medley-p
      (let* ((span (* 2 +score-music-rate+ 6)) (mix (make-array (* span (length ids)) :element-type '(signed-byte 16))))
        (loop for id in ids for k from 0 do
          (let ((pcm (sound-pcm (list :music id))))
            (format t "~&~A ~A ~,2Fs~%" id (music-title id) (/ (length pcm) (* 2.0 +score-music-rate+))) (finish-output)
            (dotimes (i span)
              (let ((fade (min 1.0 (/ i (* 2 +score-music-rate+ .25)) (/ (- span i) (* 2 +score-music-rate+ .25)))))
                (setf (aref mix (+ (* k span) i)) (round (* fade (aref pcm (mod i (length pcm))))))))))
        (write-pcm-wav (merge-pathnames "moon-chorus-medley.wav" dir) mix :channels 2 :rate +score-music-rate+))
      (progn
        (dolist (r +music-recipes+)
          (let ((id (first r)))
            (write-pcm-wav (merge-pathnames (format nil "~(~A~)-music.wav" id) dir) (sound-pcm (list :music id)) :channels 2 :rate +score-music-rate+)
            (write-pcm-wav (merge-pathnames (format nil "~(~A~)-ambience.wav" id) dir) (sound-pcm (list :ambience id)))))
        (dolist (id +sfx-keys+) (write-pcm-wav (merge-pathnames (format nil "~(~A~)-fx.wav" id) dir) (sound-pcm (list :sfx id)))))))
