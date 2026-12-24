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
  (when (and *host-asset-copy* (find-package :leaf))
    (let ((symbol (find-symbol "*MOBILE-BULK-COPY*" :leaf)))
      (when (and symbol (boundp symbol)) (setf (symbol-value symbol) *host-asset-copy*))))
  (load (merge-pathnames f *module-dir*) :verbose nil :print nil))
(dolist (f '("low-memory" "performance-r14" "performance-r15" "performance-r16" "streaming" "fast-shaders" "geometry-budget" "simulation-budget" "frame-meter"
             "parallel-runtime" "responsive-loop" "ui-cache" "packed-submit" "passive-render" "renderer-budget" "performance-r13" "audio-android"))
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
    (tv 'c::*cc-flags* (format nil "-I~A/include -D_GNU_SOURCE -DPLATFORM_ANDROID -D_THREAD_SAFE -DANDROID -fPIC -ffunction-sections -fdata-sections" root))
    (tv 'c:*cc-optimize* (if (equal (uiop:getenv "LEAF_AOT_PROFILE") "compact") "-Os" "-O2"))
    (tv 'c::*ld-flags* (format nil "-L~A -Wl,-z,max-page-size=16384 -Wl,--gc-sections" libs))
    (tv 'c::*ld-bundle-flags* (format nil "-shared -L~A -Wl,-z,max-page-size=16384 -Wl,--gc-sections" libs))
    (tv 'c::*ld-shared-flags* (format nil "-shared -L~A -Wl,-z,max-page-size=16384 -Wl,--gc-sections" libs))
    (tv 'c::*ld-libs* (concatenate 'string (or (uiop:getenv "LEAF_TARGET_LINK_LIBS") "-lecl -lgmp -lgc -lffi -landroid-support -ldl -lm") " -lGLESv3 -lEGL -landroid -llog -laaudio"))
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
;; Install the updated portable model DSL for native compilation; existing
;; portable module records and model registry remain unchanged.
(dolist (entry (source-forms "leaf/model.lisp"))
  (when (and (eq (first (cdr entry)) 'defmacro)
             (string= (symbol-name (second (cdr entry))) "DEFINE-MODEL"))
    (let ((*package* (car entry))) (eval (cdr entry)))))
(defun emit-form (out package form)
  (let ((*package* package) (*print-readably* t) (*print-pretty* nil))
    (format out "~&(in-package ~S)~%" (package-name package))
    (write form :stream out) (terpri out)))
(defun form-name (entry)
  (let ((form (cdr entry)))
    (and (consp form) (member (symbol-name (first form)) '("DEFUN" "DEFINE-MODEL") :test #'string=) (symbolp (second form)) (second form))))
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
(defun fast-record-copy-source (form)
  ;; ECL stores these records as ordinary structure slots. Copy once, update
  ;; only supplied fields. No old record is modified. Keyword behavior and
  ;; declared slot types match the portable generated helper.
  (let* ((name (second form)) (spec (cddr form))
         (with (intern (format nil "~A-WITH" name)))
         (record (intern "%LEAF-RECORD")) (copy (intern "%LEAF-COPY")))
    (loop while (or (stringp (first spec))
                    (and (consp (first spec)) (keywordp (caar spec)))) do (pop spec))
    (let ((supplied (loop for slot in spec collect (intern (format nil "%LEAF-SUPPLIED-~A" (first slot))))))
      `(defun ,with (,record &key ,@(loop for slot in spec for flag in supplied
                                       collect (list (first slot) nil flag)))
         (declare (type ,name ,record))
         (let ((,copy (copy-structure ,record)))
           ,@(loop for slot in spec for flag in supplied for i from 0
                   for type = (getf (cddr slot) :type t)
                   collect `(when ,flag
                              (si::structure-set ,copy ',name ,i (the ,type ,(first slot)))))
           ,copy)))))
(defun write-record-unit (path sources)
  ;; The installed portable modules own structure definitions. Compile only
  ;; immutable copy helpers, never redefine the structure or its constructor.
  (with-open-file (out path :direction :output :if-exists :supersede)
    (write-line "(declaim (optimize (speed 3) (safety 2) (debug 1)))" out)
    (dolist (source sources)
      (dolist (entry (source-forms source))
        (let ((form (cdr entry)) (*package* (car entry)))
          (when (and (consp form) (string= (symbol-name (first form)) "DEFINE-RECORD"))
            (emit-form out (car entry) (fast-record-copy-source form))))))))
(ensure-directories-exist ".qa/r12-native/")
(defparameter *units*
  '(("ffi")
    ("records" "leaf/input.lisp" "leaf/model.lisp" "leaf/frame.lisp" "leaf/surface.lisp" "leaf-gl/renderer.lisp"
     "tanuki/world.lisp" "tanuki/state.lisp" "tanuki/player.lisp" "tanuki/terrain.lisp" "tanuki/registry.lisp")
    ("input" "leaf/input.lisp" "leaf-mobile/touch.lisp" "leaf-mobile/android.lisp"
     "tanuki/save.lisp" "mobile/tanuki-mobile.lisp" "mobile/parallel-runtime.lisp" "mobile/low-memory.lisp" "mobile/frame-meter.lisp" "mobile/responsive-loop.lisp" "mobile/performance-r13.lisp")
    ("render" "leaf-gl/gpu.lisp" "leaf-gl/font.lisp" "leaf-gl/renderer.lisp" "leaf-gl/visibility.lisp"
     "mobile/low-memory.lisp" "mobile/fast-shaders.lisp" "mobile/ui-cache.lisp" "mobile/renderer-budget.lisp" "mobile/performance-r13.lisp" "mobile/performance-r15.lisp" "mobile/performance-r16.lisp")
    ("submit" "mobile/native-submit.lisp" "mobile/packed-submit.lisp")
    ("campaign" "tanuki/campaign.lisp" "tanuki/dialogue-personality.lisp"
     "tanuki/crime-encounters.lisp" "tanuki/dungeons.lisp" "tanuki/roaming-encounters.lisp" "tanuki/opening-layout.lisp" "tanuki/progression-mastery.lisp" "tanuki/progression-adventure.lisp" "tanuki/cho-companion.lisp")
    ("audio" "leaf-audio/score.lisp" "leaf-audio/instruments.lisp" "leaf-audio/mixer.lisp" "tanuki/intro-score.lisp" "tanuki/soundtrack.lisp" "tanuki/soundscape.lisp" "mobile/audio-android.lisp")
    ("hud" "leaf/shape2d.lisp" "tanuki/ui-skin.lisp" "tanuki/minimap.lisp" "tanuki/hud-layouts.lisp"
     "tanuki/arena-hud.lisp" "tanuki/gear-ui.lisp" "tanuki/grimoire-ui.lisp" "tanuki/skill-tree-ui.lisp" "tanuki/progression-ui.lisp"
     "tanuki/economy-ui.lisp" "tanuki/menu.lisp" "tanuki/ui.lisp")
    ("rigs" "leaf/mat4.lisp" "leaf/model.lisp" "tanuki/animation.lisp" "tanuki/models.lisp"
     "tanuki/animal-rigs.lisp" "tanuki/resident-avatar.lisp" "tanuki/cultures.lisp" "tanuki/serpent-hero.lisp")
    ("props" "tanuki/creatures.lisp" "tanuki/witness.lisp" "tanuki/frontier.lisp")
    ("gameplay" "leaf/fp.lisp" "leaf/spatial.lisp" "leaf/geometry.lisp" "tanuki/tactics.lisp" "tanuki/magic-progression.lisp" "tanuki/player.lisp" "tanuki/motion.lisp" "tanuki/traversal.lisp"
     "tanuki/gear.lisp" "tanuki/shrines.lisp" "tanuki/coach.lisp" "tanuki/arena-trials.lisp"
     "tanuki/pilgrimage.lisp" "tanuki/demo.lisp" "tanuki/duel.lisp" "tanuki/caravans.lisp"
     "tanuki/military.lisp" "tanuki/city-growth.lisp" "tanuki/living-world.lisp")
    ("scene" "tanuki/ui.lisp" "tanuki/view.lisp" "tanuki/flora.lisp" "tanuki/world-generator.lisp" "tanuki/low-end.lisp" "mobile/low-memory.lisp" "mobile/streaming.lisp" "mobile/geometry-budget.lisp"
     "mobile/simulation-budget.lisp" "mobile/frame-meter.lisp" "mobile/responsive-loop.lisp")
    ("simulation" "tanuki/air-laws.lisp" "tanuki/force-weaving.lisp" "tanuki/element-physics.lisp"
     "tanuki/world-physics.lisp" "tanuki/civilization.lisp" "tanuki/building-interiors.lisp"
     "tanuki/ruins.lisp" "tanuki/village-roads.lisp" "tanuki/terrain.lisp" "tanuki/chart.lisp"
     "tanuki/life-simulation.lisp" "tanuki/creature-intelligence.lisp" "tanuki/physics-laws.lisp"
     "tanuki/registry.lisp" "tanuki/world.lisp" "leaf-gl/native-kernels.lisp" "tanuki/glyph.lisp" "tanuki/school-dsl.lisp" "tanuki/game.lisp" "tanuki/step.lisp" "tanuki/frontier.lisp" "tanuki/ecosystem.lisp" "tanuki/combat.lisp" "leaf/fp.lisp" "mobile/performance-r13.lisp" "mobile/performance-r14.lisp" "mobile/performance-r15.lisp" "mobile/performance-r16.lisp" "mobile/passive-render.lisp")))
(defparameter *prop-names*
  '("IMP-MODEL" "SHELL-MODEL" "SPITTER-MODEL" "DASH-MODEL" "AMPERSAND-MODEL" "HEAD-MODEL" "KAKKO-MODEL" "BLOB-MODEL" "MOON-SHOT-MODEL" "COIN-MODEL" "INK-DROP-MODEL" "HEART-MODEL" "FRAGMENT-MODEL" "WITHERED-MODEL" "BUNBUKU-MODEL" "UME-MODEL" "CHO-MODEL" "WITNESS-MARKER" "BELL-COURT-MODEL" "FRONTIER-HOUSE" "FRONTIER-STALL" "FRONTIER-LANTERN" "FRONTIER-FOLK" "FRONTIER-HARE" "FRONTIER-BIRD" "FRONTIER-BEACON" "HUMAN-SEAL-WORKBENCH" "VILLAGE-WELL" "VILLAGE-GATE" "FOUNDRY-HALL-DETAIL" "VILLAGE-GARDEN" "VILLAGE-HOUSE-DETAIL"))
(defparameter *input-names*
  '("MOBILE-MAIN" "MOBILE-CONTROL-CONTEXT" "TOUCH-CONTEXT" "TOUCH-MODE" "TOUCH-OVERLAY-LAYOUT" "TOUCH-BUTTON-UI" "TOUCH-CENTER-LABEL" "TOUCH-SYMBOL" "R22-TRIM-LANE-CACHES" "R22-SAVE-WORKER" "R22-ENSURE-SAVE-SERVICE" "R22-QUEUE-AUTOSAVE" "R22-SAVE-BUSY-P" "R22-SAVE-RESULT" "R22-SHUTDOWN-SAVE-SERVICE" "PERFORM-REQUESTS" "ENCODE-VALUE" "ENCODE-ENTITY" "ENCODE-WORLD" "SNAPSHOT-GAME" "SAVE-HEADER" "WRITE-TEXT" "R20-RETRY-SURFACE" "SYNC-NATIVE-WINDOW" "R20-REPORT-STALLED-SCENE" "R17-MAILBOX-SEND" "R17-MAILBOX-TRY-SEND" "R17-MAILBOX-RECEIVE" "R17-MAILBOX-CLOSE" "R17-PRIVATE-CACHES" "R17-STAGE-ERROR" "R17-PIPELINE-STATE" "R17-PIPELINE-FAILURE" "R17-PIPELINE-PUBLISH-STATE" "R17-COPY-STAGE-COSTS" "R17-RESTORE-STAGE-COSTS" "R27-LANE-QUANTILE" "R27-LANE-SCORE" "R27-LANE-CALIBRATE" "R27-START-PLAYER-LANE" "R27-STOP-PLAYER-LANE" "R27-PLAYER-JOB" "R27-PLAYER-RESULT" "R27-PLAYER-LANE-ALLOWED-P" "R17-START-PIPELINE" "R17-STOP-PIPELINE" "R17-PARALLEL-AVAILABLE-P" "R17-PIPELINE-MARKER" "R17-CLEAR-MARKER" "R17-MOBILE-START" "R17-MOBILE-SYNC" "R17-OWNER-STOP" "R17-OWNER-REFRESH" "R17-OWNER-START-IF-READY" "R17-OWNER-SUBMIT" "R17-OWNER-FRAME" "CHOOSE-WINDOW-CONFIG" "R13-STEP-BUDGET-P" "INPUT-STEP" "INPUT-MERGE" "INPUT-CONSUME" "ACTION-MASK" "INPUT-HELD-P" "INPUT-PRESSED-P" "INPUT-RELEASED-P"
    "COMBINE-MOBILE-UI" "PHONE-METER-UI" "PHONE-RECORD-PRESENTATION" "PHONE-P90-INTERVAL" "TOUCH-KEYS" "TOUCH-OVERLAY" "TOUCH-INPUT" "TOUCH-EVENT" "VISIBLE-BUTTONS" "BUTTON-AT"
    "PUMP" "PUMP-INPUT-QUEUE" "HANDLE-INPUT-EVENT" "POINT-EVENT" "RUN-ANDROID" "IDLE-MENU-SNAPSHOT-P" "INPUT-ACTIVITY-P"
    "PRESENT-MOBILE-FRAME" "R12-BASE-PRESENT" "PHONE-TIMING-MS" "PHONE-SMOOTH" "MOBILE-SHELL-STEP" "MOBILE-MENU-SELECTION" "MOBILE-TITLE-FRAME"))
(defparameter *render-names*
  '("RENDER-BUDGET-GOVERNOR-UPDATE" "RENDER-BUDGET-LIMITS" "BUDGET-BATCH-ROOT" "BUDGET-GROUND-DISTANCE2" "BUDGET-BATCH-TRIANGLES" "BUDGET-PASS-BATCHES" "BUDGET-KEY-CONTAINS-P" "BUDGET-VEGETATION-KEY-P" "BUDGET-FIXED-ROOT-P" "BUDGET-BATCH-CATEGORY" "R16-UNIFORM-CONTEXT" "R16-UNIFORM-ENTRY" "R16-WRITE-UNIFORM" "R16-SET-UNIFORM-ENTRY" "R16-PASS-UNIFORMS" "R15-DIRECT-AVAILABLE-P" "R15-DIRECT-SHADER" "R15-GRADE-UNIFORMS" "R15-TONE-CHANNEL" "R15-GRADE-PIXELS" "R15-DEFAULT-GRADE-P" "R15-ENSURE-GRADE" "R15-NOISE-PIXELS" "R15-ENSURE-NOISE" "R15-RIM-BATCH-P" "MOBILE-VISIBLE-EMITTER-P" "R13-ATLAS-VERTICES" "UNIFORM-NAME" "SET-UNIFORM" "SET-UNIFORMS" "USE-PROGRAM" "PACK-V4S" "GEN-ID" "DELETE-ID" "BIND-TEXTURE-UNIT"
    "BIND-TARGET" "UI-CONVEX-P" "UI-VERTICES" "TESSELLATE-UI-ITEMS" "UI-ITEM-VERTICES" "ROUND-POINTS" "GLYPH-UV" "SOLID-UV"
    "UPLOAD-MESH" "STREAM-BUFFER" "UPLOAD-INSTANCES" "CHANGED-INSTANCE-SPAN" "UPDATE-INSTANCE-STREAM" "SAME-MESH-SOURCE-P" "UPLOAD-BATCH" "WATER-BATCH" "FRAME-BATCHES*"
    "SYNC-TEXTURES" "SYNC-RESOURCES" "FREE-GPU-BATCH" "FREE-GPU-MESH" "TRIM-RESOURCES" "TILE-KEY-P" "MERGE-VISIBLE-TILES"
    "BUILD-PASS-CONTEXT" "NEAREST-LIGHTS" "COMPUTE-LIGHT-MATRIX" "DRAW-BATCH" "BIND-SURFACE" "FULLSCREEN-TRIANGLE"
    "SHADOW-CONTENT-SAME-P" "DRAW-SHADOW-PASS" "DRAW-SCENE-PASS" "DRAW-PARTICLES" "DRAW-PARTICLES-CPU" "PARTICLE-SUBMISSION-GROUPS" "PACK-PARTICLE-DESCRIPTORS" "DRAW-COMPOSITE" "R38-UI-TIME-MS" "R38-UPLOAD-UI" "DRAW-UI" "DRAW-BLOOM" "DRAW-FRAME"
    "RESOLVE-SCENE" "RESOLVE-INTERFACE" "GROUP-OPAQUE-MATERIALS" "LOCAL-MESH-BOUNDS" "PACKED-BATCH-BOUNDS" "FRUSTUM-PLANES"
    "BOUNDS-VISIBLE-P" "VISIBLE-OPAQUE-P" "VISIBILITY-TILE-COORDINATE"
    "VISIBILITY-PARENT-BOUNDS" "VISIBILITY-PARENT-RELATION" "VISIBLE-PASS-BATCHES"))
(defparameter *scene-names*
  '("R40-CLUSTER-MESH" "R40-ACTOR-MESH" "R40-ACTOR-ROOT" "R40-ACTOR-BATCH-P" "R40-ACTOR-REDUCE-BATCH" "R40-ACTOR-LOD-FRAME" "R40-SCENERY-PROFILE" "R40-LITE-MESH-TRIANGLES" "R41-SCENERY-TIER" "R41-SCENERY-SIGNATURE" "R40-SCENERY-DISTANCE" "R40-SCENERY-GRASS-P" "R40-SCENERY-VEGETATION-P" "R40-SELECT-SCENERY" "R40-UNPACKED-SCENERY-BATCHES" "R40-TERRAIN-PROFILE" "R40-TERRAIN-KEY" "R40-TERRAIN-PAYLOAD" "R40-TERRAIN-CANDIDATES" "R40-TERRAIN-TOUCH-P" "R40-VISIBLE-TERRAIN" "R40-TERRAIN-CONTACTS" "R40-GAME-TERRAIN-BATCHES" "R40-TERRAIN-BATCH-P" "ENTITY-BATCHES" "GROUNDED-CREATURE-PARTS" "PLAYER-BATCHES" "PLAYER-MODEL-PARTS" "GROUNDED-ENTITY-PARTS" "SUPPORT-MESH-BOUNDS" "SUPPORT-POSITION-VERTICES" "ENTITY-PARTS" "ORGANIC-LOD-PARTS" "STORYBOOK-PARTS" "ENTITY-ROOT" "VIEW-ENTITY" "LIFE-WINDOW-LIGHTING" "GAME-LIGHTS" "GAME-EMITTERS" "SUPPORT-PART-DEPTH" "GAME-UI" "WORLD-FRAME" "GAME-FRAME" "CINEMATIC-FRAME" "VISIBLE-SCENERY-BATCHES" "VISIBLE-GENERATED-TERRAIN"
    "R23-STATIC-SCENERY" "STREAM-WITH-READER" "STREAM-TERRAIN-TILE" "STREAM-PRUNE" "STREAM-BATCH" "STREAM-READ-MESH" "STREAM-READ-INSTANCES"
    "LITE-BATCH" "LITE-MESH" "LITE-TILE-BATCH-P" "LITE-STOCK-MESHES" "TERRAIN-TILE-DIST" "COARSE-TERRAIN-TILE" "GAMEPLAY-DRAW-DISTANCE" "STREAM-TERRAIN-P" "PHONE-LOD-BATCH" "PHONE-LOW-MESH" "LIGHTER-WORLD-FRAME" "WORLDSIM-STEP"))
(defparameter *simulation-names*
  '("R19-PASSIVE-CACHE" "R19-ROTATE-Y-PACKED" "GEAR-RESOURCE-BATCHES" "WITNESS-BATCHES" "R16-ENTITIES-OF-KINDS" "BUILDING-CAMERA-CLEAR" "ROOM-SUPPORT-TERRAIN" "ROOM-PLAYER-COLLIDERS" "ROOM-PLAYER-STEP" "R16-COMBAT-ENTITIES" "LIVING-FOES" "NEARBY-WITH" "R16-KIND-TABLE" "R16-KIND-QUERY" "R16-DELTA-TABLE" "R16-REGISTER-DELTA" "R16-RESOLVE-WORLD-INDEX" "NATIVE-NEAR-QUERY" "ECS-MAP-NEAR-F32" "WORLD-ENTITY-LIST" "WORLD-REMOVE" "WORLD-ADD" "WORLD-UPDATE" "ENTITY-WITH-PROP" "APPLY-EFFECTS" "APPLY-EFFECT" "RUN-FOES" "FRONTIER-STEP" "ECO-ANIMALS" "ECO-CANDIDATE-GRID" "ECO-NEAR-CANDIDATES" "ECO-MOTION" "COMBAT-STEP" "R16-LOCAL-SERPENT-KEY" "R27-Y-ROOT-P" "R27-Y-ROOT-MUL" "R16-ROOT-PARTS" "R16-SERPENT-PLAYER-PARTS" "R15-TERRAIN-CELL" "R15-CONTACT-BASE" "R23-CELL-PLANE" "R15-CONTACT-PLANE" "R15-PLANE-DEPTH" "R15-FAST-SUPPORT-DEPTH" "R15-VIEW-ENTITIES" "R15-BUDGETED-FRONTIER" "R35-FRONTIER-DUE-P" "R15-SIM-MS" "R22-MARK-STAGE" "STEP-EXPLORE" "GAME-STEP" "SEQUENCE-GROUP-BY" "MESH-BOUNDS" "R24-PROP-SETTLED-P" "R24-PROP-GLOW" "R24-RETAINED-PROP" "R24-PACKED-PROP-KIND" "R14-VISUAL-ENTITY-PARTS" "R14-PACKED-KIND" "R14-IDLE-HERO-BATCHES" "R14-PREPARE-ROAD" "R14-ROAD-RISE" "R14-CONTACT-ROADS" "R14-RUIN-OVERLAP-P" "R14-CONTACT-HEIGHT" "R14-SUPPORT-VERTEX-DEPTH" "R14-VIEW-MS" "WORLD-OF-KIND" "R16-MAP-STATIC-OVERLAY" "R36-BUILD-ATLAS-LAYER" "R13-MINIMAP-ILLUSTRATION" "PARSE-TOKENS" "COMPILE-LOOM-SOURCE" "COMPILE-SPELL-SOURCE" "GAME-DIAGNOSTICS" "WORLD-PUT" "WORLD-SET-FLAG" "MESH-HEIGHT-SAMPLER" "MESH-HEIGHT-SAMPLER-FAST" "MESH-HEIGHT-SAMPLER-GENERIC"
    "ROAD-GAME-SYNC" "PACKED-ROAD-HEIGHT" "ROAD-CELL-KERNEL" "ROADBED-HEIGHT-OFFSET" "ROAD-SEGMENT-RISE" "TERRAIN-WITH-ROAD-PLAN"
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
      (if (and (probe-file obj) (member name (uiop:split-string (or (uiop:getenv "LEAF_REUSE_UNITS") "") :separator " ") :test #'string=))
          (push (namestring (truename obj)) objects)
          (progn
      (cond ((string= name "ffi") (write-ffi-unit src))
            ((string= name "records") (write-record-unit src (rest unit)))
            (t (write-function-unit src (rest unit)
                               :names (cond ((string= name "input") *input-names*) ((string= name "render") *render-names*) ((string= name "props") *prop-names*) ((member name '("hud" "gameplay" "rigs" "submit" "audio" "campaign") :test #'string=) nil) ((string= name "simulation") *simulation-names*) (t *scene-names*))
                               :aliases *aliases*)))
      (format t "~&R14 compiling ~A~%" name) (finish-output)
      (multiple-value-bind (file warnings fail)
          (if *cross-target* (compile-file src :target *cross-target* :system-p t :output-file obj :c-file t :h-file t :data-file t)
              (compile-file src :system-p t :output-file obj :c-file t :h-file t :data-file t))
        (declare (ignore warnings))
        (when (or fail (not file)) (error "R12 ~A failed" name))
        (push (namestring file) objects))))))
  (let ((output (or (uiop:getenv "LEAF_R12_OUTPUT") "dist/android/lib/arm64-v8a/leaf_r12")))
    (if *cross-target*
        (with-compilation-unit (:target *cross-target*)
          (c:build-shared-library output :lisp-files (nreverse objects) :init-name "init_leaf_r12"))
        (c:build-shared-library output :lisp-files (nreverse objects) :init-name "init_leaf_r12"))))
(when (and *cross-target* (not (uiop:getenv "LEAF_R12_OUTPUT")))
  (with-open-file (out "dist/android/leaf_r12-r55.ok" :direction :output :if-exists :supersede) (write-line "R55" out)))
(format t "~&R12 native runtime ready.~%")
(ext:quit)
