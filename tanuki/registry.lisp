;;;; registry.lisp — everything the game is made of, as plain data.
;;;;
;;;; A REGISTRY is an immutable record of pmaps: words, nouns, shrines, effect handlers and
;;;; event hooks. A MOD is a value holding one function, registry -> registry. The base game
;;;; is a mod too (see core.lisp and shrines.lisp). Installing mods is just a FOLD:
;;;;
;;;;     (install-mods (empty-registry) (list core-mod shrines-mod some-user-mod))
;;;;
;;;; so there is no global table to corrupt, two registries can live side by side (tests do
;;;; this all the time) and load order is explicit.
;;;;
;;;; Modders write ADD-WORD / ADD-NOUN / ADD-SHRINE / ADD-EFFECT / ADD-HOOK forms inside
;;;; DEFINE-MOD. Each of those returns an *installer* (registry -> registry). Update 2 added
;;;; ADD-FOE, ADD-ENCOUNTER, ADD-STORY, ADD-NPC, ADD-FRAGMENT, ADD-QUEST, ADD-OFFER and
;;;; ADD-PLACEMENT: enemies, arenas, lore, characters, objectives, shop stock and scenery. Update 3 added
;;;; ADD-ACHIEVEMENT: deeds that unlock a toast and a line in the journal's ledger. The big-world update added ADD-REGION: a
;;;; stretch of country with its own shape, colours, plants, weather and banner.

(in-package :tanuki)

;;; The forms built into the spell VM (glyph.lisp), described for the mandala palette.
(defparameter *special-form-docs*
  '((:seq 0 "(SEQ a b ...) does each ring in order.")
    (:if 2 "(IF test then else) chooses a ring. Zero and nothing are false.")
    (:when 1 "(WHEN test a b ...) does the rings only if the test holds.")
    (:repeat 2 "(REPEAT n ring) does a ring n times (at most 20).")
    (:let 3 "(LET x value ring) names a value inside a ring. Or several at once: (LET ((X 1) (Y 2)) ring ...).")
    (:leaf 1 "(LEAF ring) quotes: the ring is carried as a leaf and not cast.")
    (:moon 1 "(MOON leaf) unquotes: cast the ring a leaf is carrying.")
    (:map 2 "(MAP f things) calls a verb or a function on each thing and gathers the answers: (MAP LIGHT ALL-LANTERNS).")
    (:defword 3 "(DEFWORD name (params) ring ...) teaches the moon a new verb. It may call itself.")
    (:fn 2 "(FN (x y) ring ...) makes a function from a ring: (MAP (FN (X) (+ X 1)) (RANGE 3)). Give it a name first, (FN LOOP (N) ...), and it may call itself.")
    (:call 1 "(CALL f a b ...) calls a function: (CALL F 1 2). A name bound to a function can also lead a ring: (F 1 2).")
    (:cond 1 "(COND (test ring ...) (test ring ...) (ELSE ring ...)) takes the first branch whose test holds.")
    (:and 0 "(AND a b ...) is true if every one is; it stops at the first that is not.")
    (:or 0 "(OR a b ...) gives the first one that is true; it stops there.")
    (:while 2 "(WHILE test ring ...) does the rings again and again while the test holds (the moon allows 30 rounds).")
    (:each 3 "(EACH x things ring ...) names each thing in turn, runs the rings, and gathers the answers.")
    (:filter 2 "(FILTER f things) keeps the things for which f is true.")
    (:find 2 "(FIND f things) the first thing for which f is true.")
    (:any 2 "(ANY f things) is true if f is true of at least one thing.")
    (:all 2 "(ALL f things) is true if f is true of every thing.")
    (:fold 3 "(FOLD f start things) folds the things into one value: (FOLD + 0 (RANGE 5)).")
    (:sort-by 2 "(SORT-BY f things) the things in order of the number f gives for each: (SORT-BY HEALTH ALL-FOES).")
    (:is 2 "(IS kind thing) is true if the thing is of that kind: (IS IMP NEAREST-FOE).")
    (:has 2 "(HAS prop thing) is true if the thing has that property set: (HAS LIT NEAREST-LANTERN)."))
  "Name, arity and help text of the forms built into the VM, for the mandala palette.")

