;;;; renderer.lisp — DRAW-FRAME: turns one immutable FRAME into pixels.
;;;;
;;;; (draw-frame renderer frame) => renderer'
;;;; The RENDERER is an immutable record of GPU object handles and caches; drawing returns
;;;; a *new* renderer (with any freshly uploaded meshes/buffers recorded in it). The passes:
;;;;   1 shadow     depth of the world from the moon
;;;;   2 scene      sky, terrain, toon objects + ink outlines, water, glow, particles (4x MSAA, HDR)
;;;;   3 resolve    MSAA -> texture
;;;;   4 bloom      bright pass + separable blurs at 1/2 and 1/4 resolution
;;;;   5 composite  tonemap, bloom, vignette, grain, paper, "moon-time" grade
;;;;   6 ui         text and rectangles on top, unaffected by post effects

(in-package :leaf-gl)

(defconstant +shadow-size+ 2048)

(define-record gpu-mesh (vbo 0) (ebo 0) (index-count 0) (source nil) (skin-buffer 0) (index-type +unsigned-int+))
(define-record gpu-batch (vao 0) (instance-buffer 0) (data nil) (index-count 0) (mesh-key nil) (mesh-vbo 0) (mesh-generation nil) (capacity 0) (index-type +unsigned-int+))

(define-record renderer (:export t)
  (programs (pmap-empty)) (meshes (pmap-empty)) (batches (pmap-empty)) (textures (pmap-empty))
  (width 1280) (height 720) (samples 4) (profile :quality) (offscreen nil)
  (scene nil) (resolve nil) (bloom-a nil) (bloom-b nil) (bloom-c nil) (bloom-d nil) (shadow nil) (final nil) (interface nil)
  (uniform-cache (make-hash-table :test #'equal)) (resource-age (make-hash-table :test #'equal)) (tile-merge-cache (make-hash-table :test #'equal)) (frame-index 0) (texture-sources (pmap-empty)) (stats nil) (ui-items nil) (ui-count 0) (ui-capacity 0) (font-texture 0) (ui-vao 0) (ui-buffer 0) (empty-vao 0) (water-mesh nil))

(defun renderer-final-fbo (renderer)
  "The framebuffer that holds the finished image (0 = the window)."
  (if (renderer-offscreen renderer) (target-fbo (renderer-final renderer)) 0))

;;; --- Creation / resizing ---------------------------------------------------------------------------

(defun mobile-lite-p (profile)
  (and *gles* (eq profile :low-end)))

(defun profile-scale (profile)
  ;; Raise the sampling floor. The inexpensive world LOD, particle and light
  ;; limits are independent of this policy and remain in force.
  (case profile (:low-end (if (mobile-lite-p profile) .58 .75)) (:performance .85) (t 1.0)))
(defun profile-samples (profile) (if (and (not *gles*) (eq profile :quality)) 4 1))
(defun profile-shadow-size (profile) (case profile (:low-end (if (mobile-lite-p profile) 256 512)) (:performance 1024) (:quality +shadow-size+) (t 1536)))
(defun profile-tier (profile) (case profile (:low-end 2) (:performance 1) (t 0)))
(defun profile-ui-samples (profile &optional (width 1280) (height 720))
  ;; The UI receives native-resolution coverage even on low-end machines.
  ;; Avoid a large multisampled desktop-sized buffer for UHD low-end output.
  (if *gles* 1 (if (eq profile :low-end) (if (<= (* width height) 2073600) 2 1) 4)))
(defun profile-aa-strength (profile)
  (case profile (:low-end (if (mobile-lite-p profile) 0f0 .87f0)) (:performance .78f0) (:balanced .63f0) (otherwise 0f0)))
(defun profile-render-size (profile width height)
  "Native output remains WIDTHxHEIGHT. A proportional cap bounds expensive
scene work at larger windows, never stretches the scene's aspect ratio."
  (let* ((w (max 1 width)) (h (max 1 height))
         (cap (case profile (:low-end (if (mobile-lite-p profile) '(800 450) '(1152 648))) (:performance '(1920 1080))
                 (:balanced '(2560 1440)) (otherwise nil)))
         (scale (if cap (min (profile-scale profile) (/ (float (first cap) 1f0) w)
                              (/ (float (second cap) 1f0) h))
                    (profile-scale profile))))
    (values (max 1 (round (* scale w))) (max 1 (round (* scale h))))))

(define-shader present-shader
  (:vertex (include fullscreen-vertex))
  (:fragment (in vec2 v-uv) (out vec4 frag-color)
    (uniform sampler2d source)
    (defun main () void (setf frag-color (vec4 (.rgb (texture source v-uv)) 1.0)))))

(defvar *direct-single-sample-output* t
  "Alias offscreen LDR output and interface when no multisample resolve is needed.")

(defun make-targets (renderer width height)
  (multiple-value-bind (sw sh) (profile-render-size (renderer-profile renderer) width height)
  (let* (         (half-w (max 1 (floor sw 2))) (half-h (max 1 (floor sh 2)))
         (quarter-w (max 1 (floor sw 4))) (quarter-h (max 1 (floor sh 4)))
         (low (eq (renderer-profile renderer) :low-end))
         (scene (make-scene-target sw sh (renderer-samples renderer)))
         (final (and (renderer-offscreen renderer)
                     (make-color-target width height :internal +rgba8+ :type +unsigned-byte+ :label "final")))
         (ui-samples (profile-ui-samples (renderer-profile renderer) width height))
         (interface (cond
                      ;; Composite and UI can share the final texture when
                      ;; exactly one sample suffices. No extra pixel copy.
                      ((and *direct-single-sample-output* final (= ui-samples 1)) final)
                      ((mobile-lite-p (renderer-profile renderer))
                       (make-color-target width height :internal +rgba8+ :type +unsigned-byte+ :label "mobile interface"))
                      (t (make-interface-target width height ui-samples)))))
    (renderer-with renderer
      :width width :height height
      :scene scene
      :resolve (if (= (renderer-samples renderer) 1) scene (make-color-target sw sh :label "resolve"))
      :bloom-a (make-color-target (if low quarter-w half-w) (if low quarter-h half-h) :label "bloom-a")
      :bloom-b (make-color-target (if low quarter-w half-w) (if low quarter-h half-h) :label "bloom-b")
      :bloom-c (make-color-target (if low 1 quarter-w) (if low 1 quarter-h) :label "bloom-c")
      :bloom-d (make-color-target (if low 1 quarter-w) (if low 1 quarter-h) :label "bloom-d")
      :interface interface :final final))))

(defun delete-targets (renderer)
  (dolist (target (remove-duplicates (list (renderer-scene renderer) (renderer-resolve renderer) (renderer-bloom-a renderer)
                        (renderer-bloom-b renderer) (renderer-bloom-c renderer) (renderer-bloom-d renderer)
                        (renderer-final renderer) (renderer-interface renderer)) :test #'eq))
    (delete-target target)))

(defun initialize-ui-vertices (renderer)
  (gl-bind-vertex-array (renderer-ui-vao renderer))
  (gl-bind-buffer +array-buffer+ (renderer-ui-buffer renderer))
  (loop for (index size offset) in '((0 2 0) (1 2 8) (2 4 16))
        do (gl-enable-vertex-attrib-array index)
           (gl-vertex-attrib-pointer index size +gl-float+ 0 32 (cffi:make-pointer offset)))
  renderer)

(defun make-menu-targets (renderer width height)
  (renderer-with renderer :width width :height height
    :interface (make-color-target width height :internal +rgba8+ :type +unsigned-byte+ :label "menu interface")
    :final (and (renderer-offscreen renderer)
                (make-color-target width height :internal +rgba8+ :type +unsigned-byte+ :label "menu output"))))

(defun make-mobile-menu-renderer (width height &key offscreen)
  "A complete 2-D game interface without any 3-D shader compilation or
   terrain targets. The menu and loading screen can appear independently."
  (initialize-ui-vertices
   (make-menu-targets
    (make-renderer :programs (pmap-put (pmap-put (pmap-empty) :ui (link-program (ui-shader)))
                                              :present (link-program (present-shader)))
                   :empty-vao (gen-id #'gl-gen-vertex-arrays)
                   :profile :low-end :samples 1 :offscreen offscreen
                   :font-texture (make-font-texture)
                   :ui-vao (gen-id #'gl-gen-vertex-arrays)
                   :ui-buffer (gen-id #'gl-gen-buffers))
    width height)))

(defvar *particle-submit-mode* (if (equal (uiop:getenv "LEAF_CPU_PARTICLES") "1") :cpu :auto)
  "AUTO uses the optional GPU descriptor shader; CPU keeps the original
   emitter-by-emitter submission. Bind to :CPU to force safe fallback.")

(defun attach-particle-accelerator (programs)
  (if (or (pmap-has programs :particle-batch)
          (equal (uiop:getenv "LEAF_CPU_PARTICLES") "1"))
      programs
      (handler-case
          (pmap-put programs :particle-batch (link-program (particle-batch-shader)))
        (error (e)
          (format *error-output* "~&GPU particle batching unavailable; using CPU submission: ~A~%" e)
          programs))))

(defun complete-mobile-menu-renderer (menu)
  "Promote the existing menu renderer only after a player opens a 3-D mode.
   Keep its font, UI buffers and program, and retain it if shader setup fails."
  (let ((programs (renderer-programs menu)))
    (dolist (entry (pmap-to-alist (all-shaders)))
      (unless (pmap-has programs (car entry))
        (setf programs (pmap-put programs (car entry) (link-program (cdr entry))))))
    (let ((full (make-targets
                 (renderer-with menu :programs (attach-skin-accelerator (attach-particle-accelerator programs))
                   :water-mesh (make-disc-mesh :water-disc 48)
                   :shadow (make-shadow-target (profile-shadow-size (renderer-profile menu))))
                 (renderer-width menu) (renderer-height menu))))
      (delete-targets menu)
      full)))

(defun make-gl-renderer (width height &key (profile :quality) (samples (profile-samples profile)) offscreen)
  "Create the full 3-D renderer. Mobile startup uses the menu renderer instead."
  (let* ((renderer (make-renderer :programs (let ((p (attach-skin-accelerator (attach-particle-accelerator (pmap-map-values #'link-program (all-shaders))))))
                                              (if (mobile-lite-p profile)
                                                  (pmap-put p :present (link-program (present-shader))) p))
                                  :samples samples :profile profile :offscreen offscreen
                                  :font-texture (make-font-texture)
                                  :empty-vao (gen-id #'gl-gen-vertex-arrays)
                                  :ui-vao (gen-id #'gl-gen-vertex-arrays) :ui-buffer (gen-id #'gl-gen-buffers)
                                  :water-mesh (make-disc-mesh :water-disc 48)
                                  :shadow (make-shadow-target (profile-shadow-size profile))))
         (renderer (make-targets renderer width height)))
    (initialize-ui-vertices renderer)))

(defun renderer-resize (renderer width height)
  "Recreate size-dependent targets when the window size changed."
  (if (and (= width (renderer-width renderer)) (= height (renderer-height renderer)))
      renderer
      (progn (delete-targets renderer)
             (if (renderer-scene renderer) (make-targets renderer width height)
                 (make-menu-targets renderer width height)))))

(defun renderer-set-profile (renderer profile)
  "Change the render targets only on an explicit settings change; UI stays native."
  (if (eq profile (renderer-profile renderer)) renderer
      (progn
        (delete-targets renderer) (delete-target (renderer-shadow renderer))
        (make-targets (renderer-with renderer :profile profile :samples (profile-samples profile)
                                     :shadow (make-shadow-target (profile-shadow-size profile)))
                      (renderer-width renderer) (renderer-height renderer)))))

;;; --- Uploading meshes and batches (cached by key; re-uploaded only when the data object changes) ---------

(defvar *compact-gpu-indices* t)
(defun compact-index-array (indices)
  "Unsigned 16-bit indices are exact, with no topology or vertex remapping."
  (if (and *compact-gpu-indices* (plusp (length indices))
           (every (lambda (i) (<= i 65535)) indices))
      (let ((small (make-array (length indices) :element-type '(unsigned-byte 16))))
        (replace small indices)
        (values small #x1403 2))
      (values indices +unsigned-int+ 4)))

(defun upload-mesh (mesh &optional skin-source)
  (let ((vbo (gen-id #'gl-gen-buffers)) (ebo (gen-id #'gl-gen-buffers))
        (vertices (mesh-data-vertices mesh)) (indices (mesh-data-indices mesh)))
    (gl-bind-vertex-array 0)
    (gl-bind-buffer +array-buffer+ vbo)
    (cffi:with-pointer-to-vector-data (p vertices) (gl-buffer-data +array-buffer+ (* 4 (length vertices)) p +static-draw+))
    (gl-bind-buffer +element-array-buffer+ ebo)
    (multiple-value-bind (packed index-type bytes) (compact-index-array indices)
      (cffi:with-pointer-to-vector-data (p packed) (gl-buffer-data +element-array-buffer+ (* bytes (length packed)) p +static-draw+))
    (let ((skin-buffer 0))
      (when skin-source
        (let ((attributes (render-skin-source-attributes skin-source)))
          (setf skin-buffer (gen-id #'gl-gen-buffers))
          (gl-bind-buffer +array-buffer+ skin-buffer)
          (cffi:with-pointer-to-vector-data (p attributes)
            (gl-buffer-data +array-buffer+ (* 4 (length attributes)) p +static-draw+))))
      (make-gpu-mesh :vbo vbo :ebo ebo :index-count (length indices) :source mesh :skin-buffer skin-buffer :index-type index-type)))))

(defun stream-buffer (buffer data capacity)
  "Reuse allocation for shrinking/changing streams and grow geometrically.
Zero-length draws are valid; do not hand GL an empty-array pointer."
  (let* ((bytes (* 4 (length data)))
         (next (if (>= capacity (max 4 bytes)) capacity
                   (max 256 (ash 1 (integer-length (max 1 (1- bytes))))))))
    (gl-bind-buffer +array-buffer+ buffer)
    (when (/= next capacity)
      (gl-buffer-data +array-buffer+ next (cffi:null-pointer) +dynamic-draw+))
    (when (plusp bytes)
      (cffi:with-pointer-to-vector-data (p data)
        (gl-buffer-sub-data +array-buffer+ 0 bytes p)))
    next))

(defun upload-instances (buffer data &optional (capacity 0))
  (stream-buffer buffer data capacity))

(defvar *incremental-instance-upload* t
  "Enable bounded dirty spans in persistent instance buffers. Disable to
   compare the original complete-upload path.")

(defun changed-instance-span (old data)
  "Return the smallest changed contiguous float span in DATA, END exclusive.
   Shrinking an unchanged prefix requires no upload; draw count controls size."
  (declare (type (simple-array single-float (*)) old data))
  (let* ((n (length data)) (shared (min n (length old)))
         (start 0) (end n))
    (declare (type fixnum n shared start end))
    (loop while (and (< start shared) (= (aref old start) (aref data start)))
          do (incf start))
    (when (= start n) (return-from changed-instance-span (values 0 0)))
    ;; Growing DATA necessarily changes the new tail. Otherwise unchanged
    ;; suffix bytes retain their original positions in the persistent buffer.
    (when (<= n shared)
      (loop while (and (> end start)
                       (= (aref old (1- end)) (aref data (1- end))))
            do (decf end)))
    (values start end)))

(defun update-instance-stream (gpu data)
  "Keep the same GPU allocation for a small dirty span, else retain the
   original full upload (including GLES buffer renaming for large changes).
   Returns capacity, bytes transferred and whether a partial upload was used.
   The previous data object remains available until the caller commits DATA."
  (let* ((old (gpu-batch-data gpu))
         (capacity (gpu-batch-capacity gpu))
         (buffer (gpu-batch-instance-buffer gpu))
         (bytes (* 4 (length data))))
    (cond ((eq old data) (values capacity 0 nil))
          ((not *incremental-instance-upload*)
           (if (equalp old data) (values capacity 0 nil)
               (values (upload-instances buffer data capacity) bytes nil)))
          (t (multiple-value-bind (start end) (changed-instance-span old data)
               (let ((offset (* 4 start)) (dirty-bytes (* 4 (- end start))))
                 (cond ((zerop dirty-bytes) (values capacity 0 nil))
                       ;; Avoid a GL call solely to save a few dozen bytes.
                       ;; For a predominantly changed buffer, use the
                       ;; existing backend upload strategy instead.
                       ((and (<= bytes capacity) (>= bytes 768)
                             (<= (* 4 dirty-bytes) bytes))
                        (gl-bind-buffer +array-buffer+ buffer)
                        (cffi:with-pointer-to-vector-data (p data)
                          (gl-buffer-sub-data +array-buffer+ offset dirty-bytes
                                              (cffi:inc-pointer p offset)))
                        (values capacity dirty-bytes t))
                       (t (values (upload-instances buffer data capacity) bytes nil)))))))))

(defun same-mesh-source-p (a b)
  (or (eq a b)
      (and a b (equalp (mesh-data-vertices a) (mesh-data-vertices b))
           (equalp (mesh-data-indices a) (mesh-data-indices b)))))

(defun upload-batch (gpu-mesh data &optional mesh-key)
  (let ((vao (gen-id #'gl-gen-vertex-arrays)) (instances (gen-id #'gl-gen-buffers)))
    (gl-bind-vertex-array vao)
    (gl-bind-buffer +array-buffer+ (gpu-mesh-vbo gpu-mesh))
    (gl-bind-buffer +element-array-buffer+ (gpu-mesh-ebo gpu-mesh))
    (loop for (index size offset) in '((0 3 0) (1 3 12) (2 2 24) (9 4 32))
          do (gl-enable-vertex-attrib-array index)
             (gl-vertex-attrib-pointer index size +gl-float+ 0 (* 4 +vertex-floats+) (cffi:make-pointer offset)))
    (when (plusp (gpu-mesh-skin-buffer gpu-mesh))
      (gl-bind-buffer +array-buffer+ (gpu-mesh-skin-buffer gpu-mesh))
      (loop for (index offset) in '((10 0) (11 16))
            do (gl-enable-vertex-attrib-array index)
               (gl-vertex-attrib-pointer index 4 +gl-float+ 0 32 (cffi:make-pointer offset))))
    (let ((capacity (upload-instances instances data)))
    (loop for (index size offset) in '((3 4 0) (4 4 16) (5 4 32) (6 4 48) (7 4 64) (8 4 80))
          do (gl-enable-vertex-attrib-array index)
             (gl-vertex-attrib-pointer index size +gl-float+ 0 96 (cffi:make-pointer offset))
             (gl-vertex-attrib-divisor index 1))
    (make-gpu-batch :vao vao :instance-buffer instances :data data :index-count (gpu-mesh-index-count gpu-mesh) :mesh-key mesh-key :mesh-vbo (gpu-mesh-vbo gpu-mesh) :mesh-generation gpu-mesh :capacity capacity :index-type (gpu-mesh-index-type gpu-mesh)))))

(defun water-batch (frame &optional mesh)
  (let ((level (atmosphere-water-level (frame-atmosphere frame))))
    (batch-of :water (or mesh (make-disc-mesh :water-disc 48)) :water
              (list (make-draw-inst :matrix (mat4-trs (v3 0 level 0) (quat-identity) (v3 2550 1 2550)))))))

(defun frame-batches* (renderer frame)
  (append (frame-batches frame)
          (list (water-batch frame (renderer-water-mesh renderer)))))

(defvar *mobile-albedo-cache* (make-hash-table :test #'eq))
(defun load-mobile-albedo-cache (path surfaces)
  "Register only exact stock spec objects: mods with the same key still
   render their own texture. The cache contains original DSL field output."
  (when (probe-file path)
    (let ((specs (make-hash-table :test #'eq)))
      (dolist (surface (pmap-values surfaces))
        (let ((s (surface-albedo-map surface)))
          (when s (setf (gethash (texture-spec-key s) specs) s))))
      (with-open-file (in path :element-type '(unsigned-byte 8))
        (unless (= (leaf::cache-u32 in) #x3141464c) (error "Invalid mobile albedo pack"))
        (loop repeat (leaf::cache-u32 in) do
          (let* ((key (leaf::cache-text in)) (w (leaf::cache-u32 in)) (h (leaf::cache-u32 in))
                 (pixels (make-array (* w h 4) :element-type '(unsigned-byte 8)))
                 (spec (gethash key specs)))
            (unless (= (read-sequence pixels in) (length pixels)) (error "Truncated mobile albedo"))
            (when spec (setf (gethash spec *mobile-albedo-cache*) (list w h pixels)))))))))
(defun upload-texture-spec (renderer spec)
  (let ((cached (and (mobile-lite-p (renderer-profile renderer))
                     (gethash spec *mobile-albedo-cache*))))
    (if cached (apply #'make-image-texture cached)
        (make-image-texture (texture-spec-width spec) (texture-spec-height spec)
                            (leaf::cached-render-texture-spec spec)))))
(defun active-surface-textures (renderer surface)
  ;; Low-tier fragment shaders never sample normal or ORM maps.
  (let ((all (surface-textures surface)))
    (if (eq (renderer-profile renderer) :low-end)
        (remove 3 all :key #'first :test-not #'=)
        all)))

(defun sync-textures (renderer batches)
  "Upload texture specs once, or refresh a material after a mod replaces its spec."
  (fold (lambda (r batch)
          (fold (lambda (r entry)
                  (let* ((spec (second entry)) (key (texture-spec-key spec))
                         (prior (pmap-get (renderer-texture-sources r) key))
                         (old (pmap-get (renderer-textures r) key)))
                    (if (and old (or (eq prior spec) (equalp prior spec)))
                        r
                        (progn
                          (when old (delete-id #'gl-delete-textures old))
                          (renderer-with r
                            :texture-sources (pmap-put (renderer-texture-sources r) key spec)
                            :textures (pmap-put (renderer-textures r) key
                              (upload-texture-spec r spec)))))))
                r (active-surface-textures r (batch-surface batch))))
        renderer batches))

(defun sync-resources (renderer batches)
  "Resolve mesh generations and stream instance data. Rebind VAOs when their
mesh changes (including LOD and live mod reload), never draw old indices."
  (let ((r (sync-textures renderer batches))
        (sources (make-hash-table :test #'equal)) (mesh-uploads 0)
        (stream-uploads 0) (partial-stream-uploads 0) (uploaded-bytes 0))
    (dolist (batch batches)
      (let* ((pose (and (eq (batch-material batch) :toon) (skin-programs-available-p (renderer-programs r))
                         (render-skin-for-mesh (batch-mesh batch))))
             (skin-source (and pose (render-skin-pose-source pose)))
             (mesh (if skin-source (render-skin-source-mesh skin-source) (batch-mesh batch)))
             (base (if skin-source (list :skinned (mesh-data-key mesh)) (mesh-data-key mesh)))
             (seen (gethash base sources))
             ;; A frame may have two revisions of one public mesh key,
             ;; e.g. independently posed procedural models. Give variants a
             ;; separate GPU cache entry instead of corrupting the first VAO.
             (mesh-key (if (and seen (not (same-mesh-source-p seen mesh)))
                           (list :mesh-variant base (batch-key batch)) base))
             (old (pmap-get (renderer-meshes r) mesh-key))
             (existing (pmap-get (renderer-batches r) (batch-key batch))))
        (unless seen (setf (gethash base sources) mesh))
        (unless (and old (same-mesh-source-p (gpu-mesh-source old) mesh))
          (when old (free-gpu-mesh old))
          (setf old (upload-mesh mesh skin-source)
                r (renderer-with r :meshes (pmap-put (renderer-meshes r) mesh-key old)))
          (incf mesh-uploads)
          (incf uploaded-bytes (* 4 (+ (length (mesh-data-vertices mesh)) (length (mesh-data-indices mesh))
                                       (if skin-source (length (render-skin-source-attributes skin-source)) 0)))))
        (cond ((or (null existing) (not (equal (gpu-batch-mesh-key existing) mesh-key))
                   (not (eq (gpu-batch-mesh-generation existing) old)))
               (when existing (free-gpu-batch existing))
               (setf r (renderer-with r :batches (pmap-put (renderer-batches r) (batch-key batch)
                                                         (upload-batch old (batch-data batch) mesh-key))))
               (incf stream-uploads) (incf uploaded-bytes (* 4 (length (batch-data batch)))))
              ((eq (gpu-batch-data existing) (batch-data batch)) nil)
              (t (multiple-value-bind (capacity transferred partial) (update-instance-stream existing (batch-data batch))
                   (when (or (plusp transferred)
                             (/= (length (gpu-batch-data existing)) (length (batch-data batch))))
                     (setf r (renderer-with r :batches (pmap-put (renderer-batches r) (batch-key batch)
                           (gpu-batch-with existing :data (batch-data batch) :capacity capacity)))))
                   (when (plusp transferred) (incf stream-uploads))
                   (when partial (incf partial-stream-uploads))
                   (incf uploaded-bytes transferred))))))
    (renderer-with r :stats (list :mesh-uploads mesh-uploads :stream-uploads stream-uploads
                                  :partial-stream-uploads partial-stream-uploads :upload-bytes uploaded-bytes))))

(defun free-gpu-batch (gpu)
  (delete-id #'gl-delete-vertex-arrays (gpu-batch-vao gpu))
  (delete-id #'gl-delete-buffers (gpu-batch-instance-buffer gpu)))
(defun free-gpu-mesh (gpu)
  (delete-id #'gl-delete-buffers (gpu-mesh-vbo gpu))
  (delete-id #'gl-delete-buffers (gpu-mesh-ebo gpu))
  (when (plusp (gpu-mesh-skin-buffer gpu))
    (delete-id #'gl-delete-buffers (gpu-mesh-skin-buffer gpu))))

(defun trim-resources (r active)
  "Render-thread-owned residency: no GPU object used by this frame is
   evicted. Old tile VAOs and instance buffers are bounded, also while
   crossing the whole demo. Meshes are shared until their final VAO dies."
  (let* ((now (1+ (renderer-frame-index r))) (age (renderer-resource-age r))
         (low (plusp (profile-tier (renderer-profile r))))
         (map (renderer-batches r)) (meshes (renderer-meshes r))
         (limit (cond ((mobile-lite-p (renderer-profile r)) 320) (low 900) (t 1800)))
         (ttl (cond ((mobile-lite-p (renderer-profile r)) 45) (low 120) (t 360))))
    (dolist (b active)
      (setf (gethash (batch-key b) age) now))
    ;; Only scan during periodic cleanup or when over budget.
    (when (or (zerop (mod now 60)) (> (pmap-count map) limit))
      (let ((old (sort (loop for key in (pmap-keys map) unless (= now (gethash key age 0))
                             collect (cons key (gethash key age 0))) #'< :key #'cdr)))
        (dolist (entry old)
          (when (or (>= (- now (cdr entry)) ttl) (> (pmap-count map) limit))
            (let ((key (car entry)))
              (free-gpu-batch (pmap-get map key))
              (setf map (pmap-remove map key))
              (remhash key age))))
        (let ((live (make-hash-table :test #'equal)))
          (dolist (b (pmap-values map)) (setf (gethash (gpu-batch-mesh-key b) live) t))
          (dolist (key (pmap-keys meshes))
            (unless (gethash key live)
              (free-gpu-mesh (pmap-get meshes key))
              (setf meshes (pmap-remove meshes key)))))))
    (renderer-with r :batches map :meshes meshes :frame-index now)))

(defun tile-key-p (key)
  "The generic static-chunk batch convention: :tile at the innermost key."
  (and (consp key) (or (eq (first key) :tile) (tile-key-p (first key)))))
(defun merge-visible-tiles (renderer batches pass)
  "Merge only immutable spatial tile batches with identical geometry and
   render state, after culling. Each visible-set signature caches one packed
   instance vector. Turning the camera rebuilds only the groups it changes."
  (let ((groups (make-hash-table :test #'equal)) (others nil)
        (cache (renderer-tile-merge-cache renderer)))
    (dolist (b batches)
      (if (and (eq (batch-material b) :toon)
               (or (tile-key-p (batch-key b)) (mobile-lite-p (renderer-profile renderer))))
          (let* ((surface (batch-surface b))
                 (key (list :visible-tiles pass (mesh-data-key (batch-mesh b)) (batch-mesh b)
                            surface (batch-outline b))))
            (push b (gethash key groups)))
          (push b others)))
    (maphash (lambda (key reversed)
               (let* ((bs (nreverse reversed)) (signature bs)
                      (prior (gethash key cache)))
                 (push (if (and prior (equal signature (car prior))) (cdr prior)
                           (let* ((n (loop for b in bs sum (length (batch-data b))))
                                  (data (make-array n :element-type 'single-float))
                                  (offset 0))
                             (dolist (b bs)
                               (replace data (batch-data b) :start1 offset)
                               (incf offset (length (batch-data b))))
                             (let ((batch (batch-with (first bs) :key key :data data :count (/ n 24))))
                               (setf (gethash key cache) (cons signature batch))
                               batch)))
                       others)))
             groups)
    (when (> (hash-table-count cache) 512) (clrhash cache))
    (nreverse others)))

;;; --- Pass context: everything derived from the frame once -----------------------------------------------------

(define-record pass-context
  (projection nil) (view nil) (view-proj nil) (inv-view-proj nil) (light-view-proj nil)
  (eye nil) (width 0) (height 0) (uniforms nil))

(defun rgb3 (v4) (v3 (v4-x v4) (v4-y v4) (v4-z v4)))

(defun compute-light-matrix (atmosphere target &optional (shadow-size +shadow-size+))
  "Orthographic moon-light matrix around TARGET, snapped to shadow-texels to stop shimmering."
  (let* ((dir (atmosphere-sun-dir atmosphere)) (extent (atmosphere-shadow-extent atmosphere))
         (view (mat4-look-at (v3+ target (v3* dir 90f0)) target (if (> (abs (v3-y dir)) 0.95f0) (v3 0 0 1) (v3 0 1 0))))
         (texel (/ (* 2f0 extent) shadow-size))
         ;; Snap the fixed world origin, not TARGET (which is always zero in this view).
         (origin (mat4-transform-point view (v3 0 0 0)))
         (cx (- (v3-x origin) (* texel (fround (/ (v3-x origin) texel)))))
         (cy (- (v3-y origin) (* texel (fround (/ (v3-y origin) texel))))))
    (mat4-mul (mat4-ortho (- cx extent) (+ cx extent) (- cy extent) (+ cy extent) 1f0 220f0) view)))

(defun nearest-lights (frame count)
  "PURE: the COUNT point lights closest to the camera target."
  (let ((target (camera-target (frame-camera frame))))
    (subseq (sort (copy-list (frame-lights frame)) #'< :key (lambda (l) (v3-dist (point-light-position l) target)))
            0 (min count (length (frame-lights frame))))))

(defun build-pass-context (renderer frame)
  (let* ((camera (frame-camera frame)) (atmosphere (frame-atmosphere frame))
         (width (target-width (renderer-scene renderer))) (height (target-height (renderer-scene renderer))))
    (multiple-value-bind (projection view) (camera-projection-view camera (/ (float width 1f0) height))
      (let* ((view-proj (mat4-mul projection view))
             (inv-view-proj (mat4-inverse view-proj))
             (light-vp (compute-light-matrix atmosphere (camera-target camera) (target-width (renderer-shadow renderer))))
             (lights (nearest-lights frame (case (renderer-profile renderer) (:low-end 2) (:performance 4) (t 8)))) (zones (frame-zones frame)))
        (make-pass-context
         :projection projection :view view :view-proj view-proj :inv-view-proj inv-view-proj
         :light-view-proj light-vp :eye (camera-eye camera) :width width :height height
         :uniforms
         (list :view-proj view-proj :inv-view-proj inv-view-proj :light-view-proj light-vp
               :camera-pos (camera-eye camera) :time (frame-time frame) :render-tier (profile-tier (renderer-profile renderer))
               :sun-dir (atmosphere-sun-dir atmosphere) :sun-color (rgb3 (atmosphere-sun-color atmosphere))
               :ambient-color (rgb3 (atmosphere-ambient atmosphere))
               :fog-color (rgb3 (atmosphere-fog-color atmosphere)) :fog-density (atmosphere-fog-density atmosphere)
               :fog-layer (atmosphere-fog-layer atmosphere) :clouds (atmosphere-clouds atmosphere)
               :water-motion (atmosphere-water-motion atmosphere)
               :horizon-color (rgb3 (atmosphere-horizon atmosphere)) :zenith-color (rgb3 (atmosphere-zenith atmosphere))
               :water-color (rgb3 (atmosphere-water-color atmosphere))
               :moon-size (atmosphere-moon-size atmosphere) :stars (atmosphere-stars atmosphere)
               :season (atmosphere-season atmosphere)
               :shadow-map 1 :shadow-texel (/ 1f0 (target-width (renderer-shadow renderer))) :viewport (v2 width height)
               :light-count (length lights)
               :light-pos (pack-v4s (mapcar (lambda (l) (let ((p (point-light-position l)))
                                                          (v4 (v3-x p) (v3-y p) (v3-z p) (point-light-radius l))))
                                            lights) 8)
               :light-col (pack-v4s (mapcar #'point-light-color lights) 8)
               :zone-count (min 16 (length zones)) :zones (pack-v4s zones 16)))))))

;;; --- Drawing helpers ----------------------------------------------------------------------------------------------

(defun draw-batch (renderer batch)
  (let ((gpu (pmap-get (renderer-batches renderer) (batch-key batch))))
    (when (and gpu (plusp (batch-count batch)))
      (gl-bind-vertex-array (gpu-batch-vao gpu))
      (let ((pose (and (plusp (gpu-mesh-skin-buffer (gpu-batch-mesh-generation gpu)))
                       (render-skin-for-mesh (batch-mesh batch)))))
        (when pose
          (set-uniforms *bound-leaf-program* :skin-active 1 :skin-blend (render-skin-pose-blend pose)
                        :skin-palette (render-skin-pose-palette pose)))
        (gl-draw-elements-instanced +triangles+ (gpu-batch-index-count gpu) (gpu-batch-index-type gpu) (cffi:null-pointer) (batch-count batch))
        (when pose (set-uniforms *bound-leaf-program* :skin-active 0))))))

(defun bind-surface (renderer program surface)
  "Hand SURFACE's numbers to the toon PROGRAM and bind its texture maps."
  (apply #'set-uniforms program (surface-uniforms surface))
  (set-uniforms program :season-leaf (case (surface-name (or surface (default-surface))) ((:leaf :moss) 1.0) (:bark .18) (otherwise 0.0)))
  (dolist (entry (active-surface-textures renderer surface))
    (destructuring-bind (unit spec) entry
      (bind-texture-unit unit (pmap-get (renderer-textures renderer) (texture-spec-key spec))))))

(defun fullscreen-triangle (renderer)
  (gl-bind-vertex-array (renderer-empty-vao renderer))
  (gl-draw-arrays +triangles+ 0 3))

(defun material-batches (batches material) (remove material batches :key #'batch-material :test-not #'eq))

;;; --- Pass 1: shadows ---------------------------------------------------------------------------------------------------

(defvar *reuse-shadow-pass* t)
(defvar *shadow-content-cache* (make-hash-table :test #'eq :weakness :key))
(defvar *shadow-pass-reused* nil)

(defun shadow-content-same-p (prior matrix batches)
  "Exact source identity test for immutable shadow geometry. Includes order;
   no animation or light change is hidden by an approximate pose comparison."
  (and prior (equalp (car prior) matrix)
       (loop for old in (cdr prior) for new in batches
             always (and (eq (batch-mesh old) (batch-mesh new))
                         (eq (batch-data old) (batch-data new))
                         (= (batch-count old) (batch-count new))
                         (eq (batch-material old) (batch-material new))))
       (= (length (cdr prior)) (length batches))))

(defun draw-shadow-pass (renderer pc batches)
  (let* ((target (renderer-shadow renderer))
         (matrix (pass-context-light-view-proj pc)))
    (setf *shadow-pass-reused*
          (and *reuse-shadow-pass*
               (shadow-content-same-p (gethash target *shadow-content-cache*) matrix batches)))
    (when *shadow-pass-reused* (return-from draw-shadow-pass nil))
    ;; Reset validity before issuing commands. A failed draw cannot leave a
    ;; cache record promising an intact shadow target on the next render.
    (remhash target *shadow-content-cache*)
    (bind-target target)
  (gl-enable +depth-test+) (gl-depth-mask 1) (gl-clear +depth-buffer-bit+)
  (gl-enable +cull-face+) (gl-cull-face +back+)
  (gl-enable +polygon-offset-fill+) (gl-polygon-offset 2f0 4f0)
  (let ((program (use-program (renderer-programs renderer) :shadow)))
    (set-uniforms program :view-proj (pass-context-light-view-proj pc))
    (dolist (batch batches)
      (when (member (batch-material batch) '(:toon :terrain)) (draw-batch renderer batch))))
    (gl-disable +polygon-offset-fill+)
    (when *reuse-shadow-pass*
      (setf (gethash target *shadow-content-cache*) (cons matrix batches)))))

;;; --- Pass 2: the scene ------------------------------------------------------------------------------------------------------

(defun emitter-kind-id (kind)
  (ecase kind (:firefly 0) (:spark 1) (:bloom 2) (:curse 3) (:leaf 4) (:ember 5) (:smoke 6) (:streak 7) (:petal 8) (:star 9) (:glyph 10) (:rain 11) (:snow 12) (:droplet 13) (:iceflake 14) (:flame 15) (:ink-fleck 16) (:rune-spark 17)))

(defun emitter-alpha-blended-p (kind)
  "Kinds drawn as solid dark-or-light shapes rather than added light: curses and smoke."
  (member kind '(:curse :smoke :droplet :iceflake :ink-fleck)))

(defun draw-particles-cpu (renderer frame pc)
  (let* ((program (use-program (renderer-programs renderer) :particle))
         (view (pass-context-view pc))
         (planes (when *gles* (frustum-planes (pass-context-view-proj pc)))))
    (set-uniforms program :view-proj (pass-context-view-proj pc) :time (frame-time frame) :font-atlas 2
                          :cam-right (v3 (aref view 0) (aref view 4) (aref view 8))
                          :cam-up (v3 (aref view 1) (aref view 5) (aref view 9)))
    (bind-texture-unit 2 (renderer-font-texture renderer))
    (gl-bind-vertex-array (renderer-empty-vao renderer))
    (dolist (e (frame-emitters frame))
      (when (or (not *gles*) (not (fboundp 'mobile-visible-emitter-p)) (mobile-visible-emitter-p e planes))
      (if (emitter-alpha-blended-p (emitter-kind e))
          (gl-blend-func +src-alpha+ +one-minus-src-alpha+)
          (gl-blend-func +src-alpha+ +one+))
      (set-uniforms program :kind (emitter-kind-id (emitter-kind e)) :origin (emitter-origin e)
                            :start (emitter-start e) :duration (emitter-duration e) :radius (emitter-radius e)
                            :size (emitter-size e) :speed (emitter-speed e) :gravity (emitter-gravity e)
                            :color-a (emitter-color-a e) :color-b (emitter-color-b e) :seed (emitter-seed e))
      (gl-draw-arrays-instanced +triangle-strip+ 0 4 (emitter-count e))))))

(defconstant +particle-emitter-batch+ 16)
(defconstant +particle-instance-limit+ 16777216)
(defun particle-submission-groups (emitters)
  "Stable contiguous batches: never reorder alpha blends or emitter IDs.
   A batch holds at most 16 descriptors; cumulative IDs remain exact floats."
  (let ((groups nil) (group nil) (count 0) (total 0) (alpha nil))
    (labels ((flush ()
               (when group (push (nreverse group) groups))
               (setf group nil count 0 total 0)))
      (dolist (e emitters)
        (let ((next-alpha (not (null (emitter-alpha-blended-p (emitter-kind e)))))
              (n (emitter-count e)))
          (unless (<= 0 n +particle-instance-limit+)
            (return-from particle-submission-groups nil))
          (when (plusp n)
            (when (or (= count +particle-emitter-batch+)
                      (> (+ total n) +particle-instance-limit+)
                      (and group (not (eq alpha next-alpha))))
              (flush))
            (setf alpha next-alpha)
            (incf total n) (incf count) (push e group))))
      (flush))
    (nreverse groups)))

(defun pack-particle-descriptors (emitters)
  "One 80-byte descriptor per emitter, not per particle. GPU selects its
   emitter and subtracts the prefix to recover the original local ID."
  (let ((data (make-array (* 20 (length emitters)) :element-type 'single-float))
        (total 0))
    (declare (type (simple-array single-float (*)) data) (type fixnum total))
    (loop for e in emitters for i fixnum from 0 by 20 do
      (incf total (emitter-count e))
      (let ((pos (emitter-origin e)))
        (setf (aref data i) (float total 1f0)
              (aref data (+ i 1)) (float (emitter-kind-id (emitter-kind e)) 1f0)
              (aref data (+ i 2)) (emitter-start e)
              (aref data (+ i 3)) (emitter-duration e)
              (aref data (+ i 4)) (v3-x pos)
              (aref data (+ i 5)) (v3-y pos)
              (aref data (+ i 6)) (v3-z pos)
              (aref data (+ i 7)) (emitter-radius e)
              (aref data (+ i 8)) (emitter-size e)
              (aref data (+ i 9)) (emitter-speed e)
              (aref data (+ i 10)) (emitter-gravity e)
              (aref data (+ i 11)) (emitter-seed e))
        (write-v4! data (+ i 12) (emitter-color-a e))
        (write-v4! data (+ i 16) (emitter-color-b e))))
    (values data total)))

(defun draw-particles (renderer frame pc)
  (let* ((program (and (not (eq *particle-submit-mode* :cpu))
                       (pmap-get (renderer-programs renderer) :particle-batch)))
         (planes (when (and program *gles*) (frustum-planes (pass-context-view-proj pc))))
         (visible (when program
                    (remove-if-not (lambda (e)
                     (or (not *gles*) (not (fboundp 'mobile-visible-emitter-p))
                         (mobile-visible-emitter-p e planes))) (frame-emitters frame))))
         (groups (and program (particle-submission-groups visible))))
    (if (or (null groups) (every (lambda (g) (null (cdr g))) groups))
        (draw-particles-cpu renderer frame pc)
        (let ((view (pass-context-view pc)))
          (gl-use-program program)
          (set-uniforms program :view-proj (pass-context-view-proj pc) :time (frame-time frame) :font-atlas 2
                        :cam-right (v3 (aref view 0) (aref view 4) (aref view 8))
                        :cam-up (v3 (aref view 1) (aref view 5) (aref view 9)))
          (bind-texture-unit 2 (renderer-font-texture renderer))
          (gl-bind-vertex-array (renderer-empty-vao renderer))
          (dolist (group groups)
            (if (emitter-alpha-blended-p (emitter-kind (first group)))
                (gl-blend-func +src-alpha+ +one-minus-src-alpha+)
                (gl-blend-func +src-alpha+ +one+))
            (multiple-value-bind (packed count) (pack-particle-descriptors group)
              (set-uniform program "particle_records[0]" packed)
              (set-uniform program "emitter_total" (length group))
              (gl-draw-arrays-instanced +triangle-strip+ 0 4 count)))))))

(defun draw-scene-pass (renderer frame pc batches)
  (let ((programs (renderer-programs renderer)) (uniforms (pass-context-uniforms pc))
        (fog (atmosphere-fog-color (frame-atmosphere frame)))
        (groups (make-hash-table :test #'eq)))
    ;; Classify once. The old path scanned the entire list and submitted all
    ;; scene uniforms to every shader, including effects absent from the frame.
    (dolist (b batches) (push b (gethash (batch-material b) groups)))
    (maphash (lambda (key bs) (setf (gethash key groups) (nreverse bs))) groups)
    (labels ((bs (material) (gethash material groups))
             (draw-material (material program-name)
               (when (bs material)
                 (apply #'set-uniforms (use-program programs program-name) uniforms)
                 (dolist (b (bs material)) (draw-batch renderer b)))))
      (bind-target (renderer-scene renderer))
      (gl-clear-color (v4-x fog) (v4-y fog) (v4-z fog) 1f0)
      (gl-depth-mask 1)
      (gl-clear (logior +color-buffer-bit+ +depth-buffer-bit+))
      (bind-texture-unit 1 (target-texture (renderer-shadow renderer)))
      (gl-disable +depth-test+) (gl-disable +cull-face+) (gl-disable +blend+)
      (apply #'set-uniforms (use-program programs :sky) uniforms)
      (fullscreen-triangle renderer)
      (gl-enable +depth-test+) (gl-depth-func +lequal+) (gl-enable +cull-face+) (gl-cull-face +back+)
      (draw-material :terrain :terrain)
      (when (bs :toon)
        (let ((program (use-program programs :toon)) (prior :unbound))
          (apply #'set-uniforms program uniforms)
          (set-uniforms program :map-albedo 3 :map-normal 4 :map-orm 5)
          (dolist (b (bs :toon))
            (unless (eq prior (batch-surface b))
              (setf prior (batch-surface b)) (bind-surface renderer program prior))
            (draw-batch renderer b)))
        (when (some (lambda (b) (plusp (batch-outline b))) (bs :toon))
          (let ((program (use-program programs :outline)))
            (apply #'set-uniforms program uniforms)
            (gl-cull-face +front+)
            (dolist (b (bs :toon))
              (let ((width (* (batch-outline b) (surface-outline (or (batch-surface b) (default-surface))))))
                (when (plusp width) (set-uniforms program :outline-px width) (draw-batch renderer b))))
            (gl-cull-face +back+))))
      (gl-depth-mask 0) (gl-enable +blend+) (gl-blend-func +src-alpha+ +one-minus-src-alpha+)
      (draw-material :water :water)
      (gl-disable +cull-face+)
      (draw-material :ink-seal :ink-seal)
      (draw-material :spell-coat :spell-coat)
      (dolist (material '(:vortex :spell-volume))
        (when (bs material)
          (gl-enable +cull-face+) (gl-cull-face +back+)
          (draw-material material material)
          (gl-disable +cull-face+)))
      (gl-blend-func +src-alpha+ +one+)
      ;; Ribbons share the glow program; material order is preserved.
      (when (or (bs :glow) (bs :ribbon))
        (apply #'set-uniforms (use-program programs :glow) uniforms)
        (dolist (b (bs :glow)) (draw-batch renderer b))
        (dolist (b (bs :ribbon)) (draw-batch renderer b)))
      (gl-disable +cull-face+)
      (draw-material :shell :shell)
      (draw-material :energy :energy)
      (when (frame-emitters frame) (draw-particles renderer frame pc))
      (gl-depth-mask 1) (gl-disable +blend+))))

;;; --- Passes 3-5: resolve, bloom, composite --------------------------------------------------------------------------------------

(defun resolve-scene (renderer)
  (unless (eq (renderer-scene renderer) (renderer-resolve renderer))
  (let* ((scene (renderer-scene renderer)) (resolve (renderer-resolve renderer)) (w (target-width scene)) (h (target-height scene)))
    (gl-bind-framebuffer +read-framebuffer+ (target-fbo scene))
    (gl-bind-framebuffer +draw-framebuffer+ (target-fbo resolve))
    (gl-blit-framebuffer 0 0 w h 0 0 w h +color-buffer-bit+ +nearest+))))

(defun post-pass (renderer program-name target source-texture &rest uniforms)
  (bind-target target)
  (let ((program (use-program (renderer-programs renderer) program-name)))
    (bind-texture-unit 0 source-texture)
    (apply #'set-uniforms program :source 0 uniforms)
    (fullscreen-triangle renderer)))

(defun draw-bloom (renderer)
  (gl-disable +depth-test+) (gl-disable +cull-face+) (gl-disable +blend+)
  (let* ((a (renderer-bloom-a renderer)) (b (renderer-bloom-b renderer))
         (c (renderer-bloom-c renderer)) (d (renderer-bloom-d renderer))
         (texel-a (v2 (/ 1f0 (target-width a)) 0f0)) (texel-a-v (v2 0f0 (/ 1f0 (target-height a))))
         (texel-c (v2 (/ 1.5f0 (target-width c)) 0f0)) (texel-c-v (v2 0f0 (/ 1.5f0 (target-height c)))))
    (post-pass renderer :bright a (target-texture (renderer-resolve renderer)) :threshold 0.85f0)
    (post-pass renderer :blur b (target-texture a) :step-dir texel-a)
    (post-pass renderer :blur a (target-texture b) :step-dir texel-a-v)
    (unless (eq (renderer-profile renderer) :low-end)
      (post-pass renderer :blur c (target-texture a) :step-dir (v2 0f0 0f0))
      (dotimes (i (if (eq (renderer-profile renderer) :quality) 2 1))
        (post-pass renderer :blur d (target-texture c) :step-dir texel-c)
        (post-pass renderer :blur c (target-texture d) :step-dir texel-c-v)))))

(defun draw-composite (renderer frame)
  (let* ((fx (frame-postfx frame)) (w (renderer-width renderer)) (h (renderer-height renderer))
         (program (progn (gl-bind-framebuffer +framebuffer+ (target-fbo (renderer-interface renderer)))
                         (gl-viewport 0 0 w h)
                         (use-program (renderer-programs renderer) :composite))))
    (bind-texture-unit 0 (target-texture (renderer-resolve renderer)))
    (bind-texture-unit 1 (target-texture (renderer-bloom-a renderer)))
    (bind-texture-unit 2 (target-texture (if (eq (renderer-profile renderer) :low-end) (renderer-bloom-a renderer) (renderer-bloom-c renderer))))
    (set-uniforms program :scene 0 :bloom-near 1 :bloom-far 2 :exposure (postfx-exposure fx)
                          :bloom-amount (postfx-bloom fx) :vignette (postfx-vignette fx) :grain (if (mobile-lite-p (renderer-profile renderer)) 0f0 (postfx-grain fx))
                          :contrast (postfx-contrast fx) :shadow-tint (postfx-shadow-tint fx)
                          :highlight-tint (postfx-highlight-tint fx)
                          :saturation (postfx-saturation fx) :tint (rgb3 (postfx-tint fx))
                          :moon-time (postfx-moon-time fx) :time (frame-time frame) :viewport (v2 w h)
                          :scene-texel (v2 (/ 1f0 (target-width (renderer-resolve renderer)))
                                           (/ 1f0 (target-height (renderer-resolve renderer))))
                          :aa-strength (profile-aa-strength (renderer-profile renderer))
                          :aberration (if (mobile-lite-p (renderer-profile renderer)) 0f0 (postfx-aberration fx)) :radial (if (mobile-lite-p (renderer-profile renderer)) 0f0 (postfx-radial fx)) :focus (postfx-focus fx)
                          :shock (postfx-shock fx) :flash (postfx-flash fx))
    (fullscreen-triangle renderer)))

;;; --- Pass 6: UI ---------------------------------------------------------------------------------------------------------------------

(defun ui-transform (width height)
  "Map the virtual 1280x720 UI space into NDC, letterboxed, as (sx sy ox oy)."
  (let ((s (min (/ width 1280f0) (/ height 720f0))))
    (v4 (/ (* 2f0 s) width) (/ (* -2f0 s) height)
        (+ -1f0 (/ (- width (* 1280f0 s)) width)) (- 1f0 (/ (- height (* 720f0 s)) height)))))

(defvar *r38-ui-orphan* t)
(defvar *r38-ui-build-ms* 0f0)
(defvar *r38-ui-upload-ms* 0f0)
(defvar *r38-ui-draw-ms* 0f0)
(defun r38-ui-time-ms (start)
  (/ (* 1000f0 (- (get-internal-real-time) start)) internal-time-units-per-second))
(defun r38-upload-ui (buffer data capacity)
  "For mobile dynamic UI, replace complete storage instead of modifying a
   VBO which may still be in use by the GPU. Desktop retains normal streaming."
  (if (and *gles* *r38-ui-orphan*)
      (let ((bytes (* 4 (length data))))
        (gl-bind-buffer +array-buffer+ buffer)
        (cffi:with-pointer-to-vector-data (p data)
          (gl-buffer-data +array-buffer+ bytes p #x88E0)) ; GL_STREAM_DRAW
        bytes)
      (stream-buffer buffer data capacity)))
(defun draw-ui (renderer frame)
  "One ordered native-resolution draw; dynamic uploads orphan old storage."
  (let* ((start (get-internal-real-time))
         (items (frame-ui frame))
         (packed (and *gles* (find :packed-ui items :key #'first)))
         (changed (not (or (eq items (renderer-ui-items renderer))
                          (and (not packed) (equalp items (renderer-ui-items renderer))))))
         (vertices (when changed (ui-vertices items)))
         (count (if changed (floor (length vertices) 8) (renderer-ui-count renderer)))
         (r renderer))
    (setf *r38-ui-build-ms* (r38-ui-time-ms start) *r38-ui-upload-ms* 0f0)
    (when changed
      (let ((upload-start (get-internal-real-time)))
        (setf r (renderer-with r :ui-items items :ui-count count
                                :ui-capacity (if (plusp count)
                                                 (r38-upload-ui (renderer-ui-buffer r) vertices (renderer-ui-capacity r))
                                                 (renderer-ui-capacity r))))
        (setf *r38-ui-upload-ms* (r38-ui-time-ms upload-start))))
    (let ((draw-start (get-internal-real-time)))
      (when (plusp count)
        (gl-bind-framebuffer +framebuffer+ (target-fbo (renderer-interface r)))
        (gl-viewport 0 0 (renderer-width r) (renderer-height r))
        (gl-disable +depth-test+) (gl-disable +cull-face+) (unless *gles* (gl-enable +multisample+))
        (gl-enable +blend+) (gl-blend-func +src-alpha+ +one-minus-src-alpha+)
        (let ((program (use-program (renderer-programs r) :ui)))
          (bind-texture-unit 0 (renderer-font-texture r))
          (set-uniforms program :font-atlas 0 :xform (ui-transform (renderer-width r) (renderer-height r)))
          (gl-bind-vertex-array (renderer-ui-vao r))
          (gl-draw-arrays +triangles+ 0 count))
        (gl-disable +blend+))
      (setf *r38-ui-draw-ms* (r38-ui-time-ms draw-start)))
    r))

(defun resolve-interface (renderer)
  "On mobile, present through a textured triangle to the native EGL surface.
   This works even when the driver chooses a multisampled/default surface
   incompatible with a framebuffer blit. Desktop retains its normal resolve."
  (let ((w (renderer-width renderer)) (h (renderer-height renderer))
        (present (pmap-get (renderer-programs renderer) :present)))
    (cond ((= (target-fbo (renderer-interface renderer)) (renderer-final-fbo renderer))
           nil) ; output already complete; never sample a texture attached for drawing
          ((and present (plusp (target-texture (renderer-interface renderer))))
           (gl-bind-framebuffer +framebuffer+ (renderer-final-fbo renderer))
           (gl-viewport 0 0 w h)
           (gl-disable +depth-test+) (gl-disable +cull-face+) (gl-disable +blend+)
           (gl-use-program present)
           (bind-texture-unit 0 (target-texture (renderer-interface renderer)))
           (set-uniforms present :source 0)
           (fullscreen-triangle renderer))
          ((/= (target-fbo (renderer-interface renderer)) (renderer-final-fbo renderer))
           (gl-bind-framebuffer +read-framebuffer+ (target-fbo (renderer-interface renderer)))
           (gl-bind-framebuffer +draw-framebuffer+ (renderer-final-fbo renderer))
           (gl-blit-framebuffer 0 0 w h 0 0 w h +color-buffer-bit+ +nearest+)))))

;;; --- The entry point -------------------------------------------------------------------------------------------------------------------------

(defun draw-frame (renderer frame)
  "Render FRAME. Returns the (possibly updated) renderer."
  (when (and (mobile-lite-p (renderer-profile renderer))
             (null (frame-batches frame)) (null (frame-emitters frame))
             (frame-ui frame))
    (let ((*uniform-location-cache* (renderer-uniform-cache renderer)))
      (gl-bind-framebuffer +framebuffer+ (target-fbo (renderer-interface renderer)))
      (gl-viewport 0 0 (renderer-width renderer) (renderer-height renderer))
      (gl-disable +depth-test+) (gl-disable +blend+) (gl-disable +cull-face+)
      (gl-clear-color .105f0 .09f0 .145f0 1f0) (gl-clear +color-buffer-bit+)
      (let ((r (draw-ui renderer frame)))
        (resolve-interface r)
        (return-from draw-frame (renderer-with r :stats (list :ui-only t))))))
  (unless (renderer-scene renderer)
    (setf renderer (complete-mobile-menu-renderer renderer)))
  (let* ((started (get-internal-real-time))
         (*uniform-location-cache* (renderer-uniform-cache renderer))
         (batches (frame-batches* renderer frame))
         (pc (build-pass-context renderer frame))
         (scene (visible-pass-batches batches (pass-context-view-proj pc)))
         (shadow-candidates (if (mobile-lite-p (renderer-profile renderer))
                                (remove-if (lambda (b) (or (eq (batch-material b) :terrain)
                                                           (tile-key-p (batch-key b)))) batches)
                                batches))
         (shadow (visible-pass-batches shadow-candidates (pass-context-light-view-proj pc) :shadow t))
         ;; Ground grass is visually lit by the sun but need not render a
         ;; second time into the tiny low-end shadow map.
         (shadow (if (plusp (profile-tier (renderer-profile renderer)))
                     (remove-if (lambda (b) (member (mesh-data-key (batch-mesh b)) '(:tuft :tuft-mid :tuft-far :blade :blade-mid :blade-far))) shadow)
                     shadow))
         (shadow (if (eq (renderer-profile renderer) :low-end)
                     (remove-if (lambda (b)
                                  (let* ((bounds (packed-batch-bounds b)) (c (car bounds)) (ext (cdr bounds))
                                         (focus (camera-target (frame-camera frame)))
                                         (dx (max 0.0 (- (abs (- (v3-x c) (v3-x focus))) (v3-x ext))))
                                         (dz (max 0.0 (- (abs (- (v3-z c) (v3-z focus))) (v3-z ext)))))
                                    (> (+ (* dx dx) (* dz dz)) (* (if (mobile-lite-p (renderer-profile renderer)) 22.0 30.0) (if (mobile-lite-p (renderer-profile renderer)) 22.0 30.0))))) shadow)
                     shadow))
         (culled (- (count-if (lambda (b) (member (batch-material b) '(:toon :terrain))) batches)
                    (count-if (lambda (b) (member (batch-material b) '(:toon :terrain))) scene)))
         (scene-plan (multiple-value-list
                       (budget-pass-batches scene (camera-target (frame-camera frame))
                                            (renderer-profile renderer) *gles*)))
         (shadow-plan (multiple-value-list
                        (budget-pass-batches shadow (camera-target (frame-camera frame))
                                             (renderer-profile renderer) *gles* :shadow t)))
         (scene (first scene-plan)) (shadow (first shadow-plan))
         (scene (if (plusp (profile-tier (renderer-profile renderer))) (merge-visible-tiles renderer scene :scene) scene))
         (shadow (if (plusp (profile-tier (renderer-profile renderer))) (merge-visible-tiles renderer shadow :shadow) shadow))
         (active (union scene shadow :test #'eq))
         (selected (get-internal-real-time))
         (renderer (sync-resources renderer active))
         (renderer (trim-resources renderer active))
         (resident (get-internal-real-time))
         (shadow-end 0) (scene-end 0) (post-end 0) (finished 0))
    (draw-shadow-pass renderer pc shadow)
    (setf shadow-end (get-internal-real-time))
    (draw-scene-pass renderer frame pc scene)
    (setf scene-end (get-internal-real-time))
    (resolve-scene renderer)
    (draw-bloom renderer)
    (draw-composite renderer frame)
    (setf post-end (get-internal-real-time))
    (setf renderer (draw-ui renderer frame))
    (resolve-interface renderer)
    (setf finished (get-internal-real-time))
    (flet ((ms (a b) (/ (* 1000f0 (- b a)) internal-time-units-per-second))
           (triangles (list) (loop for b in list sum (* (batch-count b) (mesh-triangle-count (batch-mesh b))))))
      (renderer-with renderer :stats (append (renderer-stats renderer) (second scene-plan) (second shadow-plan)
        (list :scene-batches (length scene) :shadow-batches (length shadow)
              :culled-opaque culled :scene-triangles (triangles scene) :shadow-triangles (triangles shadow)
              :resident-meshes (pmap-count (renderer-meshes renderer))
              :resident-batches (pmap-count (renderer-batches renderer))
              :visible-instances (loop for b in scene sum (batch-count b))
              :cpu-submit-ms (ms started finished)
              :cpu-visibility-ms (ms started selected) :cpu-residency-ms (ms selected resident)
              :shadow-pass-reused *shadow-pass-reused*
              :cpu-shadow-ms (ms resident shadow-end) :cpu-scene-ms (ms shadow-end scene-end)
              :cpu-post-ms (ms scene-end post-end) :cpu-ui-ms (ms post-end finished)))))))
