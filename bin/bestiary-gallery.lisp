;;;; Native procedural-model gallery; no image assets.
(require :asdf)
(load (merge-pathnames "../load.lisp" *load-truename*))
(handler-bind ((style-warning #'muffle-warning)) (asdf:load-system :tanuki/play))
(in-package :tanuki)
(let* ((r (make-registry-with nil))
       (items (loop for spec in +beast-specs+
                    collect (let ((fn (symbol-function (seventh spec))) (stage (if (beast-boss-p spec) 2 1)))
                              (cons (second spec) (lambda (root) (funcall fn root 1.2 (make-foe-look :walk .3 :crouch .25) stage))))))
       (frame (lineup-frame items :columns 4 :gap 5.3 :distance 25.5 :look-y 1.05 :pitch .70 :turn .18
                           :meshes (registry-catalogue r) :surfaces (registry-surface-table r)))
       (path (or (second sb-ext:*posix-argv*) "bestiary.rgb")))
  (leaf-gl::with-headless-renderer (renderer :width 1280 :height 720 :profile :quality)
    (setf renderer (leaf-gl:draw-frame renderer frame))
    (leaf-gl::gl-finish)
    (with-open-file (s path :direction :output :if-exists :supersede :element-type '(unsigned-byte 8))
      (write-sequence (leaf-gl::read-framebuffer-rgb (leaf-gl::renderer-final-fbo renderer) 1280 720) s))))