;;; --- Definitions ---------------------------------------------------------------------------------

(define-record word (:export t)
  "A verb. FN is (ctx args) -> (values result effects). ARITY is a number or :any."
  (name :nameless) (arity 1) (fn nil) (doc "") (mod nil))

(define-record noun (:export t)
  "A name that stands for a value computed from the world. FN is (ctx) -> value."
  (name :nameless) (fn nil) (doc "") (mod nil))

(define-record shrine (:export t)
  "A puzzle site. ENTITIES is a list of (kind dx dz . props) placed around POS.
GOAL is a function world -> boolean. GRANTS lists words/nouns the player earns by solving it. REACH is how far
(in paces) the land is restored around it once it is solved.
CLUES and ANSWER are what Cho gives a player who keeps asking (see primer.lisp). CLUES is a list of sentences, the gentlest
first: the idea, then the words. ANSWER is the whole solution as a list of plays, each a plist (:at (dx dz) :note text :spell tokens):
stand DX, DZ paces from the shrine's centre, and draw SPELL. A shrine with an ANSWER is tested to be solved by it, using only
the words its own prerequisites have taught."
  (id :nameless) (title "") (pos (v3 0 0 0)) (entities '()) (goal nil) (fuel 400 :type integer)
  (grants '()) (requires '()) (hint "") (lore "") (reach 26.0) (clues '()) (answer '()))

(define-record foe (:export t)
  "A kind of enemy. STYLE picks a built-in brain (:melee :ranged :head :charger :summoner :weaver); BRAIN, if
given, replaces it: (world entity player-pos time dt terrain colliders) -> effects. Times are seconds,
speeds are paces per second. SHIELD foes ignore claws until stunned. GAPES foes (boss heads) fall open
at 0 HP instead of dying and can then be finished with CLOSE. POISE foes do not flinch. A CHARGER runs
in a straight line (at LUNGE paces per second) from up to KEEP paces away and is stunned if it hits a
tree. A SUMMONER keeps its distance and calls MINIONs (a foe kind), never more than BROOD alive. A WEAVER closes in like a melee foe, but sways from side to side as it comes. A HIDDEN foe
(a training dummy) is left out of the journal and of the field guide."
  (kind :imp) (title "") (lore "") (hp 4) (speed 4.0) (radius 0.6) (style :melee) (aggro 16.0)
  (reach 1.8) (windup 0.55) (strike 0.30) (recover 0.9) (damage 1) (lunge 11.0) (keep 7.0)
  (shield nil) (gapes nil) (poise nil) (mon 2) (ink-chance 0.25) (heart-chance 0.08) (brain nil)
  (minion :imp) (brood 3) (hidden nil))

(define-record lesson-step (:export t)
  "One thing the tutorial asks the player to do. TEXT says what; KEYS are the keys to show; RECIPE, if given, is a
spell (a list of tokens) the mandala should be drawn to, and the coach points at the next token. DONE is
(game mark) -> boolean, where MARK is the game as it was when the step began. BEGIN, if given, is (game) -> game and
runs once as the step starts. POINT, if given, is (game) -> (x z) or NIL: where the glowing marker stands. MODES are the
game modes in which DONE is asked (default: every mode of play). CHEER is said when the step is done."
  (id :step) (text "") (keys '()) (recipe nil) (done nil) (begin nil) (point nil) (modes nil) (cheer ""))

(define-record lesson (:export t)
  "A tutorial lesson: a TITLE, a one-line BLURB and its STEPS. PROPS are the practice things set out on the grass when it
starts, as (kind x z . props); they are removed when the lesson ends. SETUP, if given, is (game) -> game and runs
after the props are out. FOR lists the shrines whose puzzles the lesson prepares you for: Cho points to it when you ask
for help there. A PRIMER lesson is one the lessons played in order stop short of (the card at the end of the core lessons
offers it): it is for those who want the ideas behind the puzzles of the valley, not for everyone's first visit."
  (id :lesson) (title "") (blurb "") (props '()) (setup nil) (steps '()) (for '()) (primer nil))

(define-record rival (:export t)
  "A caster the tanuki can duel. KIND is its foe kind (see ADD-FOE), NAME and EPITHET what the duel hall calls it, HUE the
colour of its magic. MOVES are what it fights with: names from +DUEL-MOVES+ or DUEL-MOVE records of a mod's own. NEEDS are the
kinds of rival that must be beaten before this one will step into the ring. TAUNT is said as the round begins, DEFEAT when it falls."
  (kind :rival) (name "") (epithet "") (hue :moon) (blurb "") (taunt "") (defeat "") (moves '()) (needs '()))

(define-record encounter (:export t)
  "An ink ring: step inside and its WAVES of foes (a list of waves, each a list of (kind . count))
come out and the ring seals until all are beaten. REQUIRES shrine ids, REQUIRES-FLAGS world flags.
INTRO / CLEAR are story ids. FINALE makes clearing it end the game."
  (id :nameless) (title "") (pos (v3 0 0 0)) (radius 9.0) (waves '()) (requires '()) (requires-flags '())
  (mon 10) (praise 1) (heal 2) (intro nil) (clear nil) (finale nil))

(define-record story (:export t)
  "A card sequence shown full screen: PAGES is a list of strings."
  (id :nameless) (title "") (pages '()))

(define-record npc (:export t)
  "Somebody to talk to. DIALOGUE is (world solved) -> (values lines effects open-shop): LINES are
(speaker text) pairs, EFFECTS are applied when the talk ends, and a true OPEN-SHOP (only for an NPC
with a SHOP) opens the shop afterwards."
  (id :nameless) (name "") (kind :npc) (pos (v3 0 0 0)) (dialogue nil) (shop nil))

(define-record fragment (:export t)
  "A lore scrap lying in the world; picking it up adds it to the journal and earns praise."
  (id :nameless) (title "") (text "") (pos (v3 0 0 0)))

(define-record quest (:export t)
  "An objective. DONE is (world solved) -> boolean. TEXT is what Cho says when asked for a hint. AT says where to go:
a list (x z), a function world -> (x z), or NIL; the compass at the top of the screen points there."
  (id :nameless) (title "") (done nil) (text "") (side nil) (at nil))

(define-record offer (:export t)
  "Something to buy. CURRENCY is :mon or :praise, PRICE a number or a function of the times bought,
LIMIT how many times it can be bought, EFFECT a function hero -> hero. A consumable kept in the bag
also has HELD (hero -> how many are in the bag) and CAP (the most the bag holds): a full bag refuses."
  (id :nameless) (label "") (doc "") (currency :mon) (price 10) (limit 1) (effect nil) (held nil) (cap 9))

(define-record achievement (:export t)
  "A deed. TEST is (registry world solved) -> boolean; the first time it holds, the game shows a toast,
keeps the deed in the ledger and pays PRAISE."
  (id :nameless) (title "") (doc "") (test nil) (praise 0))

(define-record region (:export t)
  "A stretch of country with a character of its own: where it lies (X, Z, RADIUS), how the land is shaped there, what
it looks like and what grows in it. LIFT raises or sinks the ground, HILLS and RIDGE scale the rolling and the craggy
noise (1 leaves it alone), SWELL adds long dunes of that height. GROUND is a point (u v) in the ground palette:
(0 0) green meadow, (1 0) sand, (0 1) marsh, (1 1) frost, and anything between blends. FOG is an (r g b) colour for
the haze and HAZE how much thicker it is. PLANTS is a list of (kind count): what is scattered there (see PLANT-KINDS).
MOTES is a plist (:kind :a :b :gravity :count :radius :size :speed) for the specks of colour that drift around the
tanuki while it is here. TITLE and BLURB are what the banner says when the tanuki arrives."
  (id :nameless) (title "") (blurb "") (x 0.0 :type single-float) (z 0.0 :type single-float) (radius 60.0 :type single-float)
  (lift 0.0 :type single-float) (hills 1.0 :type single-float) (ridge 1.0 :type single-float) (swell 0.0 :type single-float)
  (ground '(0.0 0.0)) (fog nil) (haze 1.0 :type single-float) (plants '()) (motes nil))

(defconstant +mod-api-version+ 2)

(define-record game-mod (:export t)
  "A bundle of content: a name, what it needs, and one installer function."
  (name :nameless) (version "0.1") (requires '()) (doc "") (api 1)
  (author nil) (contributors '()) (license nil) (url nil) (install nil))

(define-record registry (:export t)
  (words (pmap-empty)) (nouns (pmap-empty)) (shrines (pmap-empty)) (shrine-order '())
  (effects (pmap-empty)) (hooks (pmap-empty)) (models (pmap-empty)) (meshes (pmap-empty)) (surfaces (pmap-empty)) (mods '())
  (foes (pmap-empty)) (stories (pmap-empty)) (mod-info '())      ; mod-info: (name version doc &rest metadata) per installed mod
  (encounters '()) (npcs '()) (fragments '()) (quests '()) (offers '()) (placements '()) (achievements '()) (lessons '())
  (regions '())
  (rivals '())
  (mod-translations (pmap-empty))
  (painters (pmap-empty)))              ; effect kind -> painter (vfx age lens) -> items, see vfx.lisp

(defun empty-registry () (make-registry))

;;; --- Lookups ----------------------------------------------------------------------------------------

(defun registry-word (r name) (values (pmap-get (registry-words r) name)))
(defun registry-noun (r name) (values (pmap-get (registry-nouns r) name)))
(defun registry-shrine (r id) (values (pmap-get (registry-shrines r) id)))
(defun registry-effect (r kind) (values (pmap-get (registry-effects r) kind)))
(defun registry-model (r kind) (values (pmap-get (registry-models r) kind)))
(defun registry-painter (r kind) (values (pmap-get (registry-painters r) kind)))
(defun registry-foe (r kind) (values (pmap-get (registry-foes r) kind)))
(defun registry-story (r id) (values (pmap-get (registry-stories r) id)))
(defun registry-encounter (r id) (find id (registry-encounters r) :key #'encounter-id))
(defun registry-npc (r id) (find id (registry-npcs r) :key #'npc-id))
(defun registry-fragment (r id) (find id (registry-fragments r) :key #'fragment-id))
(defun registry-offer (r id) (find id (registry-offers r) :key #'offer-id))
(defun registry-hooks-for (r event) (values (pmap-get (registry-hooks r) event '())))
(defun registry-all-shrines (r) (mapcar (lambda (id) (registry-shrine r id)) (registry-shrine-order r)))

;;; --- Functional updaters -------------------------------------------------------------------------------

(defun registry-add-word (r word) (registry-with r :words (pmap-put (registry-words r) (word-name word) word)))
(defun registry-add-noun (r noun) (registry-with r :nouns (pmap-put (registry-nouns r) (noun-name noun) noun)))
(defun registry-add-shrine (r shrine)
  (registry-with r :shrines (pmap-put (registry-shrines r) (shrine-id shrine) shrine)
                   :shrine-order (if (member (shrine-id shrine) (registry-shrine-order r))
                                     (registry-shrine-order r)
                                     (append (registry-shrine-order r) (list (shrine-id shrine))))))
(defun registry-add-effect (r kind fn) (registry-with r :effects (pmap-put (registry-effects r) kind fn)))
(defun registry-add-model (r kind fn) (registry-with r :models (pmap-put (registry-models r) kind fn)))
(defun registry-add-painter (r kind fn) (registry-with r :painters (pmap-put (registry-painters r) kind fn)))
(defun registry-add-mesh (r key mesh) (registry-with r :meshes (pmap-put (registry-meshes r) key (mesh-rekey mesh key))))
(defun registry-catalogue (r)
  "PURE. Every mesh a model may name: Leaf's standard shapes, the game's sculpts, and the ones mods added (a mod's mesh wins a name clash)."
  (pmap-merge (game-mesh-catalogue) (registry-meshes r)))
(defun registry-add-surface (r surface) (registry-with r :surfaces (pmap-put (registry-surfaces r) (surface-name surface) surface)))
(defun registry-surface-table (r)
  "PURE. Every surface a model may name with `:surface KEY`: the game's own materials plus the ones mods added (a mod's wins a name clash)."
  (pmap-merge (game-surface-table) (registry-surfaces r)))
(defun registry-add-hook (r event fn)
  (registry-with r :hooks (pmap-put (registry-hooks r) event (append (registry-hooks-for r event) (list fn)))))

(defun mod-credit-string-p (value max-length)
  (or (null value)
      (and (stringp value) (<= 1 (length value) max-length)
           (some (lambda (c) (not (char= c #\Space))) value)
           (every (lambda (c) (>= (char-code c) 32)) value))))

(defun validate-mod-credits (mod)
  "Optional credits are bounded, plain text. URLs are displayed, never opened automatically."
  (unless (mod-credit-string-p (game-mod-author mod) 80) (error "Invalid :author; use a nonempty string up to 80 characters."))
  (unless (and (listp (game-mod-contributors mod)) (<= (length (game-mod-contributors mod)) 8)
               (every (lambda (x) (and x (mod-credit-string-p x 60))) (game-mod-contributors mod)))
    (error "Invalid :contributors; use a list of up to eight names (strings)."))
  (unless (mod-credit-string-p (game-mod-license mod) 80) (error "Invalid :license; use a nonempty string up to 80 characters."))
  (unless (mod-credit-string-p (game-mod-url mod) 240) (error "Invalid :url; use a nonempty string up to 240 characters."))
  mod)

(defun mod-info-entry (mod)
  (list (game-mod-name mod) (game-mod-version mod) (game-mod-doc mod)
        :api (game-mod-api mod) :author (game-mod-author mod) :contributors (game-mod-contributors mod)
        :license (game-mod-license mod) :url (game-mod-url mod) :requires (game-mod-requires mod)))

(defun registry-mod-metadata (registry id)
  "The metadata plist of the installed mod ID, or NIL if it is not installed."
  (cdddr (assoc id (registry-mod-info registry))))

(defun registry-install (r mod)
  "Apply one mod's installer and remember it (and what it says about itself, for the Mods screen)."
  (unless (and (integerp (game-mod-api mod)) (<= 1 (game-mod-api mod) +mod-api-version+))
    (error "Mod ~A requires API ~A; supported versions are 1-~D." (game-mod-name mod) (game-mod-api mod) +mod-api-version+))
  (validate-mod-credits mod)
  (let ((r (funcall (game-mod-install mod) r)))
    (registry-with r :mods (append (registry-mods r) (list (game-mod-name mod)))
                     :mod-info (append (registry-mod-info r) (list (mod-info-entry mod))))))

(defun install-mods (registry mods)
  "Install MODS in dependency order. A mod may require mods already installed in REGISTRY.
Signals an error for a missing dependency or a cycle."
  (let ((installed (registry-mods registry)))
    (fold #'registry-install registry
          (sort-by-dependencies mods #'game-mod-name
                                (lambda (mod) (remove-if (lambda (r) (member r installed)) (game-mod-requires mod)))))))

;;; --- What may the player use right now? ----------------------------------------------------------------

(defun granted-names (registry)
  "Every name that some shrine hands out as a reward."
  (mapcan (lambda (s) (copy-list (shrine-grants s))) (registry-all-shrines registry)))

(defun unlocked-names (registry solved)
  "PURE: names usable when the shrines in SOLVED are done: everything that no shrine guards,
plus whatever the solved shrines grant."
  (let ((guarded (granted-names registry))
        (earned (mapcan (lambda (id) (copy-list (shrine-grants (registry-shrine registry id)))) solved)))
    (lambda (name) (or (not (member name guarded)) (member name earned)))))

(defun palette-entries (registry solved &optional permit)
  "The mandala palette: a list of (name kind doc) for everything unlocked, in a stable order:
special forms, then verbs, then nouns (each alphabetical)."
  (let ((usable (or permit (unlocked-names registry solved)))
        (by-name (lambda (a b) (string< (symbol-name (first a)) (symbol-name (first b))))))
    (flet ((entries (kind items) (sort (loop for (name doc) in items when (and (not (eq name :close)) (funcall usable name)) collect (list name kind doc)) by-name)))
      (append (loop for (name nil doc) in *special-form-docs* when (funcall usable name) collect (list name :form doc))
              (entries :verb (mapcar (lambda (w) (list (word-name w) (word-doc w))) (pmap-values (registry-words registry))))
              (entries :noun (mapcar (lambda (n) (list (noun-name n) (noun-doc n))) (pmap-values (registry-nouns registry))))))))

;;; Ordered lists keep their order; adding an item with an id already present replaces it in place.
(defun upsert-by-id (items item key)
  (if (find (funcall key item) items :key key)
      (mapcar (lambda (old) (if (eql (funcall key old) (funcall key item)) item old)) items)
      (append items (list item))))

(defun registry-region (r id) (find id (registry-regions r) :key #'region-id))

(defun registry-add-foe (r foe) (registry-with r :foes (pmap-put (registry-foes r) (foe-kind foe) foe)))
(defun registry-add-story (r story) (registry-with r :stories (pmap-put (registry-stories r) (story-id story) story)))

;;; --- The modder-facing installers ---------------------------------------------------------------------------

(defun add-word (name arity doc fn)
  "Installer: define a verb. FN is (ctx args) -> (values result effects)."
  (lambda (r) (registry-add-word r (make-word :name name :arity arity :doc doc :fn fn))))

(defun add-noun (name doc fn)
  (lambda (r) (registry-add-noun r (make-noun :name name :doc doc :fn fn))))

(defun add-shrine (&rest keys)
  "Installer: define a shrine; KEYS are the slots of SHRINE (:id :title :pos :entities :goal ...)."
  (lambda (r) (registry-add-shrine r (apply #'make-shrine keys))))

(defun add-effect (kind fn)
  "Installer: teach the world a new effect. FN is (world effect) -> world, where an effect is
a list (KIND . args)."
  (lambda (r) (registry-add-effect r kind fn)))

(defun add-model (kind fn)
  "Installer: say how entities of KIND look. FN is (entity root-matrix time since) -> list of
MODEL-PARTs (see DEFINE-MODEL); SINCE is seconds since the entity last changed state."
  (lambda (r) (registry-add-model r kind fn)))

(defun add-vfx (kind painter)
  "Installer: a kind of visual effect. PAINTER is (vfx age lens) -> a list of items to draw (see vfx.lisp): VFX is the
effect record, AGE the seconds since it began, LENS says how high the ground is and where a point lands on the screen. Begin
one with the effect (:vfx KIND x z ...)."
  (lambda (r) (registry-add-painter r kind painter)))

(defun add-mesh (key mesh)
  "Installer: a mesh that models can name with `:mesh KEY`. MESH is a MESH-DATA, usually made with Leaf's sculpting
functions (LATHE-MESH, TUBE-MESH, PILLOW-MESH, MESH-TRANSFORM, MESH-DEFORM ...); it is stored under KEY whatever key
it was built with."
  (lambda (r) (registry-add-mesh r key mesh)))

(defun add-surface (surface)
  "Installer: a material that models can name with `:surface NAME` (the surface's own :name). SURFACE is a SURFACE record, made with
MAKE-SURFACE, or SURFACE-PRESET (`(surface-preset :gold :name :temple-gold :pattern-colour (rgb .5 .3 .1))`). It can use texture maps
built from TEXTURE-COLOUR, TEXTURE-NORMAL and the FIELD-* and TEX-* functions."
  (lambda (r) (registry-add-surface r surface)))

(defun add-hook (event fn)
  "Installer: run FN on an event; it returns a list of effects. :shrine-solved calls (fn world shrine)
and :drum (the belly drum was struck) calls (fn world x z)."
  (lambda (r) (registry-add-hook r event fn)))

(defun add-foe (&rest keys)
  "Installer: a kind of enemy; KEYS are the slots of FOE (:kind :hp :speed :style ...). Give it a model with ADD-MODEL."
  (lambda (r) (registry-add-foe r (apply #'make-foe keys))))

(defun add-encounter (&rest keys)
  "Installer: an ink ring; KEYS are the slots of ENCOUNTER."
  (lambda (r) (registry-with r :encounters (upsert-by-id (registry-encounters r) (apply #'make-encounter keys) #'encounter-id))))

(defun add-story (id title &rest pages)
  "Installer: a full-screen card sequence. Trigger it with the (:story id) effect."
  (lambda (r) (registry-add-story r (make-story :id id :title title :pages pages))))

(defun add-npc (&rest keys)
  (lambda (r) (registry-with r :npcs (upsert-by-id (registry-npcs r) (apply #'make-npc keys) #'npc-id))))

(defun add-fragment (&rest keys)
  (lambda (r) (registry-with r :fragments (upsert-by-id (registry-fragments r) (apply #'make-fragment keys) #'fragment-id))))

(defun add-quest (&rest keys)
  (lambda (r) (registry-with r :quests (upsert-by-id (registry-quests r) (apply #'make-quest keys) #'quest-id))))

(defun add-offer (&rest keys)
  (lambda (r) (registry-with r :offers (upsert-by-id (registry-offers r) (apply #'make-offer keys) #'offer-id))))

(defun add-achievement (&rest keys)
  "Installer: a deed; KEYS are the slots of ACHIEVEMENT (:id :title :doc :test :praise)."
  (lambda (r) (registry-with r :achievements (upsert-by-id (registry-achievements r) (apply #'make-achievement keys) #'achievement-id))))

(defun add-region (&rest keys)
  "Installer: a region of the map; KEYS are the slots of REGION (:id :title :x :z :radius :lift :hills :ridge :ground ...).
Terrain, scenery, the sky and the map all read it."
  (lambda (r) (registry-with r :regions (upsert-by-id (registry-regions r) (apply #'make-region keys) #'region-id))))

(defun add-lesson (&rest keys)
  "Installer: a tutorial lesson; KEYS are the slots of LESSON (:id :title :blurb :props :setup :steps). Its steps are
built with MAKE-LESSON-STEP."
  (lambda (r) (registry-with r :lessons (upsert-by-id (registry-lessons r) (apply #'make-lesson keys) #'lesson-id))))

(defun registry-lesson (r id) (find id (registry-lessons r) :key #'lesson-id))

(defun add-rival (&rest keys)
  "Installer: a caster to duel; KEYS are the slots of RIVAL (:kind :name :epithet :hue :blurb :taunt :defeat :moves :needs).
The foe of that kind must be added too (ADD-FOE), and a model for it (ADD-MODEL)."
  (lambda (r) (registry-with r :rivals (upsert-by-id (registry-rivals r) (apply #'make-rival keys) #'rival-kind))))

(defun registry-rival (r kind) (find kind (registry-rivals r) :key #'rival-kind))

(defun add-placement (kind x z &rest props)
  "Installer: put an entity of KIND at (X, Z) when the world is built. PROPS is a plist."
  (lambda (r) (registry-with r :placements (append (registry-placements r) (list (list* kind x z props))))))

(defun grant-words (shrine-id names)
  "Installer: restoring the shrine SHRINE-ID also teaches NAMES (verbs and nouns). A mod uses it to give its words to a shrine
the base game made, and so to make them something to earn. If there is no such shrine the words are simply left open to all."
  (lambda (r)
    (let ((shrine (registry-shrine r shrine-id)))
      (if shrine
          (registry-add-shrine r (shrine-with shrine :grants (union (shrine-grants shrine) names)))
          r))))

(defun compose-installers (installers)
  (lambda (r) (fold (lambda (r installer) (funcall installer r)) r installers)))

(eval-when (:compile-toplevel :load-toplevel :execute)
  (defun keywordize (symbol)
    "Mod names are compared as keywords so a mod file's own package does not matter."
    (intern (symbol-name symbol) :keyword)))

(defmacro define-mod (name (&key (version "0.1") requires (doc "") (api 1) author contributors license url) &body installers)
  "An EXPRESSION that evaluates to a GAME-MOD. Bind it yourself (or let the loader collect it).
   (define-mod my-mod (:requires (core))
     (add-word :wave 0 \"Wave hello.\" (lambda (ctx args) ...)))"
  `(make-game-mod :name ,(keywordize name) :version ,version :requires ',(mapcar #'keywordize requires) :doc ,doc :api ,api
                  :author ,author :contributors ,(if (and (consp contributors) (every #'stringp contributors)) (list 'quote contributors) contributors)
                  :license ,license :url ,url
                  :install (compose-installers (list ,@installers))))

(defmacro word-lambda ((ctx &rest params) &body body)
  "Sugar for a word's function: PARAMS are bound to the evaluated arguments, CTX to the spell
context. BODY returns (values result effects); use (reply result effect...) to build that."
  (let ((args (gensym "ARGS")))
    `(lambda (,ctx ,args) (declare (ignorable ,ctx)) (destructuring-bind ,params ,args ,@body))))

(defun reply (result &rest effects) "What a word returns: its value and the effects it causes." (values result effects))
