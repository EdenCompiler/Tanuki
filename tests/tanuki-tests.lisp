;;;; Tests for the game. Run with:  sbcl --script bin/test.lisp   (no GPU needed)
;;;;
;;;; Everything in the game is pure, so most tests are one expression: build a value, call a
;;;; function, check the result.

(defpackage :tanuki-tests (:use :cl :leaf :tanuki) (:export #:run))
(in-package :tanuki-tests)

(defun run ()
  ;; Exercise the preserved full developer game. Release-specific tests below
  ;; explicitly bind the real shipped profile and test its actual entry points.
  (let ((tanuki::*public-demo-only* nil) (tanuki::*chapter-release* nil))
    (run-tests :tanuki-tests)))

(defun tk (name) (find-symbol (string name) :tanuki))
(defmacro tk-call (name &rest args) `(funcall (tk ,name) ,@args))

;;; Small helpers over the game's own internals (all in :tanuki).
(defvar *registry* nil)
(defun registry () (or *registry* (setf *registry* (tk-call "MAKE-REGISTRY-WITH" '()))))

(defun run-form (form &key (registry (registry)) (world (tk-call "BUILD-WORLD" registry)) (pos (v3 0 0 0)) (fuel 600))
  "Cast FORM to completion, applying effects as they happen, and cast any echoes. (values vm world)."
  (let ((vm (tk-call "MAKE-SPELL-VM" form :fuel fuel)))
    (flet ((drive (vm world pos)
             (loop repeat 3000
                   do (setf vm (tk-call "VM-STEP" vm (tk-call "MAKE-SPELL-CTX" :registry registry :world world :caster-pos pos)))
                      (setf world (tk-call "APPLY-EFFECTS" registry world (tk-call "VM-LAST-EFFECTS" vm)))
                      (unless (eq (tk-call "VM-STATUS" vm) :running) (return)))
             (values vm world)))
      (multiple-value-bind (vm world) (drive vm world pos)
        (loop repeat 4
              do (multiple-value-bind (echoes w) (tk-call "WORLD-TAKE-ECHOES" world)
                   (setf world w)
                   (dolist (e echoes)
                     (destructuring-bind (pool-id leaf) e
                       (setf world (nth-value 1 (drive (tk-call "MAKE-SPELL-VM" (list :moon (list :%value leaf)) :fuel 300) world
                                                       (tk-call "ENTITY-POS" (tk-call "WORLD-ENTITY" world pool-id)))))))))
        (values vm world)))))

(defun fresh-game ()
  "A small, quiet game: no opening story, low-resolution terrain."
  (tk-call "NEW-GAME" :cells 16 :intro nil))

(defun solved-p (id world)
  (let ((shrine (tk-call "REGISTRY-SHRINE" (registry) id))) (funcall (tk-call "SHRINE-GOAL" shrine) world id)))

;;; --- Glyphcraft: parsing --------------------------------------------------------------------------------------------

(deftest parse-balanced
  (check= '(:seq (:light :nearest-lantern)) (tk-call "PARSE-TOKENS" '(:open :seq :open :light :nearest-lantern :close :close))))

(deftest parse-blots
  (multiple-value-bind (form blot) (tk-call "PARSE-TOKENS" '(:open :seq :open :light))
    (check (null form))
    (check= :unclosed-ring (tk-call "BLOT-KIND" blot))
    (check= 2 (tk-call "BLOT-SUBSTITUTE-VALUE" blot))
    ;; the :close-rings restart repairs it
    (check= '(:seq (:light)) (tk-call "PARSE-TOKENS" (tk-call "REPAIR-TOKENS" '(:open :seq :open :light) blot :close-rings))))
  (multiple-value-bind (form blot) (tk-call "PARSE-TOKENS" '(:open :light :close :close))
    (declare (ignore form))
    (check= :stray-close (tk-call "BLOT-KIND" blot))
    (check= '(:light) (tk-call "PARSE-TOKENS" (tk-call "REPAIR-TOKENS" '(:open :light :close :close) blot :drop-stray))))
  (check= :empty (tk-call "BLOT-KIND" (nth-value 1 (tk-call "PARSE-TOKENS" '()))))
  (check= '(:seq (:light) (:light)) (tk-call "PARSE-TOKENS" '(:open :light :close :open :light :close))))

(deftest tokens-roundtrip
  (let ((form '(:seq (:light :nearest-lantern) (:repeat 3 (:bloom :all-sprouts)))))
    (check= form (tk-call "PARSE-TOKENS" (tk-call "FORM-TOKENS" form)))
    (check= '(:open :light :close) (tk-call "SPELL-TOKENS" '(light)))))

;;; --- Glyphcraft: the VM -------------------------------------------------------------------------------------------------

(deftest vm-is-pure-and-steppable
  (let* ((vm0 (tk-call "MAKE-SPELL-VM" '(:+ 1 (:* 2 3))))
         (ctx (tk-call "MAKE-SPELL-CTX" :registry (registry) :world (tk-call "BUILD-WORLD" (registry))))
         (vm1 (tk-call "VM-STEP" vm0 ctx)))
    ;; stepping returns a new value and leaves the old one alone
    (check (not (eq vm0 vm1)))
    (check= 0 (tk-call "VM-STEPS" vm0))
    (check= 1 (tk-call "VM-STEPS" vm1))
    (check= 7 (tk-call "VM-VALUE" (run-form '(:+ 1 (:* 2 3)))))))

(deftest vm-control-flow
  (check= 3 (tk-call "VM-VALUE" (run-form '(:if (:> 2 1) 3 4))))
  (check= 4 (tk-call "VM-VALUE" (run-form '(:if (:> 1 2) 3 4))))
  (check= 8 (tk-call "VM-VALUE" (run-form '(:let :x 3 (:+ :x 5)))))
  (check= 3 (tk-call "VM-VALUE" (run-form '(:count (:seq 1 (:map :not (:%value (1 2 3))))))))
  (check= 11 (tk-call "VM-VALUE" (run-form '(:seq (:defword :inc2 (:n) (:+ :n 2)) (:inc2 9))))))

(deftest leaf-is-a-closure
  ;; a leaf remembers the words defined where it was drawn
  (check= 12 (tk-call "VM-VALUE" (run-form '(:seq (:defword :six () 6) (:let :l (:leaf (:* 2 (:six))) (:moon :l))))))
  (check= :leaf (let ((v (tk-call "VM-VALUE" (run-form '(:leaf (:+ 1 2)))))) (if (tk-call "LEAF-VALUE-P" v) :leaf :other))))

(deftest fuel-limits-spells
  (let ((vm (run-form '(:repeat 20 (:repeat 20 (:+ 1 1))) :fuel 50)))
    (check= :exhausted (tk-call "VM-STATUS" vm))))

(deftest blots-and-restarts
  (let* ((registry (registry)) (world (tk-call "BUILD-WORLD" registry))
         (ctx (tk-call "MAKE-SPELL-CTX" :registry registry :world world))
         (vm (run-form '(:seq (:light :self) 5)))
         (blot (tk-call "VM-BLOT" vm)))
    (check= :blot (tk-call "VM-STATUS" vm))
    (check= :wrong-kind (tk-call "BLOT-KIND" blot))
    ;; SKIP: pretend (light self) returned nothing, carry on to 5
    (let ((vm (tk-call "VM-RESTART" vm :skip)))
      (loop repeat 20 while (eq (tk-call "VM-STATUS" vm) :running) do (setf vm (tk-call "VM-STEP" vm ctx)))
      (check= 5 (tk-call "VM-VALUE" vm)))
    ;; RETRY without fixing anything blots again
    (check= :blot (tk-call "VM-STATUS" (tk-call "VM-STEP" (tk-call "VM-RESTART" vm :retry) ctx)))
    ;; SUBSTITUTE supplies a value for the failed form
    (let ((vm (tk-call "VM-RESTART" vm :substitute 7)))
      (loop repeat 20 while (eq (tk-call "VM-STATUS" vm) :running) do (setf vm (tk-call "VM-STEP" vm ctx)))
      (check= 5 (tk-call "VM-VALUE" vm)))))

(deftest run-spell-signals-restartable-blots
  (let* ((registry (registry)) (world (tk-call "BUILD-WORLD" registry)) (seen nil)
         (vm (handler-bind ((tanuki::glyph-blot (lambda (c) (setf seen (tk-call "BLOT-KIND" (tk-call "GLYPH-BLOT-BLOT" c)))
                                                  (invoke-restart 'tanuki::skip))))
               (tk-call "RUN-SPELL" (tk-call "MAKE-SPELL-VM" '(:seq (:light :self) 9))
                        (lambda (vm) (declare (ignore vm)) (tk-call "MAKE-SPELL-CTX" :registry registry :world world))))))
    (check= :wrong-kind seen)
    (check= 9 (tk-call "VM-VALUE" vm))))

(deftest unknown-words-blot
  (check= :unknown (tk-call "BLOT-KIND" (tk-call "VM-BLOT" (run-form '(:frobnicate 1)))))
  (check= :verb-alone (tk-call "BLOT-KIND" (tk-call "VM-BLOT" (run-form :light))))
  (check= :arity (tk-call "BLOT-KIND" (tk-call "VM-BLOT" (run-form '(:- 1))))))

;;; --- The shrines: every puzzle must be solvable --------------------------------------------------------------------

(defun solve (id form)
  (let ((shrine (tk-call "REGISTRY-SHRINE" (registry) id)))
    (multiple-value-bind (vm world) (run-form form :pos (tk-call "SHRINE-POS" shrine) :fuel (tk-call "SHRINE-FUEL" shrine))
      (list vm world (solved-p id world)))))

(deftest lantern-court-solutions
  (check (third (solve :lantern-court '(:seq (:light :nearest-lantern) (:light :nearest-lantern) (:light :nearest-lantern)))))
  (check (third (solve :lantern-court '(:map :light :all-lanterns))))
  (check (not (third (solve :lantern-court '(:light :nearest-lantern))))))

(deftest stone-garden-solution
  (check (third (solve :stone-garden '(:repeat 3 (:shove :all-stones)))))
  (check (not (third (solve :stone-garden '(:shove :all-stones))))))

(deftest moon-pool-needs-a-leaf
  (check (third (solve :moon-pool '(:echo (:leaf (:seq (:map :light :all-lanterns) (:map :bloom :all-sprouts)))))))
  ;; without the leaf the far lanterns are out of reach, and the blot says so
  (let ((r (solve :moon-pool '(:map :light :all-lanterns))))
    (check= :nothing (tk-call "BLOT-KIND" (tk-call "VM-BLOT" (first r))))))

(deftest blight-heart-solution
  (check (third (solve :blight-heart '(:seq (:defword :tend () (:seq (:map :light :all-lanterns) (:map :bloom :all-sprouts) (:map :calm :all-wisps)))
                                           (:tend) (:echo (:leaf (:tend))))))))

(deftest every-solution-fits-its-moonlight
  (dolist (case '((:lantern-court (:map :light :all-lanterns)) (:stone-garden (:repeat 3 (:shove :all-stones)))))
    (let ((vm (first (solve (first case) (second case)))))
      (check (< (tk-call "VM-STEPS" vm) (tk-call "SHRINE-FUEL" (tk-call "REGISTRY-SHRINE" (registry) (first case))))))))

(deftest reach-is-enforced
  ;; a lantern 30 paces away cannot be lit directly
  (let* ((world (tk-call "BUILD-WORLD" (registry))) (lantern (first (tk-call "WORLD-OF-KIND" world :lantern)))
         (vm (run-form (list :light (list :%value (tk-call "ENTITY-REF" lantern))) :world world :pos (v3 100 0 100))))
    (check= :range (tk-call "BLOT-KIND" (tk-call "VM-BLOT" vm)))))

;;; --- Registry, unlocks and mods ---------------------------------------------------------------------------------------

(deftest registry-is-a-value
  (let* ((empty (tk-call "EMPTY-REGISTRY")) (full (registry)))
    (check= 0 (pmap-count (tk-call "REGISTRY-WORDS" empty)))
    (check (plusp (pmap-count (tk-call "REGISTRY-WORDS" full))))
    (check= '(:core :shrines :combat :visual-effects :lore :visuals :creatures :margin-creatures :deeds :margins :arsenal :elemental :traversal :lang :world-script :rivals :tutorial :frontier :lantern-accord :buried-margins :living-margins :scribes-satchel :witness-bell :covenant-threads) (tk-call "REGISTRY-MODS" full))))

(deftest unlocks-follow-shrines
  (let ((usable-0 (tk-call "UNLOCKED-NAMES" (registry) '())) (usable-1 (tk-call "UNLOCKED-NAMES" (registry) '(:lantern-court))))
    (check (funcall usable-0 :light))
    (check (not (funcall usable-0 :repeat)))
    (check (funcall usable-1 :repeat))
    (check (not (funcall usable-1 :echo)))))

(deftest mods-install-in-dependency-order
  (let* ((a (tk-call "MAKE-GAME-MOD" :name :a :requires '(:b) :install #'identity))
         (b (tk-call "MAKE-GAME-MOD" :name :b :requires '() :install #'identity))
         (registry (tk-call "INSTALL-MODS" (tk-call "EMPTY-REGISTRY") (list a b))))
    (check= '(:b :a) (tk-call "REGISTRY-MODS" registry))
    (check-error (tk-call "INSTALL-MODS" (tk-call "EMPTY-REGISTRY") (list a)))
    (check-error (tk-call "INSTALL-MODS" (tk-call "EMPTY-REGISTRY")
                          (list (tk-call "MAKE-GAME-MOD" :name :x :requires '(:y) :install #'identity)
                                (tk-call "MAKE-GAME-MOD" :name :y :requires '(:x) :install #'identity))))))

(defparameter *fixtures* (merge-pathnames "tests/fixtures/mods/" (asdf:system-source-directory :tanuki)))

(deftest mod-sandbox
  (multiple-value-bind (mods problems) (load-mods *fixtures*)
    (check= '(:good-minimal) (mapcar #'tk-call-name mods))
    ;; the three bad ones are reported, not fatal
    (check= 3 (length problems))
    (check (some (lambda (p) (search "RUN-PROGRAM" (cdr p))) problems))
    (check (some (lambda (p) (search "NEW-GAME" (cdr p))) problems))))
(defun tk-call-name (mod) (tk-call "GAME-MOD-NAME" mod))

(deftest loaded-mod-extends-the-game
  (let* ((mods (tk-call "LOAD-MOD-FILE" (merge-pathnames "good-minimal/mod.lisp" *fixtures*)))
         (registry (tk-call "INSTALL-MODS" (registry) mods)))
    (check= 84 (tk-call "VM-VALUE" (run-form '(:double :answer) :registry registry)))))

(deftest example-mod-works
  (let* ((mods (tk-call "LOAD-MOD-FILE" (merge-pathnames "mods/lantern-moth/mod.lisp" (asdf:system-source-directory :tanuki))))
         (registry (tk-call "INSTALL-MODS" (registry) mods))
         (world (tk-call "BUILD-WORLD" registry))
         (shrine (tk-call "REGISTRY-SHRINE" registry :moth-meadow)))
    (check shrine)
    ;; the same mod also brings a foe, an ink ring, a person, a shop item and a scrap of lore
    (check (tk-call "REGISTRY-FOE" registry :wisp))
    (check (find :wisp-ring (tk-call "REGISTRY-ENCOUNTERS" registry) :key (tk "ENCOUNTER-ID")))
    (check (find :wick (tk-call "REGISTRY-NPCS" registry) :key (tk "NPC-ID")))
    (check (find :lantern-oil (tk-call "REGISTRY-OFFERS" registry) :key (tk "OFFER-ID")))
    (check (find :wick (tk-call "WORLD-OF-KIND" world :ume) :key (lambda (e) (tk-call "ENTITY-PROP" e :npc))))
    (check (find :wisp-ring (tk-call "WORLD-OF-KIND" world :arena) :key (lambda (e) (tk-call "ENTITY-PROP" e :encounter))))
    ;; the wisp has a model of its own, and the model reads the foe's phase
    (let ((wisp (tk-call "ENTITY-WITH-PROP" (tk-call "LOOK-AT-PHASE" :windup 0.4) :kind :wisp)))
      (check (plusp (length (funcall (tk-call "REGISTRY-MODEL" registry :wisp) wisp (mat4-identity) 1.0 0.0)))))
    (multiple-value-bind (vm world)
        (run-form '(:seq (:map :hum :all-lanterns) (:map :lure :all-moths))
                  :registry registry :world world :pos (tk-call "SHRINE-POS" shrine))
      (declare (ignore vm))
      (check (funcall (tk-call "SHRINE-GOAL" shrine) world :moth-meadow)))))

(deftest modelling-mod-works
  "A mod can sculpt with solids and forge, paint with the texture DSL, add a surface, and have models name all of it."
  (let* ((mods (tk-call "LOAD-MOD-FILE" (merge-pathnames "mods/tea-house/mod.lisp" (asdf:system-source-directory :tanuki))))
         (registry (tk-call "INSTALL-MODS" (registry) mods))
         (meshes (tk-call "REGISTRY-CATALOGUE" registry))
         (surfaces (tk-call "REGISTRY-SURFACE-TABLE" registry)))
    (dolist (key '(:teapot :teacup :tea-table))
      (let ((mesh (pmap-get meshes key)))
        (check mesh)
        (check (null (mesh-problems mesh)))))
    ;; the table was forged with baked occlusion: its legs are shaded where they meet the slab, its top is not
    (let ((table (pmap-get meshes :tea-table)))
      (check (some (lambda (i) (< (vertex-float table i 8) 0.9)) (loop for i below (mesh-vertex-count table) collect i)))
      (check (some (lambda (i) (> (vertex-float table i 8) 0.99)) (loop for i below (mesh-vertex-count table) collect i))))
    (check (pmap-get surfaces :celadon))
    (check (surface-albedo-map (pmap-get surfaces :celadon)))
    ;; the mod's surface does not hide the game's own
    (check (pmap-get surfaces :fur))
    ;; the model draws the table, the pot, three cups and three puffs of steam, and the parts carry their surface names
    (let* ((parts (funcall (tk-call "REGISTRY-MODEL" registry :tea-set) nil (mat4-identity) 1.0 0.0))
           (batches (model-parts->batches :tea meshes parts :surfaces surfaces)))
      (check= 8 (length parts))
      (check (some (lambda (b) (eq (surface-name (batch-surface b)) :celadon)) batches)))))

(deftest mods-can-read-the-weather
  "The weather is a pure function of region and clock, and the mod sandbox exposes it read-only."
  (let ((api (find-package :tanuki-api)))
    (dolist (name '("WEATHER-AT" "WEATHER-LABEL"))
      (multiple-value-bind (symbol status) (find-symbol name api)
        (check (eq status :external))
        (check (fboundp symbol)))))
  (multiple-value-bind (kind strength) (tk-call "WEATHER-AT" :hollow 0.0)
    (check (keywordp kind))
    (check (<= 0.0 strength 1.0))
    ;; fair weather has no word; everything else does
    (check (null (tk-call "WEATHER-LABEL" :clear)))
    (check (stringp (tk-call "WEATHER-LABEL" :rain)))))

;;; --- The world is immutable ---------------------------------------------------------------------------------------------------

(deftest effects-leave-old-worlds-alone
  (let* ((world (tk-call "BUILD-WORLD" (registry))) (lantern (first (tk-call "WORLD-OF-KIND" world :lantern)))
         (after (tk-call "APPLY-EFFECT" (registry) world (list :set-prop (tk-call "ENTITY-ID" lantern) :lit t))))
    (check (not (tk-call "ENTITY-PROP" (tk-call "WORLD-ENTITY" world (tk-call "ENTITY-ID" lantern)) :lit)))
    (check (tk-call "ENTITY-PROP" (tk-call "WORLD-ENTITY" after (tk-call "ENTITY-ID" lantern)) :lit))))

;;; --- Terrain, scenery, models ---------------------------------------------------------------------------------------------------

(deftest terrain-is-deterministic-and-flat-at-shrines
  (let* ((a (tk-call "BUILD-TERRAIN" (registry) :cells 16)) (b (tk-call "BUILD-TERRAIN" (registry) :cells 16)))
    (check-approx (tk-call "TERRAIN-HEIGHT" a 17.0 -33.0) (tk-call "TERRAIN-HEIGHT" b 17.0 -33.0))
    (check-approx 0.0 (tk-call "TERRAIN-HEIGHT" a 0.0 0.0))
    (check-approx 0.0 (tk-call "TERRAIN-HEIGHT" a -30.0 18.0))
    ;; the pond is below the water
    (check (< (tk-call "TERRAIN-HEIGHT" a -8.0 -51.0) -2.0))))

(deftest scenery-is-seeded
  (let* ((terrain (tk-call "BUILD-TERRAIN" (registry) :cells 16))
         (a (tk-call "BUILD-SCENERY" (registry) terrain :seed 7)) (b (tk-call "BUILD-SCENERY" (registry) terrain :seed 7))
         (c (tk-call "BUILD-SCENERY" (registry) terrain :seed 8)))
    (check= (tk-call "SCENERY-COLLIDERS" a) (tk-call "SCENERY-COLLIDERS" b))
    (check (not (equal (tk-call "SCENERY-COLLIDERS" a) (tk-call "SCENERY-COLLIDERS" c))))))

(deftest models-are-functions-of-their-arguments
  (let ((a (funcall (tk "TANUKI-MODEL") (mat4-identity) 1.0 (tk-call "GALLERY-POSE" :trot) '()))
        (b (funcall (tk "TANUKI-MODEL") (mat4-identity) 1.0 (tk-call "GALLERY-POSE" :trot) '())))
    (check= (length a) (length b))
    (check= (draw-inst-matrix (model-part-inst (first a))) (draw-inst-matrix (model-part-inst (first b))) :test #'equalp))
  ;; unlit lanterns have no flame part, lit ones do
  (flet ((glows-p (lit) (some (lambda (part) (eq (model-part-material part) :glow))
                              (funcall (tk "LANTERN-MODEL") (mat4-identity) 0.0 lit))))
    (check (not (glows-p 0.0)))
    (check (glows-p 1.0))))

;;; --- Editor and layout -------------------------------------------------------------------------------------------------------

(deftest mandala-layout
  (let ((layout (tk-call "MANDALA-LAYOUT" '(:seq (:light :nearest-lantern) (:light :nearest-lantern)))))
    (check= 3 (count :ring layout :key #'first))      ; the root and two sub-rings
    (check= 5 (count :orb layout :key #'first))       ; seq, light, nearest-lantern ×2 ... 
    ;; every sub-ring lies inside the root ring
    (dolist (item (remove :orb layout :key #'first))
      (destructuring-bind (kind x y r &rest rest) item
        (declare (ignore kind rest))
        (check (<= (+ (sqrt (+ (* x x) (* y y))) r) 1.0001))))))

(deftest editor-is-immutable
  (let* ((e0 (tk-call "MAKE-EDITOR")) (e1 (tk-call "EDITOR-INSERT" e0 :open)) (e2 (tk-call "EDITOR-INSERT" e1 :light)))
    (check= '() (tk-call "EDITOR-TOKENS" e0))
    (check= '(:open :close) (tk-call "EDITOR-TOKENS" e1))
    (check= '(:open :light :close) (tk-call "EDITOR-TOKENS" e2))
    (check= '(:open :close) (tk-call "EDITOR-TOKENS" (tk-call "EDITOR-BACKSPACE" e2)))
    (check= '(:seq (:light)) (tk-call "PREVIEW-FORM" (tk-call "EDITOR-INSERT" (tk-call "EDITOR-INSERT" (tk-call "EDITOR-INSERT" (tk-call "EDITOR-INSERT" e0 :open) :seq) :open) :light)))))

;;; --- The whole game, driven by keys ------------------------------------------------------------------------------------------

(deftest play-through-first-shrine
  (let* ((km (tk-call "DEFAULT-KEYMAP")) (g (fresh-game))
         (g (tk-call "TELEPORT" g -30.0 18.0))
         (g (tk-call "TAP" g km #\e)))
    (check= :draw (tk-call "GAME-MODE" g))
    (let* ((g (tk-call "TYPE-SPELL" g km '(:seq :open :light :nearest-lantern :close :open :light :nearest-lantern :close
                                             :open :light :nearest-lantern :close :close)))
           (before g)
           (g (tk-call "CAST-AND-WAIT" g km)))
      ;; a restored shrine tells its story a moment later; the card is read before the valley moves again
      (check= :explore (tk-call "GAME-MODE" g))
      (setf g (idle g 0.2))
      (check= :story (tk-call "GAME-MODE" g))
      (setf g (skip-cards g))
      (check= :explore (tk-call "GAME-MODE" g))
      (check= '(:lantern-court) (tk-call "GAME-SOLVED" g))
      ;; new words are unlocked
      (check (member :repeat (mapcar #'first (tk-call "GAME-PALETTE" g))))
      ;; rewinding after the cast puts the puzzle back, but a restored shrine stays restored
      (let ((g (tk-call "TAP" g km 259)))
        (check= '(:lantern-court) (tk-call "GAME-SOLVED" g))
        (check (not (solved-p :lantern-court (tk-call "GAME-WORLD" g)))))
      ;; and the earlier value was never touched
      (check= '() (tk-call "GAME-SOLVED" before)))))

(deftest blot-in-the-game-offers-restarts
  (let* ((km (tk-call "DEFAULT-KEYMAP")) (g (tk-call "TELEPORT" (fresh-game) -30.0 18.0))
         (g (tk-call "TAP" g km #\e))
         (g (tk-call "TYPE-SPELL" g km '(:open :light :self :close)))
         (g (tk-call "TAP" g km 32)))
    (loop repeat 40 until (tk-call "MAIN-BLOTTED-P" g) do (setf g (tk-call "GAME-STEP" g (tk-call "KEY-INPUT" km) 0.05)))
    (check (tk-call "MAIN-BLOTTED-P" g))
    ;; S = skip
    (let ((g (tk-call "TAP" g km #\s)))
      (check (not (tk-call "MAIN-BLOTTED-P" g)))
      (check= :cast (tk-call "GAME-MODE" g)))))

(deftest rings-are-always-closed
  ;; the editor closes a ring the moment it opens it, so a page can be cast at any time
  (let* ((km (tk-call "DEFAULT-KEYMAP")) (g (tk-call "TELEPORT" (fresh-game) -30.0 18.0))
         (g (tk-call "TAP" g km #\e))
         (g (tk-call "TYPE-SPELL" g km '(:open :light :nearest-lantern))))
    (check= :draw (tk-call "GAME-MODE" g))
    (check= '(:open :light :nearest-lantern :close) (tk-call "EDITOR-TOKENS" (tk-call "GAME-EDITOR" g)))
    (check= :cast (tk-call "GAME-MODE" (tk-call "TAP" g km 32)))))

(deftest frames-are-built-from-state
  (let* ((g (fresh-game)) (frame (tk-call "GAME-FRAME" g)))
    (check (plusp (length (frame-batches frame))))
    (check (plusp (length (frame-ui frame))))
    ;; the same state gives the same picture description
    (check= (length (frame-batches frame)) (length (frame-batches (tk-call "GAME-FRAME" g))))
    (let* ((km (tk-call "DEFAULT-KEYMAP")) (drawing (tk-call "TAP" g km #\e)))
      (check (> (length (frame-batches (tk-call "GAME-FRAME" drawing))) (length (frame-batches frame)))))))
;;; =============================================================================================================================
;;; Version 2: animation, combat, ink rings, lore, shops, quests
;;; =============================================================================================================================

;;; --- Helpers: tiny pure steps over game values ----------------------------------------------------------------------------

(defun keymap () (tk-call "DEFAULT-KEYMAP"))
(defun idle (g seconds &optional (dt 0.05)) (tk-call "IDLE" g (keymap) seconds dt))
(defun world-of (g) (tk-call "GAME-WORLD" g))
(defun hero-of (g) (tk-call "GAME-HERO" g))
(defun mode-of (g) (tk-call "GAME-MODE" g))
(defun with-world (g world) (tk-call "GAME-WITH" g :world world))
(defun flagged (g &rest keys)
  (with-world g (reduce (lambda (w k) (tk-call "WORLD-SET-FLAG" w k t)) keys :initial-value (world-of g))))
(defun with-hero (g &rest plist)
  (with-world g (tk-call "WORLD-WITH" (world-of g) :hero (apply (tk "HERO-WITH") (hero-of g) plist))))

(defun spawn (world kind x z &rest props)
  "WORLD with a KIND foe standing at (X, Z)."
  (tk-call "APPLY-EFFECT" (registry) world
           (apply (tk "FOE-SPAWN-EFFECT") (registry) kind x z (tk-call "WORLD-CLOCK" world) props)))

(defun foe-of (world kind)
  (find kind (tk-call "LIVING-FOES" (registry) world) :key (tk "ENTITY-KIND")))

(defun damage (world id amount &rest opts)
  (tk-call "APPLY-EFFECT" (registry) world (list* :damage id amount 0.0 0.0 opts)))

(defun entity-now (world id) (tk-call "WORLD-ENTITY" world id))
(defun prop (world id key) (tk-call "ENTITY-PROP" (entity-now world id) key))

(defun skip-cards (g)
  "Press Enter until no story, talk or shop card is open."
  (loop repeat 32 while (member (mode-of g) '(:story :talk :shop))
        do (setf g (tk-call "TAP" g (keymap) (if (eq (mode-of g) :shop) 256 257))))
  g)

(defun fight-step (g)
  "One tick of a scripted fighter: walk up to the nearest foe and swing."
  (let* ((p (tk-call "PLAYER-POS" (tk-call "GAME-PLAYER" g)))
         (foes (sort (copy-list (tk-call "LIVING-FOES" (registry) (world-of g))) #'<
                     :key (lambda (e) (tk-call "XZ-DISTANCE" (tk-call "ENTITY-POS" e) p)))))
    (if (null foes)
        (idle g 0.2 0.016)
        (let* ((foe (first foes)) (fp (tk-call "ENTITY-POS" foe))
               (dx (- (v3-x fp) (v3-x p))) (dz (- (v3-z fp) (v3-z p))) (d (max 0.1 (sqrt (+ (* dx dx) (* dz dz)))))
               (near (if (> d 2.5) (tk-call "TELEPORT" g (+ (v3-x p) (* 1.2 (/ dx d))) (+ (v3-z p) (* 1.2 (/ dz d)))) g)))
          (tk-call "TAP" near (keymap) #\f)))))

;;; --- Animation --------------------------------------------------------------------------------------------------------------

(deftest poses-blend-slot-by-slot
  (let ((a (tk-call "MAKE-TPOSE" :bob 0.0 :pitch 1.0)) (b (tk-call "MAKE-TPOSE" :bob 2.0 :pitch -1.0)))
    (check-approx 0.0 (tk-call "TPOSE-BOB" (tk-call "TPOSE-LERP" a b 0.0)))
    (check-approx 1.0 (tk-call "TPOSE-BOB" (tk-call "TPOSE-LERP" a b 0.5)))
    (check-approx 0.0 (tk-call "TPOSE-PITCH" (tk-call "TPOSE-LERP" a b 0.5)))
    ;; the blend factor is clamped, so overshooting cannot throw a limb off the body
    (check-approx 2.0 (tk-call "TPOSE-BOB" (tk-call "TPOSE-LERP" a b 3.0)))))

(deftest every-gallery-pose-builds-a-model
  (let* ((names (symbol-value (tk "+GALLERY-POSES+")))
         (poses (mapcar (lambda (n) (tk-call "GALLERY-POSE" n)) names)))
    (check= 16 (length names))
    (dolist (pose poses)
      (let* ((parts (funcall (tk "TANUKI-MODEL") (mat4-identity) 1.0 pose '()))
             (keys (mapcar #'model-part-mesh parts)))
        (check= 1 (count :tanuki-body keys))
        (check= 4 (count :tanuki-paw keys))
        (check= 2 (count :tanuki-ear keys))
        (check= 1 (count (tk-call "TANUKI-FACE-KEY" (tk-call "TPOSE-BLINK" pose) (tk-call "TPOSE-MOUTH" pose)) keys))))
    ;; sixteen different bodies: no two stills are the same pose
    (check= (length poses) (length (remove-duplicates poses :test #'equalp)))))

(deftest the-claw-combo-alternates-sides
  (let ((right (tk-call "GALLERY-POSE" :claw-right)) (left (tk-call "GALLERY-POSE" :claw-left)))
    (check (/= (tk-call "TPOSE-HIP-FR" right) (tk-call "TPOSE-HIP-FR" left)))
    (check (/= (tk-call "TPOSE-HIP-FL" right) (tk-call "TPOSE-HIP-FL" left)))))

(define-model test-critter (time n)
  (:let ((r (* 0.5 n))))
  (part joint :at (0 1 0) :when nil)
  (part body :parent joint :mesh :sphere :scale (r r r))
  (part ghost :when (> n 5)))

(deftest model-dsl-lets-and-invisible-joints
  (check= 1 (length (test-critter (mat4-identity) 0.0 2)))       ; the joint is not drawn
  (check= 2 (length (test-critter (mat4-identity) 0.0 6)))       ; :when switches a part on
  (check (not (equalp (draw-inst-matrix (model-part-inst (first (test-critter (mat4-identity) 0.0 2))))
                      (draw-inst-matrix (model-part-inst (first (test-critter (mat4-identity) 0.0 4))))))))

(deftest foe-animation-reads-the-phase
  (flet ((look (phase age) (tk-call "FOE-LOOK" (tk-call "LOOK-AT-PHASE" phase age))))
    (check (> (tk-call "FOE-LOOK-CROUCH" (look :windup 0.4)) 0.5))
    (check-approx 0.0 (tk-call "FOE-LOOK-CROUCH" (look :chase 1.0)))
    (check-approx 1.0 (tk-call "FOE-LOOK-WALK" (look :chase 1.0)))
    (check (> (tk-call "FOE-LOOK-LUNGE" (look :strike 0.15)) 0.2))
    (check-approx 1.0 (tk-call "FOE-LOOK-STUN" (look :stunned 0.5)))
    (check (> (tk-call "FOE-LOOK-DYING" (look :dying 0.5)) 0.3))))

(deftest every-creature-model-builds
  (let ((root (mat4-identity)))
    (dolist (name '("IMP-MODEL" "SHELL-MODEL" "SPITTER-MODEL" "HEAD-MODEL"))
      (dolist (phase '(:emerge :chase :windup :strike :recover :stunned :gaping :dying))
        (check (plusp (length (funcall (tk name) root 1.0 (tk-call "FOE-LOOK" (tk-call "LOOK-AT-PHASE" phase 0.3))))))))
    (check (plusp (length (tk-call "KAKKO-MODEL" root 1.0 1.0))))
    (check (plusp (length (tk-call "BUNBUKU-MODEL" root 1.0 0.0 0.0))))
    (check (plusp (length (tk-call "WITHERED-MODEL" root 1.0 0.0))))
    ;; blooming adds blossom parts
    (check (> (length (tk-call "WITHERED-MODEL" root 1.0 1.0)) (length (tk-call "WITHERED-MODEL" root 1.0 0.0))))))

;;; --- Foes: brains, damage, shields, boss heads ---------------------------------------------------------------------------------

(deftest an-imp-chases-winds-up-and-strikes
  (let* ((g (fresh-game)) (terrain (tk-call "GAME-TERRAIN" g)) (colliders (tk-call "GAME-COLLIDERS" g))
         (pp (v3 10.0 0.0 3.0)) (world (spawn (world-of g) :imp 10.0 -9.0)) (phases '()) (time 0.0))
    (loop repeat 160
          do (incf time 0.05)
             (setf world (tk-call "COMBAT-STEP" (registry) (tk-call "WORLD-WITH" world :clock time) pp time 0.05 terrain colliders))
             (pushnew (tk-call "FOE-PHASE" (foe-of world :imp)) phases))
    (dolist (phase '(:emerge :chase :windup :strike :recover))
      (check (member phase phases)))
    ;; and the strike reports a hit that the game will turn into damage
    (check (find :hit (tk-call "WORLD-EVENTS" world) :key #'first))))

(deftest shields-swallow-claws-but-not-spells-or-the-drum
  (let* ((world (spawn (world-of (fresh-game)) :shell 0.0 0.0)) (id (tk-call "ENTITY-ID" (foe-of world :shell)))
         (hp (prop world id :hp)))
    (check (prop world id :shield))
    (check= hp (prop world id :hp))
    (check= hp (prop (damage world id 2) id :hp))                          ; claws: nothing
    (check (< (prop (damage world id 2 :pierce t) id :hp) hp))             ; spells go through
    (check (not (prop (damage world id 0 :break t :stun 2.0) id :shield))))) ; the drum breaks the guard

(deftest killed-foes-spill-pickups
  (let* ((world (spawn (world-of (fresh-game)) :imp 0.0 0.0)) (id (tk-call "ENTITY-ID" (foe-of world :imp)))
         (world (damage world id 99)))
    (check= :dying (prop world id :phase))
    (check (null (tk-call "LIVING-FOES" (registry) world)))
    (check (plusp (length (tk-call "WORLD-OF-KIND" world :drop))))))

(deftest boss-heads-gape-and-must-be-closed
  (let* ((world (spawn (world-of (fresh-game)) :head 0.0 0.0)) (id (tk-call "ENTITY-ID" (foe-of world :head)))
         (opened (damage world id 99)))
    (check= :gaping (prop opened id :phase))
    (check (foe-of opened :head))                                            ; not dead: a worn-down head still lives
    (check= :dying (prop (tk-call "APPLY-EFFECT" (registry) opened (list :close id)) id :phase))
    ;; a head that is still whole resists CLOSE
    (check (not (eq :dying (prop (tk-call "APPLY-EFFECT" (registry) world (list :close id)) id :phase))))))

(deftest claws-sweep-a-cone-and-the-third-hit-spins
  (let* ((world (spawn (spawn (world-of (fresh-game)) :imp 0.0 2.0) :imp 0.0 -2.0))
         (ahead (find 2.0 (tk-call "LIVING-FOES" (registry) world) :key (lambda (e) (v3-z (tk-call "ENTITY-POS" e)))))
         (behind (find -2.0 (tk-call "LIVING-FOES" (registry) world) :key (lambda (e) (v3-z (tk-call "ENTITY-POS" e)))))
         (hits-of (lambda (combo)
                    (let ((fx (tk-call "SLASH-EFFECTS" (registry) world (tk-call "MAKE-PLAYER" :pos (v3 0.0 0.0 0.0) :yaw 0.0 :combo combo) 0)))
                      (mapcar #'second (remove :damage fx :key #'first :test-not #'eq))))))
    (check (member (tk-call "ENTITY-ID" ahead) (funcall hits-of 1)))
    (check (not (member (tk-call "ENTITY-ID" behind) (funcall hits-of 1))))
    (check (member (tk-call "ENTITY-ID" behind) (funcall hits-of 3)))))     ; the tail-spin covers every side

(deftest the-drum-stuns-and-breaks-guards
  (let* ((world (spawn (world-of (fresh-game)) :shell 0.0 2.0))
         (fx (tk-call "DRUM-EFFECTS" (registry) world (tk-call "MAKE-PLAYER" :pos (v3 0.0 0.0 0.0)))))
    (check (find :damage fx :key #'first))
    (let ((after (tk-call "APPLY-EFFECTS" (registry) world fx)))
      (check (not (prop after (tk-call "ENTITY-ID" (foe-of after :shell)) :shield))))))

;;; --- Spells that fight ---------------------------------------------------------------------------------------------------------

(deftest combat-words-cost-ink-and-blot-when-the-brush-is-dry
  (let* ((g (fresh-game)) (world (spawn (world-of g) :imp 3.0 0.0)) (id (tk-call "ENTITY-ID" (foe-of world :imp)))
         (hp (prop world id :hp))
         (dry (tk-call "WORLD-WITH" world :hero (tk-call "HERO-WITH" (tk-call "WORLD-HERO" world) :ink 0.0))))
    (check= :ink (tk-call "BLOT-KIND" (tk-call "VM-BLOT" (run-form '(:strike :nearest-foe) :world dry))))
    (multiple-value-bind (vm after) (run-form '(:strike :nearest-foe) :world world)
      (declare (ignore vm))
      (check (< (prop after id :hp) hp))
      (check (< (hero-ink-of after) (hero-ink-of world))))))

(defun hero-ink-of (world) (tk-call "HERO-INK" (tk-call "WORLD-HERO" world)))

(deftest mend-heals-and-ward-protects
  (let* ((world (tk-call "WORLD-WITH" (world-of (fresh-game)) :hero (tk-call "HERO-WITH" (tk-call "WORLD-HERO" (world-of (fresh-game))) :hp 2))))
    (multiple-value-bind (vm after) (run-form '(:mend :self) :world world)
      (declare (ignore vm))
      (check (> (tk-call "HERO-HP" (tk-call "WORLD-HERO" after)) 2)))
    (multiple-value-bind (vm after) (run-form '(:ward :self) :world world)
      (declare (ignore vm))
      (check (> (tk-call "HERO-WARD-UNTIL" (tk-call "WORLD-HERO" after)) (tk-call "WORLD-CLOCK" after))))))

;;; --- Ink rings, loot, defeat ----------------------------------------------------------------------------------------------------

(deftest ink-rings-seal-and-cleared-rings-pay
  (let* ((g (skip-cards (idle (tk-call "TELEPORT" (flagged (with-hero (fresh-game) :hp 60 :max-hp 60) :met-bunbuku) 16.0 -14.0) 0.3)))
         (arena (first (tk-call "WORLD-OF-KIND" (world-of g) :arena)))
         (ring (find :ink-ring-1 (tk-call "WORLD-OF-KIND" (world-of g) :arena) :key (lambda (e) (tk-call "ENTITY-PROP" e :encounter)))))
    (declare (ignore arena))
    (check= :active (tk-call "ENTITY-PROP" ring :state))
    (check (tk-call "ACTIVE-ARENA" (world-of g)))
    (check (plusp (length (tk-call "LIVING-FOES" (registry) (world-of g)))))
    ;; fight it out: the ring opens, pays mon, and stays cleared
    (let ((g (reduce (lambda (g i) (declare (ignore i)) (fight-step g)) (make-list 700) :initial-value g)))
      (check (tk-call "WORLD-FLAG" (world-of g) (list :cleared :ink-ring-1)))
      (check (null (tk-call "ACTIVE-ARENA" (world-of g))))
      (check (>= (tk-call "HERO-MON" (hero-of g)) 14))
      (check (null (tk-call "LIVING-FOES" (registry) (world-of g)))))))

(deftest rings-stay-shut-until-their-conditions-are-met
  (let* ((g (idle (tk-call "TELEPORT" (fresh-game) 16.0 -14.0) 0.3)))       ; Bunbuku has not been met
    (check (null (tk-call "ACTIVE-ARENA" (world-of g))))
    (check (null (tk-call "LIVING-FOES" (registry) (world-of g))))
    ;; the second ring wants the Lantern Court restored
    (let ((g (idle (tk-call "TELEPORT" (flagged (fresh-game) :met-bunbuku) -40.0 -8.0) 0.3)))
      (check (null (tk-call "ACTIVE-ARENA" (world-of g)))))))

(deftest the-last-wave-of-the-den-wins-the-game
  (let* ((calm (world-of (fresh-game)))
         (den (find :kakko-den (tk-call "WORLD-OF-KIND" calm :arena) :key (lambda (e) (tk-call "ENTITY-PROP" e :encounter))))
         (world (tk-call "APPLY-EFFECT" (registry) calm (tk-call "FX-PATCH" (tk-call "ENTITY-ID" den) :state :active :wave 3 :lull-at 0.0)))
         (fx (tk-call "ENCOUNTER-EFFECTS" (registry) world (v3 64.0 0.0 -60.0) 10.0 '(:blight-heart))))
    (check (member '(:flag :won t) fx :test #'equal))
    (check (member '(:flag (:cleared :kakko-den) t) fx :test #'equal))
    ;; the earlier rings pay out and clear, but do not end the game
    (let* ((ring (find :ink-ring-1 (tk-call "WORLD-OF-KIND" calm :arena) :key (lambda (e) (tk-call "ENTITY-PROP" e :encounter))))
           (world (tk-call "APPLY-EFFECT" (registry) calm (tk-call "FX-PATCH" (tk-call "ENTITY-ID" ring) :state :active :wave 2 :lull-at 0.0)))
           (fx (tk-call "ENCOUNTER-EFFECTS" (registry) world (v3 16.0 0.0 -20.0) 10.0 '())))
      (check (member '(:flag (:cleared :ink-ring-1) t) fx :test #'equal))
      (check (not (member '(:flag :won t) fx :test #'equal))))))

(deftest defeat-wakes-you-at-the-circle-and-reopens-the-ring
  (let* ((g (skip-cards (idle (tk-call "TELEPORT" (flagged (fresh-game) :met-bunbuku) 16.0 -14.0) 0.3)))
         (g (with-hero g :hp 1))
         (g (loop repeat 900 until (eq (mode-of g) :defeat) do (setf g (idle g 0.1 0.016)) finally (return g))))
    (check= :defeat (mode-of g))
    (let ((g (idle g 6.0 0.05)))
      (check= :explore (mode-of g))
      (check= (tk-call "HERO-MAX-HP" (hero-of g)) (tk-call "HERO-HP" (hero-of g)))
      (check (null (tk-call "ACTIVE-ARENA" (world-of g))))
      (check (null (tk-call "LIVING-FOES" (registry) (world-of g)))))))

;;; --- The rewind rules ---------------------------------------------------------------------------------------------------------

(deftest late-rewinds-undo-puzzles-but-not-fights
  (let* ((before (world-of (fresh-game)))
         (lantern (first (tk-call "WORLD-OF-KIND" before :lantern)))
         (after (spawn (tk-call "APPLY-EFFECT" (registry) before (list :set-prop (tk-call "ENTITY-ID" lantern) :lit t)) :imp 5.0 5.0))
         (late (tk-call "REWIND-WORLD" (registry) before after))
         (full (tk-call "REWIND-WORLD" (registry) before after :full t)))
    (check (not (prop late (tk-call "ENTITY-ID" lantern) :lit)))            ; the puzzle goes back ...
    (check (foe-of late :imp))                                               ; ... the imp stays where it is
    (check (not (foe-of full :imp)))))                                       ; a cast-time rewind undoes everything

(deftest praise-for-a-tree-is-paid-once
  (let* ((world (world-of (fresh-game)))
         (once (tk-call "APPLY-EFFECT" (registry) world (list :praise-once '(:tree 7) 2)))
         (twice (tk-call "APPLY-EFFECT" (registry) once (list :praise-once '(:tree 7) 2)))
         (other (tk-call "APPLY-EFFECT" (registry) twice (list :praise-once '(:tree 8) 2))))
    (check= 2 (tk-call "HERO-PRAISE" (tk-call "WORLD-HERO" once)))
    (check= 2 (tk-call "HERO-PRAISE" (tk-call "WORLD-HERO" twice)))
    (check= 4 (tk-call "HERO-PRAISE" (tk-call "WORLD-HERO" other)))))

;;; --- People, the shop and the story -------------------------------------------------------------------------------------------------

(defun offer-named (id) (find id (tk-call "REGISTRY-OFFERS" (registry)) :key (tk "OFFER-ID")))

(deftest buying-spends-praise-and-raises-the-price
  (let* ((world (tk-call "WORLD-WITH" (world-of (fresh-game)) :hero (tk-call "HERO-WITH" (tk-call "WORLD-HERO" (world-of (fresh-game))) :praise 20 :mon 5)))
         (heart (offer-named :heart)) (max-before (tk-call "HERO-MAX-HP" (tk-call "WORLD-HERO" world))))
    (multiple-value-bind (bought message) (tk-call "BUY-OFFER" world heart)
      (declare (ignore message))
      (check= (+ max-before 2) (tk-call "HERO-MAX-HP" (tk-call "WORLD-HERO" bought)))
      (check= 17 (tk-call "HERO-PRAISE" (tk-call "WORLD-HERO" bought)))
      (check= 1 (tk-call "TIMES-BOUGHT" bought heart))
      (check (> (tk-call "PRICE-OF" heart 1) (tk-call "PRICE-OF" heart 0)))
      ;; the old world is untouched
      (check= 0 (tk-call "TIMES-BOUGHT" world heart)))
    ;; too poor: nothing changes
    (check= world (tk-call "BUY-OFFER" world (offer-named :rice)) :test (lambda (a b) (= (tk-call "HERO-MON" (tk-call "WORLD-HERO" a)) (tk-call "HERO-MON" (tk-call "WORLD-HERO" b)))))
    ;; purchases stop at the limit
    (let ((sold-out (reduce (lambda (w i) (declare (ignore i)) (tk-call "WORLD-WITH" (tk-call "BUY-OFFER" w heart)
                                                                          :hero (tk-call "HERO-WITH" (tk-call "WORLD-HERO" (tk-call "BUY-OFFER" w heart)) :praise 50)))
                            (make-list 6) :initial-value (tk-call "WORLD-WITH" world :hero (tk-call "HERO-WITH" (tk-call "WORLD-HERO" world) :praise 50)))))
      (check= 3 (tk-call "TIMES-BOUGHT" sold-out heart)))))

(deftest bunbuku-talks-and-opens-his-shop
  (let* ((g (tk-call "TELEPORT" (fresh-game) 3.4 5.2))
         (talk (tk-call "TAP" g (keymap) 257)))
    (check= :talk (mode-of talk))
    ;; the first meeting sets the flag when the talk ends, then the shop is offered
    (let ((done (skip-cards (reduce (lambda (g i) (declare (ignore i)) (if (eq (mode-of g) :shop) g (tk-call "TAP" g (keymap) 257))) (make-list 12) :initial-value talk))))
      (check (tk-call "WORLD-FLAG" (world-of done) :met-bunbuku)))))

(deftest the-journal-follows-the-story
  (let ((g (fresh-game)))
    (check= :meet-bunbuku (tk-call "QUEST-ID" (tk-call "CURRENT-QUEST" g)))
    (check= :first-cast (tk-call "QUEST-ID" (tk-call "CURRENT-QUEST" (flagged g :met-bunbuku))))
    (check (some (lambda (entry) (tk-call "QUEST-SIDE" (car entry))) (tk-call "QUEST-LIST" g)))
    ;; main objectives come before optional ones
    (let ((sides (mapcar (lambda (entry) (and (tk-call "QUEST-SIDE" (car entry)) t)) (tk-call "QUEST-LIST" g))))
      (check= sides (stable-sort (copy-list sides) (lambda (a b) (and (not a) b)))))))

(deftest the-ring-comes-loose-only-when-the-drum-is-played-beside-bunbuku
  (let* ((world (world-of (fresh-game))) (bunbuku (first (tk-call "WORLD-OF-KIND" world :bunbuku)))
         (pos (tk-call "ENTITY-POS" bunbuku))
         (ready (tk-call "WORLD-SET-FLAG" world (list :solved :moon-pool) t)))
    ;; too early, too far, then just right
    (check (not (tk-call "WORLD-FLAG" (tk-call "RUN-HOOKS" (registry) :drum world (v3-x pos) (v3-z pos)) :ring-freed)))
    (check (not (tk-call "WORLD-FLAG" (tk-call "RUN-HOOKS" (registry) :drum ready (+ (v3-x pos) 30.0) (v3-z pos)) :ring-freed)))
    (check (tk-call "WORLD-FLAG" (tk-call "RUN-HOOKS" (registry) :drum ready (v3-x pos) (v3-z pos)) :ring-freed))))

(deftest the-world-is-stocked-by-its-mods
  (let ((r (registry)))
    (dolist (kind '(:imp :shell :spitter :head)) (check (tk-call "REGISTRY-FOE" r kind)))
    (check= 19 (length (tk-call "REGISTRY-ENCOUNTERS" r)))
    (check= 150 (length (tk-call "REGISTRY-NPCS" r)))
    (check= 5 (length (tk-call "REGISTRY-OFFERS" r)))
    (check= 35 (length (tk-call "REGISTRY-FRAGMENTS" r)))
    (check= 32 (length (tk-call "REGISTRY-QUESTS" r)))
    (check (tk-call "REGISTRY-STORY" r :intro))
    ;; every story an encounter or hook can ask for exists
    (dolist (enc (tk-call "REGISTRY-ENCOUNTERS" r))
      (dolist (id (list (tk-call "ENCOUNTER-INTRO" enc) (tk-call "ENCOUNTER-CLEAR" enc)))
        (when id (check (tk-call "REGISTRY-STORY" r id)))))
    ;; every wave names a foe that exists
    (dolist (enc (tk-call "REGISTRY-ENCOUNTERS" r))
      (dolist (wave (tk-call "ENCOUNTER-WAVES" enc))
        (dolist (spec wave) (check (tk-call "REGISTRY-FOE" r (car spec))))))))

(deftest all-screens-render
  (let* ((km (keymap)) (g (fresh-game))
         (story (fresh-game-with-intro))
         (talk (tk-call "TAP" (tk-call "TELEPORT" g 3.4 5.2) km 257))
         (shop (loop with s = talk repeat 32 until (eq (mode-of s) :shop) do (setf s (tk-call "TAP" s km 257)) finally (return s)))
         (journal (tk-call "TAP" g km #\j)))
    (dolist (state (list g story talk shop journal))
      (let ((frame (tk-call "GAME-FRAME" state)))
        (check (plusp (length (frame-batches frame))))
        (check (plusp (length (frame-ui frame))))))
    (check= :story (mode-of story))
    (check= :shop (mode-of shop))
    (check= :journal (mode-of journal))))

(defun fresh-game-with-intro () (tk-call "NEW-GAME" :cells 16 :intro t))

(deftest fights-show-up-in-the-frame
  (let* ((calm (fresh-game))
         (busy (with-world calm (spawn (world-of calm) :imp 2.0 10.0))))
    (check (> (length (frame-ui (tk-call "GAME-FRAME" busy))) (length (frame-ui (tk-call "GAME-FRAME" calm)))))   ; a health bar
    (check (>= (length (frame-batches (tk-call "GAME-FRAME" busy))) (length (frame-batches (tk-call "GAME-FRAME" calm)))))))

(deftest the-camera-is-a-function-of-the-game
  (let* ((g (fresh-game)) (a (tk-call "GAME-CAMERA" g)) (b (tk-call "GAME-CAMERA" g)))
    (check= (camera-eye a) (camera-eye b) :test #'equalp)
    (check= (camera-eye a) (camera-eye (tk-call "GAME-CAMERA" (tk-call "GAME-WITH" g :shake 0.0))) :test #'equalp)))


;;; =============================================================================================================================
;;; Version 3: menus, saving, the map, the bag, difficulty, new foes, deeds
;;; =============================================================================================================================

(defun press (g &rest keys) (apply (tk "TAP") g (keymap) keys))
(defun presses (g &rest keys) "Press each key in turn, one after another." (reduce (lambda (g k) (press g k)) keys :initial-value g))
(defun title-game (&rest keys) (apply (tk "NEW-GAME") :cells 16 :title t keys))
(defun seen-tutorial () "Settings of a player who has already been asked about the Training Grove." (tk-call "MAKE-SETTINGS" :tutorial t))
(defun screen-of (g) (getf (tk-call "GAME-SCENE" g) :screen))
(defun menu-labels (g) (mapcar (tk "MENU-ROW-LABEL") (tk-call "MENU-ROWS" g)))
(defun selected-label (g) (tk-call "MENU-ROW-LABEL" (nth (tk-call "GAME-MENU" g) (tk-call "MENU-ROWS" g))))
(defun choose (g label)
  "Move the menu cursor down to LABEL and press Enter."
  (loop repeat 20 until (equal (selected-label g) label) do (setf g (press g 264)))
  (unless (equal (selected-label g) label) (error "no row ~S in ~S" label (menu-labels g)))
  (press g 257))
(defun via (g &rest labels)
  "Choose each of LABELS in turn: a way through the menus, such as (via paused \"Extras\" \"Wardrobe\")."
  (dolist (label labels g) (setf g (choose g label))))
(defun outbox-of (g) (tk-call "GAME-OUTBOX" g))
(defun fresh-slots ()
  (list (cons 1 (list :stamp 100 :time 61.0 :shrines 1 :shrine-total 4 :lore 2 :lore-total 10 :difficulty :normal :chapter "Restore the Stone Garden" :mods '()))
        (cons :auto (list :stamp 300 :time 3700.0 :shrines 2 :shrine-total 4 :lore 5 :lore-total 10 :difficulty :fierce :chapter "Restore the Moon Pool" :mods '()))))

(defun call-with-temp-directory (fn)
  (let ((dir (merge-pathnames (format nil "tanuki-test-~D-~D/" (get-universal-time) (random 1000000 (make-random-state t))) (uiop:temporary-directory))))
    (unwind-protect (funcall fn dir)
      (uiop:delete-directory-tree dir :validate t :if-does-not-exist :ignore))))
(defmacro with-temp-directory ((var) &body body) `(call-with-temp-directory (lambda (,var) ,@body)))

;;; --- Menus -----------------------------------------------------------------------------------------------------------------

(deftest the-title-screen-starts-a-new-adventure
  (let ((g (title-game :settings (seen-tutorial))))
    (check= :menu (mode-of g))
    (check= :title (screen-of g))
    (check= '("Continue" "Play Story Demo" "New Game" "Load Game" "Training" "Extras" "Settings" "Play Bell Demo" "Quit") (menu-labels g))
    ;; with no saves Continue and Load are greyed out, so the cursor rests on New Game
    (let ((g (idle g 0.2)))
      (check= "Play Story Demo" (selected-label g))
      (check= :story (mode-of (press g 257)))
      (let ((new (press (press g 264) 257)))
        (check= :new (screen-of new))
        (check= "Normal" (selected-label new))
        (let ((started (press new 257)))
          (check= :story (mode-of started))                      ; the opening cards
          (check= :normal (tk-call "WORLD-FLAG" (world-of started) :difficulty)))
        (let ((fierce (press (press new 264) 257)))
          (check= :fierce (tk-call "WORLD-FLAG" (world-of fierce) :difficulty)))))
    ;; the valley turns slowly behind the menu, but the world clock stands still
    (let ((later (idle g 2.0)))
      (check (/= (tk-call "RIG-YAW" (tk-call "GAME-RIG" g)) (tk-call "RIG-YAW" (tk-call "GAME-RIG" later))))
      (check-approx 0.0 (tk-call "WORLD-CLOCK" (world-of later))))))

(deftest the-cursor-skips-greyed-out-rows
  (let* ((g (idle (title-game) 0.1)) (down (press g 264)))
    (check= "New Game" (selected-label down))                           ; Load Game is greyed out
    (check= "Training" (selected-label (press down 264)))
    (check= "Extras" (selected-label (press (press down 264) 264)))
    (check= "Play Story Demo" (selected-label (press down 265)))
    (check= "Quit" (selected-label (press (press down 265) 265)))  ; Continue is greyed out too, so the cursor wraps round
    (let ((with-saves (idle (title-game :slots (fresh-slots)) 0.1)))
      (check= "Continue" (selected-label with-saves))
      (check= "Play Story Demo" (selected-label (press with-saves 264))))))

(deftest continue-loads-the-newest-save
  (let* ((g (idle (title-game :slots (fresh-slots)) 0.1)) (go (press g 257)))
    (check= '((:load :auto)) (outbox-of go))
    ;; the load screen lists the autosave and three slots; empty slots are greyed out
    (let* ((screen (choose g "Load Game")) (rows (tk-call "MENU-ROWS" screen)))
      (check= :load (screen-of screen))
      (check= '("Autosave" "Slot 1" "Slot 2" "Slot 3" "Back") (mapcar (tk "MENU-ROW-LABEL") rows))
      (check= '(t t nil nil t) (mapcar (tk "MENU-ROW-ENABLED") rows))
      (check= '((:load 1)) (outbox-of (choose screen "Slot 1")))
      (check= :title (screen-of (press screen 256))))))             ; ESC goes back one screen

(deftest escape-pauses-the-world
  (let* ((g (fresh-game)) (paused (press g 256)))
    (check= :menu (mode-of paused))
    (check= :pause (screen-of paused))
    (check= '("Resume" "Save Game" "Load Game" "Training" "Extras" "Settings" "Return to Title" "Quit") (menu-labels paused))
    (let ((later (idle paused 1.5)))
      (check-approx (tk-call "WORLD-CLOCK" (world-of paused)) (tk-call "WORLD-CLOCK" (world-of later)))
      (check= :explore (mode-of (press later 256)))
      (check= :explore (mode-of (choose later "Resume"))))))

(deftest saving-from-the-pause-menu-asks-the-program
  (let* ((paused (press (fresh-game) 256)) (screen (choose paused "Save Game")))
    (check= '("Slot 1" "Slot 2" "Slot 3" "Back") (menu-labels screen))
    (let ((saved (choose screen "Slot 2")))
      (check= '((:save 2)) (outbox-of saved))
      (check= :explore (mode-of saved)))))                           ; the menu closes; the program will say 'Saved'

(deftest settings-change-and-ask-to-be-remembered
  (let* ((options (choose (press (fresh-game) 256) "Settings")))
    (check= '("Difficulty" "Screen shake" "Dialogue speed" "Mini-map" "Language" "HUD layout" "Graphics" "Audio" "HUD detail" "Controls" "Back") (menu-labels options))
    (let ((flipped (choose (press options 264) "Screen shake")))
      (check (not (tk-call "SETTINGS-SHAKE" (tk-call "GAME-SETTINGS" flipped))))
      (check (tk-call "SETTINGS-MINIMAP" (tk-call "GAME-SETTINGS" flipped)))
      (check= '((:settings)) (outbox-of flipped))
      ;; the camera obeys: no shake while the setting is off
      (let ((shaking (tk-call "GAME-WITH" flipped :shake 1.0)))
        (check= (camera-eye (tk-call "GAME-CAMERA" shaking)) (camera-eye (tk-call "GAME-CAMERA" (tk-call "GAME-WITH" shaking :shake 0.0))) :test #'equalp)))
    ;; difficulty can be turned up or down with LEFT and RIGHT while playing
    (check= :fierce (tk-call "WORLD-FLAG" (world-of (press options 262)) :difficulty))
    (check= :gentle (tk-call "WORLD-FLAG" (world-of (press options 263)) :difficulty))
    ;; the title screen has the same rows: there the difficulty is the one a new game starts on
    (check= '("Difficulty" "Screen shake" "Dialogue speed" "Mini-map" "Language" "HUD layout" "Graphics" "Audio" "HUD detail" "Controls" "Back") (menu-labels (choose (idle (title-game) 0.1) "Settings")))))

(deftest quitting-and-returning-to-the-title-ask-first
  (let* ((title (idle (title-game) 0.1)) (quit (choose title "Quit")))
    (check (tk-call "GAME-QUIT" quit)))
  (let* ((rich (with-hero (press (fresh-game) 256) :mon 77))
         (ask (choose rich "Return to Title")))
    (check= :confirm (screen-of ask))
    (check= :pause (screen-of (choose ask "No, go back")))
    (let ((title (choose ask "Yes")))
      (check= :title (screen-of title))
      (check= 0 (tk-call "HERO-MON" (hero-of title))))               ; a new adventure waits behind the title
    (check (not (tk-call "GAME-QUIT" (choose ask "No, go back"))))
    (check (tk-call "GAME-QUIT" (choose (choose rich "Quit") "Yes")))))

(deftest every-menu-screen-draws
  (let* ((title (idle (title-game :slots (fresh-slots)) 0.1)) (paused (press (fresh-game) 256))
         (states (list title (choose title "New Game") (choose title "Load Game") (via title "Settings") (via title "Settings" "Controls") (via title "Extras" "Mods")
                       (via title "Extras") (via title "Training") (via title "Extras" "Workshop")
                       paused (choose paused "Save Game") (via paused "Settings") (via paused "Extras") (via paused "Extras" "Wardrobe") (choose paused "Quit"))))
    (dolist (g states)
      (let ((frame (tk-call "GAME-FRAME" g)))
        (check (plusp (length (frame-ui frame))))
        (check (plusp (length (frame-batches frame))))))
    (check= '(:controls :mods) (mapcar #'screen-of (list (via title "Settings" "Controls") (via title "Extras" "Mods"))))))

;;; --- Saving and loading -----------------------------------------------------------------------------------------------------

(defun interesting-game ()
  "A game in which a few things have happened."
  (let* ((g (fresh-game)) (world (world-of g)) (lantern (tk-call "ENTITY-ID" (first (tk-call "WORLD-OF-KIND" world :lantern))))
         (world (tk-call "APPLY-EFFECTS" (registry) world
                         (list (list :gain :mon 42) (list :flag :met-bunbuku t) (list :flag (list :bought :heart) 2)
                               (list :set-prop lantern :lit t) (list :note "ignored"))))
         (world (spawn world :imp 10.0 10.0))
         (g (tk-call "GAME-WITH" (with-world g world) :solved '(:lantern-court))))
    (idle (tk-call "TELEPORT" g -12.0 7.0) 0.5)))

(defun entity-signature (e)
  (list (tk-call "ENTITY-ID" e) (tk-call "ENTITY-KIND" e) (tk-call "V3-X" (tk-call "ENTITY-POS" e)) (tk-call "V3-Z" (tk-call "ENTITY-POS" e))
        (sort (mapcar (lambda (kv) (format nil "~S" kv)) (pmap-to-alist (tk-call "ENTITY-PROPS" e))) #'string<)))

(deftest a-save_is_plain_text_that_restores_the_same_game
  (let* ((g (interesting-game)) (text (tk-call "WRITE-TEXT" (tk-call "SNAPSHOT-GAME" g :stamp 12345)))
         (restored (tk-call "RESTORE-GAME" (fresh-game) (tk-call "READ-TEXT" text))))
    (check (stringp text))
    (check (not (find #\Newline text)))
    (check= :explore (mode-of restored))
    (check= (tk-call "GAME-SOLVED" g) (tk-call "GAME-SOLVED" restored))
    (check= (tk-call "GAME-TIME" g) (tk-call "GAME-TIME" restored))
    (check= (tk-call "HERO->PLIST" (hero-of g)) (tk-call "HERO->PLIST" (hero-of restored)))
    (check= 42 (tk-call "HERO-MON" (hero-of restored)))
    (check= (tk-call "PLAYER-POS" (tk-call "GAME-PLAYER" g)) (tk-call "PLAYER-POS" (tk-call "GAME-PLAYER" restored)) :test #'equalp)
    (check (tk-call "WORLD-FLAG" (world-of restored) :met-bunbuku))
    (check= 2 (tk-call "WORLD-FLAG" (world-of restored) (list :bought :heart)))
    (check= (tk-call "WORLD-FLAG" (world-of g) :fog) (tk-call "WORLD-FLAG" (world-of restored) :fog))   ; the charted map comes back too
    (check= (mapcar #'entity-signature (tk-call "WORLD-ENTITY-LIST" (world-of g)))
            (mapcar #'entity-signature (tk-call "WORLD-ENTITY-LIST" (world-of restored))))
    ;; and the restored game goes on playing
    (let ((later (idle restored 1.0)))
      (check= :explore (mode-of later))
      (check (> (tk-call "GAME-TIME" later) (tk-call "GAME-TIME" restored))))))

(deftest vectors-and-odd-values-survive-saving
  (check= (v3 1.5 2.0 -3.25) (tk-call "DECODE-VALUE" (tk-call "READ-TEXT" (tk-call "WRITE-TEXT" (tk-call "ENCODE-VALUE" (v3 1.5 2.0 -3.25))))) :test #'equalp)
  (check= (v4 1.0 2.0 3.0 4.0) (tk-call "DECODE-VALUE" (tk-call "ENCODE-VALUE" (v4 1.0 2.0 3.0 4.0))) :test #'equalp)
  (check= '(:a (1 2.5 "x") :b) (tk-call "DECODE-VALUE" (tk-call "ENCODE-VALUE" '(:a (1 2.5 "x") :b))))
  (check= 123456789012345678901234567890 (tk-call "READ-TEXT" (tk-call "WRITE-TEXT" 123456789012345678901234567890)))
  ;; a function cannot be saved
  (check-error (tk-call "ENCODE-VALUE" (list 1 #'car))))

(deftest reading-a-save-never-evaluates-anything
  (check-error (tk-call "READ-TEXT" "#.(+ 1 2)") tanuki::save-error)
  (check-error (tk-call "READ-TEXT" "(unbalanced") tanuki::save-error)
  (check-error (tk-call "RESTORE-GAME" (fresh-game) '(:nothing 1)) tanuki::save-error)
  (check-error (tk-call "RESTORE-GAME" (fresh-game) (list :tanuki-save 99)) tanuki::save-error))

(deftest the-outbox-saves-and-loads-through-files
  (with-temp-directory (dir)
    (let* ((g (interesting-game)) (here (tk-call "PLAYER-POS" (tk-call "GAME-PLAYER" g)))
           (saved (tk-call "PERFORM-REQUESTS" (tk-call "GAME-REQUEST" (tk-call "GAME-REQUEST" g '(:save 2)) '(:scan)) dir :stamp 3000000000)))
      (check (null (outbox-of saved)))
      (check (probe-file (tk-call "SLOT-PATH" dir 2)))
      (check (search "Saved to slot 2" (tk-call "GAME-TOAST" saved)))
      ;; the scan lists the slot (and the autosave the story had already asked for)
      (check (member 2 (mapcar #'car (tk-call "GAME-SLOTS" saved))))
      (check= 1 (getf (cdr (assoc 2 (tk-call "GAME-SLOTS" saved))) :shrines))
      (check (stringp (getf (cdr (assoc 2 (tk-call "GAME-SLOTS" saved))) :chapter)))
      ;; walk away, then load: the tanuki is back where it was saved
      (let* ((away (tk-call "TELEPORT" saved 40.0 -10.0))
             (loaded (tk-call "PERFORM-REQUESTS" (tk-call "GAME-REQUEST" away '(:load 2)) dir)))
        (check= here (tk-call "PLAYER-POS" (tk-call "GAME-PLAYER" loaded)) :test #'equalp)
        (check= 42 (tk-call "HERO-MON" (hero-of loaded)))
        (check (search "Loaded slot 2" (tk-call "GAME-TOAST" loaded)))))))

(deftest a-missing-or-damaged-save-is-reported-not_fatal
  (with-temp-directory (dir)
    (let* ((g (fresh-game)) (missing (tk-call "PERFORM-REQUESTS" (tk-call "GAME-REQUEST" g '(:load 3)) dir)))
      (check (search "Could not load" (tk-call "GAME-TOAST" missing)))
      (check= :explore (mode-of missing))
      (tk-call "WRITE-TEXT-FILE" (tk-call "SLOT-PATH" dir 1) "this is not a save")
      (let ((damaged (tk-call "PERFORM-REQUESTS" (tk-call "GAME-REQUEST" g '(:load 1)) dir)))
        (check (search "Could not load" (tk-call "GAME-TOAST" damaged)))
        (check= (tk-call "GAME-TIME" g) (tk-call "GAME-TIME" damaged)))
      (check (null (tk-call "SCAN-SAVES" dir))))))                  ; a damaged file is simply not listed

(deftest settings-are-remembered-between-runs
  (with-temp-directory (dir)
    (check (tk-call "SETTINGS-SHAKE" (tk-call "READ-SETTINGS-FILE" dir)))   ; no file yet: the defaults
    (let* ((off (tk-call "GAME-WITH" (fresh-game) :settings (tk-call "MAKE-SETTINGS" :shake nil :minimap nil :hints t))))
      (tk-call "PERFORM-REQUESTS" (tk-call "GAME-REQUEST" off '(:settings)) dir)
      (let ((back (tk-call "READ-SETTINGS-FILE" dir)))
        (check (not (tk-call "SETTINGS-SHAKE" back)))
        (check (not (tk-call "SETTINGS-MINIMAP" back)))
        (check (tk-call "SETTINGS-HINTS" back))))))

(deftest the-game-autosaves_when_the_story_moves_on
  (let* ((g (fresh-game)) (calm (idle g 0.6)))
    (check (null (outbox-of calm)))                                 ; nothing has happened yet
    (let* ((cleared (idle (flagged g (list :cleared :ink-ring-1)) 0.6)))
      (check= '((:save :auto)) (outbox-of cleared))
      (check= 1 (tk-call "WORLD-FLAG" (world-of cleared) :autosave-mark))
      ;; once asked for, it is not asked for again
      (check= 1 (length (outbox-of (idle cleared 1.0)))))
    ;; never in the middle of a fight
    (let* ((arena (first (tk-call "WORLD-OF-KIND" (world-of g) :arena)))
           (sealed (tk-call "WORLD-UPDATE" (world-of (flagged g (list :cleared :ink-ring-1))) (tk-call "ENTITY-ID" arena)
                            (lambda (e) (tk-call "ENTITY-WITH-PROP" e :state :active)))))
      (check (null (outbox-of (idle (with-world g sealed) 0.6)))))))

;;; --- The chart, the mini-map and waystones ------------------------------------------------------------------------------------

(deftest the-chart-is-a-grid-of-cells
  (multiple-value-bind (col row) (tk-call "CHART-CELL" 0.0 0.0) (check= '(40 40) (list col row)))
  (multiple-value-bind (col row) (tk-call "CHART-CELL" -900.0 900.0) (check= '(0 79) (list col row)))    ; clamped to the grid
  (let ((chart (tk-call "BUILD-CHART" (tk-call "GAME-TERRAIN" (fresh-game)))))
    (check= 6400 (length chart))
    (check (every (lambda (c) (<= 0 c 19)) chart))                 ; class 0-4, plus 5 per biome
    (check (find 2 chart))))                                       ; there is grass in the valley

(deftest walking-charts-the-valley
  (let* ((w (world-of (fresh-game))) (w1 (tk-call "REVEAL-AROUND" w 0.0 0.0)))
    (check (not (tk-call "CHARTED-P" w 40 40)))                    ; the old world is untouched
    (check (tk-call "CHARTED-P" w1 40 40))
    (check (tk-call "CHARTED-P" w1 42 40))
    (check (not (tk-call "CHARTED-P" w1 46 40)))
    (check (eq w1 (tk-call "REVEAL-AROUND" w1 1.0 1.0)))           ; same cell: nothing to do
    (let ((w2 (tk-call "REVEAL-AROUND" w1 60.0 0.0)))
      (check (tk-call "CHARTED-P" w2 45 40))
      (check (tk-call "CHARTED-P" w2 40 40))                       ; what was charted stays charted
      (check (> (tk-call "CHARTED-FRACTION" w2) (tk-call "CHARTED-FRACTION" w1) 0.0))))
  ;; and the game does it by itself as the tanuki moves
  (let* ((g (idle (tk-call "TELEPORT" (fresh-game) 40.0 -20.0) 0.2)))
    (multiple-value-bind (col row) (tk-call "CHART-CELL" 40.0 -20.0) (check (tk-call "CHARTED-P" (world-of g) col row)))))

(deftest the-minimap-can-be-switched-off
  (let* ((on (tk-call "GAME-FRAME" (fresh-game)))
         (off (tk-call "GAME-FRAME" (tk-call "GAME-WITH" (fresh-game) :settings (tk-call "MAKE-SETTINGS" :minimap nil)))))
    (check (> (length (frame-ui on)) (length (frame-ui off))))))

(deftest hints-can-be-switched-off
  (let* ((on (tk-call "GAME-FRAME" (fresh-game)))
         (off (tk-call "GAME-FRAME" (tk-call "GAME-WITH" (fresh-game) :settings (tk-call "MAKE-SETTINGS" :hints nil)))))
    (check (> (length (frame-ui on)) (length (frame-ui off))))))

(deftest every-restored-shrine-is-a-waystone
  (check= '(:circle) (mapcar #'first (tk-call "WAYSTONES" (registry) '())))
  (check= '(:circle :lantern-court :moon-pool) (mapcar #'first (tk-call "WAYSTONES" (registry) '(:moon-pool :lantern-court)))))

(deftest the-map-travels-to-a-waystone
  (let* ((g (tk-call "GAME-WITH" (fresh-game) :solved '(:lantern-court))) (map (press g #\m)))
    (check= :journal (mode-of map))
    (check= 4 (tk-call "GAME-TAB" map))
    (check (plusp (length (frame-ui (tk-call "GAME-FRAME" map)))))
    (let* ((there (presses map 264 257)) (p (tk-call "PLAYER-POS" (tk-call "GAME-PLAYER" there))))
      (check= :explore (mode-of there))
      (check-approx -30.0 (v3-x p) 0.01)
      (check-approx 21.0 (v3-z p) 0.01))
    ;; a sealed ink ring holds you in
    (let* ((arena (first (tk-call "WORLD-OF-KIND" (world-of g) :arena)))
           (sealed (tk-call "WORLD-UPDATE" (world-of g) (tk-call "ENTITY-ID" arena) (lambda (e) (tk-call "ENTITY-WITH-PROP" e :state :active))))
           (stuck (presses (press (with-world g sealed) #\m) 264 257)))
      (check= :journal (mode-of stuck))
      (check (search "holds you" (tk-call "GAME-TOAST" stuck))))
    ;; ESC and M both close the map
    (check= :explore (mode-of (press map 256)))
    (check= :explore (mode-of (press map #\m)))))

;;; --- The bag, and difficulty ----------------------------------------------------------------------------------------------------

(deftest rice-and-ink-pots-wait-in-the-bag
  (let* ((g (with-hero (fresh-game) :mon 100 :hp 3 :ink 2.0)) (world (world-of g)))
    (let ((hero (tk-call "WORLD-HERO" (tk-call "BUY-OFFER" world (offer-named :rice)))))
      (check= 1 (tk-call "HERO-RICE" hero))
      (check= 3 (tk-call "HERO-HP" hero)))                         ; bought, not eaten
    (let ((hero (tk-call "WORLD-HERO" (tk-call "BUY-OFFER" world (offer-named :ink-pot)))))
      (check= 1 (tk-call "HERO-POTS" hero)))
    ;; Q eats a rice ball, Z tips a pot of ink
    (let ((eaten (press (with-hero g :rice 2) #\q)))
      (check= 1 (tk-call "HERO-RICE" (hero-of eaten)))
      (check= 8 (tk-call "HERO-HP" (hero-of eaten))))
    (let ((drunk (press (with-hero g :pots 1) #\z)))
      (check= 0 (tk-call "HERO-POTS" (hero-of drunk)))
      (check-approx 8.0 (tk-call "HERO-INK" (hero-of drunk))))
    ;; nothing to eat, or nothing to heal: nothing is used up
    (check= 0 (tk-call "HERO-RICE" (hero-of (press g #\q))))
    (check= 2 (tk-call "HERO-RICE" (hero-of (press (with-hero g :rice 2 :hp 8) #\q))))
    (check= 1 (tk-call "HERO-POTS" (hero-of (press (with-hero g :pots 1 :ink 8.0) #\z))))))

(deftest a-full-bag-refuses
  (let* ((g (with-hero (fresh-game) :mon 100 :rice 9)))
    (multiple-value-bind (world message) (tk-call "BUY-OFFER" (world-of g) (offer-named :rice))
      (check (search "bag is full" message))
      (check= 100 (tk-call "HERO-MON" (tk-call "WORLD-HERO" world)))
      (check= 9 (tk-call "HERO-RICE" (tk-call "WORLD-HERO" world))))))

(deftest difficulty-scales-foes
  (flet ((foe-hp-at (difficulty kind)
           (let* ((world (spawn (tk-call "WORLD-SET-FLAG" (world-of (fresh-game)) :difficulty difficulty) kind 0.0 0.0)) (e (foe-of world kind)))
             (list (prop world (tk-call "ENTITY-ID" e) :hp) (prop world (tk-call "ENTITY-ID" e) :max-hp)))))
    (check= '(3 3) (foe-hp-at :gentle :imp))
    (check= '(4 4) (foe-hp-at :normal :imp))
    (check= '(6 6) (foe-hp-at :fierce :imp))
    (check= '(6 6) (foe-hp-at :gentle :shell))
    (check= '(12 12) (foe-hp-at :fierce :shell))
    (check= 1 (tk-call "SCALE-COUNT" 1 0.1))))                     ; never rounds a foe down to nothing

(deftest difficulty-scales-blows-and-ink
  (flet ((hp-after-a-2-damage-hit (difficulty)
           (let* ((g (tk-call "GAME-WITH" (fresh-game) :world (tk-call "WORLD-SET-FLAG" (world-of (fresh-game)) :difficulty difficulty)))
                  (p (tk-call "PLAYER-POS" (tk-call "GAME-PLAYER" g))))
             (tk-call "HERO-HP" (hero-of (tk-call "PLAYER-STRUCK" g (v3-x p) (v3-z p) 1.0 2)))))
         (regen-after-a-second (difficulty)
           (let ((g (with-hero (tk-call "GAME-WITH" (fresh-game) :world (tk-call "WORLD-SET-FLAG" (world-of (fresh-game)) :difficulty difficulty)) :ink 0.0)))
             (tk-call "HERO-INK" (hero-of (tk-call "REGEN-INK" g 1.0))))))
    (check= 7 (hp-after-a-2-damage-hit :gentle))
    (check= 6 (hp-after-a-2-damage-hit :normal))
    (check= 5 (hp-after-a-2-damage-hit :fierce))
    (check (> (regen-after-a-second :gentle) (regen-after-a-second :normal) (regen-after-a-second :fierce)))))

;;; --- New foes ---------------------------------------------------------------------------------------------------------------------

(deftest a-dash-paws-then-charges-straight
  (let* ((g (fresh-game)) (terrain (tk-call "GAME-TERRAIN" g)) (colliders (pack-circles '()))
         (pp (v3 10.0 0.0 3.0)) (world (spawn (world-of g) :dash 10.0 -9.0)) (phases '()) (start-z -9.0) (best-z -9.0) (time 0.0))
    (loop repeat 140
          do (incf time 0.05)
             (setf world (tk-call "COMBAT-STEP" (registry) (tk-call "WORLD-WITH" world :clock time) pp time 0.05 terrain colliders))
             (let ((e (foe-of world :dash)))
               (pushnew (tk-call "FOE-PHASE" e) phases)
               (setf best-z (max best-z (v3-z (tk-call "ENTITY-POS" e))))))
    (dolist (phase '(:emerge :chase :windup :strike :recover)) (check (member phase phases)))
    (check (> best-z (+ start-z 8.0)))                              ; it really ran
    (check (find :hit (tk-call "WORLD-EVENTS" world) :key #'first))
    (let ((hit (find :hit (tk-call "WORLD-EVENTS" world) :key #'first)))
      (check= 2 (fifth hit)))))                                     ; and it hurts

(deftest a-tree-in-the-way-stuns-a-charging-dash
  (let* ((g (fresh-game)) (terrain (tk-call "GAME-TERRAIN" g)) (world (spawn (world-of g) :dash 0.0 0.0))
         (e (foe-of world :dash)) (def (tk-call "REGISTRY-FOE" (registry) :dash)))
    (multiple-value-bind (move crashed) (tk-call "CHARGE-STEP" e def 1.0 0.0 17.0 0.1 terrain (pack-circles '((2.0 0.0 1.0))))
      (check crashed)
      (check (null move)))
    (multiple-value-bind (move crashed) (tk-call "CHARGE-STEP" e def 0.0 1.0 17.0 0.1 terrain (pack-circles '()))
      (check (not crashed))
      (check move))
    ;; the brain turns a crash into a stun and a shake
    (let* ((id (tk-call "ENTITY-ID" e))
           (striking (tk-call "WORLD-UPDATE" world id (lambda (e) (tk-call "ENTITY-WITH-PROPS" e (list :phase :strike :phase-at 0.0 :aim-x 1.0 :aim-z 0.0)))))
           (effects (tk-call "CHARGER-BRAIN" def (entity-now striking id) (v3 20.0 0.0 0.0) 0.1 0.1 terrain (pack-circles '((2.0 0.0 1.0))))))
      (check (find :stunned effects :key (lambda (fx) (and (eq (first fx) :phase) (third fx)))))
      (check (find :shake effects :key #'first)))))

(deftest an-ampersand-calls-imps-and-they-dissolve-with-it
  (let* ((g (fresh-game)) (terrain (tk-call "GAME-TERRAIN" g)) (colliders (pack-circles '()))
         (pp (v3 0.0 0.0 9.0)) (world (spawn (world-of g) :ampersand 0.0 0.0)) (id (tk-call "ENTITY-ID" (foe-of world :ampersand))) (time 0.0))
    (flet ((run (seconds) (loop repeat (round seconds 0.05)
                                do (incf time 0.05)
                                   (setf world (tk-call "COMBAT-STEP" (registry) (tk-call "WORLD-WITH" world :clock time) pp time 0.05 terrain colliders)))))
      (run 12.0)
      (let ((minions (tk-call "MINIONS-OF" (registry) world id)))
        (check (<= 2 (length minions) 3))                           ; never more than its brood
        (check (every (lambda (m) (eq (tk-call "ENTITY-KIND" m) :imp)) minions)))
      ;; silence the summoner: its imps come apart
      (setf world (damage world id 99))
      (run 2.0)
      (check (null (tk-call "MINIONS-OF" (registry) world id)))
      (check (null (remove :ampersand (mapcar #'tk-call-kind (tk-call "LIVING-FOES" (registry) world))))))))
(defun tk-call-kind (e) (tk-call "ENTITY-KIND" e))

(deftest the-new-foes-are-in-the-bestiary
  (let ((r (registry)))
    (dolist (kind '(:dash :ampersand))
      (check (tk-call "REGISTRY-FOE" r kind))
      (check (tk-call "REGISTRY-MODEL" r kind))
      (check (tk-call "REGISTRY-NOUN" r (intern (format nil "NEAREST-~A" kind) :keyword))))
    (check= :charger (tk-call "FOE-STYLE" (tk-call "REGISTRY-FOE" r :dash)))
    (check= :summoner (tk-call "FOE-STYLE" (tk-call "REGISTRY-FOE" r :ampersand)))
    ;; every pose of the bestiary produces parts
    (let ((lineup (tk-call "CREATURE-LINEUP" :foes)))
      (check= 36 (length lineup))
      (dolist (item lineup) (check (plusp (length (funcall (cdr item) (mat4-translation (v3 0.0 0.0 0.0))))))))
    ;; and the journal lists them
    (check (find "Dash" (mapcar #'first (tk-call "JOURNAL-ROWS" (tk-call "GAME-WITH" (fresh-game) :tab 2) 2)) :test #'string=))))

(deftest the-new-rings-sit-clear-of-everything-else
  (let* ((r (registry)) (rings (tk-call "REGISTRY-ENCOUNTERS" r)))
    (check (find :ink-ring-5 rings :key (tk "ENCOUNTER-ID")))
    (check (find :ink-ring-6 rings :key (tk "ENCOUNTER-ID")))
    (loop for (a . rest) on rings
          do (dolist (b rest)
               (check (> (tk-call "XZ-DISTANCE" (tk-call "ENCOUNTER-POS" a) (tk-call "ENCOUNTER-POS" b))
                         (+ (tk-call "ENCOUNTER-RADIUS" a) (tk-call "ENCOUNTER-RADIUS" b)))
                      (format nil "~A overlaps ~A" (tk-call "ENCOUNTER-ID" a) (tk-call "ENCOUNTER-ID" b)))))
    (dolist (s (tk-call "REGISTRY-ALL-SHRINES" r))
      (dolist (e rings)
        (check (> (tk-call "XZ-DISTANCE" (tk-call "SHRINE-POS" s) (tk-call "ENCOUNTER-POS" e)) (+ 12.0 (tk-call "ENCOUNTER-RADIUS" e))))))))

;;; --- The ledger and deeds ----------------------------------------------------------------------------------------------------------

(deftest deeds-are-earned-once
  (let* ((g (fresh-game)) (r (registry)) (w (tk-call "WORLD-WITH" (world-of g) :kills 1)))
    (check= '(:first-blot) (mapcar (tk "ACHIEVEMENT-ID") (tk-call "NEW-DEEDS" r w '())))
    (let ((recorded (tk-call "RECORD-DEED" w (first (tk-call "NEW-DEEDS" r w '())))))
      (check (null (tk-call "NEW-DEEDS" r recorded '()))))
    ;; the game notices it by itself, with a toast, and keeps it in the ledger
    (let ((later (idle (with-world g w) 0.6)))
      (check (tk-call "WORLD-FLAG" (world-of later) (list :deed :first-blot)))
      (check (search "First Blot" (tk-call "GAME-TOAST" later))))
    ;; some deeds pay praise
    (let* ((restorer (find :restorer (tk-call "REGISTRY-ACHIEVEMENTS" r) :key (tk "ACHIEVEMENT-ID")))
           (paid (tk-call "RECORD-DEED" (world-of g) restorer)))
      (check= 2 (tk-call "HERO-PRAISE" (tk-call "WORLD-HERO" paid))))
    (check= 26 (length (tk-call "REGISTRY-ACHIEVEMENTS" r)))))

(deftest the-ledger-counts-what-you-do
  (let* ((g (tk-call "TELEPORT" (fresh-game) 0.0 8.0))
         (swung (idle (press g #\f) 0.7 0.016))
         (drummed (idle (press g #\v) 1.0 0.016)))
    (check (plusp (tk-call "WORLD-FLAG" (world-of swung) :slashes 0)))
    (check (plusp (tk-call "WORLD-FLAG" (world-of drummed) :drums 0)))
    (check= 1 (tk-call "WORLD-FLAG" (world-of (tk-call "BEGIN-DEFEAT" g)) :deaths))
    (check= 1 (tk-call "WORLD-FLAG" (world-of (tk-call "REWIND" (tk-call "GAME-WITH" g :snapshot (cons (world-of g) '())))) :rewinds))
    (let ((rows (tk-call "LEDGER-ROWS" (registry) (tk-call "WORLD-WITH" (world-of g) :kills 7) '(:moon-pool) 3725.0)))
      (check= "1h 02m" (second (assoc "Time in the Hollow" rows :test #'string=)))
      (check= "7" (second (assoc "Foes defeated" rows :test #'string=)))
      (check= "1 / 8" (second (assoc "Shrines restored" rows :test #'string=)))
      (check= "0 / 18" (second (assoc "Ink rings cleared" rows :test #'string=))))
    (check= "2m 05s" (tk-call "FORMAT-PLAYTIME" 125.0))
    ;; the ledger and map tabs draw
    (dolist (tab '(3 4))
      (check (plusp (length (frame-ui (tk-call "GAME-FRAME" (tk-call "GAME-WITH" g :mode :journal :tab tab)))))))))

(deftest a-mod-can-add-a-deed
  (let* ((mods (tk-call "LOAD-MOD-FILE" (merge-pathnames "mods/lantern-moth/mod.lisp" (asdf:system-source-directory :tanuki))))
         (registry (tk-call "INSTALL-MODS" (registry) mods))
         (deed (find :moth-friend (tk-call "REGISTRY-ACHIEVEMENTS" registry) :key (tk "ACHIEVEMENT-ID")))
         (world (tk-call "BUILD-WORLD" registry)))
    (check deed)
    (check (not (funcall (tk-call "ACHIEVEMENT-TEST" deed) registry world '())))
    (check (funcall (tk-call "ACHIEVEMENT-TEST" deed) registry (tk-call "WORLD-SET-FLAG" world (list :cleared :wisp-ring) t) '()))
    ;; the Mods screen lists it among the installed mods
    (check (find :lantern-moth (mapcar #'first (tk-call "REGISTRY-MOD-INFO" registry))))))

;;; --- The tutorial: the Training Grove ----------------------------------------------------------------------------------------------
;;; The lessons watch what the player does, so these tests play them: the keys are pressed the way a player presses them,
;;; and after each action the coach must be on exactly the step we expect, no sooner and no later.

(defun coach-of (g) (tk-call "GAME-COACH" g))
(defun step-id (g) (let ((step (tk-call "COACH-STEP-OF" g))) (and step (tk-call "LESSON-STEP-ID" step))))
(defun lesson-no (g) (tk-call "COACH-LESSON" (coach-of g)))
(defun settle (g) (idle g 0.7 0.016))
(defun hold (g keys seconds)
  "Keep KEYS pressed for SECONDS, frame after frame, as a finger on the keyboard would."
  (let ((prev (tk-call "INITIAL-INPUT" (keymap))))
    (dotimes (i (ceiling seconds 0.016) g)
      (setf prev (tk-call "INPUT-STEP" prev (tk-call "MAKE-RAW-INPUT" :keys (mapcar (tk "KEY-CODE") keys)) (keymap)))
      (setf g (tk-call "GAME-STEP" g prev 0.016)))))
(defun grove (&key (lesson 0) (all nil) mods (seen t))
  "The Training Grove at LESSON, entered the way a player enters it: through the Tutorial entry of the title screen.
SEEN nil is a player who has never finished the lessons."
  (let* ((title (idle (apply #'title-game :mods mods (when seen (list :settings (seen-tutorial)))) 0.2 0.016))
         (lessons (via title "Training" "Training Grove")))
    (settle (if (and all (= lesson 0))
                (choose lessons "Play All Lessons")
                (press (loop with g = lessons repeat (+ 1 lesson) do (setf g (press g 264)) finally (return g)) 257)))))
(defun things (g kind) (tk-call "PRACTICE-THINGS" g kind))
(defun scarecrow (g) (tk-call "PRACTICE-THING" g :scarecrow))
(defun expect (g id &optional (label ""))
  (check= id (step-id g)) (when (string/= label "") (format t "")) g)
(defun next-lesson (g)
  "The lesson-complete card is up: press its Next Lesson row."
  (check= :lesson-done (screen-of g))
  (settle (choose g "Next Lesson")))
(defun talk-through (g) (loop repeat 32 while (member (mode-of g) '(:talk :story :shop)) do (setf g (press g 257))) g)

(deftest the-title-offers-the-tutorial
  (let* ((title (idle (title-game :settings (seen-tutorial)) 0.2)) (lessons (via title "Training" "Training Grove")))
    (check= :lessons (screen-of lessons))
    (check= '("Play All Lessons" "1. First Steps" "2. Claws and Belly Drum" "3. Glyphcraft" "4. Satchel, Journal and Map" "5. The Spellbook" "6. The Workbench"
              "7. Many at Once" "8. Holding a Spell" "9. Names and Numbers" "10. A Word of Your Own" "Back")
            (menu-labels lessons))
    (check= :practice (screen-of (press lessons 256)))
    (check= :title (screen-of (press (press lessons 256) 256)))
    ;; asking for a lesson puts the tanuki in the grove, with the coach on the lesson's first step
    (let ((g (choose lessons "3. Glyphcraft")))
      (check= :explore (mode-of g))
      (check= 2 (lesson-no g))
      (check= :stand (step-id g))
      (check= 2 (length (things g :lantern)))
      (check= 1 (length (things g :scarecrow))))))

(deftest the-first-time-question-is-asked-once
  (let* ((title (idle (title-game) 0.2)) (asked (choose title "New Game")))
    (check= :first-time (screen-of asked))
    (check= '("Yes, show me" "No, begin the story" "Back") (menu-labels asked))
    ;; "no" is remembered in the settings the program keeps, and goes on to the difficulty choice
    (let ((no (choose asked "No, begin the story")))
      (check= :new (screen-of no))
      (check (tk-call "SETTINGS-TUTORIAL" (tk-call "GAME-SETTINGS" no)))
      (check (member '(:settings) (outbox-of no) :test #'equal)))
    ;; "yes" starts the lessons
    (check= :first-steps (tk-call "LESSON-ID" (tk-call "COACH-LESSON-OF" (settle (choose asked "Yes, show me")))))
    ;; once answered it is not asked again, and neither is it asked of someone who has saves
    (check= :new (screen-of (choose (idle (title-game :settings (seen-tutorial)) 0.2) "New Game")))
    (check= :new (screen-of (choose (idle (title-game :slots (fresh-slots)) 0.2) "New Game")))))

(deftest the-lessons-wait-for-the-player
  ;; left alone, no lesson gets past its first step: nothing is "done" just because time passes
  (dotimes (i 10)
    (let* ((g (grove :lesson i)) (first-id (step-id g)) (later (idle g 5.0 0.05)))
      (check= first-id (step-id later))
      (check= 0 (tk-call "COACH-STEP" (coach-of later)))
      (check= :explore (mode-of later)))))

(deftest every-lesson-step-has-a-test-and-words
  (let ((lessons (tk-call "REGISTRY-LESSONS" (registry))))
    (check= '(:first-steps :claws :glyphcraft :satchel :spellbook :workbench :many :holding :numbers :own-word) (mapcar (tk "LESSON-ID") lessons))
    (dolist (lesson lessons)
      (check (plusp (length (tk-call "LESSON-STEPS" lesson))))
      (dolist (step (tk-call "LESSON-STEPS" lesson))
        (check (functionp (tk-call "LESSON-STEP-DONE" step)) (format nil "~A has no test" (tk-call "LESSON-STEP-ID" step)))
        (check (plusp (length (tk-call "LESSON-STEP-TEXT" step))))
        ;; a recipe is a spell the checker has no complaint about (made-up names and numbers are fine, unknown words are not)
        (let ((diags (tk-call "ANALYZE-SPELL" (tk-call "LESSON-STEP-RECIPE" step) (registry) (constantly t)
                              (tk-call "LIBRARY-ARITIES" (list (list :double (symbol-value (tk "+DOUBLE-WORD+"))) (list :tend (symbol-value (tk "+TEND-WORD+"))))))))
          (check (notany (lambda (d) (eq :error (tk-call "DIAG-SEVERITY" d))) diags)
                 (format nil "~A: ~S" (tk-call "LESSON-STEP-ID" step) (mapcar (tk "DIAG-MESSAGE") diags))))))))

(deftest lesson-one-is-played-by-walking-and-jumping
  (let ((g (expect (grove :all t) :look)))
    (check= :first-steps (tk-call "LESSON-ID" (tk-call "COACH-LESSON-OF" g)))
    ;; turning the camera
    (setf g (expect (settle (hold g '(263) 0.8)) :walk))
    ;; the marker is a place on the grass; standing on it is the step
    (let ((marker (tk-call "COACH-MARKER" g)))
      (check= 2 (length marker))
      (setf g (settle (tk-call "TELEPORT" g (first marker) (second marker)))))
    (setf g (expect g :run))
    (setf g (expect (settle (hold g (list 340 #\w) 1.0)) :jump))
    (setf g (expect (settle (press g 32)) :talk))
    ;; the last step is talking to Bunbuku to the end of the conversation
    (setf g (settle (tk-call "TELEPORT" g 3.6 3.4)))
    (setf g (expect g :talk))
    (setf g (press g 257))
    (check (member (mode-of g) '(:talk :story)))
    (setf g (settle (talk-through g)))
    (check= :lesson-done (screen-of g))
    (check= '("Next Lesson" "Repeat This Lesson" "Choose a Lesson" "Back to the Title") (menu-labels g))))

(deftest lesson-two-is-a-fight-with-a-scarecrow
  (let ((g (grove :lesson 1 :all t)))
    (setf g (expect (idle g 1.2 0.016) :approach))
    (let ((dummy (scarecrow g)))
      (check (tk-call "REGISTRY-FOE" (tk-call "GAME-REGISTRY" g) :scarecrow))
      (check= 60 (tk-call "ENTITY-PROP" dummy :hp)))
    (setf g (expect (settle (tk-call "TELEPORT" g -3.0 2.5)) :claw))
    (setf g (expect (idle (settle (press g #\f)) 0.4 0.016) :combo))
    ;; three claws in a row: the third is the spinning tail
    (dotimes (i 3) (setf g (idle (press g #\f) 0.2 0.016)))
    (setf g (expect (idle g 1.0 0.016) :roll))
    (setf g (expect (idle (press g #\c) 1.0 0.016) :guard))
    ;; the guard is up: claws bounce off, and that does not count as a hit
    (check (tk-call "ENTITY-PROP" (scarecrow g) :shield))
    (setf g (settle (tk-call "TELEPORT" g -3.0 -0.2)))
    (let ((hp (tk-call "ENTITY-PROP" (scarecrow g) :hp)))
      (setf g (idle (press g #\f) 0.6 0.016))
      (check= hp (tk-call "ENTITY-PROP" (scarecrow g) :hp))
      (check= :guard (step-id g)))
    ;; the belly drum breaks the guard and stuns it
    (setf g (settle (press g #\v)))
    (setf g (expect (idle g 0.8 0.016) :open))
    (check (not (tk-call "ENTITY-PROP" (scarecrow g) :shield)))
    (check= :stunned (tk-call "FOE-PHASE" (scarecrow g)))
    ;; and a claw on the dazed scarecrow ends the lesson
    (setf g (idle (press g #\f) 0.5 0.016))
    (setf g (settle g))
    (check= :lesson-done (screen-of g))))

(deftest the-scarecrow-mends-and-cannot-die
  (let* ((g (grove :lesson 1)) (g (idle g 1.2 0.05)) (id (tk-call "ENTITY-ID" (scarecrow g)))
         (hurt (with-world g (damage (world-of g) id 50))))
    (check (< (prop (world-of hurt) id :hp) 20))
    ;; badly hurt, it mends at once; lightly hurt, it mends when left alone
    (check= 60 (prop (world-of (idle hurt 0.2 0.05)) id :hp))
    (let ((scratched (with-world g (damage (world-of g) id 5))))
      (check= 55 (prop (world-of scratched) id :hp))
      (check= 60 (prop (world-of (idle scratched 3.5 0.05)) id :hp)))
    ;; it never appears in the field guide
    (check (not (find "Scarecrow" (mapcar #'first (tk-call "JOURNAL-ROWS" (tk-call "GAME-WITH" g :tab 2) 2)) :test #'search)))))

(deftest lesson-three-teaches-glyphcraft-by-drawing-spells
  (let ((g (grove :lesson 2 :all t)))
    (setf g (expect g :stand))
    (setf g (expect (settle (tk-call "TELEPORT" g 0.0 3.0)) :open))
    (setf g (expect (settle (press g #\e)) :first-spell))
    ;; a wrong word is pointed out, and only the recipe finishes the step
    (setf g (settle (tk-call "TYPE-SPELL" g (keymap) '(:open :light :self :close))))
    (check= :first-spell (step-id g))
    (multiple-value-bind (matched next extra) (tk-call "RECIPE-PROGRESS" (tk-call "LESSON-STEP-RECIPE" (tk-call "COACH-STEP-OF" g)) (tk-call "EDITOR-TOKENS" (tk-call "GAME-EDITOR" g)))
      (check= 2 matched) (check= :nearest-lantern next) (check extra))
    (setf g (settle (tk-call "TYPE-SPELL" (tk-call "GAME-WITH" g :editor (tk-call "MAKE-EDITOR")) (keymap) (tk-call "LESSON-STEP-RECIPE" (tk-call "COACH-STEP-OF" g)))))
    (setf g (expect g :cast))
    (check (not (tk-call "LANTERN-LIT-P" g)))
    (setf g (expect (idle (press g 32) 3.0 0.016) :rewind))
    (check (tk-call "LANTERN-LIT-P" g))
    ;; rewinding puts the lanterns out
    (setf g (expect (settle (press g 259)) :again))
    (check (not (tk-call "LANTERN-LIT-P" g)))
    (setf g (expect (idle (press (press g #\e) 32) 3.0 0.016) :blot-draw))
    ;; the deliberate mistake
    (setf g (settle (tk-call "TYPE-SPELL" (press (settle g) #\e) (keymap) '(:open :light :self :close))))
    (setf g (idle (press g 32) 2.0 0.016))
    (check= :blot-fix (step-id g))
    (check= :cast (mode-of g))
    (setf g (expect (idle (press g #\s) 1.0 0.016) :strike))
    ;; the scarecrow has its guard up; a spell goes through it
    (check (tk-call "ENTITY-PROP" (scarecrow g) :shield))
    (setf g (settle (tk-call "TYPE-SPELL" (press (settle g) #\e) (keymap) '(:open :strike :nearest-foe :close))))
    (setf g (expect (idle (press g 32) 3.0 0.016) :combine))
    (setf g (settle (tk-call "TYPE-SPELL" (press (settle g) #\e) (keymap) (tk-call "LESSON-STEP-RECIPE" (tk-call "COACH-STEP-OF" g)))))
    (setf g (idle (press g 32) 5.0 0.016))
    (setf g (settle g))
    (check= :lesson-done (screen-of g))))

(deftest lesson-four-is-the-satchel-the-journal-and-the-menu
  (let ((g (grove :lesson 3 :all t)))
    ;; the lesson hurts the tanuki and dries the brush, so there is something to heal
    (setf g (expect (idle g 1.0 0.016) :rice))
    (check= 3 (tk-call "HERO-HP" (tk-call "GAME-HERO" g)))
    (setf g (expect (settle (press g #\q)) :ink))
    (check (= (tk-call "HERO-HP" (tk-call "GAME-HERO" g)) (tk-call "HERO-MAX-HP" (tk-call "GAME-HERO" g))))
    (setf g (expect (settle (press g #\z)) :hint))
    (setf g (expect (settle (press g #\h)) :journal))
    (setf g (expect (settle (press g #\j)) :map))
    (dotimes (i 4) (setf g (press g 262)))
    (setf g (expect (settle g) :close))
    (setf g (expect (settle (press g 256)) :pause))
    (setf g (expect (settle (press g 256)) :resume))
    (check= :pause (screen-of g))
    (check= :lesson-done (screen-of (settle (settle (press g 256)))))))

(deftest lesson-five-keeps-a-spell-in-the-spellbook
  (let ((g (grove :lesson 4 :all t :seen nil)))
    (setf g (expect g :stand))
    (setf g (expect (settle (tk-call "TELEPORT" g 0.0 3.0)) :draw))
    (setf g (expect (settle (tk-call "TYPE-SPELL" (press g #\e) (keymap) '(:open :light :nearest-lantern :close))) :save))
    (setf g (expect (settle (press g 340 290)) :leave))        ; Shift + F1
    (check= '(:open :light :nearest-lantern :close) (tk-call "BOOK-SLOT" (world-of g) 1))
    (setf g (expect (settle (press g 256)) :quick))
    (setf g (idle (press g #\1) 2.5 0.016))                  ; digit 1 casts slot 1
    (setf g (settle g))
    (check= :lesson-done (screen-of g))
    ;; the workbench lesson still follows, so the lessons are not finished yet and nothing is remembered
    (check= '("Repeat This Lesson" "Choose a Lesson" "Back to the Title") (menu-labels g))
    (check (not (tk-call "SETTINGS-TUTORIAL" (tk-call "GAME-SETTINGS" g))))))

(deftest skipping-and-leaving-the-grove-give-the-adventure-back
  (let* ((g (idle (tk-call "TELEPORT" (fresh-game) -12.0 7.0) 0.5))
         (g (flagged g :met-bunbuku))
         (paused (press g 256)) (lessons (via paused "Training" "Training Grove")))
    (check= :lessons (screen-of lessons))
    (let ((in (settle (choose lessons "2. Claws and Belly Drum"))))
      (check= 1 (lesson-no in))
      (check (tk-call "COACHING-P" in))
      ;; inside, the pause menu cannot save, but can skip and leave
      (let ((menu (press in 256)))
        (check= '("Resume" "Skip This Step" "Skip This Lesson" "Lessons" "Settings" "Leave the Grove") (menu-labels menu))
        (let ((skipped (choose menu "Skip This Step")))
          (check= :explore (mode-of skipped))
          (check= 1 (tk-call "COACH-STEP" (coach-of skipped))))
        (check= :lesson-done (screen-of (choose menu "Skip This Lesson")))
        ;; leaving asks first, then the tanuki is back where it was, in the world it was in
        (let* ((sure (choose menu "Leave the Grove")) (out (choose sure "Yes")))
          (check= :confirm (screen-of sure))
          (check= :explore (mode-of out))
          (check (not (tk-call "COACHING-P" out)))
          (check (eq (tk-call "WORLD-ENTITIES" (world-of paused)) (tk-call "WORLD-ENTITIES" (world-of out))))
          (check= (tk-call "PLAYER-POS" (tk-call "GAME-PLAYER" g)) (tk-call "PLAYER-POS" (tk-call "GAME-PLAYER" out)) :test #'equalp))))
    ;; nothing from the grove is saved, not even by the autosave
    (let ((played (idle (settle (choose lessons "1. First Steps")) 3.0 0.05)))
      (check (null (outbox-of played))))))

(deftest recipes-are-followed-word-by-word
  (let ((recipe '(:open :light :nearest-lantern :close)))
    (check= '(0 :open nil) (multiple-value-list (tk-call "RECIPE-PROGRESS" recipe '())))
    (check= '(2 :nearest-lantern nil) (multiple-value-list (tk-call "RECIPE-PROGRESS" recipe '(:open :light))))
    (check= '(2 :nearest-lantern t) (multiple-value-list (tk-call "RECIPE-PROGRESS" recipe '(:open :light :self))))
    (check= '(4 nil nil) (multiple-value-list (tk-call "RECIPE-PROGRESS" recipe recipe)))
    (check= '(4 nil t) (multiple-value-list (tk-call "RECIPE-PROGRESS" recipe (append recipe '(:open)))))
    ;; opening a ring needs no key of its own, so the palette points at the verb; closing it is the ] key
    (check= :light (tk-call "RECIPE-TARGET" recipe 0))
    (check= :nearest-lantern (tk-call "RECIPE-TARGET" recipe 2))
    (check (null (tk-call "RECIPE-TARGET" recipe 3)))))

(deftest the-coach-draws-on-the-screen
  (let* ((g (grove :lesson 2 :all t)) (stood (settle (tk-call "TELEPORT" g 0.0 3.0)))
         (drawing (settle (press stood #\e)))
         (states (list g stood drawing (press (settle (press drawing 256)) 256)
                       (choose (press (grove) 256) "Lessons") (press (grove) 256)
                       (tk-call "SKIP-LESSON" (grove)) (grove :lesson 1))))
    (dolist (state states)
      (let ((frame (tk-call "GAME-FRAME" state)))
        (check (plusp (length (frame-ui frame))))
        (check (plusp (length (frame-batches frame))))))
    ;; the beacon stands over the walk marker: the grass-ring batch only exists while there is a marker
    (let ((names (mapcar #'batch-key (frame-batches (tk-call "GAME-FRAME" (settle (tk-call "SKIP-STEP" (grove))))))))
      (check (member :coach-rings names)))
    (check (not (member :coach-rings (mapcar #'batch-key (frame-batches (tk-call "GAME-FRAME" (fresh-game)))))))))

;;; --- The spellbook -----------------------------------------------------------------------------------------------------------------

(deftest the-spellbook-keeps-five-spells
  (let* ((w (world-of (fresh-game))) (light '(:open :light :nearest-lantern :close)))
    (check= 5 (symbol-value (tk "+BOOK-SLOTS+")))
    (check= 0 (tk-call "BOOK-COUNT" w))
    (let ((w2 (tk-call "BOOK-PUT" (tk-call "BOOK-PUT" w 2 light) 5 '(:open :strike :nearest-foe :close))))
      (check= light (tk-call "BOOK-SLOT" w2 2))
      (check= 2 (tk-call "BOOK-COUNT" w2))
      (check (null (tk-call "BOOK-SLOT" w2 1)))
      ;; writing an empty page clears a slot, and the old world is untouched
      (check= 1 (tk-call "BOOK-COUNT" (tk-call "BOOK-PUT" w2 2 '())))
      (check= 0 (tk-call "BOOK-COUNT" w)))
    (check= "light nearest-lantern" (tk-call "SPELL-TITLE" light))
    (check= "seq light nearest-lantern" (tk-call "SPELL-TITLE" '(:open :seq :open :light :nearest-lantern :close :close)))
    (check= "light neare.." (tk-call "CLIP-TEXT" "light nearest-lantern" 13))))

(deftest the-spellbook-is-used-with-the-function-keys-and-digits
  (let* ((g (tk-call "TELEPORT" (fresh-game) -30.0 18.0)) (drawing (press g #\e))
         (written (press (tk-call "TYPE-SPELL" drawing (keymap) '(:open :light :nearest-lantern :close)) 340 291)))   ; Shift + F2
    (check= '(:open :light :nearest-lantern :close) (tk-call "BOOK-SLOT" (world-of written) 2))
    (check (search "Slot 2" (tk-call "GAME-TOAST" written)))
    ;; F2 in the valley opens the mandala with that spell on the page
    (let* ((valley (press written 256)) (opened (press valley 291)))
      (check= :explore (mode-of valley))
      (check= :draw (mode-of opened))
      (check= '(:open :light :nearest-lantern :close) (tk-call "EDITOR-TOKENS" (tk-call "GAME-EDITOR" opened)))
      ;; F2 in the mandala calls it back onto an empty page
      (let ((cleared (press (tk-call "GAME-WITH" opened :editor (tk-call "MAKE-EDITOR")) 291)))
        (check= '(:open :light :nearest-lantern :close) (tk-call "EDITOR-TOKENS" (tk-call "GAME-EDITOR" cleared)))))
    ;; the digit casts it without the mandala
    (let ((cast (press (press written 256) #\2)))
      (check= :cast (mode-of cast))
      (check= 1 (tk-call "WORLD-FLAG" (world-of cast) :book-casts)))
    ;; an empty slot says so instead of casting
    (let ((empty (press (press written 256) #\4)))
      (check= :explore (mode-of empty))
      (check (search "empty" (tk-call "GAME-TOAST" empty))))
    ;; Shift + F with an empty page clears the slot
    (let ((cleared (press (tk-call "GAME-WITH" written :editor (tk-call "MAKE-EDITOR")) 340 291)))
      (check (null (tk-call "BOOK-SLOT" (world-of cleared) 2))))
    ;; the strip along the bottom of the screen shows the spells, and the book is kept in a save
    (check (plusp (length (frame-ui (tk-call "GAME-FRAME" (press written 256))))))
    (let ((restored (tk-call "RESTORE-GAME" written (tk-call "SNAPSHOT-GAME" written))))
      (check= '(:open :light :nearest-lantern :close) (tk-call "BOOK-SLOT" (world-of restored) 2)))))

;;; --- The bestiary and new deeds ---------------------------------------------------------------------------------------------------------

(deftest defeated-foes-are-counted-per-kind
  (let* ((g (tk-call "TELEPORT" (fresh-game) 0.0 8.0)) (w (world-of g)))
    (check= 0 (tk-call "DEFEATED-COUNT" w :imp))
    (let* ((w2 (spawn w :imp 2.0 8.0)) (id (tk-call "ENTITY-ID" (foe-of w2 :imp))))
      (let* ((killed (idle (with-world g (damage w2 id 99)) 1.5 0.05)))
        (check= 1 (tk-call "DEFEATED-COUNT" (world-of killed) :imp))
        (check= 0 (tk-call "DEFEATED-COUNT" (world-of killed) :shell))
        ;; the field guide shows the count, and leaves out the training dummy
        (let ((rows (tk-call "JOURNAL-ROWS" (tk-call "GAME-WITH" killed :tab 2) 2)))
          (check (find "Ink Imp (x1)" (mapcar #'first rows) :test #'string=))
          (check (find "Shellback" (mapcar #'first rows) :test #'string=))
          (check (not (find "Scarecrow" (mapcar #'first rows) :test #'search))))
        (check= 1 (car (tk-call "FOE-KINDS-MET" (registry) (world-of killed))))
        (check (> (cdr (tk-call "FOE-KINDS-MET" (registry) (world-of killed))) 1))))))

(deftest the-new-deeds-are-earned-from-play
  (let* ((r (registry)) (w (world-of (fresh-game))) (id-of (tk "ACHIEVEMENT-ID"))
         (earned (lambda (world) (mapcar id-of (tk-call "NEW-DEEDS" r world '())))))
    (check (null (funcall earned w)))
    (check (member :spell-keeper (funcall earned (tk-call "BOOK-PUT" (tk-call "BOOK-PUT" (tk-call "BOOK-PUT" w 1 '(:open :light :close)) 2 '(:open :light :close)) 3 '(:open :light :close)))))
    (check (member :quick-draw (funcall earned (tk-call "WORLD-SET-FLAG" w :book-casts 5))))
    (check (member :imp-bane (funcall earned (tk-call "WORLD-SET-FLAG" w (tk-call "DEFEATED-KEY" :imp) 20))))
    (check (member :hundred-blots (funcall earned (tk-call "WORLD-WITH" w :kills 100))))
    ;; the naturalist needs one of every kind in the field guide, and not the scarecrow
    (let* ((kinds (mapcar (tk "FOE-KIND") (remove-if (tk "FOE-HIDDEN") (pmap-values (tk-call "REGISTRY-FOES" r)))))
           (all (reduce (lambda (world kind) (tk-call "WORLD-SET-FLAG" world (tk-call "DEFEATED-KEY" kind) 1)) kinds :initial-value w)))
      (check (not (member :scarecrow kinds)))
      (check (member :naturalist (funcall earned all)))
      (check (not (member :naturalist (funcall earned (tk-call "WORLD-SET-FLAG" all (tk-call "DEFEATED-KEY" (first kinds)) 0))))))))

;;; --- A mod's own lesson --------------------------------------------------------------------------------------------------------------------

(deftest a-mod-can-add-a-lesson
  (let* ((mod (first (tk-call "LOAD-MOD-FILE" (merge-pathnames "mods/lantern-moth/mod.lisp" (asdf:system-source-directory :tanuki)))))
         (g (grove :lesson 10 :mods (list mod))))
    (check= '(:first-steps :claws :glyphcraft :satchel :spellbook :workbench :many :holding :numbers :own-word :moth-manners)
            (mapcar (tk "LESSON-ID") (tk-call "LESSON-LIST" g)))
    (check= :stand (step-id g))
    (check= 1 (length (things g :sprout)))
    (setf g (expect (settle (tk-call "TELEPORT" g -3.0 3.0)) :hum))
    ;; the mod's own word, HUM, wakes the sprout beside the lantern: that is what the step waits for
    (setf g (settle (tk-call "TYPE-SPELL" (press g #\e) (keymap) '(:open :hum :nearest-lantern :close))))
    (check= :hum (step-id g))
    (setf g (settle (idle (press g 32) 3.0 0.016)))
    (check= :lesson-done (screen-of g))
    (check (prop (world-of g) (tk-call "ENTITY-ID" (tk-call "PRACTICE-THING" g :sprout)) :bloom))))

;;; --- Modelling: the catalogue, limbs and mods that bring their own shapes ----------------------------------------------------------

(defun unknown-meshes (parts catalogue)
  "The mesh keys among PARTS that CATALOGUE does not have (NIL when every part can be drawn)."
  (remove-duplicates (remove-if (lambda (key) (pmap-has catalogue key)) (mapcar #'model-part-mesh parts))))

(deftest every-model-names-meshes-the-catalogue-has
  (let ((catalogue (tk-call "REGISTRY-CATALOGUE" (registry))) (seen 0))
    ;; the tanuki in every pose of the animation sheet
    (dolist (pose (symbol-value (tk "+GALLERY-POSES+")))
      (let ((parts (funcall (tk "TANUKI-MODEL") (mat4-identity) 1.0 (tk-call "GALLERY-POSE" pose) '())))
        (incf seen (length parts))
        (check (null (unknown-meshes parts catalogue)) (list pose (unknown-meshes parts catalogue)))))
    ;; every foe, character, pickup, tree and the Serpent, in every state the bestiary shows
    (dolist (group '(:foes :practice :folk :world :boss))
      (dolist (item (tk-call "CREATURE-LINEUP" group))
        (let ((parts (funcall (cdr item) (mat4-identity))))
          (incf seen (length parts))
          (check (plusp (length parts)) (car item))
          (check (null (unknown-meshes parts catalogue)) (list (car item) (unknown-meshes parts catalogue))))))
    ;; the base entities
    (dolist (parts (list (funcall (tk "LANTERN-MODEL") (mat4-identity) 1.0 1.0) (funcall (tk "LANTERN-MODEL") (mat4-identity) 1.0 0.0)
                         (funcall (tk "STONE-MODEL") (mat4-identity) 1.0) (funcall (tk "PLINTH-MODEL") (mat4-identity) 1.0)
                         (funcall (tk "SPROUT-MODEL") (mat4-identity) 1.0 0.0) (funcall (tk "SPROUT-MODEL") (mat4-identity) 1.0 1.0)
                         (funcall (tk "WISP-MODEL") (mat4-identity) 1.0 0.5) (funcall (tk "POOL-MODEL") (mat4-identity) 1.0)))
      (incf seen (length parts))
      (check (null (unknown-meshes parts catalogue)) (unknown-meshes parts catalogue)))
    (check (> seen 1000) "a lot of parts were checked")))

(deftest the-tanuki-is-built-from-limbs
  (let* ((parts (funcall (tk "TANUKI-MODEL") (mat4-identity) 1.0 (tk-call "GALLERY-POSE" :trot) '()))
         (keys (mapcar #'model-part-mesh parts))
         (limbs (count-if (lambda (k) (let ((n (symbol-name k))) (or (search "CAPSULE-" n) (search "BONE-" n) (search "SPIKE-" n)))) keys)))
    (check (<= 24 (length parts) 35) (length parts))
    (check= 1 (count :tanuki-body keys))
    (check= 2 (count :tanuki-ear keys))
    (check (= limbs 9) "eight articulated leg sections and the leaf stem")
    (check= 4 (count :tanuki-paw keys))
    (check= 1 (count :tanuki-head keys))
    (check= 1 (count-if (tk "TANUKI-TAIL-KEY-P") keys))
    (check (member :egg keys)) (check (member :leaf keys)) (check (not (member :claw keys)))
    (check (every (lambda (p) (every #'finite-number-p (coerce (draw-inst-matrix (model-part-inst p)) 'list))) parts)
           "no pose produces a NaN or infinite matrix")))

(defun finite-number-p (x) (and (realp x) (= x x) (< (abs x) 1f6)))

(deftest every-foe-model-gives-finite-matrices-in-every-state
  (dolist (group '(:foes :practice :folk :world :boss))
    (dolist (item (tk-call "CREATURE-LINEUP" group))
      (dolist (part (funcall (cdr item) (mat4-identity)))
        (check (every #'finite-number-p (coerce (draw-inst-matrix (model-part-inst part)) 'list)) (car item))))))

(deftest the-serpent-neck-is-a-chain-of-limbs
  (let* ((look (tk-call "FOE-LOOK" (tk-call "LOOK-AT-PHASE" :chase 2.0)))
         (parts (tk-call "NECK-PARTS" (mat4-translation (v3 0 0 -2)) look 1.0 0.0 -4.0)))
    (check= 9 (length parts))
    (check (every (lambda (p) (search "-" (symbol-name (model-part-mesh p)))) parts))
    (check (null (unknown-meshes parts (tk-call "REGISTRY-CATALOGUE" (registry)))))))

(deftest a-mod-can-add-a-mesh
  (let* ((mods (tk-call "LOAD-MOD-FILE" (merge-pathnames "mods/lantern-moth/mod.lisp" (asdf:system-source-directory :tanuki))))
         (registry (tk-call "INSTALL-MODS" (registry) mods))
         (catalogue (tk-call "REGISTRY-CATALOGUE" registry))
         (wing (pmap-get catalogue :moth-wing)) (twin (pmap-get catalogue :moth-wing-r)))
    (check wing) (check twin) (check (pmap-has catalogue :wisp-tail))
    (check (pmap-has catalogue :egg) "the standard shapes are still there")
    (check (null (mesh-problems wing)))
    (check (eq :moth-wing (mesh-data-key wing)) "stored under the name the mod gave")
    (check (eq :moth-wing-r (mesh-data-key twin)))
    ;; the twin is the mirror image: its bounds in x are the original's, negated
    (check-approx (- (v3-x (nth-value 1 (mesh-bounds wing)))) (v3-x (nth-value 0 (mesh-bounds twin))) 1f-4)
    (check (> (winding-agreement-of twin) 0.95) "mirroring kept the faces pointing outward")
    ;; the mod's models use them, and the game's catalogue is enough to draw them
    (let ((moth (funcall (tk-call "REGISTRY-MODEL" registry :moth)
                         (tk-call "ENTITY-WITH-PROP" (tk-call "LOOK-AT-PHASE" :chase 1.0) :kind :moth) (mat4-identity) 1.0 0.0)))
      (check (member :moth-wing (mapcar #'model-part-mesh moth)))
      (check (member :moth-wing-r (mapcar #'model-part-mesh moth)))
      (check (null (unknown-meshes moth catalogue)))
      (check (notevery (lambda (k) (pmap-has (tk-call "REGISTRY-CATALOGUE" (registry)) k)) (mapcar #'model-part-mesh moth))
             "without the mod these shapes would not exist"))))

(defun winding-agreement-of (mesh)
  (let ((agree 0) (total 0))
    (dotimes (ti (mesh-triangle-count mesh))
      (let* ((corners (loop for k below 3 collect (aref (mesh-data-indices mesh) (+ (* 3 ti) k))))
             (pos (mapcar (lambda (i) (leaf::vertex-position mesh i)) corners))
             (geometric (v3-cross (v3- (second pos) (first pos)) (v3- (third pos) (first pos))))
             (shading (reduce #'v3+ (mapcar (lambda (i) (leaf::vertex-normal mesh i)) corners))))
        (when (> (v3-len geometric) 1f-7)
          (incf total)
          (when (> (v3-dot geometric shading) 0f0) (incf agree)))))
    (if (zerop total) 1.0 (/ agree total 1.0))))

(deftest a-mod-mesh-wins-a-name-clash
  (let* ((registry (tk-call "REGISTRY-ADD-MESH" (registry) :egg (make-sphere-mesh :whatever 8 6)))
         (egg (pmap-get (tk-call "REGISTRY-CATALOGUE" registry) :egg)))
    (check= (mesh-vertex-count (make-sphere-mesh :x 8 6)) (mesh-vertex-count egg))
    (check (eq :egg (mesh-data-key egg)) "the key is rewritten so the renderer caches it separately")
    (check (< (mesh-vertex-count egg) (mesh-vertex-count (pmap-get (unit-mesh-catalogue) :egg))))
    (check (not (eq egg (pmap-get (tk-call "REGISTRY-CATALOGUE" (registry)) :egg))) "the base registry is unchanged")))

(defparameter *vase-mod-source*
  "(define-model vase-model (time)
  (part body :mesh :vase :at (0 0 0) :scale (1 1 1) :color (rgb 0.8 0.5 0.4))
  (part hip-l :at (0.5 1 0) :when nil :mirror (hip-r))
  (part foot-l :parent hip-l :at (0 -0.5 0) :when nil :mirror (foot-r))
  (limb leg-l :from hip-l :to foot-l :radius 0.1 :radius-end 0.06 :color (rgb 0.3 0.2 0.2) :mirror (leg-r)))

(define-mod vase-mod (:version \"1.0\" :requires (core) :doc \"A vase with two legs, to show a mod can model.\")
  (add-mesh :vase (mesh-smooth-normals
                   (lathe-mesh :vase '((0 0) (0.6 0 :sharp) (0.8 0.8) (0.4 1.4) (0.5 1.6 :sharp) (0 1.6)) :segments 12)))
  (add-model :vase (lambda (e root time since) (declare (ignore e since)) (vase-model root time))))
"
  "A mod written entirely with the modelling forms: add-mesh, lathe-mesh, a limb and a mirrored twin.")

(deftest a-mod-can-model-with-limbs-and-lathes
  (let ((file (merge-pathnames "tanuki-vase-mod.lisp" (uiop:temporary-directory))))
    (with-open-file (o file :direction :output :if-exists :supersede) (write-string *vase-mod-source* o))
    (let* ((mods (tk-call "LOAD-MOD-FILE" file))
           (registry (tk-call "INSTALL-MODS" (registry) mods))
           (catalogue (tk-call "REGISTRY-CATALOGUE" registry))
           (parts (funcall (tk-call "REGISTRY-MODEL" registry :vase) nil (mat4-identity) 1.0 0.0)))
      (check= 1 (length mods))
      (check (pmap-has catalogue :vase))
      (check (null (mesh-problems (pmap-get catalogue :vase))))
      (check-approx 1.6 (v3-y (nth-value 1 (mesh-bounds (pmap-get catalogue :vase)))) 0.01)
      (check= 3 (length parts))                         ; the vase and two limbs; the joints draw nothing
      (check (null (unknown-meshes parts catalogue))))
    (delete-file file)))

;;; --- Weather -------------------------------------------------------------------------------------------------------------------------

(defun weather-clocks (region) (declare (ignore region)) (loop for c from 0.0 below 6000.0 by 7.0 collect c))
(defun weather-kinds (region) (remove-duplicates (mapcar (lambda (c) (nth-value 0 (tk-call "WEATHER-AT" region c))) (weather-clocks region))))

(deftest weather-is-a-pure-function-of-the-region-and-the-clock
  (dolist (c '(0.0 91.5 400.0 2222.0))
    (check= (multiple-value-list (tk-call "WEATHER-AT" :hollow c)) (multiple-value-list (tk-call "WEATHER-AT" :hollow c))))
  (dolist (region '(:hollow :comma-marsh :footnote-peaks :ellipsis-dunes nil))
    (dolist (c (weather-clocks region))
      (multiple-value-bind (kind strength) (tk-call "WEATHER-AT" region c)
        (check (member kind '(:clear :rain :snow :mist :dust :blossom)))
        (check (<= 0.0 strength 1.0))
        (when (eq kind :clear) (check-approx 0.0 strength))))))

(deftest each-climate-has-its-own-weather
  (check (member :snow (weather-kinds :footnote-peaks)))
  (check (not (member :snow (weather-kinds :ellipsis-dunes))))
  (check (member :dust (weather-kinds :ellipsis-dunes)))
  (check (member :mist (weather-kinds :comma-marsh)))
  (check (member :rain (weather-kinds :hollow)))
  (check (not (member :rain (weather-kinds :ellipsis-dunes)))))

(deftest a-spell-of-weather-fades-in-and-out
  (let* ((turn (symbol-value (tk "+WEATHER-TURN+")))
         (c (loop for c from 0.0 by turn when (not (eq :clear (tk-call "WEATHER-AT" :footnote-peaks (+ c (* 0.5 turn))))) return c)))
    (check-approx 0.0 (nth-value 1 (tk-call "WEATHER-AT" :footnote-peaks c)) 0.001)
    (check (> (nth-value 1 (tk-call "WEATHER-AT" :footnote-peaks (+ c (* 0.5 turn)))) 0.5))
    (check (< (nth-value 1 (tk-call "WEATHER-AT" :footnote-peaks (+ c (* 0.99 turn)))) 0.1))))

(deftest weather-falls-as-particles-that-grow-with-its-strength
  (let ((here (v3 3.0 0.0 4.0)))
    (check (null (tk-call "WEATHER-EMITTERS" :clear 0.0 here)))
    (check (null (tk-call "WEATHER-EMITTERS" :rain 0.01 here)))
    (dolist (kind '(:rain :snow :mist :dust :blossom))
      (let ((light (tk-call "WEATHER-EMITTERS" kind 0.3 here)) (heavy (tk-call "WEATHER-EMITTERS" kind 1.0 here)))
        (check= 1 (length heavy))
        (check (> (emitter-count (first heavy)) (emitter-count (first light))))
        (check (member (emitter-kind (first heavy)) '(:rain :snow :smoke :petal)))))
    (check= :rain (emitter-kind (first (tk-call "WEATHER-EMITTERS" :rain 0.8 here))))))

(deftest weather-changes-the-sky
  (let* ((clear (tk-call "ATMOSPHERE-AT" (tk-call "TERRAIN-REGIONS" (tk-call "GAME-TERRAIN" (fresh-game))) 0.0 0.0 0.0))
         (rainy (tk-call "WEATHER-ATMOSPHERE" clear :rain 1.0)) (misty (tk-call "WEATHER-ATMOSPHERE" clear :mist 1.0)))
    (check (eq clear (tk-call "WEATHER-ATMOSPHERE" clear :clear 0.0)))
    (check (> (atmosphere-fog-density rainy) (atmosphere-fog-density clear)))
    (check (> (atmosphere-fog-density misty) (atmosphere-fog-density rainy)))
    (check (< (v4-x (atmosphere-sun-color rainy)) (v4-x (atmosphere-sun-color clear))))))

(deftest lightning-flickers-only-in-a-hard-rain
  (let ((flashes (loop for c from 0.0 below 33.0 by 0.05 collect (tk-call "WEATHER-FLASH" :rain 1.0 c))))
    (check (some #'plusp flashes))
    (check (some #'zerop flashes))
    (check (every (lambda (f) (<= 0.0 f 1.0)) flashes)))
  (check (every #'zerop (loop for c from 0.0 below 33.0 by 0.5 collect (tk-call "WEATHER-FLASH" :rain 0.4 c))))
  (check (every #'zerop (loop for c from 0.0 below 33.0 by 0.5 collect (tk-call "WEATHER-FLASH" :snow 1.0 c)))))

(deftest the-weather-setting-turns-the-sky-off-and-is-kept
  (let* ((g (fresh-game)) (off (tk-call "GAME-WITH" g :settings (tk-call "SETTINGS-WITH" (tk-call "GAME-SETTINGS" g) :weather nil))))
    (check (tk-call "SETTINGS-WEATHER" (tk-call "GAME-SETTINGS" g)))
    (check= :clear (tk-call "WEATHER-HERE" off))
    (let ((again (tk-call "PLIST->SETTINGS" (tk-call "SETTINGS->PLIST" (tk-call "GAME-SETTINGS" off)))))
      (check (not (tk-call "SETTINGS-WEATHER" again))))))

;;; --- Photo mode ----------------------------------------------------------------------------------------------------------------------

(defun photo-of (g) (tk-call "GAME-PHOTO" g))
(defun photographer () (press (idle (fresh-game) 0.3 0.016) #\p))

(deftest p-puts-the-camera-in-the-photographers-hands
  (let ((g (photographer)))
    (check= :photo (mode-of g))
    (check (photo-of g))
    (check= :explore (mode-of (press g 256)))
    (check (null (photo-of (press g 256))))
    (check= :explore (mode-of (press g #\p)))))

(deftest the-world-holds-still-in-photo-mode
  (let* ((g (photographer)) (clock (tk-call "WORLD-CLOCK" (world-of g))) (later (idle g 2.0 0.05)))
    (check-approx clock (tk-call "WORLD-CLOCK" (world-of later)))
    (check= :photo (mode-of later))))

(deftest the-arrows-orbit-and-w-s-zoom
  (let* ((g (photographer)) (p0 (photo-of g))
         (turned (hold g '(262) 0.5)) (zoomed (hold g '(#\w) 0.5)) (far (hold g '(#\s) 3.0)))
    (check (> (abs (- (tk-call "PHOTO-YAW" (photo-of turned)) (tk-call "PHOTO-YAW" p0))) 0.3))
    (check (< (tk-call "PHOTO-DISTANCE" (photo-of zoomed)) (tk-call "PHOTO-DISTANCE" p0)))
    (check (<= (tk-call "PHOTO-DISTANCE" (photo-of far)) 86.0))
    (let ((tilted (hold g '(265) 5.0)))
      (check (<= (tk-call "PHOTO-PITCH" (photo-of tilted)) 1.45)))
    (let ((close (hold g '(#\w) 5.0))) (check (>= (tk-call "PHOTO-DISTANCE" (photo-of close)) 2.0)))))

(deftest the-photo-camera-orbits-and-stays-above-the-ground
  (let* ((g (photographer)) (cam (tk-call "GAME-CAMERA" g)) (turned (tk-call "GAME-CAMERA" (hold g '(262) 1.0))))
    (check (> (v3-dist (camera-eye cam) (camera-eye turned)) 1.0))
    (let* ((low (tk-call "GAME-WITH" g :photo (tk-call "PHOTO-WITH" (photo-of g) :pitch -0.1 :distance 20.0)))
           (eye (camera-eye (tk-call "GAME-CAMERA" low))))
      (check (>= (v3-y eye) (+ 0.5 (tk-call "TERRAIN-HEIGHT" (tk-call "GAME-TERRAIN" g) (v3-x eye) (v3-z eye))))))))

(deftest tab-changes-the-filter-and-it-reaches-the-picture
  (let* ((g (photographer)) (inked (press (press g 258) 258)))
    (check= :natural (tk-call "PHOTO-FILTER" (photo-of g)))
    (check= :vivid (tk-call "PHOTO-FILTER" (photo-of (press g 258))))
    (check= :ink (tk-call "PHOTO-FILTER" (photo-of inked)))
    (check-approx 0.0 (postfx-saturation (frame-postfx (tk-call "GAME-FRAME" inked))))
    (check (> (postfx-saturation (frame-postfx (tk-call "GAME-FRAME" g))) 0.5))
    ;; and round again to where it started
    (check= :natural (tk-call "PHOTO-FILTER" (photo-of (reduce (lambda (g k) (press g k)) (make-list 6 :initial-element 258) :initial-value g))))))

(deftest t-chooses-the-sky-and-the-weather-follows
  (let* ((g (photographer)) (rainy (press g #\t)))
    (check= :auto (tk-call "PHOTO-SKY" (photo-of g)))
    (check= :clear (tk-call "PHOTO-SKY" (photo-of rainy)))
    (check= :rain (tk-call "PHOTO-SKY" (photo-of (press rainy #\t))))
    (check= :rain (nth-value 0 (tk-call "WEATHER-HERE" (press rainy #\t))))
    (check (some (lambda (e) (eq (emitter-kind e) :rain)) (frame-emitters (tk-call "GAME-FRAME" (press rainy #\t)))))
    (check (notany (lambda (e) (eq (emitter-kind e) :rain)) (frame-emitters (tk-call "GAME-FRAME" rainy))))))

(deftest v-changes-the-pose-and-h-hides-the-panel
  (let ((g (photographer)))
    (check= :cast (tk-call "PHOTO-POSE" (photo-of (press g #\v))))
    (check= :stand (tk-call "PHOTO-POSE" (photo-of (press (press g #\v) #\v))))
    (let ((hidden (press g #\h)))
      (check (tk-call "PHOTO-HIDE-UI" (photo-of hidden)))
      (check (null (frame-ui (tk-call "GAME-FRAME" hidden))))
      (check (frame-ui (tk-call "GAME-FRAME" g))))))

(deftest the-shutter-asks-the-program-for-a-file-and-the-frame-carries-it
  (with-temp-directory (dir)
    (let* ((g (photographer)) (shot (press g 257)))
      (check (equal '((:photo)) (outbox-of shot)))
      (check (null (frame-capture (tk-call "GAME-FRAME" g))))
      (let* ((done (tk-call "PERFORM-REQUESTS" shot dir :stamp 3000000000)) (frame (tk-call "GAME-FRAME" done)))
        (check= 1 (tk-call "PHOTO-COUNT" (photo-of done)))
        (check (null (outbox-of done)))
        (check (search "tanuki-3000000000-001.png" (frame-capture frame)))
        (check (search "Photograph saved" (tk-call "GAME-TOAST" done)))
        ;; for the moment of the shutter the picture has no interface in it, and the shutter flashes
        (check (null (frame-ui frame)))
        (check (> (postfx-flash (frame-postfx frame)) 0.3))
        ;; a second photograph is a second file
        (let ((second (tk-call "PERFORM-REQUESTS" (press (idle done 1.0 0.05) 257) dir :stamp 3000000000)))
          (check (search "-002.png" (frame-capture (tk-call "GAME-FRAME" second)))))
        ;; later the interface comes back, and the file name stays so the renderer will not write it twice
        (let ((later (frame-ui (tk-call "GAME-FRAME" (idle done 1.0 0.05)))))
          (check later))
        (check (equal (frame-capture frame) (frame-capture (tk-call "GAME-FRAME" (idle done 1.0 0.05)))))))))

(deftest photo-files-are-named-by-session-and-number
  (let ((path (tk-call "PHOTO-FILE" #p"/tmp/saves/" 3000000000 7)))
    (check (search "photos/tanuki-3000000000-007.png" (namestring path)))
    (check (not (equal path (tk-call "PHOTO-FILE" #p"/tmp/saves/" 3000000001 7))))))

(deftest photo-mode-is-not-for-the-training-grove
  (let ((g (press (grove :lesson 0) #\p)))
    (check (not (eq :photo (mode-of g))))))

(deftest the-pause-menu-opens-photo-mode
  (let ((g (via (press (idle (fresh-game) 0.3 0.016) 256) "Extras" "Photo Mode")))
    (check= :photo (mode-of g))))

;;; --- The wardrobe --------------------------------------------------------------------------------------------------------------------

(defun with-deeds (g &rest deeds)
  (tk-call "GAME-WITH" g :world (reduce (lambda (w d) (tk-call "WORLD-SET-FLAG" w (list :deed d) t)) deeds :initial-value (world-of g))))
(defun outfit (g) (tk-call "OUTFIT-OF" (world-of g)))
(defun tanuki-parts (outfit) (funcall (tk "TANUKI-MODEL") (mat4-identity) 1.0 (tk-call "GALLERY-POSE" :idle) outfit))
(defun worn (g slot) (tk-call "WORN-ID" (world-of g) slot))

(deftest the-tanuki-starts-in-its-own-leaf-and-gourd
  (check= '(:head :leaf :neck :none :hip :gourd) (outfit (fresh-game))))

(deftest the-wardrobe-is-well-formed
  (let ((wardrobe (symbol-value (tk "+WARDROBE+"))) (registry (registry)))
    (check= '(:head :neck :hip) (tk-call "WARDROBE-SLOTS"))
    (dolist (slot (tk-call "WARDROBE-SLOTS"))
      (let ((ids (mapcar #'first (tk-call "WARDROBE-ITEMS" slot))))
        (check= (length ids) (length (remove-duplicates ids)))
        (check (member (tk-call "WARDROBE-DEFAULT" slot) ids))
        (check (null (tk-call "ITEM-DEED" (find (tk-call "WARDROBE-DEFAULT" slot) (tk-call "WARDROBE-ITEMS" slot) :key #'first))))
        (dolist (item (tk-call "WARDROBE-ITEMS" slot))      ; every deed an item asks for is a real one in the ledger
          (when (tk-call "ITEM-DEED" item)
            (check (find (tk-call "ITEM-DEED" item) (tk-call "REGISTRY-ACHIEVEMENTS" registry) :key (tk "ACHIEVEMENT-ID")))))))
    (check (> (length wardrobe) 2))))

(deftest only-earned-things-can-be-worn
  (let* ((g (fresh-game)) (world (world-of g)))
    (check (eq world (tk-call "WEAR" world :head :kasa)))                       ; not earned: nothing changes
    (check= :leaf (worn g :head))
    (let* ((earned (with-deeds g :first-blot)) (w (tk-call "WEAR" (world-of earned) :head :kasa)))
      (check= :kasa (tk-call "WORN-ID" w :head))
      (check= '(:head :kasa :neck :none :hip :gourd) (tk-call "OUTFIT-OF" w)))
    (check (eq world (tk-call "WEAR" world :head :no-such-hat)))))

(deftest trying-on-cycles-through-what-is-owned
  (let* ((g (with-deeds (fresh-game) :first-blot :ring-breaker)) (world (world-of g)))
    (check= :kasa (tk-call "WORN-ID" (tk-call "WEAR-NEXT" world :head 1) :head))
    (check= :mask (tk-call "WORN-ID" (tk-call "WEAR-NEXT" (tk-call "WEAR-NEXT" world :head 1) :head 1) :head))
    (check= :leaf (tk-call "WORN-ID" (tk-call "WEAR-NEXT" (tk-call "WEAR-NEXT" (tk-call "WEAR-NEXT" world :head 1) :head 1) :head 1) :head))   ; wraps
    (check= :mask (tk-call "WORN-ID" (tk-call "WEAR-NEXT" world :head -1) :head))                                                               ; and goes back
    ;; with nothing earned there is only one thing to wear
    (check= :leaf (tk-call "WORN-ID" (tk-call "WEAR-NEXT" (world-of (fresh-game)) :head 1) :head))
    ;; the hip has two free things, the gourd and nothing at all
    (check= :none (tk-call "WORN-ID" (tk-call "WEAR-NEXT" (world-of (fresh-game)) :hip 1) :hip))
    (check= :gourd (tk-call "WORN-ID" (tk-call "WEAR-NEXT" (tk-call "WEAR-NEXT" (world-of (fresh-game)) :hip 1) :hip 1) :hip))))

(deftest what-is-worn-reaches-the-model
  (let* ((plain (tanuki-parts '())) (hat (tanuki-parts '(:head :kasa))) (full (tanuki-parts '(:head :kasa :neck :scarf :hip :lantern)))
         (catalogue (tk-call "REGISTRY-CATALOGUE" (registry))))
    (check (> (length hat) (length plain)))
    (check (> (length full) (length hat)))
    (check= 1 (- (length hat) (length plain)))
    (dolist (outfit '((:head :band) (:head :mask) (:neck :bell) (:neck :scarf) (:hip :lantern) (:hip :none) (:head :kasa :neck :bell :hip :lantern)))
      (let ((parts (tanuki-parts outfit)))
        (check (null (unknown-meshes parts catalogue)))
        (check (every (lambda (p) (every #'finite-number-p (coerce (draw-inst-matrix (model-part-inst p)) 'list))) parts))))
    ;; the gourd gives way to the lantern or to nothing
    (check (< (length (tanuki-parts '(:hip :none))) (length plain)))
    (check= (length (tanuki-parts '(:head :band))) (length (tanuki-parts '(:head :band))))))

(deftest the-wardrobe-screen-changes-the-outfit
  (let* ((g (with-deeds (idle (fresh-game) 0.3 0.016) :first-blot)) (wardrobe (via (press g 256) "Extras" "Wardrobe")))
    (check= :wardrobe (screen-of wardrobe))
    (check= '("Headwear" "Neckwear" "At the hip" "Back") (menu-labels wardrobe))
    (check (tk-call "WARDROBE-OPEN-P" wardrobe))
    (let ((tried (press wardrobe 262)))                                   ; RIGHT on Headwear
      (check= :kasa (worn tried :head))
      (check= "Straw hat" (tk-call "MENU-ROW-VALUE" (first (tk-call "MENU-ROWS" tried)))))
    (check= :kasa (worn (press wardrobe 263) :head))                       ; LEFT from the leaf goes back round to the hat
    (check= :leaf (worn (press (press wardrobe 262) 262) :head))
    ;; the hint names what is still to earn, with the deed
    (check (search "deed" (tk-call "MENU-ROW-HINT" (first (tk-call "MENU-ROWS" wardrobe)))))
    ;; leaving the screen puts the camera back, and the choice is kept
    (let ((back (press (press wardrobe 262) 256)))
      (check (not (tk-call "WARDROBE-OPEN-P" back)))
      (check= :kasa (worn back :head)))))

(deftest the-wardrobe-camera-turns-round-the-tanuki
  (let* ((g (with-deeds (idle (fresh-game) 0.3 0.016) :first-blot)) (wardrobe (via (press g 256) "Extras" "Wardrobe"))
         (pos (tk-call "PLAYER-POS" (tk-call "GAME-PLAYER" wardrobe)))
         (c0 (tk-call "WARDROBE-CAMERA" pos 0.0 0.0)) (c1 (tk-call "WARDROBE-CAMERA" pos 0.0 3.0)))
    (check (> (v3-dist (camera-eye c0) (camera-eye c1)) 2.0))
    (check-approx (v3-dist (v3 (v3-x pos) 0.0 (v3-z pos)) (v3 (v3-x (camera-eye c0)) 0.0 (v3-z (camera-eye c0))))
                  (v3-dist (v3 (v3-x pos) 0.0 (v3-z pos)) (v3 (v3-x (camera-eye c1)) 0.0 (v3-z (camera-eye c1)))) 0.01)
    (check (> (v3-dist (camera-eye (tk-call "GAME-CAMERA" wardrobe)) (camera-eye (tk-call "GAME-CAMERA" (press (press wardrobe 256) 256)))) 0.5))))

(deftest the-outfit-is-kept-in-saves
  (let* ((g (tk-call "GAME-WITH" (with-deeds (fresh-game) :first-blot :spell-slinger)
                     :world (tk-call "WEAR" (tk-call "WEAR" (world-of (with-deeds (fresh-game) :first-blot :spell-slinger)) :head :kasa) :neck :scarf)))
         (back (tk-call "RESTORE-GAME" (fresh-game) (tk-call "READ-TEXT" (tk-call "WRITE-TEXT" (tk-call "SNAPSHOT-GAME" g :stamp 99))))))
    (check= '(:head :kasa :neck :scarf :hip :gourd) (outfit back))))

(deftest the-wardrobe-lineup-and-sculpts-are-clean
  (let ((catalogue (tk-call "REGISTRY-CATALOGUE" (registry))))
    (dolist (key '(:kasa :scarf :cord :fox-mask))
      (check (pmap-has catalogue key))
      (check (null (mesh-problems (pmap-get catalogue key)))))
    (check= 9 (length (tk-call "WARDROBE-LOOKS")))
    (check (frame-batches (tk-call "WARDROBE-FRAME")))))

;;; --- Effects that reach the whole picture, and every sculpted mesh ----------------------------------------------------------------------

(defun post-field (fields key) (getf fields key))

(deftest a-quiet-world-asks-nothing-of-the-picture
  (let* ((g (fresh-game)) (fields (tk-call "VFX-POST-FIELDS" (world-of g) 5.0 (tk-call "GAME-LENS" g))))
    (check-approx 0.0 (post-field fields :aberration))
    (check-approx 0.0 (post-field fields :radial))
    (check (null (post-field fields :shock)))))

(deftest a-blow-tears-the-colours-and-a-shock-wave-warps-the-picture
  (let* ((g (idle (fresh-game) 0.3 0.016)) (pos (tk-call "PLAYER-POS" (tk-call "GAME-PLAYER" g))) (t0 (tk-call "WORLD-TIME" (world-of g)))
         (hit (tk-call "WORLD-FLOURISH" (world-of g) :slash (v3-x pos) (v3-z pos) :life 0.5 :size 1.5))
         (wave (tk-call "WORLD-FLOURISH" (world-of g) :shock (v3-x pos) (v3-z pos) :life 0.8 :size 6.0))
         (lens (tk-call "GAME-LENS" g)))
    (check (> (post-field (tk-call "VFX-POST-FIELDS" hit (+ t0 0.05) lens) :aberration) 0.0))
    (let ((fields (tk-call "VFX-POST-FIELDS" wave (+ t0 0.2) lens)))
      (when (post-field fields :shock)                                  ; the wave is on screen
        (check (> (v4-w (post-field fields :shock)) 0.0))
        (check (<= 0.0 (v4-x (post-field fields :shock)) 1.0))))
    ;; and when it is over it asks for nothing
    (check-approx 0.0 (post-field (tk-call "VFX-POST-FIELDS" hit (+ t0 5.0) lens) :aberration))))

(deftest every-sculpted-mesh-is-sound
  (dolist (mesh (symbol-value (tk "+SCULPTS+")))
    (check (null (mesh-problems mesh)) (mesh-data-key mesh))
    (check (> (length (mesh-data-indices mesh)) 100) (mesh-data-key mesh)))
  (let ((keys (mapcar #'mesh-data-key (symbol-value (tk "+SCULPTS+")))))
    (check= (length keys) (length (remove-duplicates keys)))))

;;; --- The Workshop ------------------------------------------------------------------------------------------------------------------------

(defun workshop-game ()
  "A game with the Workshop open, reached the way a player does it: from the pause menu."
  (via (press (idle (fresh-game) 0.3 0.016) 256) "Extras" "Workshop"))
(defun workshop-of (g) (tk-call "GAME-WORKSHOP" g))
(defun workshop-report-of (g) (tk-call "WORKSHOP-REPORT" (workshop-of g) (outfit g)))
(defun subject-label (g) (first (tk-call "WORKSHOP-CURRENT" (workshop-of g))))
(defun adjust (g label direction)
  "Move the menu cursor to LABEL and press LEFT (-1) or RIGHT (+1)."
  (loop repeat 20 until (equal (selected-label g) label) do (setf g (press g 264)))
  (press g (if (plusp direction) 262 263)))

(deftest the-workshop-opens-from-the-pause-menu-and-from-the-title
  (let ((g (workshop-game)))
    (check (tk-call "WORKSHOP-OPEN-P" g))
    (check= :workshop (screen-of g))
    (check (member "Subject" (menu-labels g) :test #'string=))
    (check (not (tk-call "WORKSHOP-OPEN-P" (press g 256))) "ESC leaves"))
  (let ((g (via (title-game :settings (seen-tutorial)) "Extras" "Workshop")))
    (check (tk-call "WORKSHOP-OPEN-P" g))
    (check= :workshop (screen-of g))))

(deftest the-workshop-lists-everything-the-game-can-draw
  (let* ((g (workshop-game)) (w (workshop-of g)) (subjects (tk-call "WORKSHOP-SUBJECTS" w)) (registry (tk-call "GAME-REGISTRY" g)))
    (check (equal "tanuki" (first (first subjects))) "the tanuki comes first")
    (check (= (length subjects) (length (remove-duplicates (mapcar #'first subjects) :test #'string=))) "no two subjects share a name")
    (check (find :imp subjects :key #'third) "the foes' models are there")
    (check (find :tanuki-head subjects :key #'third) "so are the sculpted meshes")
    (check (= (+ 2 (length (pmap-keys (tk-call "REGISTRY-MODELS" registry))) (length (pmap-keys (tk-call "GAME-MESHES" g)))) (length subjects)))
    ;; the group narrows the list
    (let ((models (tk-call "WORKSHOP-SET-GROUP" w :models)) (meshes (tk-call "WORKSHOP-SET-GROUP" w :meshes)))
      (check (every (lambda (s) (member (second s) '(:tanuki :serpent :model))) (tk-call "WORKSHOP-SUBJECTS" models)))
      (check (every (lambda (s) (eq :mesh (second s))) (tk-call "WORKSHOP-SUBJECTS" meshes))))))

(deftest the-workshop-turns-through-its-subjects
  (let* ((g (workshop-game)) (first-label (subject-label g)) (g2 (adjust g "Subject" 1)) (g3 (adjust g2 "Subject" -1)))
    (check= "tanuki" first-label)
    (check (not (equal first-label (subject-label g2))))
    (check (equal first-label (subject-label g3)) "LEFT undoes RIGHT")
    (check (not (equal first-label (subject-label (adjust g "Subject" -1)))) "and it wraps round the other way")
    (let ((turned (adjust (adjust g "Group" 1) "Group" 1)))
      (check= :meshes (tk-call "WORKSHOP-GROUP" (workshop-of turned)))
      (check (every (lambda (s) (eq :mesh (second s))) (list (tk-call "WORKSHOP-CURRENT" (workshop-of turned))))))))

(deftest every-subject-can-be-put-on-the-stage
  (let* ((g (workshop-game)) (w (workshop-of g)) (n (length (tk-call "WORKSHOP-SUBJECTS" w))) (problems 0))
    (dotimes (i n)
      (let* ((w (tk-call "WORKSHOP-WITH" w :pick i)) (report (tk-call "WORKSHOP-REPORT" w (outfit g))) (camera (tk-call "WORKSHOP-CAMERA" w report)))
        (if (getf report :problem)
            (incf problems)
            (progn (check (getf report :parts) (format nil "~A has parts" (first (tk-call "WORKSHOP-CURRENT" w))))
                   (check (getf report :lo))
                   (check (>= (v3-y (getf report :lo)) -0.001) "it stands on the floor")))
        (check (finite-number-p (v3-x (camera-eye camera))))
        (check (> (v3-len (v3- (camera-eye camera) (camera-target camera))) 0.1))))
    (check (< problems (max 1 (floor n 5))) (format nil "~D of ~D models would not draw on a plain stage" problems n))))

(deftest the-camera-stands-far-enough-back-for-the-subject
  (let* ((g (workshop-game)) (w (workshop-of g)))
    (flet ((distance (pick)
             (let* ((w (tk-call "WORKSHOP-WITH" w :pick pick :spin nil)) (report (tk-call "WORKSHOP-REPORT" w (outfit g))) (camera (tk-call "WORKSHOP-CAMERA" w report)))
               (values (v3-len (v3- (camera-eye camera) (camera-target camera))) (v3-len (v3- (getf report :hi) (getf report :lo)))))))
      (multiple-value-bind (near small) (distance 0)
        (let* ((meshes (tk-call "WORKSHOP-SET-GROUP" w :meshes)) (all (tk-call "WORKSHOP-SUBJECTS" meshes)) (big nil) (big-size 0.0))
          (dotimes (i (length all))
            (let* ((w2 (tk-call "WORKSHOP-WITH" meshes :pick i :spin nil)) (report (tk-call "WORKSHOP-REPORT" w2 (outfit g))))
              (when (and (getf report :lo) (> (v3-len (v3- (getf report :hi) (getf report :lo))) big-size))
                (setf big-size (v3-len (v3- (getf report :hi) (getf report :lo))) big w2))))
          (let* ((report (tk-call "WORKSHOP-REPORT" big (outfit g))) (camera (tk-call "WORKSHOP-CAMERA" big report)))
            (check (> big-size small) "something is bigger than the tanuki")
            (check (> (v3-len (v3- (camera-eye camera) (camera-target camera))) near) "so the camera backs away from it")))))))

(deftest the-workshop-can-dress-a-subject-in-any-surface
  (let* ((g (workshop-game)) (plain (workshop-report-of g)) (dressed (adjust g "Surface" 1)) (report (workshop-report-of dressed)) (chosen (tk-call "WORKSHOP-DRESS" (workshop-of dressed))))
    (check (null (getf (parts-stats-of plain) :dressed)))
    (check chosen "RIGHT picks the first surface")
    (let ((toon (remove-if-not (lambda (p) (eq :toon (tk-call "MODEL-PART-MATERIAL" p))) (getf report :parts))))
      (check toon)
      (check (every (lambda (p) (eq chosen (tk-call "MODEL-PART-SURFACE" p))) toon) "every toon part wears it"))
    (check (equal (list chosen) (getf (getf report :stats) :surfaces)) "and the numbers say so")
    ;; round the other way is the model's own again
    (check (null (tk-call "WORKSHOP-DRESS" (workshop-of (adjust dressed "Surface" -1)))))))
(defun parts-stats-of (report) (getf report :stats))

(deftest the-workshop-measures-what-is-on-the-stage
  (let* ((g (workshop-game)) (report (workshop-report-of g)) (stats (getf report :stats)))
    (check (plusp (getf stats :parts)))
    (check (plusp (getf stats :triangles)))
    (check (>= (getf stats :vertices) (getf stats :meshes)))
    (check (every #'plusp (tk-call "REPORT-SIZE" report)) "the tanuki has a width, a height and a depth")
    (check (= (length (getf report :parts)) (getf stats :parts)))
    ;; a bigger outfit has more parts
    (let ((more (tk-call "WORKSHOP-REPORT" (tk-call "WORKSHOP-WITH" (workshop-of g) :outfit :all) (outfit g)))
          (less (tk-call "WORKSHOP-REPORT" (tk-call "WORKSHOP-WITH" (workshop-of g) :outfit :bare) (outfit g))))
      (check (> (getf (getf more :stats) :parts) (getf (getf less :stats) :parts))))))

(deftest the-lights-and-overlays-are-all-there
  (let* ((g (workshop-game)) (report (workshop-report-of g)))
    (dolist (light (mapcar #'first (symbol-value (tk "+WORKSHOP-LIGHTS+"))))
      (let ((atmosphere (tk-call "WORKSHOP-ATMOSPHERE" light)))
        (check (typep atmosphere 'atmosphere))
        (check (= 1.0 (atmosphere-restoration atmosphere)) "full colour on the stage")
        (check (finite-number-p (tk-call "V4-X" (tk-call "WORKSHOP-FLOOR-COLOR" light))))))
    (check (= 2 (length (tk-call "WORKSHOP-LIGHTS" report :studio))) "the studio has a key and a rim")
    (check (null (tk-call "WORKSHOP-LIGHTS" report :day)))
    ;; the frame is the stage, and carries the box when asked
    (let* ((boxed (tk-call "GAME-FRAME" (adjust g "Measure" 1)))                     ; numbers and box
           (none (tk-call "GAME-FRAME" (adjust (adjust (adjust g "Measure" 1) "Measure" 1) "Measure" 1))))   ; bounds -> topology -> off
      (check (> (length (frame-batches boxed)) (length (frame-batches none))) "the box is two more batches")
      (check (> (length (frame-ui boxed)) (length (frame-ui none))) "and the numbers are text over the picture"))))

(deftest the-workshop-keeps-time-and-asks-for-the-folder-now-and-then
  (let* ((g (workshop-game)) (later (idle g 1.5 0.05)))
    (check (plusp (tk-call "WORKSHOP-CLOCK" (workshop-of later))) "the stage's clock runs")
    (check (member :watch-mods (mapcar #'first (outbox-of later))) "it asks whether the mods folder changed")
    ;; and the request is cleared by the shell; with auto-reload off it never asks
    (let* ((quiet (adjust g "Auto reload" 1)) (later (idle quiet 3.0 0.05)))
      (check (null (tk-call "WORKSHOP-AUTO" (workshop-of quiet))))
      (check (null (outbox-of later))))))

(defun write-mod-folder (dir name source)
  (let ((file (merge-pathnames (format nil "~A/mod.lisp" name) dir)))
    (ensure-directories-exist file)
    (with-open-file (o file :direction :output :if-exists :supersede) (write-string source o))
    file))

(deftest the-workshop-reads-the-mods-folder-again
  (with-temp-directory (dir)
    (let* ((g (workshop-game)) (before (length (tk-call "WORKSHOP-SUBJECTS" (workshop-of g)))))
      ;; nothing there yet: a plain reload still works, and says so
      (let ((same (tk-call "PERFORM-REQUESTS" (tk-call "GAME-REQUEST" g '(:reload-mods)) dir :mods-directory dir)))
        (check= before (length (tk-call "WORKSHOP-SUBJECTS" (workshop-of same))))
        (check= 1 (tk-call "WORKSHOP-RELOADS" (workshop-of same))))
      ;; a new mod appears: its model is on offer, and the subject on the stage has not moved
      (write-mod-folder dir "vase" *vase-mod-source*)
      (let* ((picked (tk-call "WORKSHOP-WITH" (workshop-of g) :pick 3)) (g (tk-call "GAME-WITH" g :workshop picked)) (label (subject-label g))
             (g (tk-call "PERFORM-REQUESTS" (tk-call "GAME-REQUEST" g '(:watch-mods)) dir :mods-directory dir))
             (subjects (tk-call "WORKSHOP-SUBJECTS" (workshop-of g))))
        (check (find :vase subjects :key #'third) "the vase model is on offer")
        (check (equal label (subject-label g)) "the stage did not jump")
        (check (null (tk-call "WORKSHOP-PROBLEMS" (workshop-of g))))
        ;; asking again when nothing changed does nothing at all
        (let ((again (tk-call "PERFORM-REQUESTS" (tk-call "GAME-REQUEST" g '(:watch-mods)) dir :mods-directory dir)))
          (check (eq (workshop-of g) (workshop-of again)) "the folder is the same, so the workshop is the same"))
        ;; and the vase can be stood on the stage
        (let* ((w (workshop-of g)) (i (position :vase subjects :key #'third :test #'eq))
               (report (tk-call "WORKSHOP-REPORT" (tk-call "WORKSHOP-WITH" w :pick i) (outfit g))))
          (check (null (getf report :problem)))
          (check= 3 (length (getf report :parts))))))))

(deftest a-broken-mod-is-reported-on-the-stage-and-nothing-is-lost
  (with-temp-directory (dir)
    (write-mod-folder dir "vase" *vase-mod-source*)
    (let* ((g (tk-call "PERFORM-REQUESTS" (tk-call "GAME-REQUEST" (workshop-game) '(:reload-mods)) dir :mods-directory dir))
           (good (length (tk-call "WORKSHOP-SUBJECTS" (workshop-of g)))))
      (write-mod-folder dir "typo" "(define-mod typo (:requires (core)) (add-noun :oops")
      (let* ((g (tk-call "PERFORM-REQUESTS" (tk-call "GAME-REQUEST" g '(:watch-mods)) dir :mods-directory dir)) (problems (tk-call "WORKSHOP-PROBLEMS" (workshop-of g))))
        (check= 1 (length problems))
        (check (search "typo" (car (first problems))))
        (check (= good (length (tk-call "WORKSHOP-SUBJECTS" (workshop-of g)))) "the mods that load are still there")
        ;; the panel lists it
        (let ((hud (tk-call "GAME-UI" g)))
          (check (find-if (lambda (item) (and (eq :text (first item)) (search "MODS THAT WOULD NOT LOAD" (fifth item)))) hud))))
      ;; mend it and the problem goes
      (write-mod-folder dir "typo" "(define-mod typo (:requires (core)))")
      (let ((g (tk-call "PERFORM-REQUESTS" (tk-call "GAME-REQUEST" g '(:reload-mods)) dir :mods-directory dir)))
        (check (null (tk-call "WORKSHOP-PROBLEMS" (workshop-of g))))))))

(deftest reloading-with-no-mods-folder-is-a-gentle-no
  (let ((g (tk-call "PERFORM-REQUESTS" (tk-call "GAME-REQUEST" (workshop-game) '(:reload-mods)) (uiop:temporary-directory) :mods-directory nil)))
    (check (search "no mods folder" (tk-call "GAME-TOAST" g)))
    (check= 0 (tk-call "WORKSHOP-RELOADS" (workshop-of g)))))

;;; --- The loader --------------------------------------------------------------------------------------------------------------------------

(deftest the-loader-notices-changed-sources-whatever-their-dates
  "load.lisp fingerprints the source files' contents, so an update unpacked over an old copy can never leave old compiled code in use."
  (let ((fingerprint (find-symbol "SOURCES-FINGERPRINT" :cl-user)))
    (when (and fingerprint (fboundp fingerprint))     ; load.lisp is what defines it; run from the REPL without it there is nothing to test
      (with-temp-directory (root)
        (flet ((write-source (name text)
                 (let ((file (merge-pathnames name root)))
                   (ensure-directories-exist file)
                   (with-open-file (out file :direction :output :if-exists :supersede) (write-string text out))))
               (fingerprint () (funcall fingerprint root)))
          (write-source "leaf.asd" "(defsystem :leaf)")
          (write-source "leaf/a.lisp" "(defun a () 1)")
          (write-source "tanuki/b.lisp" "(defun b () 2)")
          (let ((first (fingerprint)))
            (check (equal first (fingerprint)) "the same files give the same manifest")
            (write-source "tanuki/b.lisp" "(defun b () 3)")
            (check (not (equal first (fingerprint))) "a changed file changes it, whatever its date")
            (write-source "tanuki/b.lisp" "(defun b () 2)")
            (check (equal first (fingerprint)) "and putting it back puts the manifest back")
            (write-source "tanuki/c.lisp" "(defun c () 4)")
            (check (not (equal first (fingerprint))) "a new file changes it too")))))))

(deftest tanuki-scroll-caps-remain-attached-in-every-pose
  (dolist (name (symbol-value (tk "+GALLERY-POSES+")))
    (let* ((parts (tk-call "TANUKI-MODEL" (mat4-identity) 1.0 (tk-call "GALLERY-POSE" name) '()))
           (shaft (find :cylinder parts :key #'model-part-mesh))
           (caps (remove-if-not (lambda (p) (and (eq (model-part-surface p) :vermilion)
                                                (eq (model-part-mesh p) :sphere))) parts)))
      (check shaft)
      (check= 2 (length caps))
      (when (and shaft (= 2 (length caps)))
        (dolist (y '(0.0 1.0))
          (let ((end (mat4-transform-point (draw-inst-matrix (model-part-inst shaft)) (v3 0 y 0))))
            (check (< (apply #'min
                             (mapcar (lambda (p) (v3-dist end
                                       (mat4-transform-point (draw-inst-matrix (model-part-inst p)) (v3 0 0 0)))) caps))
                      0.001)))))
      (check= 1 (count-if (tk "TANUKI-TAIL-KEY-P") parts :key #'model-part-mesh)))))

(deftest tanuki-mask-is-painted-on-the-skull
  (let ((a (tk-call "TANUKI-MASK-FIELD" 0.146 0.025 0.245))
        (b (tk-call "TANUKI-MASK-FIELD" -0.146 0.025 0.245)))
    (check-approx a b)
    (check (> a 0.9))
    (check (< (tk-call "TANUKI-MASK-FIELD" 0.0 -0.06 0.34) 0.01))
    (check (< (tk-call "TANUKI-MASK-FIELD" 0.146 0.025 -0.24) 0.01))))

(deftest storybook-expressions-change-paint-not-geometry
  (let* ((meshes (tk-call "GAME-MESH-CATALOGUE"))
         (base (pmap-get meshes :tanuki-head))
         (vertices (mesh-data-vertices base)))
    (dolist (key '(:tanuki-head-half :tanuki-head-closed :tanuki-head-talk :tanuki-head-closed-mouth))
      (let* ((variant (pmap-get meshes key)) (other (mesh-data-vertices variant)))
        (check (equalp (mesh-data-indices base) (mesh-data-indices variant)))
        (check= (length vertices) (length other))
        (check (not (equalp vertices other)))
        (check (loop for i from 0 below (length vertices) by 12
                     always (loop for j below 8 always (= (aref vertices (+ i j)) (aref other (+ i j))))))))
    (check= :tanuki-head (tk-call "TANUKI-FACE-KEY" 0.0 0.0))
    (check= :tanuki-head-half (tk-call "TANUKI-FACE-KEY" 0.4 0.0))
    (check= :tanuki-head-closed (tk-call "TANUKI-FACE-KEY" 1.0 0.0))
    (check= :tanuki-head-talk (tk-call "TANUKI-FACE-KEY" 0.0 1.0))
    (check= :tanuki-head-closed-mouth (tk-call "TANUKI-FACE-KEY" 1.0 1.0))))

(deftest storybook-material-does-not-change-other-shading
  (let ((coat (pmap-get (tk-call "GAME-SURFACE-TABLE") :tanuki-coat)))
    (check= :illustration (surface-style coat))
    (check-approx 0.0 (surface-bump coat))
    (check-approx 0.0 (surface-specular coat))
    (check-approx 2.0 (v4-y (getf (surface-uniforms coat) :surf-b)))
    (check-approx 1.0 (v4-y (getf (surface-uniforms (make-surface :style :smooth)) :surf-b)))
    (check-approx 0.0 (v4-y (getf (surface-uniforms (make-surface :style :toon)) :surf-b)))))

(deftest painted-valley-materials-preserve-purpose-and-custom-surfaces
  (let ((surfaces (tk-call "GAME-SURFACE-TABLE")))
    (dolist (name '(:fur :bark :leaf :stone :ink :cloth :storybook-default :tile))
      (let ((s (pmap-get surfaces name)))
        (check= :illustration (surface-style s)) (check-approx 0.0 (surface-bump s))))
    (check= :inlay (surface-pattern (pmap-get surfaces :tile)))
    (check= 13 (surface-pattern-id :inlay))
    (check= :smooth (surface-style (pmap-get surfaces :gold))))
  (let* ((p (make-model-part :surface nil :material :toon :inst (make-draw-inst)))
         (custom (make-model-part :surface :mod-paint :material :toon :inst (make-draw-inst)))
         (glow (make-model-part :surface nil :material :glow :inst (make-draw-inst)))
         (converted (tk-call "STORYBOOK-PARTS" (list p custom glow))))
    (check= :storybook-default (model-part-surface (first converted)))
    (check (eq (model-part-inst p) (model-part-inst (first converted))))
    (check (eq custom (second converted)))
    (check (eq glow (third converted)))))

(deftest illustrated-shrine-details-are-cosmetic-and-deterministic
  (let* ((g (fresh-game))
         (terrain (tk-call "GAME-TERRAIN" g))
         (shrine (first (tk-call "REGISTRY-ALL-SHRINES" (tk-call "GAME-REGISTRY" g))))
         (pillars (tk-call "PILLAR-INSTANCES" terrain shrine))
         (trims (tk-call "SHRINE-POST-TRIMS" terrain shrine)))
    (check= 10 (length pillars))
    (check= 30 (length trims))
    (check (equalp trims (tk-call "SHRINE-POST-TRIMS" terrain shrine)))
    (loop for pillar in pillars for i from 0
          do (let ((p (mat4-transform-point (draw-inst-matrix pillar) (v3 0 0 0))))
               (dolist (trim (subseq trims (* i 3) (+ (* i 3) 3)))
                 (let ((q (mat4-transform-point (draw-inst-matrix trim) (v3 0 0 0))))
                   (check-approx (v3-x p) (v3-x q))
                   (check-approx (v3-z p) (v3-z q))))))))
