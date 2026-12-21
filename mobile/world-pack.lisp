(in-package :tanuki)
;;; The stock valley is baked by the same game engine on the build computer.
;;; The world simulation, villages, wildlife, combat and saves remain live.
;;; Only unchanging terrain and initial scenery buffers are loaded from disk.
(defun mobile-pack-read (path registry)
  (with-open-file (in path :element-type '(unsigned-byte 8))
    (unless (= (leaf::cache-u32 in) #x3157564c) (error "Invalid valley packet"))
    (let* ((meta (leaf::cache-text in))
           (meshes (make-array (leaf::cache-u32 in)))
           (data (make-array 0))
           (surfaces (registry-surface-table registry)))
      (dotimes (i (length meshes)) (setf (aref meshes i) (leaf::cache-read-mesh in)))
      (setf data (make-array (leaf::cache-u32 in)))
      (dotimes (i (length data))
        (setf (aref data i) (leaf::cache-vector in (make-array (leaf::cache-u32 in) :element-type 'single-float) t)))
      (let ((batches (make-array (length (getf meta :batches)))))
        (loop for (key mesh material surface data-index count outline) in (getf meta :batches)
              for i from 0 do
          (setf (aref batches i)
                (make-batch :key key :mesh (aref meshes mesh) :material material
                            :surface (when surface (pmap-get surfaces surface))
                            :data (aref data data-index) :count count :outline outline)))
        (flet ((batch-list (ids) (mapcar (lambda (i) (aref batches i)) ids)))
          (let* ((size (getf meta :size)) (cells (getf meta :cells))
                 (mesh (aref meshes (getf meta :terrain)))
                 (height (mesh-height-sampler mesh size cells))
                 (physics (lambda (x z) (max (+ (funcall height x z) (roadbed-height-offset x z))
                                              (or (ruin-floor-level-at x z) most-negative-single-float))))
                 (terrain (make-terrain :size size :mesh mesh :visual-height-fn height :height-fn physics
                                        :sites (loop for (x z radius ramp h) in (getf meta :sites)
                                                    collect (make-site :x x :z z :radius radius :ramp ramp :height h))
                                        :regions (registry-regions registry) :render-tiles (batch-list (getf meta :tiles))))
                 (scenery (make-scenery :batches (batch-list (getf meta :scenery))
                                        :colliders (getf meta :colliders) :natural-colliders (getf meta :natural)
                                        :chunks (loop for (key a b c) in (getf meta :chunks)
                                                      collect (list key (batch-list a) (batch-list b) (batch-list c))))))
            (list registry terrain scenery (pack-circles (scenery-colliders scenery))
                  (coerce (getf meta :chart) 'simple-vector))))))))
(defvar *mobile-template* nil)
(defvar *unbaked-world-template* (symbol-function 'world-template))
(defun mobile-world-template (mods cells)
  (if mods (funcall *unbaked-world-template* mods cells)
      (or *mobile-template*
          (setf *mobile-template*
                (mobile-pack-read
                 (merge-pathnames "leaf-app/valley.bin" (uiop:ensure-directory-pathname (uiop:getenv "HOME")))
                 (base-mod-registry))))))
(when (member :leaf-mobile-build *features*)
  (setf (symbol-function 'world-template) #'mobile-world-template))

;;; Older portable modules generated symbol names via printer settings;
;;; normalize baked geometry identifiers across ECL and SBCL.
(defun canonical-mobile-model-keys ()
  (setf leaf::+limb-keys+
        (mapcar (lambda (f) (cons (car f) (map 'vector
          (lambda (a) (intern (format nil "~A-~,1F" (symbol-name (car f)) a) :keyword))
          leaf:+limb-aspects+))) leaf:+limb-families+)
        leaf::+muscle-limb-keys+
        (mapcar (lambda (f) (cons (car f) (map 'vector
          (lambda (a) (intern (format nil "MUSCLE-~A-~,1F" (symbol-name (car f)) a) :keyword))
          leaf:+limb-aspects+))) leaf:+limb-families+)))
(when (member :leaf-mobile-build *features*) (canonical-mobile-model-keys))
(defun quad-body-key (species) (intern (format nil "ANATOMY-QUAD-~A" (symbol-name species)) :keyword))
(defun serpent-hero-body-key (mode index) (intern (format nil "SERPENT-TAIL-~A-~D" (symbol-name mode) index) :keyword))
(defun resident-head-key (species &optional low) (intern (format nil "NPC-HEAD-~A~A" (symbol-name species) (if low "-LOW" "")) :keyword))
(defun architect-key (kind token) (intern (format nil "ARCHITECT-~A-~A" (symbol-name kind) (symbol-name token)) :keyword))
