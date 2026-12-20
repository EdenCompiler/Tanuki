;;;; Native smoke test: an opaque white vector circle over black should resolve
;;;; into intermediate coverage pixels, even with a one-sample 3D scene.
(require :asdf)
(load (merge-pathnames "../load.lisp" *load-truename*))
(handler-bind ((style-warning #'muffle-warning)) (asdf:load-system :tanuki/play))
(in-package :tanuki)
(leaf-gl::with-headless-renderer (r :width 160 :height 90 :samples 1)
  (leaf-gl::bind-target (leaf-gl::renderer-interface r))
  (leaf-gl::gl-clear-color 0f0 0f0 0f0 1f0)
  (leaf-gl::gl-clear leaf-gl::+color-buffer-bit+)
  (leaf-gl::draw-ui r (make-frame :ui (list (ui-disc 640 360 200 (v4 1 1 1 1)))))
  (leaf-gl::resolve-interface r)
  (leaf-gl::gl-finish)
  (let* ((rgb (leaf-gl::read-framebuffer-rgb (leaf-gl::renderer-final-fbo r) 160 90))
         (partial (loop for i below (length rgb) by 3 for v = (aref rgb i) count (< 0 v 255)))
         (opaque (loop for i below (length rgb) by 3 count (= 255 (aref rgb i)))))
    (format t "UI 4x MSAA coverage: ~D partial edge pixels, ~D opaque pixels; GL error 0x~X~%"
            partial opaque (leaf-gl::gl-get-error))
    (assert (> partial 30)) (assert (> opaque 1000))))
