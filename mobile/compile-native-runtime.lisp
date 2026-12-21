;;;; Native R12 runtime acceleration, authored entirely in Common Lisp.
;;;; Host ECL 26.5.5 reads the exact portable module manifest and builds
;;;; an additional shared library for ARM64 Android. No phone compiler.
(require :asdf)
(require :cmp)
(pushnew :android *features*) (pushnew :leaf-mobile-build *features*)
(setf *print-case* :upcase)
(defparameter *module-dir* (truename "dist/android/precompiled/"))
;; ECL FASC is portable bytecode; restore native compiler after loading.
(defparameter *host-asset-copy*
  ;; Only used with a compiler-only host built without libffi; this copies
  ;; the already validated typed asset vector. It is not part of the APK.
  (unless (fboundp 'si::call-cfun)
    (compile nil '(lambda (raw dest)
                    (ffi:c-inline (raw dest (length raw)) (:object :object :unsigned-long) :void
                                  "__builtin_memcpy((#1)->vector.self.b8,(#0)->vector.self.b8,#2)" :one-liner t)
                    dest))))
(ext:install-bytecodes-compiler)
(dolist (f (getf (with-open-file (in (merge-pathnames "manifest.sexp" *module-dir*)) (read in)) :modules))
  (when (and *host-asset-copy* (string= f "module-124.fasc"))
    (setf (symbol-value (find-symbol "*MOBILE-BULK-COPY*" :leaf)) *host-asset-copy*))
  (load (merge-pathnames f *module-dir*) :verbose nil :print nil))
(dolist (f '("low-memory" "streaming" "fast-shaders" "geometry-budget" "simulation-budget" "frame-meter"
             "responsive-loop" "ui-cache" "renderer-budget" "performance-r13"))
  (load (format nil "mobile/~A.lisp" f) :verbose nil :print nil))
(ext:install-c-compiler)

(defparameter *cross-target* (when (uiop:getenv "LEAF_TARGET_INFO")
                              (c:read-target-info (uiop:getenv "LEAF_TARGET_INFO"))))
(defun tv (symbol value)
  (let ((entry (assoc symbol *cross-target*)))
    (if entry (setf (cdr entry) value) (push (cons symbol value) *cross-target*))))
