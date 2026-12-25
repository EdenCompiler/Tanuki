;;;; game.lisp — the game state and its one pure step function.
;;;;
;;;;     (game-step game input dt)  ->  a new game
;;;;
;;;; GAME is an immutable record. Modes:
;;;;   :explore  walk the valley, fight, talk       :draw   edit a spell in the mandala (the world stands still)
;;;;   :cast     the spell runs, one beat at a time; blots stop it and ask what to do
;;;;   :story    a full-screen card sequence        :talk   a conversation      :shop   spend mon and praise
;;;;   :journal  quests, lore, foes, ledger, map    :defeat the tanuki has fallen; a moment later it wakes at the circle
;;;;   :menu     the title screen and the pause menu (see menu.lisp)
;;;;   :photo    photo mode: the world holds still and the camera is free (see photo.lisp)
;;;; Because states are values, REWIND is just "go back to the old value". The game never touches the disk
;;;; either: to save, load or write the settings it puts a request in its OUTBOX (a list), and the program around
;;;; it (see save.lisp and play.lisp) carries the requests out and hands back the new game.
;;;;
;;;; Only :explore lets time pass in the world (WORLD-CLOCK): every other mode freezes the foes, the
;;;; way Okami's brush freezes the screen. Each step below is a small function game -> game.

(in-package :tanuki)

;;; --- Records ----------------------------------------------------------------------------------------------------

;;; --- Input bindings --------------------------------------------------------------------------------------------

(defun letter-action (char) (intern (format nil "LETTER-~A" (char-upcase char)) :keyword))
(defun digit-action (n) (intern (format nil "DIGIT-~D" n) :keyword))
(defun book-action (n) (intern (format nil "BOOK-~D" n) :keyword))

(defun key-action (code) (intern (format nil "KEY-~D" code) :keyword))

