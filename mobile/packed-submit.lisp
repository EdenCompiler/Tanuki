;;;; R19 retained dispatch buffers. Compatible with every existing GL3
;;;; material and transparent ordering. Opaque groups share a uniform value.
(in-package :leaf-gl)
(defvar *r19-dispatch-context* nil)
(defvar *r19-dispatch-pointers* nil)
(defvar *r19-draw-commands* (make-array 1024 :element-type '(unsigned-byte 32)))
(defvar *r19-draw-params* (make-array 256 :element-type 'single-float))
(defvar *r19-submitted-draws* 0)
(defvar *r19-submit-groups* 0)
(defun r19-dispatch-available-p ()
  (and *gles* (fboundp 'r33-native-submit)
       (not (uiop:getenv "LEAF_DISABLE_PACKED_SUBMIT"))
       (progn
         (unless (eq *r19-dispatch-context* *uniform-location-cache*)
           (setf *r19-dispatch-context* *uniform-location-cache*
                 *r19-dispatch-pointers*
                 (ignore-errors
                   (let ((pointers (mapcar #'cffi:foreign-symbol-pointer
                       '("glBindVertexArray" "glDrawElementsInstanced" "glUniform1f"))))
                     (unless (some #'cffi:null-pointer-p pointers) pointers)))))
         *r19-dispatch-pointers*)))
(defun r19-submit-group (renderer batches &optional program uniform value-fn)
  "Conventional draws, packed in native memory. The non-native branch has
   exactly the previous uniform and draw behavior."
  ;; Native packed commands have one scalar uniform only. Bone palettes are
  ;; per-batch; preserve ordered runs of unaffected native commands and send
  ;; skinned draws through the ordinary palette-aware renderer.
  (when (and (skin-programs-available-p (renderer-programs renderer))
             (some (lambda (b) (render-skin-for-mesh (batch-mesh b))) batches))
    (let ((run nil))
      (labels ((flush-run ()
                 (when run
                   (r19-submit-group renderer (nreverse run) program uniform value-fn)
                   (setf run nil))))
        (dolist (b batches)
          (if (render-skin-for-mesh (batch-mesh b))
              (progn
                (flush-run)
                (when uniform (set-uniform program uniform (funcall value-fn b)))
                (draw-batch renderer b)
                (incf *r19-submitted-draws*))
              (push b run)))
        (flush-run)))
    (return-from r19-submit-group nil))
  (let ((pointers (r19-dispatch-available-p)))
    (if (not pointers)
        (dolist (b batches)
          (when uniform (set-uniform program uniform (funcall value-fn b)))
          (draw-batch renderer b))
        (let* ((size (length batches))
               (entry (and uniform (r16-uniform-entry program uniform)))
               (location (if entry (r16-uniform-location entry) -1))
               (count 0)
               (map (renderer-batches renderer)))
          (when (> size (length *r19-draw-params*))
            (let ((capacity (max size (* 2 (length *r19-draw-params*)))))
              (setf *r19-draw-commands* (make-array (* 4 capacity) :element-type '(unsigned-byte 32))
                    *r19-draw-params* (make-array capacity :element-type 'single-float))))
          (let ((commands *r19-draw-commands*) (params *r19-draw-params*))
            (declare (type (simple-array (unsigned-byte 32) (*)) commands)
                     (type (simple-array single-float (*)) params)
                     (type fixnum count))
            (dolist (b batches)
              (let ((gpu (pmap-get map (batch-key b))))
                (when (and gpu (plusp (batch-count b)))
                  (let ((off (* count 4)))
                    (setf (aref commands off) (gpu-batch-vao gpu)
                          (aref commands (+ off 1)) (gpu-batch-index-count gpu)
                          (aref commands (+ off 2)) (batch-count b)
                          (aref commands (+ off 3)) (gpu-batch-index-type gpu)
                          (aref params count) (if uniform (float (funcall value-fn b) 1f0) 0f0))
                    (incf count)))))
            (when (plusp count)
              (r33-native-submit commands params count (first pointers) (second pointers) (third pointers) location)
              ;; The ordinary uniform cache must know the final driver state.
              (when (and entry (>= location 0))
                (setf (r16-uniform-seen entry) t (r16-uniform-value entry) (aref params (1- count))))
              (incf *r19-submitted-draws* count)
              (incf *r19-submit-groups*)))))))