(when *cross-target*
  (let ((clang (uiop:getenv "LEAF_CLANG")) (root (uiop:getenv "LEAF_TARGET_ROOT"))
        (libs (uiop:getenv "LEAF_TARGET_LIBS")))
    (tv 'c:*cc* clang) (tv 'c::*ld* clang)
    (tv 'c::*ecl-include-directory* (concatenate 'string root "/include/"))
    (tv 'c::*ecl-library-directory* (concatenate 'string libs "/"))
    (tv 'c::*ecl-data-directory* (concatenate 'string root "/lib/ecl-26.5.5/"))
    (tv 'c::*cc-flags* (format nil "-I~A/include -D_GNU_SOURCE -DPLATFORM_ANDROID -D_THREAD_SAFE -DANDROID -fPIC" root))
    (tv 'c:*cc-optimize* "-O2")
    (tv 'c::*ld-flags* (format nil "-L~A -Wl,-z,max-page-size=16384" libs))
    (tv 'c::*ld-bundle-flags* (format nil "-shared -L~A -Wl,-z,max-page-size=16384" libs))
    (tv 'c::*ld-shared-flags* (format nil "-shared -L~A -Wl,-z,max-page-size=16384" libs))
    (tv 'c::*ld-libs* "-lecl -lgmp -lgc -lffi -landroid-support -lGLESv3 -lEGL -landroid -llog -ldl -lm")
    (tv 'c::*ld-rpath* "")
    (pushnew :leaf-mobile-build (cdr (assoc '*features* *cross-target*)))
    (pushnew :dffi (cdr (assoc '*features* *cross-target*)))))
;; Native direct calls for Android-exported GLES and NDK functions.
;; No desktop-only GL or GLFW API is linked into the mobile library.
(setf cffi-sys:*cffi-ecl-method* (if *cross-target* :c/c++ :dlopen))

(defun source-forms (path)
  (let ((*package* (find-package :cl-user)) (result nil))
    (with-open-file (in path)
      (loop for form = (read in nil :eof) until (eq form :eof) do
        (when (and (consp form) (symbolp (first form)))
          (when (string= (symbol-name (first form)) "IN-PACKAGE")
            (setf *package* (find-package (second form))))
          (push (cons *package* form) result))))
    (nreverse result)))
(defun emit-form (out package form)
  (let ((*package* package) (*print-readably* t) (*print-pretty* nil))
    (format out "~&(in-package ~S)~%" (package-name package))
    (write form :stream out) (terpri out)))
(defun form-name (entry)
  (let ((form (cdr entry)))
    (and (consp form) (eq (first form) 'defun) (symbolp (second form)) (second form))))
(defun write-ffi-unit (path)
  (with-open-file (out path :direction :output :if-exists :supersede)
    (write-line "(declaim (optimize (speed 3) (safety 2) (debug 1)))" out)
    (dolist (entry (source-forms "leaf-gl/ffi.lisp"))
      (let ((form (cdr entry)))
        (when (and (consp form) (string= (symbol-name (first form)) "DEFINE-GL-FUNCTIONS"))
          (emit-form out (car entry)
                     (cons (first form) (remove-if (lambda (spec) (string= (second spec) "glDrawBuffer")) (rest form)))))))
    (when *cross-target*
      (dolist (entry (source-forms "leaf-mobile/android.lisp"))
        (let ((form (cdr entry)))
          (when (and (consp form) (string= (symbol-name (first form)) "BINDINGS"))
            (emit-form out (car entry)
                       (cons (first form) (remove-if-not
                                          (lambda (spec) (some (lambda (prefix) (eql 0 (search prefix (second spec))))
                                                '("ANativeWindow_" "ALooper_" "AInput" "AMotionEvent_" "AKeyEvent_" "ANativeActivity_" "egl" "__android_log_")))
                                          (rest form))))))))))
(defun write-function-unit (path sources &key names aliases)
  ;; ALIASES preserve original functions captured by mobile patch wrappers.
  ;; Last definition wins, just as loading the source modules in order does.
  (let ((defs (make-hash-table :test #'eq)) (order nil) (extra nil))
    (dolist (source sources)
      (dolist (entry (source-forms source))
        (let ((name (form-name entry)))
          (when (and name (or (null names) (member (symbol-name name) names :test #'string=)))
            (unless (gethash name defs) (push name order))
            (setf (gethash name defs) entry)
            (dolist (alias aliases)
              (destructuring-bind (file original renamed variable) alias
                (when (and (string= file source) (string= original (symbol-name name)))
                  (let* ((pkg (car entry)) (symbol (intern renamed pkg))
                         (copy (copy-list (cdr entry))))
                    (setf (second copy) symbol)
                    (push (list pkg copy variable symbol) extra)))))))))
    (with-open-file (out path :direction :output :if-exists :supersede)
      (write-line "(declaim (optimize (speed 3) (safety 2) (debug 1)))" out)
      (setf extra (nreverse extra))
      (dolist (alias extra)
        (destructuring-bind (pkg form variable symbol) alias
          (declare (ignore variable symbol))
          (emit-form out pkg form)))
      (dolist (name (nreverse order))
        (let ((entry (gethash name defs))) (emit-form out (car entry) (cdr entry))))
      (dolist (alias extra)
        (destructuring-bind (pkg form variable symbol) alias
          (declare (ignore form))
          (emit-form out pkg `(setf ,(intern variable pkg) (symbol-function ',symbol))))))))
(ensure-directories-exist ".qa/r12-native/")
(defparameter *units*
  '(("ffi")
    ("input" "leaf/input.lisp" "leaf-mobile/touch.lisp" "leaf-mobile/android.lisp"
     "mobile/tanuki-mobile.lisp" "mobile/low-memory.lisp" "mobile/frame-meter.lisp" "mobile/responsive-loop.lisp" "mobile/performance-r13.lisp")
    ("render" "leaf-gl/gpu.lisp" "leaf-gl/font.lisp" "leaf-gl/renderer.lisp" "leaf-gl/visibility.lisp"
     "mobile/low-memory.lisp" "mobile/fast-shaders.lisp" "mobile/ui-cache.lisp" "mobile/renderer-budget.lisp" "mobile/performance-r13.lisp")
    ("hud" "leaf/shape2d.lisp" "tanuki/ui-skin.lisp" "tanuki/minimap.lisp" "tanuki/hud-layouts.lisp"
     "tanuki/arena-hud.lisp" "tanuki/gear-ui.lisp" "tanuki/grimoire-ui.lisp" "tanuki/skill-tree-ui.lisp"
     "tanuki/economy-ui.lisp" "tanuki/menu.lisp" "tanuki/ui.lisp")
    ("scene" "tanuki/ui.lisp" "tanuki/view.lisp" "tanuki/low-end.lisp" "mobile/low-memory.lisp" "mobile/streaming.lisp" "mobile/geometry-budget.lisp"
     "mobile/simulation-budget.lisp" "mobile/frame-meter.lisp" "mobile/responsive-loop.lisp")
    ("simulation" "tanuki/air-laws.lisp" "tanuki/force-weaving.lisp" "tanuki/element-physics.lisp"
     "tanuki/world-physics.lisp" "tanuki/civilization.lisp" "tanuki/building-interiors.lisp"
     "tanuki/ruins.lisp" "tanuki/village-roads.lisp" "tanuki/terrain.lisp" "tanuki/chart.lisp"
     "tanuki/life-simulation.lisp" "tanuki/creature-intelligence.lisp" "tanuki/physics-laws.lisp"
     "tanuki/registry.lisp" "tanuki/world.lisp" "leaf/fp.lisp" "mobile/performance-r13.lisp")))
(defparameter *input-names*
  '("R13-STEP-BUDGET-P" "INPUT-STEP" "INPUT-MERGE" "INPUT-CONSUME" "ACTION-MASK" "INPUT-HELD-P" "INPUT-PRESSED-P" "INPUT-RELEASED-P"
    "COMBINE-MOBILE-UI" "PHONE-METER-UI" "TOUCH-KEYS" "TOUCH-OVERLAY" "TOUCH-INPUT" "TOUCH-EVENT" "VISIBLE-BUTTONS" "BUTTON-AT"
    "PUMP" "PUMP-INPUT-QUEUE" "HANDLE-INPUT-EVENT" "POINT-EVENT" "RUN-ANDROID" "IDLE-MENU-SNAPSHOT-P" "INPUT-ACTIVITY-P"
    "PRESENT-MOBILE-FRAME" "R12-BASE-PRESENT" "PHONE-TIMING-MS" "PHONE-SMOOTH" "MOBILE-SHELL-STEP" "MOBILE-MENU-SELECTION" "MOBILE-TITLE-FRAME"))
(defparameter *render-names*
  '("MOBILE-VISIBLE-EMITTER-P" "R13-ATLAS-VERTICES" "UNIFORM-NAME" "SET-UNIFORM" "SET-UNIFORMS" "USE-PROGRAM" "PACK-V4S" "GEN-ID" "DELETE-ID" "BIND-TEXTURE-UNIT"
    "BIND-TARGET" "UI-CONVEX-P" "UI-VERTICES" "TESSELLATE-UI-ITEMS" "UI-ITEM-VERTICES" "ROUND-POINTS" "GLYPH-UV" "SOLID-UV"
    "UPLOAD-MESH" "STREAM-BUFFER" "UPLOAD-INSTANCES" "SAME-MESH-SOURCE-P" "UPLOAD-BATCH" "WATER-BATCH" "FRAME-BATCHES*"
    "SYNC-TEXTURES" "SYNC-RESOURCES" "FREE-GPU-BATCH" "FREE-GPU-MESH" "TRIM-RESOURCES" "TILE-KEY-P" "MERGE-VISIBLE-TILES"
    "BUILD-PASS-CONTEXT" "NEAREST-LIGHTS" "COMPUTE-LIGHT-MATRIX" "DRAW-BATCH" "BIND-SURFACE" "FULLSCREEN-TRIANGLE"
    "DRAW-SHADOW-PASS" "DRAW-SCENE-PASS" "DRAW-PARTICLES" "DRAW-COMPOSITE" "DRAW-UI" "DRAW-BLOOM" "DRAW-FRAME"
    "RESOLVE-SCENE" "RESOLVE-INTERFACE" "GROUP-OPAQUE-MATERIALS" "LOCAL-MESH-BOUNDS" "PACKED-BATCH-BOUNDS" "FRUSTUM-PLANES"
    "BOUNDS-VISIBLE-P" "VISIBLE-OPAQUE-P" "VISIBLE-PASS-BATCHES"))
(defparameter *scene-names*
  '("ENTITY-BATCHES" "GAME-LIGHTS" "GAME-EMITTERS" "SUPPORT-PART-DEPTH" "GAME-UI" "WORLD-FRAME" "GAME-FRAME" "CINEMATIC-FRAME" "VISIBLE-SCENERY-BATCHES" "VISIBLE-GENERATED-TERRAIN"
    "STREAM-TERRAIN-TILE" "STREAM-PRUNE" "STREAM-BATCH" "STREAM-READ-MESH" "STREAM-READ-INSTANCES"
    "LITE-BATCH" "LITE-MESH" "LITE-TILE-BATCH-P" "LITE-STOCK-MESHES" "TERRAIN-TILE-DIST" "COARSE-TERRAIN-TILE" "GAMEPLAY-DRAW-DISTANCE" "STREAM-TERRAIN-P" "PHONE-LOD-BATCH" "PHONE-LOW-MESH" "LIGHTER-WORLD-FRAME" "WORLDSIM-STEP"))
(defparameter *simulation-names*
  '("SEQUENCE-GROUP-BY" "WORLD-OF-KIND" "R13-MINIMAP-ILLUSTRATION" "WORLD-PUT" "WORLD-SET-FLAG" "MESH-HEIGHT-SAMPLER"
    "ROAD-GAME-SYNC" "ROADBED-HEIGHT-OFFSET" "ROAD-SEGMENT-RISE" "TERRAIN-WITH-ROAD-PLAN"
    "TERRAIN-HEIGHT" "TERRAIN-VISUAL-HEIGHT" "RUIN-FLOOR-CONTAINING" "RUIN-FLOOR-LEVEL-AT" "RUIN-FLOOR-LEVEL"
    "RUIN-COLLIDERS" "RUIN-NEAR" "DESTRUCTIBLE-COLLIDERS" "ROOM-CURRENT" "ROOM-BUILT-P"
    "CIVIC-RESIDENT-PRESENT-P" "CIVIC-DESTROYED-P" "CIVIC-SCENERY-BATCHES" "CIVIC-VEGETATION-KEY-P"
    "WORLD-BODY-P" "BODY-LIVE-STEP" "BODY-PLAYER-CONTACT" "BODY-INTEGRATE" "BODY-COLLISION" "BODIES-OF"
    "BODY-SWEEP" "BODY-MOMENTUM" "BODY-SPEED" "BODY-MASS" "BODY-ORIGIN" "BODY-SHAPE" "BODY-RADIUS"
    "AIR-STEP" "WEAVE-STEP" "ACTIVE-WEAVES" "GROUND-MATERIAL-STEP" "AIR-VORTEX-ACTIVE-P"
    "LIFE-ENABLED-P" "LIFE-DOORS-STEP" "LIFE-MIND-WARNINGS" "LIFE-ALIVE-P" "LIFE-TOWN"
    "AI-FOE-STEP" "AI-OBSERVE" "AI-REPOSITION-EFFECTS" "REVEAL-AROUND" "CHART-CELL"
    "REGISTRY-FOE" "REGISTRY-MODEL" "REGISTRY-ALL-SHRINES" "PHYSICS-MOMENTUM-OF" "PHYSICS-SCALE"))
(defparameter *aliases*
  '(("mobile/responsive-loop.lisp" "R12-BASE-PRESENT" "R12-RAW-PRESENT" "*PHONE-ORIGINAL-PRESENT*")
    ("mobile/tanuki-mobile.lisp" "MOBILE-SHELL-STEP" "R12-RAW-SHELL-STEP" "*R10-NORMAL-STEP*")
    ("mobile/low-memory.lisp" "MOBILE-SHELL-STEP" "R12-LOW-SHELL-STEP" "*R11-SHELL-STEP-BEFORE-METER*")
    ("mobile/frame-meter.lisp" "MOBILE-SHELL-STEP" "R12-METER-SHELL-STEP" "*R12-PRIOR-SHELL-STEP*")
    ("leaf-gl/renderer.lisp" "SYNC-TEXTURES" "R12-RAW-SYNC-TEXTURES" "*R12-TEXTURE-SYNC-ORIGINAL*")
    ("mobile/low-memory.lisp" "LIGHTER-WORLD-FRAME" "R12-RAW-LIGHTER-WORLD-FRAME" "*PHONE-LIGHTER-ORIGINAL*")
    ("tanuki/ui.lisp" "GAME-UI" "R12-RAW-GAME-UI" "*R12-GAME-UI-ORIGINAL*")
    ("mobile/streaming.lisp" "GAME-FRAME" "R12-RAW-GAME-FRAME" "*R11-GAME-FRAME-BEFORE-METER*")))
(let ((objects nil))
  (dolist (unit *units*)
    (let* ((name (first unit)) (src (format nil ".qa/r12-native/~A.lisp" name))
           (obj (format nil ".qa/r12-native/~A.o" name)))
      (if (string= name "ffi")
          (write-ffi-unit src)
          (write-function-unit src (rest unit)
                               :names (cond ((string= name "input") *input-names*) ((string= name "render") *render-names*) ((string= name "hud") nil) ((string= name "simulation") *simulation-names*) (t *scene-names*))
                               :aliases *aliases*))
      (format t "~&R12 compiling ~A~%" name) (finish-output)
      (multiple-value-bind (file warnings fail)
          (if *cross-target* (compile-file src :target *cross-target* :system-p t :output-file obj :c-file t :h-file t :data-file t)
              (compile-file src :system-p t :output-file obj :c-file t :h-file t :data-file t))
        (declare (ignore warnings))
        (when (or fail (not file)) (error "R12 ~A failed" name))
        (push (namestring file) objects))))
  (let ((output (or (uiop:getenv "LEAF_R12_OUTPUT") "dist/android/lib/arm64-v8a/leaf_r12")))
    (if *cross-target*
        (with-compilation-unit (:target *cross-target*)
          (c:build-shared-library output :lisp-files (nreverse objects) :init-name "init_leaf_r12"))
        (c:build-shared-library output :lisp-files (nreverse objects) :init-name "init_leaf_r12"))))
(format t "~&R12 native runtime ready.~%")
(ext:quit)