(defparameter +sign-keys+ '(44 45 46 47 61) "The punctuation keys that type into the search box: , - . / =")

(defun default-keymap ()
  (make-input-bindings
   (append '((:forward #\w) (:back #\s) (:strafe-left #\a) (:strafe-right #\d)
             (:left 263) (:right 262) (:up 265) (:down 264) (:jump 32) (:run 340 344)
             (:attack #\f) (:drum #\v) (:dodge #\c) (:journal #\j) (:hint #\h)
             (:mandala #\e) (:click 1000) (:controls 298) (:hud-detail 299) (:confirm 257) (:backspace 259) (:clear 261) (:cast 32) (:tab 258)
             (:home 268) (:end 269) (:page-up 266) (:page-down 267) (:shift 340 344) (:ctrl 341 345) (:alt 342 346)
             (:creative-debug 292) (:creative-fly 295) (:creative-tools 296) (:civilizations 297)
             (:open-ring 91) (:close-ring 93) (:pace #\m) (:step #\n) (:escape 256))
           (loop for d from 0 to 9 collect (list (digit-action d) (code-char (+ 48 d))))
           (loop for code in +sign-keys+ collect (list (key-action code) code))
           (loop for n from 1 to +book-slots+ collect (list (book-action n) (+ 289 n)))   ; F1 is key 290
           (loop for c across "ABCDEFGHIJKLMNOPQRSTUVWXYZ" collect (list (letter-action c) c)))))

(defun pressed-digit (input) (loop for d from 0 to 9 when (input-pressed-p input (digit-action d)) return d))
(defun pressed-book-key (input) (loop for n from 1 to +book-slots+ when (input-pressed-p input (book-action n)) return n))
(defun pressed-letter (input) (loop for c across "ABCDEFGHIJKLMNOPQRSTUVWXYZ" when (input-pressed-p input (letter-action c)) return c))
(defun typed-char (input)
  "The character a newly pressed key types into the search box (a US keyboard: SHIFT turns 8 into *, = into +, / into ?),
or NIL. Letters come out small; the search does not mind."
  (let ((shift (input-held-p input :shift)))
    (or (let ((c (pressed-letter input))) (and c (char-downcase c)))
        (let ((d (pressed-digit input))) (and d (if shift (char ")!@#$%^&*(" d) (digit-char d))))
        (loop for code in +sign-keys+
              when (input-pressed-p input (key-action code))
                return (if shift (ecase code (44 #\<) (45 #\_) (46 #\>) (47 #\?) (61 #\+)) (code-char code))))))

(defun advance-pressed-p (input) (or (input-pressed-p input :confirm) (input-pressed-p input :jump)))

;;; --- Construction --------------------------------------------------------------------------------------------------

(defun built-in-mods ()
  "The mods that are the game itself, in the order they are written."
  (list +core-mod+ +shrines-mod+ +combat-mod+ +vfx-mod+ +lore-mod+ +visuals-mod+ +creatures-mod+ +margin-creatures-mod+ +deeds-mod+ +margins-mod+
        +arsenal-mod+ +elemental-mod+ +traversal-mod+ +lang-mod+ +world-script-mod+ +rivals-mod+ +tutorial-mod+ +frontier-mod+ +demo-mod+ +ruins-mod+ +bestiary-mod+ +gear-mod+ +witness-mod+ +heritage-mod+ +roaming-mod+))

(defun built-in-mod-names () (mapcar #'game-mod-name (built-in-mods)))

(defvar *base-mod-registry* nil)
(defun base-mod-registry ()
  "Built-ins are immutable; authoring validation and startup share the base."
  (or *base-mod-registry* (setf *base-mod-registry* (crime-registry (install-mods (empty-registry) (built-in-mods))))))
(defun make-registry-with (mods)
  "The base game plus MODS (a list of game-mod values), installed in dependency order."
  (install-mods (base-mod-registry) mods))

(defun fresh-player (terrain)
  (destructuring-bind (x z) +start-point+
    (make-player :pos (v3 x (terrain-height terrain x z) z) :yaw 2.44)))

(defun start-rig () (make-rig :yaw -.70 :focus (v3 (first +start-point+) 2.5 (second +start-point+))))

(defun game-reset (g &key (difficulty :normal) (intro t) (earned-magic intro))
  "PURE: G with a brand-new adventure: the valley as it was, the tanuki at the circle, nothing solved. What
belongs to the program rather than the story (registry, terrain, settings, what is on disk) is kept."
  (when (dungeon-active-p (game-world g))
    (setf g (dungeon-parent-map g)))
  (when (and (fboundp 'campaign-atlas-remote-p) (campaign-atlas-remote-p (game-world g)))
    (setf g (campaign-atlas-install-map g :quoted-valley)))
  (let* ((registry (game-registry g))
         (g (game-with g :mode :explore :scene '() :queue '() :menu 0 :tab 0 :casts '() :snapshot nil :solved '()
                         :won nil :coach nil :duel nil :trial nil :creative-back nil :cast-count 0 :shake 0.0 :freeze-until 0.0 :toast "" :toast-until -1.0 :note-at -10.0 :hurt-at -10.0 :pace :normal :beat 0.0
                         :world (world-set-flag (world-set-flag (world-set-flag (world-with (build-world registry) :time (game-time g)) :difficulty difficulty) :hero-race (game-selected-race g)) :world-seed (generated-world-seed (game-terrain g)))
                         :player (fresh-player (game-terrain g)) :rig (start-rig) :editor (make-editor))))
    (let ((g (if earned-magic (game-with g :world (magic-start (game-world g))) g)))
      (when intro (setf g (body-install-world g)))
      (if (and intro (registry-story registry :intro)) (open-story g :intro) g))))

(defvar *terrain-sampling-step* 5f0)
(defvar *stock-world-templates* (make-hash-table :test #'equal))
(defun world-template (mods cells)
  "Share immutable stock terrain, scenery and chart. Every adventure still
constructs a fresh world; modded registries are always built from scratch."
  (let* ((cells (max cells (ceiling *terrain-size* *terrain-sampling-step*))) (key (list cells *terrain-size*)) (cached (and (null mods) (gethash key *stock-world-templates*))))
    (or cached
        (let* ((registry (make-registry-with mods)) (terrain (build-terrain registry :cells cells))
               (scenery (chunk-scenery (build-scenery registry terrain) (registry-meshes registry)))
               (template (list registry terrain scenery (pack-circles (scenery-colliders scenery)) (build-chart terrain))))
          (when (null mods) (setf (gethash key *stock-world-templates*) template))
          template))))

(defun new-game (&key (mods '()) (cells 576) (intro t) title (settings (make-settings)) (slots '()))
  "A game at the start. INTRO shows the opening story cards (tests and screenshots pass NIL). With TITLE the
game starts on the title screen instead, the valley turning slowly behind the menu."
  (destructuring-bind (registry terrain scenery colliders chart) (world-template mods cells)
    (let ((g (make-game :registry registry :terrain terrain :scenery scenery
                        :colliders colliders :meshes (registry-catalogue registry) :surfaces (registry-surface-table registry)
                        :world (world-set-flag (build-world registry) :hero-race :tanuki) :selected-race :tanuki :player (fresh-player terrain) :rig (start-rig)
                        :settings settings :slots slots :chart chart)))
      (if title (open-screen g :title) (game-reset g :intro intro)))))

(defun game-request (g request)
  "G with REQUEST added to its outbox, for the program around the game to carry out."
  (cond ((and (side-trip-p g) (member (first request) '(:save :load))) g)
        ;; All requests are executed against the final immutable game snapshot.
        ;; Nested progression/restoration hooks often request the same autosave.
        ;; Retain barriers and explicit manual saves in their original order.
        ((and (equal request '(:save :auto))
              (equal (first (game-outbox g)) request)) g)
        (t (game-with g :outbox (cons request (game-outbox g))))))

(defun open-screen (g screen &rest props)
  "The menu mode, showing SCREEN (:title :pause :practice :extras :settings :new :load :save :controls :mods :confirm and the rest, see MENU-ROWS). The
first screen opened is the menu's BASE (:title or :pause): ESC from there resumes, and Settings differ."
  (game-with g :mode :menu :menu 0 :scene (list* :screen screen :base screen props)))

(defun game-say (game text &optional (seconds 4.5))
  (game-with game :toast text :toast-at (game-time game) :toast-until (+ (game-time game) seconds)))

(defun presentation-say (g kind title text &optional (seconds 5f0))
  "Attach a transient illustrated story card to an already-earned event.
The ordinary toast remains the source of truth, including for mods and
existing callbacks. Scene metadata is never a world flag or a save reward."
  (let ((next (game-say g text seconds)))
    (game-with next :scene
      (list* :presentation (list :kind kind :title title :text text :at (game-time next))
             (remove-key (game-scene next) :presentation)))))

(defun presentation-event (g)
  (let ((event (getf (game-scene g) :presentation)))
    (when (and (eq (game-mode g) :explore) event
               (= (getf event :at -1f0) (game-toast-at g))
               (equal (getf event :text) (game-toast g))
               (< (game-time g) (game-toast-until g)))
      event)))

(defun active-redactor (g)
  (find :redactor (living-foes (game-registry g) (game-world g)) :key #'entity-kind))

(defun cave-interior-camera (g camera)
  "Within an arch, keep the follow camera below the ceiling and in the
   walked corridor. No clipping through the closed roof."
  (let* ((p (player-pos (game-player g)))
         (c (find-if (lambda (c) (and (< (abs (- (v3-x p) (third c))) 4.4f0)
                                     (< (abs (- (v3-z p) (fourth c))) 16f0)
                                     (< (- (v3-y p) (terrain-height (game-terrain g) (v3-x p) (v3-z p))) 3f0))) +world-caves+)))
    (when c
      (let* ((target (v3+ p (v3 0 .78f0 0)))
             (yaw (rig-yaw (game-rig g)))
             (cx (third c)) (x (clampf (+ (v3-x p) (* 2.8f0 (sin yaw))) (- cx 2.75f0) (+ cx 2.75f0)))
             (z (+ (v3-z p) (* 2.8f0 (cos yaw))))
             (eye (v3 x (+ (v3-y p) 1.85f0) z)))
        (camera-with camera :target target :eye eye :fov .85f0)))))

(defun building-camera-clear (g camera)
  "Use building footprint volumes to shorten the orbit boom before it
   enters a wall or roof. Ignore unbuilt/destroyed structures and high roofs
   outside the ray. This is separate from the player's ground collision."
  (let* ((target (camera-target camera))
         (delta (v3- (camera-eye camera) target)) (length (v3-len delta))
         (dir (v3-norm delta)) (distance length) (terrain (game-terrain g)))
    (dolist (e (if (and (member :leaf-mobile-build *features*) (fboundp 'r16-entities-of-kinds))
                   (r16-entities-of-kinds (game-world g) '(:frontier-house :village-hall :frontier-stall))
                   (world-entity-list (game-world g))))
      (when (and (member (entity-kind e) '(:frontier-house :village-hall :frontier-stall))
                 (not (entity-prop e :civic-planned)) (not (civic-destroyed-p e))
                 (< (xz-distance (entity-pos e) target) (+ length 15f0)))
        (let* ((p (entity-pos e)) (angle (entity-prop e :yaw 0f0))
               (at (terrain-point terrain (v3-x p) (v3-z p)))
               (local (v3-rotate-y (v3- target at) (- angle)))
               (ray (v3-rotate-y dir (- angle)))
               (hall (eq (entity-kind e) :village-hall))
               (stall (eq (entity-kind e) :frontier-stall))
               (plan (architect-blueprint (entity-prop e :theme :orchard) (entity-prop e :house-seed (entity-id e))
                                           (if hall :hall (entity-prop e :house-role :home))))
               (scale (entity-prop e :size 1f0))
               (x (if stall 1.75f0 (* .5f0 (+ (getf plan :width) .85f0) scale (if hall 1.22f0 1f0))))
               (z (if stall 1.55f0 (* .5f0 (+ (getf plan :depth) 1.15f0) scale (if hall 1.12f0 1f0))))
               (y (if stall 2.65f0 (* scale (if hall 14f0 12f0))))
               (hit (ray-aabb-hit local ray (v3 (- x) -.15f0 (- z)) (v3 x y z) distance)))
          (when (and hit (> hit .02f0)) (setf distance (max .68f0 (- hit .38f0)))))))
    (if (< distance length)
        (let* ((eye (v3+ target (v3* dir distance)))
               (safe-y (max (v3-y eye) (+ .36f0 (terrain-height terrain (v3-x eye) (v3-z eye))))))
          (camera-with camera :eye (v3 (v3-x eye) safe-y (v3-z eye))))
        camera)))

(defun game-camera (g)
  "The camera for this game state (the HUD projects world points through it too)."
  (cond
    ((and (eq (game-mode g) :photo) (game-photo g)) (photo-camera (game-photo g) (game-rig g) (game-terrain g)))
    ((and (eq (game-mode g) :talk)
          (or (social-resident-p (getf (game-scene g) :npc))
              (speech-atlas-location (getf (game-scene g) :npc)))
          (social-camera g)))
    ((wardrobe-open-p g) (wardrobe-camera (player-pos (game-player g)) (player-yaw (game-player g)) (game-time g)))
    (t (let* ((player (game-player g))
              (camera (rig-camera (game-rig g) (game-terrain g) :shake (if (settings-shake (game-settings g)) (game-shake g) 0.0) :time (game-time g)
                                                   :speed (player-speed-ratio player) :since-landing (- (game-time g) (player-landed-at player)))))
         (cond ((active-redactor g)
                ;; Widen the lens and raise camera slightly without changing input bearing.
                (camera-with camera :fov 1.04 :eye (v3+ (camera-eye camera) (v3 0 2.1 0))))
               ((and (member (game-mode g) '(:draw :cast)) (margin-apparatus-p g) (loom-focus-spec g))
                (let* ((spec (loom-focus-spec g)) (p (player-pos player))
                       (d (getf spec :distance)) (yaw (spell-aim-yaw g))
                       (x (+ (v3-x p) (* d (sin yaw)))) (z (+ (v3-z p) (* d (cos yaw)))))
                  (camera-with camera :target (v3 x (+ (terrain-height (game-terrain g) x z) (* .5 (getf spec :height))) z))))
               ((or (trial-p g) (dueling-p g) (spell-sandbox-p g)) (arena-view-camera camera))
               (t (or (room-camera g camera) (cave-interior-camera g camera) (cho-reveal-camera g (building-camera-clear g (ruin-camera g camera))))))))))

;;; --- The palette ---------------------------------------------------------------------------------------------------

(defun game-known-shrines (game)
  "The shrines whose words the palette offers: all of them in the training grove (which is for learning to write, not for
earning words), otherwise the ones that have been restored."
  (cond ((or (campaign-p (game-world game)) (living-world-p (game-world game)) (pilgrimage-p (game-world game))) (remove-duplicates (append (campaign-magic-shrines (game-world game)) (game-solved game))))
        ((or (coaching-p game) (creative-p game)) (mapcar #'shrine-id (registry-all-shrines (game-registry game))))
        ((demo-p (game-world game))
         (let ((w (game-world game)) (known (game-solved game)))
           (when (world-flag w :demo-petal) (setf known (adjoin :stone-garden known)))
           (when (world-flag w :demo-sun) (setf known (adjoin :moon-pool known)))
           known))
        (t (game-solved game))))

(defun game-glyph-permit (g)
  (magic-allowance (game-registry g) (game-known-shrines g) (game-world g)))

(defun game-palette (game)
  "The visible palette and its descriptions agree with the actual cast policy."
  (let* ((w (game-world game)) (permit (game-glyph-permit game)))
    (let ((entries (append (loop for (name kind doc) in (palette-entries (game-registry game) (game-known-shrines game) permit)
                  when (funcall permit name)
                    collect (list name kind (magic-word-doc w name doc)))
            (library-palette (library w)))))
      (if (school-dsl-active-p game) (school-editor-palette game entries) entries))))

(defun editor-context (game)
  "Where the cursor stands in the spell on the page (see CURSOR-CONTEXT)."
  (let ((editor (game-editor game))) (cursor-context (editor-tokens editor) (cursor-of editor))))

(defun game-shown (game)
  "What the palette shows now: the words of GAME-PALETTE that match what has been typed, with the names in reach first."
  (palette-view (game-editor game) (game-palette game) (editor-context game)))

(defun game-diagnostics (game)
  "The same glyph permission predicate used by the live VM."
  (let ((tokens (editor-tokens (game-editor game))))
    (multiple-value-bind (form blot) (compile-spell-source tokens)
      (let ((problem (and (not blot) (school-source-problem game tokens form))))
        (cond ((and (loom-source-p tokens) blot)
               (list (make-diag :start 0 :end (length tokens) :message (blot-message blot))))
              (problem (list (make-diag :start 0 :end (length tokens) :message problem)))
              (t (let ((source (if (loom-source-p tokens) (form-tokens form) tokens)))
                   (append (analyze-spell source (game-registry game)
                            (game-glyph-permit game) (library-arities (library (game-world game))))
                           (script-literal-errors source (game-glyph-permit game))))))))))

(defun fuel-for (registry pos)
  "Moonlight (VM steps) available to a spell cast at POS: the nearest shrine's budget."
  (let ((near (remove-if-not (lambda (s) (< (xz-distance (shrine-pos s) pos) 30.0)) (registry-all-shrines registry))))
    (if near (reduce #'max near :key #'shrine-fuel) 240)))

;;; --- Things within arm's reach -------------------------------------------------------------------------------

(defun nearby-with (g prop range)
  "Nearest eligible property, without sorting or building a world-sized list."
  (world-nearest-property (game-world g) prop (player-pos (game-player g)) range))

(defun nearby-npc (g) (nearby-with g :npc 3.4))
(defun npc-display-name (g nid)
  "Procedurally born citizens have no static registry row."
  (let ((npc (registry-npc (game-registry g) nid)))
    (cond ((crime-npc-key (game-world g) nid) (crime-name (crime-npc-key (game-world g) nid))) (npc (npc-name npc))
          ((campaign-atlas-npc-info (game-world g) nid)
           (first (campaign-atlas-npc-info (game-world g) nid)))
          ((npc-village-id nid) (resident-name (resident-of nid)))
          (t "Traveler"))))
(defun npc-prompt-title (g nid)
  (let ((profile (and (npc-village-id nid) (resident-of nid))))
    (if profile (format nil "~A / ~A" (npc-display-name g nid) (getf profile :role))
        (format nil "Speak to ~A" (npc-display-name g nid)))))


;;; --- Time standing still -------------------------------------------------------------------------------------

(defun idle-step (g input dt)
  "A card or menu is open: the tanuki breathes and blinks, nothing else moves."
  (when (creative-flying-p g) (return-from idle-step (creative-hover g input dt)))
  (game-with g :player (room-player-step g (game-player g) input 0.0 (game-time g) dt (game-terrain g) (destructible-colliders g) :enabled nil :waterwalk (travel-active-p (game-world g) :tidewalk))))

(defun hold-still (g input dt)
  "Mandala open or spell running: the tanuki stands, the camera draws in."
  (when (creative-flying-p g) (return-from hold-still (creative-hover g input dt t)))
  (let* ((player (room-player-step g (game-player g) input (rig-yaw (game-rig g)) (game-time g) dt (game-terrain g) (ruin-colliders g) :enabled nil :casting t :waterwalk (travel-active-p (game-world g) :tidewalk)
                              :gravity-scale (physics-scale (game-world g) nil :gravity)
                              :mass-scale (physics-scale (game-world g) nil :mass) :friction-scale (physics-scale (game-world g) nil :friction))))
    (game-with g :player player :rig (rig-step (game-rig g) input dt (player-pos player) t (game-terrain g)))))

(defun freeze-step (g input dt)
  "Hit-stop: a heavy blow has landed and the world holds its breath. The foes, the effects and the clock stand still, the tanuki holds
exactly the pose and speed it had (see PLAYER-HOLD), a key pressed meanwhile is kept for the moment it ends, and the camera can still be
turned, so the pause costs nothing but a beat of weight."
  (game-with g :player (player-hold (game-player g) input (game-time g) dt)
               :rig (rig-look (game-rig g) input dt nil)))

;;; --- Stories, talk, shop, journal -------------------------------------------------------------------------

(defun open-story (g id)
  (game-with g :mode :story :scene (if (intro-id-p id) (intro-scene g id) (list :story id :page 0))))

(defun leave-story (g)
  "The next queued story, or back to the valley."
  (if (game-queue g)
      (game-with (open-story g (first (game-queue g))) :queue (rest (game-queue g)))
      (cond ((and (pilgrimage-p (game-world g)) (eq (getf (game-scene g) :story) :pilgrim-ending))
             (if *chapter-release*
                 (game-request (open-screen (game-with g :world (world-set-flag (world-set-flag (game-world g) :pilgrimage-ending-seen t) :chapter-completed 1)) :chapter-complete) (quote (:save :auto)))
                 (open-screen g :demo-complete)))
            ((and (demo-p (game-world g)) (eq (getf (game-scene g) :story) :demo-ending)) (open-screen g :demo-complete))
            ((and (world-flag (game-world g) :witness-demo)
                  (member (getf (game-scene g) :story) '(:witness-remember :witness-rest)))
             (open-screen g :witness-complete))
            (t (game-with g :mode :explore :scene '())))))

(defun step-story (g input dt)
  (when (intro-active-p g) (return-from step-story (intro-step g input)))
  (let* ((g (idle-step g input dt))
         (g (if (and (demo-p (game-world g)) (member (getf (game-scene g) :story) '(:demo-intro :demo-court :demo-boss :demo-boss-win :demo-ending)))
                (game-with g :rig (rig-with (game-rig g) :yaw (+ (rig-yaw (game-rig g)) (* .17 dt)))) g))
         (scene (game-scene g)) (story (registry-story (game-registry g) (getf scene :story)))
         (page (getf scene :page 0)))
    (cond ((null story) (leave-story g))
          ((input-pressed-p input :escape) (leave-story g))
          ((advance-pressed-p input)
           (if (< (1+ page) (length (story-pages story)))
               (game-with g :scene (list :story (story-id story) :page (1+ page)))
               (leave-story g)))
          (t g))))

(defun begin-talk (g entity)
  "Start the conversation of the NPC standing at ENTITY. Its dialogue function sees the world as it is now."
  (when (entity-prop entity :crime-case) (return-from begin-talk (crime-begin-talk g entity)))
  (let* ((registry (game-registry g)) (nid (entity-prop entity :npc))
         (npc (or (registry-npc registry nid)
                  (campaign-atlas-npc (game-world g) nid (entity-pos entity))
                  (when (life-citizen-index nid)
                    (let ((profile (life-profile entity)))
                      (make-npc :id nid :name (resident-name profile) :kind :frontier-folk
                                :pos (entity-pos entity)
                                :dialogue (resident-dialogue profile
                                            (village-resident-dialogue (resident-name profile) (life-town entity) (getf profile :role)))))))))
    (unless npc (return-from begin-talk g))
    (multiple-value-bind (lines effects open-shop)
        (multiple-value-bind (handled lines effects shop)
            (when (fboundp 'campaign-talk) (campaign-talk (game-world g) (game-solved g) (npc-id npc)))
          (if handled (values lines effects shop)
              (multiple-value-bind (demo-handled lines effects shop)
                  (demo-talk (game-world g) (game-solved g) (npc-id npc))
                (if demo-handled (values lines effects shop)
                    (if (npc-dialogue npc)
                        (multiple-value-bind (lines effects shop) (funcall (npc-dialogue npc) (game-world g) (game-solved g))
                          (values (cond ((social-resident-p (npc-id npc)) (speech-resident-lines (game-world g) (npc-id npc) lines effects)) ((speech-character (npc-id npc)) (speech-named-lines (game-world g) (npc-id npc) lines)) (t lines)) effects shop))
                        (values (list (list (npc-name npc) "...")) '() nil))))))
      (let* ((nid (npc-id npc))
             (lesson (progression-teacher-lesson (game-world g) nid))
             (chapter (multiple-value-list (regional-chapter-dialogue (game-world g) nid)))
             (lines (append lines (first chapter) (regional-recovery-npc-lines (game-world g) nid) (progression-teacher-lines lesson)))
             (effects (append effects (second chapter) (when lesson (list (list :flag (list :research-knowledge lesson) t)))))
             (p (game-player g))
             (d (v3- (entity-pos entity) (player-pos p)))
             (g (game-with g :mode :talk :menu 0
                           :world (if (or (social-resident-p nid) (speech-atlas-location nid))
                                      (world-put (game-world g) (entity-with-prop (entity-with-prop entity :yaw (atan (- (v3-x d)) (- (v3-z d)))) :moving 0.0))
                                      (game-world g))
                           :player (player-with p :yaw (atan (v3-x d) (v3-z d)) :vel (v3 0 0 0))
                           :scene (list :npc nid :lines lines :line 0 :effects effects :shop (and open-shop (npc-shop npc)) :character-dialogue (and (not (demo-p (game-world g))) (speech-conversation-p nid))))))
        (if (and (not (demo-p (game-world g))) (social-resident-p nid) (social-memory (game-world g) :met nid) (null effects) (null lines))
            (social-hub g) (dialogue-start g))))))

(defun end-talk (g)
  "Apply what the conversation set in motion, then open the shop if it asked to."
  (let* ((scene (game-scene g))
         (g (game-with g :world (apply-effects (game-registry g) (game-world g) (getf scene :effects)))))
    (if (getf scene :shop)
        (game-with g :mode :shop :scene (list :shop (getf scene :npc)) :menu 0)
        (game-with g :mode :explore :scene '()))))

(defun remove-key (plist key)
  (loop for (k v) on plist by #'cddr unless (eq k key) append (list k v)))

(defun step-talk (g input dt)
  (let* ((g (idle-step g input dt)) (scene (game-scene g)))
    (cond ((input-pressed-p input :escape) (case (getf scene :social-stage) ((:stance :personal :campaign) (social-hub g)) (:party (cho-opening-menu g :cho)) (:speech-choice (speech-menu g :personal)) (t (end-talk g))))
          ((and (social-menu-p g) (input-pressed-p input :up))
           (game-with g :menu (mod (1- (game-menu g)) (length (social-options g)))))
          ((and (social-menu-p g) (input-pressed-p input :down))
           (game-with g :menu (mod (1+ (game-menu g)) (length (social-options g)))))
          ((and (social-menu-p g) (pressed-digit input) (plusp (pressed-digit input)))
           (or (social-select g (1- (pressed-digit input))) g))
          ((advance-pressed-p input) (social-talk-advance g))
          (t g))))

;;; The shop. Prices may depend on how many times something was bought.

(defun times-bought (world offer) (world-flag world (list :bought (offer-id offer)) 0))
(defun price-of (offer bought) (let ((p (offer-price offer))) (if (functionp p) (funcall p bought) p)))
(defun purse (hero currency) (ecase currency (:mon (hero-mon hero)) (:praise (hero-praise hero))))

(defun shop-village (g)
  (npc-village-id (getf (game-scene g) :shop)))
(defun shop-offers (g)
  (let ((all (registry-offers (game-registry g))))
    (if (shop-village g) (remove-if-not (lambda (o) (member (offer-id o) '(:rice :ink-pot))) all) all)))
(defun effective-offer-price (world offer &optional village)
  (village-price world village (price-of offer (times-bought world offer)) (offer-currency offer)))

(defun buy-offer (world offer &optional village)
  "PURE: (values world' message). Checks the limit and the purse, takes the payment, applies the effect."
  (let* ((hero (world-hero world)) (bought (times-bought world offer)) (price (effective-offer-price world offer village)))
    (cond ((and (magic-balanced-p world) (eq (offer-id offer) :inkwell) (< (magic-rank world) 5))
           (values world "Deep Inkwell requires Glyphcraft rank 5."))
          ((and (magic-balanced-p world) (eq (offer-id offer) :claws) (< (magic-rank world) 3))
           (values world "Sharpened Claws requires Glyphcraft rank 3."))
          ((not (village-trade-allowed-p world village)) (values world "The villagers will not trade with you yet."))
          ((>= bought (offer-limit offer)) (values world "Sold out."))
          ((and (offer-held offer) (>= (funcall (offer-held offer) hero) (offer-cap offer))) (values world "Your bag is full."))
          ((< (purse hero (offer-currency offer)) price)
           (values world (format nil "You need ~D ~(~A~).  You have ~D." price (offer-currency offer) (purse hero (offer-currency offer)))))
          (t (let* ((paid (ecase (offer-currency offer)
                            (:mon (hero-with hero :mon (- (hero-mon hero) price)))
                            (:praise (hero-with hero :praise (- (hero-praise hero) price)))))
                    (hero (funcall (offer-effect offer) paid)))
               (values (world-set-flag (world-with world :hero hero) (list :bought (offer-id offer)) (1+ bought))
                       (format nil "Bought ~A." (offer-label offer))))))))

(defun step-shop (g input dt)
  (when (shop-village g) (return-from step-shop (step-market (idle-step g input dt) input)))
  (let* ((g (idle-step g input dt)) (offers (shop-offers g)) (n (max 1 (length offers))))
    (cond ((input-pressed-p input :escape) (game-with g :mode :explore :scene '()))
          ((input-pressed-p input :up) (game-with g :menu (mod (1- (game-menu g)) n)))
          ((input-pressed-p input :down) (game-with g :menu (mod (1+ (game-menu g)) n)))
          ((and offers (advance-pressed-p input))
           (multiple-value-bind (world message) (buy-offer (game-world g) (nth (mod (game-menu g) n) offers) (shop-village g))
             (game-say (game-with g :world world) message 3.0)))
          (t g))))

;;; The journal: tab 0 objectives, 1 lore, 2 foes, 3 the ledger, 4 the map (where ENTER travels to a waystone).

(defun journal-tabs () '("OBJECTIVES" "LORE" "FOES" "LEDGER" "MAP" "REPUTATION" "RESIDENTS" "GLYPHS" "TRAILS"))
(defun open-map (g) (if (side-trip-p g) (game-with g :mode :journal :tab +map-tab+ :menu 0) (campaign-atlas-open g)))

(defun open-objectives (g)
  (let* ((q (current-quest g))
         (index (and q (position (quest-id q) (quest-list g) :key (lambda (e) (quest-id (car e)))))))
    (game-with g :mode :journal :tab 0 :menu (or index 0))))

(defun fast-travel (g)
  "Glide to the waystone selected on the map. Not out of a sealed ink ring."
  (when (dungeon-active-p (game-world g))
    (return-from fast-travel (game-say g "Return through the dungeon entrance before traveling." 3f0)))
  (when (campaign-atlas-remote-p (game-world g)) (return-from fast-travel (campaign-atlas-open g)))
  (let* ((stops (waystones (game-registry g) (game-solved g) (game-world g))) (stop (nth (mod (game-menu g) (length stops)) stops)))
    (if (active-arena (game-world g))
        (game-say g "The ink ring holds you here." 3.0)
        (destructuring-bind (id title x z) stop
          (let* ((tz (if (eq id :circle) z (+ z 3.0))) (ground (terrain-height (game-terrain g) x tz)))
            (game-say (game-with g :mode :explore :scene '()
                                   :world (physics-clear-player (game-world g))
                                   :player (player-with (game-player g) :pos (v3 x ground tz) :vel (v3 0.0 0.0 0.0) :kinetic-drift (v3 0 0 0) :vy 0.0 :grounded t)
                                   :rig (rig-with (game-rig g) :focus (v3 x (+ ground 1.5) tz)))
                      (format nil "You glide to ~A." title) 3.0))))))

(defun step-journal (g input dt)
  (let* ((g (idle-step g input dt)) (tabs (length (journal-tabs))) (map-p (= (game-tab g) +map-tab+))
         (stops (length (waystones (game-registry g) (game-solved g) (game-world g))))
         (count (journal-row-count g)))
    (cond ((or (input-pressed-p input :escape) (input-pressed-p input :journal) (and map-p (input-pressed-p input :letter-m)))
           (game-with g :mode :explore))
          ((input-pressed-p input :right) (game-with g :tab (mod (1+ (game-tab g)) tabs) :menu 0))
          ((input-pressed-p input :left) (game-with g :tab (mod (1- (game-tab g)) tabs) :menu 0))
          ((input-pressed-p input :home) (game-with g :menu 0))
          ((input-pressed-p input :end) (game-with g :menu (max 0 (1- count))))
          ((input-pressed-p input :page-down) (game-with g :menu (min (max 0 (1- count)) (+ (game-menu g) 8))))
          ((input-pressed-p input :page-up) (game-with g :menu (max 0 (- (game-menu g) 8))))
          ((and map-p (input-pressed-p input :confirm)) (fast-travel g))
          ((and (campaign-p (game-world g)) (= (game-tab g) 8) (input-pressed-p input :confirm)) (exploration-track g))
          ((and (campaign-p (game-world g)) (= (game-tab g) 0) (input-pressed-p input :confirm))
           (track-journal-objective g))
          ((input-pressed-p input :down) (game-with g :menu (if map-p (mod (1+ (game-menu g)) stops) (min (max 0 (1- count)) (1+ (game-menu g))))))
          ((input-pressed-p input :up) (game-with g :menu (if map-p (mod (1- (game-menu g)) stops) (max 0 (1- (game-menu g))))))
          (t g))))

(defun quest-list (g)
  "(quest . done) for every objective: main ones first, in story order, then the optional ones."
  (let ((registry (game-registry g)) (world (game-world g)) (solved (game-solved g)))
    (flet ((entry (q) (cons q (and (funcall (quest-done q) world solved) t))))
      (cond ((creative-p g) nil)
            ((dungeon-active-p world) (remove nil (list (cons (dungeon-objective g) nil) (dungeon-extra-quest g))))
            ((campaign-p world) (append (campaign-quest-list g) (mapcar #'entry (remove-if-not #'quest-side (registry-quests registry)))))
            ((living-world-p world) (mapcar #'entry (remove-if-not #'quest-side (registry-quests registry))))
            ((pilgrimage-p world) (pilgrimage-quest-list g))
            ((world-flag world :witness-demo)
             ;; A standalone demo has its own six-step campaign, not the
             ;; unrelated full adventure or optional-quest index.
             (mapcar #'entry (mapcar (lambda (q) (quest-with q :side nil)) +witness-quests+)))
            ((demo-p world) (mapcar #'entry +demo-quests+))
            (t (append (mapcar #'entry (remove-if #'quest-side (registry-quests registry)))
                       (mapcar #'entry (remove-if-not #'quest-side (registry-quests registry)))))))))

(defun track-journal-objective (g)
  (let* ((row (nth (game-menu g) (quest-list g))) (w (game-world g)) (d (dungeon-current g)))
    (unless (and row (not (cdr row))) (return-from track-journal-objective g))
    (cond (d (game-say (game-with g :world (dungeon-state-set w d :tracked
                                (if (eq (quest-id (car row)) :dungeon-current) :main :annex))) "Dungeon objective tracked." 2f0))
          ((and (campaign-p w) (find (quest-id (car row)) (campaign-quest-list g) :key (lambda (r) (quest-id (car r)))))
           (game-say (game-with g :world (world-set-flag w :campaign-tracked (quest-id (car row)))) "Objective tracked." 2f0))
          (t g))))
(defun r55-current-quest-uncached (g)
  "The first unfinished main objective, or NIL outside a story session."
  (when (dungeon-active-p (game-world g))
    (let* ((d (dungeon-current g)) (extra (dungeon-extra-quest g)))
      (return-from r55-current-quest-uncached (if (and (eq (dungeon-state (game-world g) d :tracked) :annex) extra (not (cdr extra)))
                                      (car extra) (dungeon-objective g)))))
  (when (and (not (side-trip-p g)) (campaign-p (game-world g))) (return-from r55-current-quest-uncached (campaign-current-quest g)))
  (when (or (creative-p g) (living-world-p (game-world g))) (return-from r55-current-quest-uncached nil))
  (if (pilgrimage-p (game-world g)) (pilgrimage-current-quest g)
    (if (world-flag (game-world g) :witness-demo)
      (witness-active-quest g)
      (or (witness-active-quest g) (car (find-if (lambda (entry) (and (not (cdr entry)) (not (quest-side (car entry))))) (quest-list g)))))))

(defun current-quest (g)
  "Memoize only inside a frame/step cache and only for the same game value."
  (if *world-query-cache*
      (let ((table (or (gethash :r55-quest *world-query-cache*)
                       (setf (gethash :r55-quest *world-query-cache*) (make-hash-table :test #'eq)))))
        (multiple-value-bind (quest found) (gethash g table)
          (if found quest (setf (gethash g table) (r55-current-quest-uncached g)))))
      (r55-current-quest-uncached g)))

(defun cho-hint (g)
  "Cho the moth helps. Beside a shrine that is still waiting, each ask climbs a rung of its ladder (see primer.lisp); anywhere
else she reads the next objective aloud."
  (when (cho-opening-p g) (return-from cho-hint (cho-open g)))
  (when (dungeon-active-p (game-world g))
    (return-from cho-hint (game-say g (message-format "Cho: ~A" (quest-text (current-quest g))) 7f0)))
  (when (and (not (side-trip-p g)) (campaign-p (game-world g)))
    (let ((q (campaign-current-quest g))) (return-from cho-hint (game-say g (message-format "Cho: ~A" (if q (quest-text q) "The covenant is complete. You can still explore, trade, and take side quests.")) 9f0))))
  (when (living-world-p (game-world g)) (return-from cho-hint (game-say g "Cho: This is your life. Explore, trade, study glyphs, visit a temple or choose how to face the border wars." 7.0)))
  (when (and (not (side-trip-p g)) (or (pilgrimage-p (game-world g)) (world-flag (game-world g) :witness-demo)))
    (let ((q (current-quest g)))
      (return-from cho-hint (game-say g (message-format "Cho: ~A" (if q (quest-text q) "The bell's story is complete. Explore freely or return to the title.")) 9.0))))
  (multiple-value-bind (asked text) (ask-cho g)
    (if text
        (game-say asked text 14.0)
        (let ((q (current-quest g)))
          (game-say g (message-format "Cho: ~A" (if q (quest-text q) "Everything is written down. Go and enjoy the quiet."))
                    9.0)))))

;;; --- Exploring and fighting ---------------------------------------------------------------------------------------

(defun advance-clock (g dt)
  (let ((w (game-world g))) (game-with g :world (world-with w :clock (+ (world-clock w) dt)))))

(defparameter *camera-lead* 0.20 "Seconds of travel the camera looks ahead of the tanuki, so the way it is going is the part of the valley in view.")
(defparameter *camera-lead-limit* 2.0 "The farthest, in paces, the camera ever looks ahead.")

(defun camera-lead (player)
  "(values dx dz): a step ahead of the tanuki along the way it is moving, never more than *CAMERA-LEAD-LIMIT* paces."
  (let* ((vel (player-vel player)) (len (sqrt (+ (* (v3-x vel) (v3-x vel)) (* (v3-z vel) (v3-z vel))))))
    (if (< len 0.5)
        (values 0.0 0.0)
        (let ((lead (/ (min *camera-lead-limit* (* *camera-lead* len)) len)))
          (values (* lead (v3-x vel)) (* lead (v3-z vel)))))))

(defun camera-subject (g player)
  "Where the camera looks: a little ahead of the tanuki. In a duel it looks a third of the way toward the rival (never more than four
paces), so both stay in the picture."
  (let ((rival (or (and (dueling-p g) (first (living-foes (game-registry g) (game-world g)))) (active-redactor g))) (pos (player-pos player)))
    (multiple-value-bind (lx lz) (camera-lead player)
      (if (null rival)
          (v3 (+ (v3-x pos) lx) (v3-y pos) (+ (v3-z pos) lz))
          (multiple-value-bind (ux uz dist) (direction-to pos (entity-pos rival))
            (let ((shift (min 4.0 (* 0.33 dist))))
              (v3 (+ (v3-x pos) (* ux shift) (* 0.5 lx)) (+ (v3-y pos) (if (eq (entity-kind rival) :redactor) 1.0 0.0)) (+ (v3-z pos) (* uz shift) (* 0.5 lz)))))))))

;;; --- Dust ---------------------------------------------------------------------------------------------------------

(defparameter *footfall-stride* 2.4 "Paces of running between one puff of dust and the next.")

(defun landing-p (old new) "Did the tanuki land hard on this step? (PLAYER-STEP stamps LANDED-AT when it does.)" (/= (player-landed-at old) (player-landed-at new)))

(defun footfall-p (old new)
  "Does a running foot come down on this step? The stride has crossed a multiple of *FOOTFALL-STRIDE* while the tanuki is on the ground and past a walk."
  (and (player-grounded new) (> (player-speed-ratio new) 1.3)
       (if (and (player-motion old) (player-motion new)) (motion-footfall-p old new)
           (/= (floor (player-stride old) *footfall-stride*) (floor (player-stride new) *footfall-stride*)))))

(defun raise-dust (world old new)
  "WORLD with the dust the tanuki's feet raised between the player OLD and the player NEW: a cloud and a ring on a hard landing, a small
puff at each running footfall."
  (let ((x (v3-x (player-pos new))) (z (v3-z (player-pos new))))
    (cond ((and (eq (player-action new) :roll) (not (eq (player-action old) :roll)))
           (world-flourish (world-flourish world :burst x z :lift 0.13 :size 1.35 :hue :dust :life 0.46)
                           :ring x z :lift 0.10 :size 1.1 :hue :moon :life 0.28))
          ((landing-p old new)
           (world-flourish (world-flourish world :burst x z :lift 0.15 :size 1.6 :hue :dust :life 0.5)
                           :ring x z :lift 0.1 :size 1.8 :hue :dust :life 0.35))
          ((footfall-p old new) (world-flourish world :burst x z :lift 0.1 :size 1.1 :hue :dust :life 0.4))
          (t world))))

(defun move-player (g input dt)
  "The tanuki and the camera take one step. Claws turn toward the nearest foe when a swing begins; hard landings and running feet raise dust."
  (when (creative-flying-p g) (return-from move-player (creative-flight-step g input dt)))
  (let* ((g (travel-safe-restore g)) (registry (game-registry g)) (world (game-world g)) (old (game-player g))
         (motion (multiple-value-list (physics-player-drift world dt)))
         (drift (first motion)) (world (second motion))
         (aim (when (eq (current-wish old input (game-time g)) :attack)
                (multiple-value-bind (wx wz) (move-wish input (rig-yaw (game-rig g)))
                  (let ((desired (when (> (+ (* wx wx) (* wz wz)) 0.1) (atan wx wz))))
                    (or (aim-yaw registry world (player-pos old) desired) desired (player-yaw old))))))
         (player (let ((*walk-speed* (* *walk-speed* (if (serpent-p world) 1.12f0 1f0)))
                       (*run-speed* (* *run-speed* (if (serpent-p world) 1.10f0 1f0))))
                   (room-player-step g old input (rig-yaw (game-rig g)) (game-time g) dt (game-terrain g) (ruin-colliders g)
                              :aim aim :arena (active-arena world) :glide (world-flag world :leaf-glide)
                              :gravity-scale (physics-scale world nil :gravity)
                              :mass-scale (physics-scale world nil :mass)
                              :friction-scale (* (physics-scale world nil :friction) (ground-friction-factor world (player-pos (game-player g)))) :drift drift
                              :waterwalk (and (travel-available-p g) (travel-active-p world :tidewalk)) :windstep (and (travel-available-p g) (travel-active-p world :windstep)))))
         (world (if (and (physics-momentum-of world nil)
                         (> (+ (expt (v3-x drift) 2) (expt (v3-z drift) 2)) .0001)
                         (< (+ (expt (v3-x (player-kinetic-drift player)) 2)
                               (expt (v3-z (player-kinetic-drift player)) 2)) .0001))
                    (world-set-flag world :kinetic-momentum nil) world))
         (world (raise-dust (if (> (player-glide01 player) 0.5) (count-up world :glide-time dt) world) old player)))
    (travel-track (game-with g :player player :world world
                 :rig (rig-step (game-rig g) input dt (camera-subject g player) nil (game-terrain g))) old)))

(defun run-hooks (registry event world &rest args)
  "Fold the hooks registered for EVENT over WORLD; each returns a list of effects."
  (fold (lambda (w hook) (apply-effects registry w (apply hook w args))) world (registry-hooks-for registry event)))

(defun land-blows (g dt)
  "If a swing or the belly drum lands on this step, its effects hit the world. The drum also
runs the :drum hooks (Bunbuku's ring answers to it)."
  (let* ((registry (game-registry g)) (world (game-world g)) (player (game-player g)) (pos (player-pos player))
         (blow (action-strike player (game-time g) dt)))
    (game-with g :world
               (body-blow g (case blow
                 (:slash (civic-area-damage
                          (apply-effects registry (count-up (civilian-claw-reputation registry world player) :slashes)
                                         (slash-effects registry world player (gear-claw-might world)))
                          pos (if (= (player-combo player) 3) 3.7 3.0) (+ 2 (gear-claw-might world))
                          (unless (= (player-combo player) 3) (player-yaw player))))
                 (:drum (civic-area-damage (run-hooks registry :drum (apply-effects registry (count-up world :drums)
                                                                 (cons (list :vfx :shock (v3-x pos) (v3-z pos) :lift 0.2 :size 4.8 :hue :earth :life 0.6)
                                                                       (drum-effects registry world player)))
                                   (v3-x pos) (v3-z pos)) pos 4.6f0 2))
                 (t world)) blow))))

(defun run-foes (g dt)
  (let* ((registry (game-registry g)) (world (game-world g)) (pp (player-pos (game-player g))) (clock (world-clock world))
         (world (combat-step registry world pp clock dt (game-terrain g) (ruin-colliders g)
                              :observation (make-combat-observation :velocity (player-vel (game-player g))
                                            :yaw (player-yaw (game-player g)) :action (if (eq (game-mode g) :cast) :cast (player-action (game-player g)))
                                            :warded (> (hero-ward-until (world-hero world)) clock))))
         (world (apply-effects registry world (encounter-effects registry world pp clock (game-solved g)))))
    (game-with g :world world)))

(defparameter *ink-regen* 0.35 "Ink the brush recovers per second while exploring.")

(defun regen-ink (g dt)
  (let* ((w (game-world g)) (rate (magic-regen-rate w (magic-threat-p g))))
    (game-with g :world (world-hero-update w
       (lambda (h) (hero-with h :ink (min (float (hero-max-ink h) 1.0)
                  (+ (hero-ink h) (* rate (difficulty-factor w :regen) (moon-ink-factor (world-clock w)) dt)))))))))

(defun gather-fragment (g)
  "Walking over a lore scrap picks it up: praise, a journal entry and a moment to read it."
  (let* ((e (nearby-with g :frag 1.7)) (f (and e (registry-fragment (game-registry g) (entity-prop e :frag)))))
    (if (and e f)
        (game-say (game-with g :world (history-player-record (apply-effects (game-registry g) (game-world g) (list (list :found (entity-id e) (fragment-id f)))) nil :fragment (format nil "The Wanderer discovered the record ~A." (fragment-title f))))
                  (format nil "~A: ~A  (+1 praise)" (fragment-title f) (fragment-text f)) 10.0)
        g)))

(defun mirror-up-p (world) (> (world-flag world :mirror-until -1.0) (world-clock world)))

(defun reflect-blow (g x z r)
  "The mirror takes a blow that would have landed. Nothing hurts the tanuki, and the foes standing where the blow came from
are thrown back by their own force. The tanuki is untouchable for a moment, so one swing is turned back once, not every frame."
  (let* ((registry (game-registry g)) (world (game-world g)) (player (game-player g)) (pp (player-pos player))
         (victims (remove-if-not (lambda (e) (<= (xz-distance (entity-pos e) (v3 x 0.0 z)) (+ r 1.0))) (living-foes registry world))))
    (game-with g :player (player-with player :invuln-until (+ (game-time g) 0.8))
                 :world (apply-effects registry (if (magic-balanced-p world) (world-set-flag world :mirror-until -1.0) world)
                                       (append (list (list :vfx :shock (v3-x pp) (v3-z pp) :size 3.2 :hue :mirror :life 0.5)
                                                     (list :vfx :text (v3-x pp) (v3-z pp) :lift 2.6 :hue :mirror :size 1.0 :life 1.0 :text "REFLECTED"))
                                               (loop for e in victims collect (list :damage (entity-id e) 2 (v3-x pp) (v3-z pp) :pierce t :knock 6.0)))))))

(defun dodged-blow-p (player x z r time)
  "Did the tanuki roll clear of a blow at (X, Z) with reach R? It is mid-roll, its invulnerability is still running, and the blow was
meant for where it stands."
  (and (eq (player-action player) :roll) (not (player-vulnerable-p player time))
       (<= (xz-distance (player-pos player) (v3 x 0.0 z)) (+ r 0.5))))

(defun celebrate-dodge (g)
  "The tanuki rolled clear of a blow that would have landed: a ring of light and the word DODGED where it stands, and a count for the ledger.
Once for every blow, never more than twice a second."
  (let* ((world (game-world g)) (clock (world-clock world)) (pp (player-pos (game-player g))))
    (if (< (- clock (world-flag world :dodge-at -10.0)) 0.5)
        g
        (game-with g :world (apply-effects (game-registry g) (count-up (world-set-flag world :dodge-at clock) :dodges)
                                           (list (list :vfx :ring (v3-x pp) (v3-z pp) :lift 0.3 :size 2.4 :hue :gold :life 0.5)
                                                 (list :gain :ink (if (magic-balanced-p world) .45 0.0))
                                                 (list :vfx :text (v3-x pp) (v3-z pp) :lift 2.4 :hue :gold :size 0.9 :life 0.8 :text "DODGED")))))))

(defun player-struck (g x z r damage)
  "A (:hit x z r damage) event lands if the tanuki stands in the circle, is not dodging or flinching, and is not warded. A mirror
turns it back on whoever threw it."
  (when (and (creative-p g) (world-flag (game-world g) :creative-invulnerable)) (return-from player-struck g))
  (let* ((player (game-player g)) (world (game-world g)) (hero (world-hero world)) (time (game-time g)))
    (cond ((dodged-blow-p player x z r time) (celebrate-dodge g))
          ((not (and (<= (xz-distance (player-pos player) (v3 x 0.0 z)) (+ r 0.5)) (player-vulnerable-p player time)
                     ))
           g)
          ((> (hero-ward-until hero) (world-clock world))
           (if (magic-balanced-p world)
               (game-say (game-with g :world (world-hero-update world (lambda (h) (hero-with h :ward-until -1.0)))
                                        :player (player-with player :invuln-until (+ time .25))) "Ward absorbed one hit." 1.5)
               g))
          ((mirror-up-p world) (reflect-blow g x z r))
          (t (let ((pp (player-pos player)))
               (game-with g :world (world-push-event (world-flourish (world-with world :hero (hero-with hero :hp (- (hero-hp hero) (gear-damage-taken world (scale-count damage (difficulty-factor world :damage))))))
                                                                     :burst (v3-x pp) (v3-z pp) :lift 1.0 :size 1.3 :hue :blood :life 0.5)
                                                     (list :freeze 0.06))
                            :player (player-hurt player time x z :knock (/ 9.0 (physics-scale world nil :mass))) :shake (max (game-shake g) 0.6) :hurt-at time))))))

(defun react-to-event (g event)
  "What the game itself does about one event the world reported."
  (case (first event)
    (:hit (destructuring-bind (x z r damage &optional source attack) (rest event)
            (let* ((w (game-world g)) (hp (hero-hp (world-hero w)))
                   (next (player-struck g x z r damage))
                   (outcome (cond ((< (hero-hp (world-hero (game-world next))) hp) :hit)
                                  ((and (creative-p g) (world-flag w :creative-invulnerable)) :ignored)
                                  ((dodged-blow-p (game-player g) x z r (game-time g)) :dodged)
                                  ((and (<= (xz-distance (player-pos (game-player g)) (v3 x 0 z)) (+ r .5f0))
                                        (> (hero-ward-until (world-hero w)) (world-clock w))) :blocked)
                                  (t :miss))))
              (if source (game-with next :world (ai-record-feedback (game-world next) source attack outcome)) next))))
    (:shake (game-with g :shake (max (game-shake g) (float (second event) 1.0))))
    (:freeze (if (settings-shake (game-settings g))
                 (game-with g :freeze-until (max (game-freeze-until g) (+ (game-time g) (float (second event) 1.0))))
                 g))
    (:story (when (or (creative-p g) (living-world-p (game-world g))) (return-from react-to-event g))
             (let ((story (if (and (demo-p (game-world g)) (eq (second event) :court-done)) :demo-court (second event))))
              (game-with g :queue (append (game-queue g) (list story)))))
    (:clang (if (world-flag (game-world g) :clang-hint)
                g
                (game-say (game-with g :world (world-set-flag (game-world g) :clang-hint t))
                          "CLANG! A shell shrugs off claws. Drum it open (V) or strike it with moonlight." 6.0)))
    (t g)))

(defun react-to-events (g)
  (multiple-value-bind (events world) (world-take-events (game-world g))
    (let ((g (fold #'react-to-event (game-with g :world world) events)))
      (if (and (not (living-world-p (game-world g))) (world-flag (game-world g) :won) (null (game-won g))) (game-with g :won (game-time g)) g))))

(defun begin-defeat (g)
  (game-say (game-with g :mode :defeat :scene (list :since (game-time g)) :world (count-up (game-world g) :deaths))
            "The ink closes over Poko..." 3.0))

(defun respawn (g)
  "Wake at the stone circle: hearts and ink full, a quarter of the mon lost, sealed rings reopened."
  (let* ((world (world-set-flag (world-set-flag (physics-clear-player (reset-arenas (game-world g))) :air-vortex nil) :ground-doses nil)) (hero (world-hero world))
         (pos (or (pilgrimage-checkpoint-position g) (demo-respawn-position g))) (player (fresh-player (game-terrain g)))
         (player (if pos (player-with player :pos pos) player)))
    (game-say (game-with g :mode :explore :scene '() :casts '() :player player
                           :rig (if pos (rig-with (game-rig g) :focus (v3+ pos (v3 0 1.5 0))) (start-rig))
                           :world (world-with world :hero (hero-with hero :hp (hero-max-hp hero) :ink (float (hero-max-ink hero) 1.0)
                                                                          :mon (- (hero-mon hero) (floor (hero-mon hero) 4)) :ward-until -1.0)))
              (if pos "You wake by Sunreed's gate. The ink ring has reset." "You wake at the stone circle. The ink ring has reset.") 6.0)))

(defun step-defeat (g input dt)
  (let ((g (idle-step g input dt)))
    (if (> (- (game-time g) (getf (game-scene g) :since 0.0)) 2.8) (respawn g) g)))

(defun magic-supply-ready-p (w)
  (or (not (magic-balanced-p w)) (>= (world-clock w) (world-flag w :supply-ready-at -1.0))))
(defun magic-supply-used (w)
  (if (magic-balanced-p w) (world-set-flag w :supply-ready-at (+ (world-clock w) 1.25)) w))
(defun eat-rice (g)
  "Q: a rice ball restores three hearts in earned Glyphcraft."
  (let* ((w (game-world g)) (h (world-hero w)) (balanced (magic-balanced-p w)))
    (cond ((not (magic-supply-ready-p w)) (game-say g "Wait before using another supply." 1.3))
          ((<= (hero-rice h) 0) (game-say g "No rice balls in the bag. Bunbuku sells them." 3.0))
          ((>= (hero-hp h) (hero-max-hp h)) (game-say g "Your hearts are already full." 2.5))
          (t (let* ((hp (if balanced (min (hero-max-hp h) (+ (hero-hp h) 3)) (hero-max-hp h)))
                    (w (magic-supply-used (world-with w :hero (hero-with h :rice (1- (hero-rice h)) :hp hp)))))
               (game-say (game-with g :world w)
                         (if balanced "Rice restores three hearts." "You eat a rice ball. Every heart is restored.") 3.0))))))

(defun drink-ink (g)
  "Z: a pot restores 65% of the brush, not unlimited magic."
  (let* ((w (game-world g)) (h (world-hero w)) (balanced (magic-balanced-p w))
         (cap (float (hero-max-ink h) 1f0)))
    (cond ((not (magic-supply-ready-p w)) (game-say g "Wait before using another supply." 1.3))
          ((<= (hero-pots h) 0) (game-say g "No pots of ink in the bag. Bunbuku sells them." 3.0))
          ((>= (hero-ink h) cap) (game-say g "The brush is already full." 2.5))
          (t (let* ((ink (if balanced (min cap (+ (hero-ink h) (max 2.0 (* .65 cap)))) cap))
                    (w (magic-supply-used (world-with w :hero (hero-with h :pots (1- (hero-pots h)) :ink ink)))))
               (game-say (game-with g :world w)
                         (if balanced "Ink pot restored part of the brush." "You tip a pot of ink over the brush. It is full.") 3.0))))))

;;; The spellbook: five favourite spells. In the valley the digits 1-5 cast one at once and F1-F5 open the mandala with it
;;; drawn; in the mandala F1-F5 call a spell back and Shift+F1-F5 write the one on the page into a slot.

(defun book-digit (input) (let ((d (pressed-digit input))) (and d (<= 1 d +book-slots+) d)))

(defun open-book-spell (g n)
  "F1-F5 in the valley: the mandala opens with the spell of slot N already drawn."
  (let ((tokens (book-slot (game-world g) n)))
    (if tokens
        (game-with g :mode :draw :editor (editor-load (game-editor g) (canonical-player-tokens tokens)))
        (game-say g (format nil "Slot ~D of the spellbook is empty." n) 2.5))))

(defun book-key (g input n)
  "F1-F5 in the mandala. Plain: call slot N back onto the page. With SHIFT: write the page into slot N (an empty page clears it)."
  (if (input-held-p input :run)
      (let ((tokens (editor-tokens (game-editor g))))
        (when (and (school-dsl-active-p g) tokens (find :error (game-diagnostics g) :key #'diag-severity))
          (return-from book-key (game-say g "Fix the source before binding this spell." 3.0)))
        (game-say (game-with g :world (book-put (game-world g) n tokens))
                  (if tokens (format nil "Slot ~D now holds: ~A" n (spell-title tokens)) (format nil "Slot ~D cleared." n)) 3.0))
      (let ((tokens (book-slot (game-world g) n)))
        (if tokens
            (game-with g :editor (editor-load (game-editor g) (canonical-player-tokens tokens)))
            (game-say g (format nil "Slot ~D is empty. Shift+F~D writes the page into it." n n) 3.0)))))

(defun quick-cast (g n)
  "The digits 1-5 in the valley: cast the spell of slot N without opening the mandala."
  (let ((tokens (book-slot (game-world g) n)))
    (if (null tokens)
        (game-say g (format nil "Slot ~D of the spellbook is empty. In the mandala, Shift+F~D keeps the spell on the page." n n) 4.0)
        (let ((cast (begin-cast (game-with g :editor (editor-load (game-editor g) (canonical-player-tokens tokens))))))
          (if (eq (game-mode cast) :cast)
              (game-with cast :world (count-up (game-world cast) :book-casts))
              cast)))))

;;; Photo mode: P in the valley (or the pause menu) lets the world stand still while the player frames a picture.

(defun enter-photo (g)
  "Photo mode, starting from the camera as the player had it. Not in the Training Grove or a duel, which are not the adventure."
  (if (side-trip-p g)
      (game-say g "Photo mode is for the adventure itself." 3.0)
      (game-with g :mode :photo :scene '() :menu 0
                   :photo (make-photo :yaw (rig-yaw (game-rig g)) :pitch (rig-pitch (game-rig g))))))

(defun leave-photo (g) (game-with g :mode :explore :photo nil))

(defun pose-player (g photo input dt)
  "The tanuki in photo mode: breathing and blinking, or in the casting stance if the photographer asked for that."
  (if (eq (photo-pose photo) :cast)
      (game-with g :player (room-player-step g (game-player g) input (rig-yaw (game-rig g)) (game-time g) dt (game-terrain g) (ruin-colliders g) :enabled nil :casting t :waterwalk (travel-active-p (game-world g) :tidewalk)))
      (idle-step g input dt)))

(defun step-photo (g input dt)
  "The camera obeys the keys; ENTER or SPACE takes the picture (a request for the program: it picks the file), ESC or P puts the camera away."
  (let* ((photo (photo-step (game-photo g) input dt)) (g (game-with (pose-player g photo input dt) :photo photo)))
    (cond ((or (input-pressed-p input :escape) (input-pressed-p input :letter-p)) (leave-photo g))
          ((advance-pressed-p input) (game-request (game-with g :photo (photo-with photo :shutter (game-time g))) '(:photo)))
          (t g))))

(defun explore-command (g input)
  "The keys that are not movement or blows: mandala, rewind, journal, map, the bag, Cho's hint, talking, the pause menu."
  (when (spell-sandbox-p g) (return-from explore-command (spell-sandbox-command g input)))
  (setf g (room-validate-level g))
  (when (input-pressed-p input :confirm)
    (let ((action (room-action g)))
      (when action (return-from explore-command (room-interact g action)))))
  (when (and (input-pressed-p input :confirm) (ocean-near g))
    (return-from explore-command (ocean-open g (ocean-near g))))
  (when (and (input-pressed-p input :confirm) (cavern-near g))
    (return-from explore-command (cavern-harvest g (cavern-near g))))
  (when (and (input-pressed-p input :confirm) (history-near g))
    (return-from explore-command (history-open g (history-near g))))
  (when (and (input-pressed-p input :confirm) (religion-near g))
    (return-from explore-command (religion-open g (religion-near g))))
  (when (and (input-pressed-p input :confirm) (war-front-near g))
    (return-from explore-command (war-front-open g (war-front-near g))))
  (when (and (input-pressed-p input :confirm) (railway-near g))
    (return-from explore-command (railway-open g (railway-near g))))
  (let ((special (creative-command g input)))
    (when special (return-from explore-command special)))
  (let ((npc (nearby-npc g)))
    (cond ((and (trial-p g) (or (input-pressed-p input :backspace) (input-pressed-p input :journal)
                               (input-pressed-p input :letter-m))) (game-say g "Trial runs use their own rules. No travel or rewind." 2.0)) ((input-pressed-p input :controls) (push-screen (open-screen g :pause) :controls))
          ((input-pressed-p input :hud-detail) (flip-setting g :full-hud))
          ((input-pressed-p input :letter-i) (open-gear g))
          ((input-pressed-p input :letter-k) (open-grimoire g))
          ((input-pressed-p input :letter-b) (cycle-minimap-range g))
          ((input-pressed-p input :mandala) (game-with g :mode :draw))
          ((input-pressed-p input :letter-p) (enter-photo g))
          ((and (input-pressed-p input :backspace) (game-snapshot g)) (rewind g))
          ((input-pressed-p input :journal) (open-objectives g))
          ((input-pressed-p input :letter-m) (open-map g))
          ((input-pressed-p input :letter-g) (travel-shortcut g :tidewalk))
          ((input-pressed-p input :letter-r) (travel-shortcut g :windstep))
          ((input-pressed-p input :letter-t) (travel-shortcut g :seekpath))
          ((input-pressed-p input :letter-q) (eat-rice g))
          ((input-pressed-p input :letter-z) (drink-ink g))
          ((input-pressed-p input :hint) (cho-hint g))
          ((pressed-book-key input) (open-book-spell g (pressed-book-key input)))
          ((book-digit input) (quick-cast g (book-digit input)))
          ((input-pressed-p input :escape) (open-screen g :pause))
          ((and (input-pressed-p input :confirm) (pilgrimage-near g)) (pilgrimage-interact g))
          ((and (input-pressed-p input :confirm) (witness-near g)) (witness-interact g))
          ((and (input-pressed-p input :confirm) (caravan-near g)) (caravan-interact g))
          ((and (input-pressed-p input :confirm) (dungeon-interaction g)) (dungeon-interact g))
          ((and (input-pressed-p input :confirm) (adventure-prompt g)) (adventure-interact g))
          ((and (input-pressed-p input :confirm) (ruin-interaction g)) (ruin-interact g))
          ((and (input-pressed-p input :confirm) (heritage-near g)) (heritage-interact g (heritage-near g)))
          ((and (input-pressed-p input :letter-y) (gear-near-node g)) (gear-harvest g))
          ((and (null npc) (input-pressed-p input :confirm) (gear-near-node g)) (gear-harvest g))
          ((and npc (input-pressed-p input :confirm)) (begin-talk g npc))
          ((and (input-pressed-p input :confirm) (eco-near g)) (eco-observe g (eco-near g)))
          (t g))))

;;; Record keeping: the chart, the deeds, the autosave.

(defun check-deeds (g)
  "Any achievement that has just come true goes into the ledger, with a toast."
  (let ((new (new-deeds (game-registry g) (game-world g) (game-solved g))))
    (if new
        (game-say (game-with g :world (fold #'record-deed (game-world g) new))
                  (format nil "Deed: ~{~A~^, ~}" (mapcar #'achievement-title new)) 6.0)
        g)))

(defun progress-mark (g)
  "A number that only grows as the story moves: shrines restored, rings cleared, the ending."
  (+ (length (game-solved g)) (rings-cleared (game-registry g) (game-world g)) (if (world-flag (game-world g) :won) 1 0)
     (if (demo-p (game-world g)) (demo-quest-progress (game-world g) (game-solved g)) 0)))

(defun autosave-on-progress (g)
  "Ask for an autosave when the story has moved on since the last one, but never in the middle of a fight."
  (let ((mark (progress-mark g)))
    (if (and (> mark (world-flag (game-world g) :autosave-mark 0)) (null (active-arena (game-world g))))
        (game-request (game-with g :world (world-set-flag (game-world g) :autosave-mark mark)) '(:save :auto))
        g)))

(defun note-region (g)
  "Crossing into another region puts its name on the screen."
  (when (and (not (side-trip-p g)) (ruin-near g)) (return-from note-region g))
  (let ((pos (player-pos (game-player g))))
    (multiple-value-bind (world banner) (enter-region (game-registry g) (game-world g) (v3-x pos) (v3-z pos))
      (let ((g (game-with g :world world))) (if banner (game-say g banner 6.0) g)))))

(defun keep-records (g dt)
  "Chart the ground under the tanuki's feet every step; check deeds and autosave four times a second."
  (let* ((pos (player-pos (game-player g)))
         (g (note-region (game-with g :world (reveal-around (game-world g) (v3-x pos) (v3-z pos))))))
    (if (and (< (mod (game-time g) 0.25) dt) (not (side-trip-p g))) (autosave-on-progress (check-deeds g)) g)))

(defun frozen-p (g)
  "Hit-stop: for a few frames after a heavy blow the whole world holds still, and the blow lands with some weight."
  (< (game-time g) (game-freeze-until g)))

#+leaf-mobile-build (declaim (special *r15-sim-costs*))
(eval-when (:compile-toplevel :load-toplevel :execute)
  (unless (macro-function 'r15-sim-timed)
    (defmacro r15-sim-timed (category form) (declare (ignore category)) form)))
(defun step-explore (g input dt)
  (when (or (dungeon-active-p (game-world g)) (campaign-atlas-remote-p (game-world g)))
    (return-from step-explore (campaign-atlas-step g input dt)))
  (when (boundp '*r15-sim-costs*) (clrhash *r15-sim-costs*))
  (if (frozen-p g)
      (freeze-step g input dt)
      (let* ((g (advance-clock g dt))
             (g (if #+leaf-mobile-build (fboundp 'r15-sim-ms) #-leaf-mobile-build nil
                    (r15-sim-timed :air (game-with g :world (air-step (game-registry g) (game-world g) (player-pos (game-player g)) dt (game-terrain g) (ruin-colliders g))))
                    (game-with g :world (air-step (game-registry g) (game-world g) (player-pos (game-player g)) dt (game-terrain g) (ruin-colliders g)))))
             (before (game-player g))
             (g (if #+leaf-mobile-build (fboundp 'r15-sim-ms) #-leaf-mobile-build nil (r15-sim-timed :move (move-player g input dt)) (move-player g input dt))) (g (if #+leaf-mobile-build (fboundp 'r15-sim-ms) #-leaf-mobile-build nil (r15-sim-timed :contacts (body-player-contact g before)) (body-player-contact g before)))
             (g (land-blows g dt)) (g (if #+leaf-mobile-build (fboundp 'r15-sim-ms) #-leaf-mobile-build nil (r15-sim-timed :bodies (body-live-step g dt)) (body-live-step g dt))) (g (if #+leaf-mobile-build (fboundp 'r15-sim-ms) #-leaf-mobile-build nil (r15-sim-timed :foes (run-foes g dt)) (run-foes g dt))) (g (if (fboundp 'r15-budgeted-frontier) (r15-sim-timed :frontier (r15-budgeted-frontier g dt)) (frontier-step g dt))) (g (if #+leaf-mobile-build (fboundp 'r15-sim-ms) #-leaf-mobile-build nil (r15-sim-timed :civil (worldsim-step g dt)) (worldsim-step g dt)))
             (g (if #+leaf-mobile-build (fboundp 'r15-sim-ms) #-leaf-mobile-build nil (r15-sim-timed :misc (react-to-events (travel-collect (gather-fragment (regen-ink g dt))))) (react-to-events (travel-collect (gather-fragment (regen-ink g dt)))))) (g (if #+leaf-mobile-build (fboundp 'r15-sim-ms) #-leaf-mobile-build nil (r15-sim-timed :journal (keep-records g dt)) (keep-records g dt))))
        (cond ((<= (hero-hp (game-hero g)) 0) (cond ((spell-sandbox-p g) (spell-sandbox-respawn g)) ((creative-p g) (creative-respawn g)) ((or (dueling-p g) (trial-p g)) g) (t (begin-defeat g))))
              ((game-queue g) (leave-story g))
              (t (social-flush-save (explore-command g input)))))))

;;; --- Drawing ------------------------------------------------------------------------------------------------------------

(defun literal-entry (editor)
  "What the search box holds, taken exactly as typed: a number, or a name of one's own. NIL when it is neither."
  (let ((text (string-downcase (editor-query editor))))
    (cond ((parse-number-text text) (list (parse-number-text text) :number ""))
          ((valid-name-text-p text) (list (name-token text) :name "")))))

(defun accept-entry (g input)
  "ENTER: write the selected entry at the cursor. With SHIFT a verb goes in bare, without a ring of its own; with CTRL what was
typed goes in just as it was typed."
  (let ((editor (game-editor g)))
    (if (input-held-p input :ctrl)
        (editor-accept editor (literal-entry editor) (editor-context g) :bare t)
        (editor-accept editor (editor-selected-entry editor (game-shown g)) (editor-context g) :bare (or (and (school-dsl-active-p g) (margin-apparatus-p g)) (input-held-p input :shift))))))

(defun query-char-p (char) (or (alphanumericp char) (find char "-+*/<>=!?%_.")))

(defun edit-chord (g input)
  "CTRL and a key: the editing commands that are not about the cursor's place. Returns the editor, or NIL if no chord was pressed."
  (let ((ed (game-editor g)))
    (flet ((pressed (key) (input-pressed-p input key)))
      (cond ((pressed :letter-z) (if (input-held-p input :shift) (editor-redo ed) (editor-undo ed)))
            ((pressed :letter-y) (editor-redo ed))
            ((pressed :letter-c) (editor-copy ed))
            ((pressed :letter-x) (editor-cut ed))
            ((pressed :letter-v) (editor-paste ed))
            ((pressed :letter-d) (editor-duplicate ed))
            ((pressed :letter-w) (editor-wrap ed))
            ((pressed :letter-u) (editor-unwrap ed))))))

(defun edit-with-input (g input)
  "One keypress of editing: (game input) -> editor. The arrows walk the rings (CTRL: over whole rings, out of and into them;
ALT with left and right: carry the next thing along); UP and DOWN choose in the palette; letters, digits and signs are typed into
the search box; ENTER writes the chosen entry; [ makes a ring and ] leaves it."
  (let* ((ed (game-editor g)) (ctrl (input-held-p input :ctrl)) (alt (input-held-p input :alt)) (shift (input-held-p input :shift))
         (count (length (game-shown g))))
    (flet ((pressed (key) (input-pressed-p input key)))
      (cond ((pressed :left) (cond (ctrl (editor-along ed -1)) (alt (editor-swap ed -1)) (t (editor-left ed))))
            ((pressed :right) (cond (ctrl (editor-along ed 1)) (alt (editor-swap ed 1)) (t (editor-right ed))))
            ((pressed :up) (if ctrl (editor-out ed) (editor-move ed count -1)))
            ((pressed :down) (if ctrl (editor-in ed) (editor-move ed count 1)))
            ((pressed :home) (editor-home ed))
            ((pressed :end) (editor-end ed))
            ((pressed :page-up) (editor-category-step ed -1))
            ((pressed :page-down) (editor-category-step ed 1))
            ((pressed :tab) (editor-category-step ed (if shift -1 1)))
            ((pressed :open-ring) (editor-insert-ring ed))
            ((pressed :close-ring) (editor-step-out ed))
            ((pressed :backspace) (editor-backspace ed))
            ((and (pressed :clear) (not ctrl)) (if shift (editor-clear ed) (editor-delete ed)))
            ((pressed :confirm) (accept-entry g input))
            (ctrl (or (edit-chord g input) ed))
            (t (let ((char (typed-char input))) (if (and char (query-char-p char)) (editor-type ed char) ed)))))))

;;; Trying a spell on a copy of the world, and keeping words in the library

(defun spell-aim-yaw (g)
  "The camera looks toward the target, opposite its orbit bearing.
   Capture this angle once when casting; no homing or aim snapping."
  (float (+ (rig-yaw (game-rig g)) +pi+) 1f0))
(defun ghost-cast (g)
  "PURE: cast the page on the world as it is now and report what it would have come to, without touching the game: a plist of
:STATUS (:done :blot :exhausted or :nothing), :STEPS, :FUEL, :VALUE, :EFFECTS (how many things it did), :INK (how much it cost),
:NOTES (what SAY wrote) and :MESSAGE (what a blot said). The world is a value, so a trial costs nothing."
  (let ((tokens (editor-tokens (game-editor g))))
    (multiple-value-bind (form blot) (compile-spell-source tokens)
      (let ((problem (and (not blot) (school-source-problem g tokens form))))
        (when problem (setf blot (make-blot :kind :syntax :message problem :restarts nil))))
      (if blot
          (list :status :nothing :message (blot-message blot))
          (let* ((registry (game-registry g)) (world (school-for-spell (game-world g) tokens)) (pos (player-pos (game-player g)))
                 (world (if (magic-balanced-p world) (world-set-flag world :glyph-uses 0) world))
                 (fuel (fuel-for registry pos)) (ink (hero-ink (world-hero world))) (effects 0) (notes '()) (beats 0)
                 (cast (make-cast :vm (make-spell-vm form :fuel fuel :env (library-env (library world))) :form form :pos pos :discipline (mastery-discipline world) :permit (and (magic-balanced-p world) (game-glyph-permit g)) :yaw (spell-aim-yaw g) :tokens tokens :fuel fuel)))
            (loop while (and (eq (vm-status (cast-vm cast)) :running) (< beats 4000))
                  do (multiple-value-setq (cast world) (beat-cast registry world cast))
                     (incf beats)
                     (dolist (fx (vm-last-effects (cast-vm cast)))
                       (incf effects)
                       (when (eq (first fx) :note) (push (second fx) notes))))
            (let ((vm (cast-vm cast)))
              (list :status (vm-status vm) :steps (vm-steps vm) :fuel fuel :value (vm-value vm) :effects effects
                    :ink (max 0.0 (- ink (hero-ink (world-hero world)))) :notes (reverse notes)
                    :message (and (vm-blot vm) (blot-message (vm-blot vm))))))))))

(defun try-page (g)
  "CTRL+T: a trial cast of the page, the result kept in the editor until the page changes."
  (game-with g :editor (editor-with (game-editor g) :ghost (ghost-cast g))))

(defun keep-word (g)
  "CTRL+S: write the word on the page into the library. The page is a (defword ...) ring, or the node at the cursor is one; or the
search box holds a name, and the whole page becomes that word with no parameters."
  (when (school-dsl-active-p g)
    (return-from keep-word (open-grimoire g :inscribe)))
  (let* ((ed (game-editor g)) (tokens (editor-tokens ed)) (at (cursor-of ed)) (node (node-at-cursor tokens at))
         (here (and node (subseq tokens (car node) (cdr node))))
         (name (let ((text (string-downcase (editor-query ed)))) (and (valid-name-text-p text) (name-token text))))
         (word (cond ((and here (library-word-name here)) here)
                     ((library-word-name tokens) tokens)
                     ((and name tokens) (append (list :open :defword name :open :close) tokens (list :close))))))
    (if (null word)
        (game-say g "Nothing to keep: put a (defword name (params) body) on the page, or type a name and press CTRL+S to keep the page itself." 5.0)
        (let ((new (library-put (game-world g) word)))
          (if (eq new (game-world g))
              (game-say g "The library is full." 3.0)
              (game-say (game-with g :world new :editor (editor-reset-query ed))
                        (format nil "Kept ~(~A~) in your library. It is under MINE in the palette." (library-word-name word)) 4.0))))))

(defun forget-word (g)
  "CTRL+DELETE: take the selected word of the palette out of the library."
  (let* ((ed (game-editor g)) (entry (editor-selected-entry ed (game-shown g))))
    (if (and entry (eq (second entry) :mine))
        (game-say (game-with g :world (library-remove (game-world g) (first entry))) (format nil "~(~A~) is gone from your library." (first entry)) 3.0)
        (game-say g "Select one of your own words (the MINE tab) to remove it." 3.0))))

(defun step-draw (g input dt)
  (let ((g (hold-still g input dt)) (ctrl (input-held-p input :ctrl)))
    (cond ((input-pressed-p input :escape)
           (if (plusp (length (editor-query (game-editor g))))
               (game-with g :editor (editor-reset-query (game-editor g)))
               (game-with g :mode :explore)))
          ((input-pressed-p input :cast) (begin-cast g))
          ((and ctrl (input-pressed-p input :letter-k)) (open-grimoire g :inscribe))
          ((and ctrl (input-pressed-p input :letter-s)) (keep-word g))
          ((and ctrl (input-pressed-p input :letter-t)) (try-page g))
          ((and ctrl (input-pressed-p input :clear)) (forget-word g))
          ((pressed-book-key input) (book-key g input (pressed-book-key input)))
          (t (game-with g :editor (edit-with-input g input))))))

;;; --- Casting ----------------------------------------------------------------------------------------------------------

(defun begin-cast (g)
  "Parse the mandala. A parse blot with a repair restart is repaired for the player (and said so)."
  (when (and (magic-threat-p g)
             (or (not (magic-ready-p (game-world g))) (not (eq (player-action (game-player g)) :none))))
    (return-from begin-cast (game-say (game-with g :mode :explore) "Finish your movement or recover the brush before casting." 1.2)))
  (let ((tokens (editor-tokens (game-editor g))))
    (multiple-value-bind (form blot) (compile-spell-source tokens)
      (let ((problem (and (not blot) (school-source-problem g tokens form))))
        (when problem (setf blot (make-blot :kind :syntax :message problem :restarts nil))))
      (if blot
          (let ((fix (find-if (lambda (r) (member r '(:close-rings :drop-stray))) (blot-restarts blot))))
            (if fix
                (game-say (game-with g :editor (editor-load (game-editor g) (repair-tokens tokens blot fix)))
                            (format nil "~A Restart ~(~A~) applied: cast again." (blot-message blot) fix) 6.0)
                (game-say g (blot-message blot))))
          (let* ((pos (player-pos (game-player g))) (fuel (fuel-for (game-registry g) pos)) (world (school-for-spell (public-magic-reputation (game-world g) pos) tokens))
                 (world (if (magic-balanced-p world) (world-set-flag world :glyph-uses 0) world)))
            (game-with g :mode :cast :pace :normal :beat 0.0 :cast-count (1+ (game-cast-count g))
                         :snapshot (cons world (game-solved g))
                         :world (guided-world g tokens (world-set-flag world :casts (1+ (world-flag world :casts 0))))
                         :casts (list (make-cast :vm (make-spell-vm form :fuel fuel :env (library-env (library world))) :form form :pos pos :discipline (mastery-discipline world) :yaw (spell-aim-yaw g) :permit (and (magic-balanced-p world) (game-glyph-permit g))
                                                 :release-at (float (+ (game-time g) (if (magic-balanced-p world) (magic-windup world) 0.0)) 1f0) :kind :you
                                                 :tokens tokens :fuel fuel))))))))

(defun echo-cast (world echo &optional permit)
  "A (pool-id leaf) request from the world becomes a new cast at the pool."
  (destructuring-bind (pool-id leaf) echo
    (make-cast :vm (make-spell-vm (list :moon (list :%value leaf)) :fuel 300) :form (leaf-value-form leaf) :kind :echo :fuel 300 :permit permit
               :pos (entity-pos (world-entity world pool-id)) :tokens (form-tokens (leaf-value-form leaf)))))

(defun beat-cast (registry world cast)
  "One beat of one cast. PURE: (values cast' world')."
  (let* ((vm (vm-step (cast-vm cast) (make-spell-ctx :registry registry :world world :discipline (and (eq (cast-kind cast) :you) (or (cast-discipline cast) (mastery-discipline world))) :caster-pos (cast-pos cast) :caster-yaw (cast-yaw cast) :permit (cast-permit cast)
                                          :range 14.0)))
         (world (apply-effects registry world (vm-last-effects vm)))
         (world (if (and (eq (cast-kind cast) :you) (null (vm-effects (cast-vm cast)))
                         (vm-last-effects vm) (not (member (vm-status vm) '(:blot :exhausted))))
                    (calligraphy-release-world world cast) world)))
    (if (and (eq (cast-kind cast) :echo) (eq (vm-status vm) :blot))
        (values (cast-with cast :vm (vm-with vm :status :done :blot nil))
                (world-note world (format nil "The echo faltered: ~A" (blot-message (vm-blot vm)))))
        (values (cast-with cast :vm vm) world))))

(defun beat-casts (g)
  "Advance every running cast by one beat, then start any echoes the world is holding."
  (let* ((registry (game-registry g))
         (acc (fold (lambda (acc cast)
                      (destructuring-bind (world . done) acc
                        (if (eq (vm-status (cast-vm cast)) :running)
                            (multiple-value-bind (c w) (beat-cast registry world cast) (cons w (cons c done)))
                            (cons world (cons cast done)))))
                    (cons (game-world g) '()) (game-casts g))))
    (multiple-value-bind (echoes world) (world-take-echoes (car acc))
      (game-with g :world world
                   :casts (append (reverse (cdr acc)) (mapcar (lambda (e) (echo-cast world e (and (main-cast g) (cast-permit (main-cast g))))) echoes))))))

(defun casting-done-p (g) (notany (lambda (c) (eq (vm-status (cast-vm c)) :running)) (game-casts g)))

(defun pace-rate (pace) (ecase pace (:normal 16.0) (:slow 3.5) (:paused 0.0)))
(defun next-pace (pace) (ecase pace (:normal :slow) (:slow :paused) (:paused :normal)))

;;; Rewinding. The mandala freezes the world, so right after a cast the whole world can go back (hearts
;;; and ink too: you get your ink back). Later, only the PUZZLE world goes back: lanterns, stones,
;;; sprouts. The tanuki's purse, the foes, the flags and the shrines already restored stay as they are,
;;; so rewinding can never be used to farm praise or to heal.

(defun living-entity-p (registry e)
  "Foes, pickups, characters, lore scraps and rings: things a late rewind must leave alone."
  (or (registry-foe registry (entity-kind e)) (member (entity-kind e) '(:drop :blob :moon-shot :arena :kakko :world-body))
      (entity-prop e :npc) (entity-prop e :frag)))

(defun rewind-world (registry before now &key full)
  "PURE: NOW with the puzzle entities taken from BEFORE (or, with FULL, simply BEFORE). The clocks stay current."
  (if full
      (world-with before :time (world-time now) :clock (world-clock now))
      (let ((puzzle (remove-if (lambda (e) (living-entity-p registry e)) (world-entity-list before)))
            (live (remove-if-not (lambda (e) (living-entity-p registry e)) (world-entity-list now))))
        (guide-undone registry before
                      (world-with now :echoes '()
                                      :entities (fold (lambda (m e) (pmap-put m (entity-id e) e)) (pmap-empty) (append puzzle live)))))))

(defun rewind (g)
  "Go back to the world as it was before the last spell. (Immutable data makes this nearly one line.)"
  (when (magic-threat-p g)
    (return-from rewind (game-say g "Combat cannot be rewound." 1.5)))
  (destructuring-bind (world . solved) (game-snapshot g)
    (let* ((casting (and (eq (game-mode g) :cast) (not (magic-balanced-p (game-world g)))))
           (back (game-with g :world (rewind-world (game-registry g) world (game-world g) :full casting)
                              :solved (if casting solved (game-solved g)) :snapshot nil :casts '() :mode :explore)))
      (game-say (game-with back :world (count-up (game-world back) :rewinds)) "The moon turns back time." 3.0))))

(defun finish-cast (g text)
  (let* ((w (game-world g))
         (w (if (and (magic-balanced-p w) (plusp (world-flag w :glyph-uses 0)))
                (magic-cooldown-world w) w)))
    (game-say (game-with g :world w :mode :explore :casts '()) text)))

(defun handle-blot (g input)
  "The main spell has blotted: R retries the form, S skips it, U substitutes the suggestion."
  (let* ((blot (vm-blot (cast-vm (main-cast g))))
         (restart (cond ((input-pressed-p input :letter-r) :retry) ((input-pressed-p input :letter-s) :skip)
                        ((input-pressed-p input :letter-u) :substitute))))
    (if (and restart (member restart (blot-restarts blot)))
        (game-with g :casts (cons (cast-with (main-cast g) :vm (vm-restart (cast-vm (main-cast g)) restart)) (rest (game-casts g))))
        g)))

(defun step-cast (g input dt)
  (let* ((g (hold-still g input dt))
         (pace (if (magic-threat-p g) :normal (if (input-pressed-p input :pace) (next-pace (game-pace g)) (game-pace g))))
         (acc (+ (game-beat g) (* (if (and (magic-balanced-p (game-world g)) (eq pace :normal)) 24.0 (pace-rate pace)) dt) (if (and (eq pace :paused) (input-pressed-p input :step)) 1.0 0.0)))
         (beats (floor acc))
         (g (game-with g :pace pace :beat (- acc beats))))
    (cond ((and (input-pressed-p input :backspace) (not (trial-p g))) (rewind g))
          ((input-pressed-p input :escape) (finish-cast g "You let the spell go."))
          ((and (main-cast g) (< (game-time g) (cast-release-at (main-cast g))))
           (game-with g :beat 0.0))
          ((main-blotted-p g) (handle-blot g input))
          (t (let ((g (fold (lambda (g i) (declare (ignore i)) (if (main-blotted-p g) g (beat-casts g))) g (make-list beats))))
               (cond ((main-blotted-p g) g)
                     ((casting-done-p g)
                      (finish-cast (progression-practice (mastery-practice g)) (if (eq (vm-status (cast-vm (main-cast g))) :exhausted)
                                         "The moon ran out of light: the spell was cut short."
                                         (if (and (consp (cast-form (main-cast g)))
                                                  (assoc (first (cast-form (main-cast g))) +travel-spells+)
                                                  (world-notes (game-world g)))
                                             (first (world-notes (game-world g)))
                                             (format nil "The spell settles. (~D steps)" (vm-steps (cast-vm (main-cast g))))))))
                     (t g)))))))

;;; --- Shrines ----------------------------------------------------------------------------------------------------------------

(defun solve-shrine (g shrine)
  (let ((registry (game-registry g)) (p (shrine-pos shrine)))
    (presentation-say (game-with g :solved (cons (shrine-id shrine) (game-solved g))
                             :world (run-hooks registry :shrine-solved
                                               (world-flourish (world-flourish (world-flourish (game-world g) :pillar (v3-x p) (v3-z p) :size 3.0 :hue :gold :life 1.6)
                                                                               :shock (v3-x p) (v3-z p) :lift 0.3 :size 18.0 :hue :gold :life 1.4)
                                                               :flash (v3-x p) (v3-z p) :size 0.5 :hue :gold :life 0.9)
                                               shrine))
                :restoration (shrine-title shrine)
                (format nil "~A is restored!~@[ New: ~{~(~A~)~^, ~}~]" (shrine-title shrine) (shrine-grants shrine)) 7.0)))

(defun check-shrines (g)
  (when (creative-p g) (return-from check-shrines g))
  (let* ((registry (game-registry g)) (solved (game-solved g)) (world (game-world g))
         (done (remove-if-not (lambda (s) (and (not (member (shrine-id s) solved))
                                               (every (lambda (r) (member r solved)) (shrine-requires s))
                                               (funcall (shrine-goal s) world (shrine-id s))))
                              (registry-all-shrines registry))))
    (let ((g (fold #'solve-shrine g done)))
      (if (and (magic-balanced-p (game-world g)) (not (pilgrimage-p (game-world g))) done)
          (game-with g :world (magic-promote (game-world g) (min 5 (1+ (length (game-solved g))))))
          g))))
