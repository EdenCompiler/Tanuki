;;;; Rebuild the embedded RLE atlas using developer-supplied licensed fonts.
;;;; The shipped font data is untouched unless explicitly running this tool.
(load (merge-pathnames "common.lisp" *load-truename*))
(in-package :leaf-tools)
(defun build-font (nunito caveat output)
  (unless (every #'probe-file (list nunito caveat)) (fail "Provide Nunito and Caveat TTF files"))
  (let ((atlas (make-array (* 1024 1024) :element-type '(unsigned-byte 8) :initial-element 0))
        (chars (concatenate 'string (map 'string #'code-char (loop for i from 32 below 127 collect i)) "ÁÀÂÃÉÊÍÓÔÕÚÜÇáàâãéêíóôõúüçºª°’“”")))
    (uiop:with-temporary-file (:pathname raw :type "gray" :keep t)
      (unwind-protect
        (loop for font in (list nunito caveat) for bank from 0 do
          (loop for c across chars for i from 0 unless (char= c #\Space) do
            (let* ((extra (>= i 95)) (slot (if extra (- i 95) i)) (x (* 64 (mod slot 16)))
                   (y (* 64 (+ (if extra (+ 12 (* bank 2)) (* bank 6)) (floor slot 16))))
                   (w (if (zerop bank) 47 51)))
              ;; Render the glyph into an antialiased, centered 64px tile.
              (run "magick" "-background" "black" "-fill" "white" "-font" font "-pointsize" (if extra "62" "72")
                   (format nil "label:~A" (case c (#\\ "\\\\") (#\% "%%") (#\@ "\\@") (otherwise (string c)))) "-resize" (format nil "~Dx64>" w)
                   "-gravity" "center" "-extent" "64x64" "-colorspace" "Gray" "-depth" "8" (format nil "GRAY:~A" raw))
              (let ((data (read-bytes raw)))
                (unless (= (length data) 4096) (fail "Unexpected glyph buffer"))
                (dotimes (row 64) (replace atlas data :start1 (+ x (* 1024 (+ y row))) :start2 (* 64 row) :end2 (* 64 (1+ row))))))))
        (delete-file raw)))
    (loop for y from 320 below 384 do (fill atlas 255 :start (+ (* y 1024) 960) :end (* (1+ y) 1024)))
    (ensure-directories-exist output)
    (with-open-file (s output :direction :output :if-exists :supersede)
      (format s ";;;; Generated Nunito and Caveat atlas; see docs/FONT-LICENSE-*.txt.~%(in-package :leaf-gl)~%(defparameter *storybook-font-rle* #(~%")
      (loop with runs = 0 for start = 0 then end while (< start (length atlas))
            for v = (aref atlas start) for end = (or (position-if-not (lambda (x) (= x v)) atlas :start (1+ start)) (length atlas))
            do (format s "~D ~D " (- end start) v) (when (zerop (mod (incf runs) 14)) (terpri s)))
      (format s "~%))~%"))))
(main (lambda () (let ((a (args))) (build-font (or (option "--nunito" a) "/usr/share/fonts/truetype/artifacts/nunito/Nunito_700Bold.ttf") (or (option "--caveat" a) "/usr/share/fonts/truetype/artifacts/caveat/Caveat_700Bold.ttf") (or (option "--output" a) (merge-pathnames "leaf-gl/font-data.lisp" root))))))
