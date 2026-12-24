;;;; Original Leaf texture-spec bytes. Runtime loads them as ordinary RGB
;;;; pigment maps; no Lisp interpreter or extra dependency in the game.
(require :asdf)
(pushnew (uiop:ensure-directory-pathname (first (uiop:command-line-arguments))) asdf:*central-registry* :test #'equal)
(handler-bind ((style-warning #'muffle-warning)) (asdf:load-system :tanuki))
(in-package :tanuki)
(let ((specs (list +illustrated-plaster+ +illustrated-brick+ +illustrated-stone+
                   +illustrated-wood+ +illustrated-shingles+ +illustrated-thatch+
                   +road-earth-map+ +road-stone-map+ +road-straw-map+ +bark-albedo+ +illustrated-cloth+))
      (dir (uiop:ensure-directory-pathname (second (uiop:command-line-arguments)))))
  (ensure-directories-exist dir)
  (with-open-file (fixture (third (uiop:command-line-arguments)) :direction :output :if-exists :supersede)
    (format fixture "/* Original R39 texture-spec RGB bytes: size and FNV-1a. */~%static const PaintOracle paint_oracle[]={~%")
    (loop for spec in specs for i from 1
          for rgba = (leaf:render-texture-spec spec)
          for width = (leaf:texture-spec-width spec)
          for height = (leaf:texture-spec-height spec)
          for hash = #x811c9dc5 do
      (with-open-file (out (merge-pathnames (format nil "paint-~2,'0D.rgb" i) dir)
                           :direction :output :if-exists :supersede :element-type '(unsigned-byte 8))
        (loop for p from 0 below (length rgba) by 4 do
          (dotimes (c 3)
            (let ((v (aref rgba (+ p c))))
              (write-byte v out)
              (setf hash (ldb (byte 32 0) (* (logxor hash v) #x01000193)))))))
      (format fixture "{~D,~D,0x~8,'0XU},~%" width height hash))
    (format fixture "};~%")))
(uiop:quit 0)
