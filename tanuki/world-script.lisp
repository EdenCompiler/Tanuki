;;;; World Script — the Scribe's public, typed interface to reality.
;;;; A world-field is a capability, not a Lisp symbol naming an arbitrary
;;;; entity slot. A revision is immutable data, with a captured precondition.
;;;; Only the interpreter can lower a legal revision to registered spell effects.
(in-package :tanuki)

;; name, accepted subject, rank, native implementation, read/write description.
;; :event fields describe an emitted operation, rather than persistent state.
(defparameter +world-fields+
  '((:radiance :lantern 1 :light "Lantern light: 0 dark, 1 lit.")
    (:growth (:sprout :withered) 2 :bloom "A sleeping plant: 0 dormant, 1 blooming.")
    (:harmony :wisp 1 :calm "A restless wisp: 0 restless, 1 calm.")
    (:impulse :self 1 :lance "Emit one aimed moonbolt. 1 ink; may miss.")
    (:pulse :self 2 :burst "Emit one close moon ring. 2 ink.")
    (:mending :self 2 :mend "Restore rank-bounded hearts. 3-4 ink.")
    (:vigor :living 1 :vigor "Read hearts; write a bounded change, healing self or striking a foe.")
    (:protection :self 3 :ward "One defensive contact. 4 ink.")
    (:wetness :foe 3 :drench "Water inscription; heat reacts into steam. 2 ink.")
    (:heat :foe 3 :kindle "Fire inscription; water reacts into steam. 3 ink.")
    (:rooting :foe 3 :snare "Briefly pin a hostile creature. Ink and rank apply.")
    (:signature :foe 3 :mark "Write a temporary mark. 3 ink.")
    (:frost-state :foe 4 :rime "Freeze a soaked foe or briefly chill a dry one.")
    (:fracture :foe 4 :shatter "Break brittle ink; more effective after rooting.")
    (:conduction :foe 4 :surge "Lightning follows wet ink between nearby foes.")
    (:reflection :self 5 :mirror "One reflected contact. 5 ink.")
    (:gravity :gravity-body 2 :physics "Gravity percentage 65-140 for 8 seconds. 2 ink; changes your jump or an object's fall.")
    (:mass :mobile 3 :physics "Inertial mass percentage 60-160 for 6 seconds. 3 ink; ordinary foes, loose objects or self.")
    (:friction :mobile 3 :physics "Traction percentage 30-160 for 6 seconds. 2 ink; changes stopping and drift.")
    (:momentum :mobile 4 :physics "Signed momentum -8 to 8; natural objects cost 2 ink, living targets 3.")
    (:lift :body 3 :physics "Upward momentum 0-6. Natural objects cost 2 ink; gravity then governs the fall.")
    (:material-state :body 2 nil "Read only: dose code (0 none, 1 fire, 2 water, 3 cold, 4 charge, 5 steam, 6 ice, 7 conductive).")
    (:wind-material :self 4 nil "Read only: same material codes for the active vortex.")
    (:height-above-ground :body 2 nil "Read only: current height of a loose object above terrain.")
    (:inertial-mass :body 2 nil "Read only: effective mass of a loose object.")
    (:pressure :self 4 :air "Local pressure in hPa. Rewrite within 24 below or 16 above ambient. 1 ink.")
    (:humidity :self 4 :air "Local moisture percent, bounded by ambient air. 1 ink.")
    (:temperature :self 4 :air "Surface air temperature in Celsius, within 6 degrees of ambient. 1 ink.")
    (:wind-shear :self 4 :air "Local wind shear 0-20; up to 8 above ambient. 1 ink.")
    (:vorticity :self 4 nil "Read only: atmospheric vortex potential from 0-100.")
    (:vortex-active :self 4 nil "Read only: 1 while a vortex is active.")
    (:ambient-pressure :self 4 nil "Read only: surrounding pressure.")
    (:ambient-humidity :self 4 nil "Read only: surrounding humidity.")
    (:ambient-temperature :self 4 nil "Read only: surrounding temperature.")
    (:ambient-shear :self 4 nil "Read only: surrounding wind shear.")
    (:guard-state :foe 1 nil "Read only: 1 if the foe's shield is closed.")
    (:windup-state :foe 1 nil "Read only: 1 while a foe telegraphs or commits.")
    (:ink-level :self 1 nil "Read only: current brush ink.")
    (:heart-limit :self 1 nil "Read only: maximum hearts.")
    (:color-state :any 1 nil "Read only: 1 inside a restored color zone.")
    (:pigments :self 1 nil "Read only: number of the four village witnesses recovered.")
    (:range-to :any 1 nil "Read only: distance from the brush in paces.")))

(defun script-field-spec (field)
  (and (world-field-p field) (assoc (world-field-name field) +world-fields+)))
(defun script-checked-field (ctx field)
  (let ((spec (script-field-spec field)))
    (unless spec (glyph-fail :type "A world field is needed, such as RADIANCE or VIGOR."))
    (require-glyph ctx (first spec))
    spec))

(defun script-subject (ctx target kind)
  (unless (ref-p target) (glyph-fail :type "Choose one world reference, not a list or a number."))
  (let* ((self (aimed-self-p target))
         (entity (unless self (world-entity (spell-ctx-world ctx) (ref-id target))))
         (foe (and entity (entity-foe (spell-ctx-registry ctx) entity) (foe-alive-p entity))))
    (unless (or self entity) (glyph-fail :nothing "The referenced sentence no longer exists."))
    (unless (case kind
              (:self self) (:any t) (:living (or self foe)) (:foe foe)
              (:mobile (or self (world-body-p entity) (and foe (physics-ordinary-foe-p entity))))
              (:gravity-body (or self (world-body-p entity)))
              (:body (world-body-p entity))
              (otherwise (and entity (if (listp kind) (member (entity-kind entity) kind)
                                           (eq (entity-kind entity) kind)))))
      (glyph-fail :wrong-kind "This field does not belong to that subject."))
    (when (and entity (> (xz-distance (entity-pos entity) (spell-ctx-caster-pos ctx))
                         (target-reach ctx entity)))
      (glyph-fail :range "The sentence lies beyond your brush."))
    entity))

(defun script-color-state (w p)
  (if (some (lambda (zone)
              (<= (+ (expt (- (v4-x zone) (v3-x p)) 2) (expt (- (v4-z zone) (v3-z p)) 2))
                  (expt (v4-w zone) 2)))
            (world-zones w))
      1 0))
(defun script-read (ctx target field)
  (destructuring-bind (name kind rank verb doc) (script-checked-field ctx field)
    (declare (ignore rank verb doc))
    (let* ((w (spell-ctx-world ctx)) (e (script-subject ctx target kind))
           (h (world-hero w)) (now (world-clock w)))
      (case name
        (:radiance (truth (entity-prop e :lit)))
        (:growth (truth (entity-prop e :bloom)))
        (:harmony (truth (entity-prop e :calm)))
        (:vigor (if e (entity-prop e :hp 0) (hero-hp h)))
        (:protection (truth (> (hero-ward-until h) now)))
        (:wetness (truth (wet-p e now)))
        (:heat (truth (burning-p e now)))
        (:rooting (truth (eq (foe-phase e) :stunned)))
        (:signature (truth (marked-p e now)))
        (:frost-state (truth (icebound-p e now)))
        (:reflection (truth (> (world-flag w :mirror-until -1.0) now)))
        (:guard-state (truth (entity-prop e :shield)))
        (:windup-state (truth (member (foe-phase e) '(:windup :strike))))
        (:ink-level (hero-ink h))
        (:heart-limit (hero-max-hp h))
        (:color-state (script-color-state w (if e (entity-pos e) (spell-ctx-caster-pos ctx))))
        (:pigments (if (pilgrimage-p w)
                       (count-if (lambda (n) (>= (pilgrimage-index w) n)) '(7 13 19 22))
                       0))
        (:range-to (if e (xz-distance (entity-pos e) (spell-ctx-caster-pos ctx)) 0))
        ((:gravity :mass :friction :momentum :lift) (physics-script-read ctx e name))
        (:material-state (element-code (entity-dose e now)))
        (:wind-material (element-code (vortex-dose (world-flag w :air-vortex) now)))
        (:height-above-ground (v3-y (entity-pos e)))
        (:inertial-mass (body-mass w e))
        ((:pressure :humidity :temperature :wind-shear :vorticity :vortex-active
          :ambient-pressure :ambient-humidity :ambient-temperature :ambient-shear) (air-field-read ctx name))
        ;; An event is not retroactively changing a stored property.
        (otherwise 0)))))

(defun script-lower (ctx target field before after)
  "Check the allowed transition and return a canonical native word and an
   optional requested maximum heart delta. No arbitrary world mutation."
  (destructuring-bind (name kind rank action doc) (script-checked-field ctx field)
    (declare (ignore kind rank doc))
    (unless action (glyph-fail :readonly "~A is part of the world's history, not an editable clause." name))
    (when (eq action :air)
      (air-validate-write ctx name after)
      (return-from script-lower (values (unless (= before after) :air) nil)))
    (when (eq action :physics)
      (physics-validate-write name after)
      (return-from script-lower (values (unless (= before after) :physics) nil)))
    (unless (and (integerp after) (>= after 0))
      (glyph-fail :type "A rewritten value must be a nonnegative whole number."))
    (cond
      ((eq name :vigor)
       (let* ((w (spell-ctx-world ctx)) (self (aimed-self-p target))
              (max-hp (hero-max-hp (world-hero w)))
              (delta (abs (- before after)))
              (verb (if self :mend :strike))
              (limit (if (magic-balanced-p w) (if self (magic-heal-cap w) (magic-damage-cap w)) (if self 3 5))))
         (require-glyph ctx verb)
         (unless (and (if self (<= before after max-hp) (<= 0 after before))
                      (<= delta limit))
           (glyph-fail :law "VIGOR may change by at most ~D here. You cannot heal a foe, harm yourself, or write impossible hearts." limit))
         (values (and (plusp delta) verb) delta)))
      (t
       (require-glyph ctx action) ; includes shrine gate, not merely the field rank
       (unless (= after 1)
         (glyph-fail :law "~A accepts 1 only; the Scribe's original clause cannot be erased." name))
       (values (unless (and (= before 1) (member name '(:radiance :growth :harmony))) action) nil)))))

(defun script-draft (ctx target field after)
  (let ((before (script-read ctx target field)))
    (script-lower ctx target field before after)
    (make-world-revision :target target :field field :before before :after after)))

(defun script-commit (ctx revision)
  (unless (world-revision-p revision) (glyph-fail :type "COMMIT needs a revision created with DRAFT."))
  (let* ((target (world-revision-target revision)) (field (world-revision-field revision))
         (before (world-revision-before revision)) (after (world-revision-after revision))
         (current (script-read ctx target field)))
    (unless (= before current)
      (glyph-fail :stale "The sentence changed from ~A to ~A. READ it again before COMMIT." before current))
    (multiple-value-bind (action delta) (script-lower ctx target field current after)
      (when (eq action :air)
        (return-from script-commit (air-script-effects ctx target (world-field-name field) current after)))
      (when (eq action :physics)
        (return-from script-commit
          (physics-script-effects ctx target
                                  (unless (aimed-self-p target)
                                    (world-entity (spell-ctx-world ctx) (ref-id target)))
                                  (world-field-name field) current after)))
      (if (null action)
          (values target nil nil nil)
          (let ((word (registry-word (spell-ctx-registry ctx) action)))
            (unless word (glyph-fail :unknown "The world no longer knows that action."))
            (multiple-value-bind (result effects) (funcall (word-fn word) ctx (list target))
              ;; Canonical action is used by the VM's existing cost/cap system.
              ;; DELTA is applied after mastery bonuses and rank caps.
              (values result
                      (append effects
                              (list (list :note (format nil "Clause ~A: ~A -> ~A" (world-field-name field) before after)))
                              (when (member action '(:light :bloom :calm))
                                (let ((e (world-entity (spell-ctx-world ctx) (ref-id target))))
                                  (list (list :vfx :text (v3-x (entity-pos e)) (v3-z (entity-pos e))
                                              :lift 1.3 :hue (if (eq action :bloom) :leaf :gold)
                                              :size .8 :life .85 :text (format nil "~A = ~A" (world-field-name field) after))))))
                      action delta)))))))

(defun script-limit-delta (effects delta)
  (if (null delta) effects
      (loop for fx in effects collect
        (cond ((eq (first fx) :damage) (append (list* :damage (second fx) (min delta (third fx)) (cdddr fx)) (list :max-dealt delta)))
              ((and (eq (first fx) :gain) (eq (second fx) :hp)) (list :gain :hp (min delta (third fx))))
              (t fx)))))

(defun script-permitted-p (ctx name)
  (and (magic-rank-allows-p (spell-ctx-world ctx) name)
       (or (not (spell-ctx-permit ctx)) (funcall (spell-ctx-permit ctx) name))))
(defun script-readable-fields (ctx target)
  (script-subject ctx target :any)
  (loop for spec in +world-fields+ for name = (first spec)
        when (and (script-permitted-p ctx name)
                  (handler-case (progn (script-subject ctx target (second spec)) t)
                    (glyph-error () nil)))
        collect (make-world-field :name name)))
(defun script-inspect (ctx target)
  (let* ((subject (script-subject ctx target :any))
         (fields (script-readable-fields ctx target)))
    (make-world-inscription :kind (if subject (entity-kind subject) :self)
                            :fields (loop for field in fields collect
                                      (cons (world-field-name field) (script-read ctx target field))))))
(defun script-editable-p (ctx target field)
  (handler-case
      (let* ((spec (script-checked-field ctx field)) (action (fourth spec)))
        (script-subject ctx target (second spec))
        (and action (script-permitted-p ctx (if (eq action :vigor)
                                              (if (aimed-self-p target) :mend :strike) action))))
    (glyph-error () nil)))

(defun script-field-installer (spec)
  (let ((name (first spec)) (doc (fifth spec)))
    (add-noun name doc (lambda (ctx) (declare (ignore ctx)) (make-world-field :name name)))))

(defparameter +world-script-mod+
  (define-mod world-script (:author "Dev" :version "1.0" :requires (lang elemental)
                                :doc "Typed field capabilities, immutable revisions, read/commit preconditions and bounded native effects.")
    (compose-installers (mapcar #'script-field-installer +world-fields+))
    (element-noun-installers)
    (weave-installers)
    (throw-element-word)
    (lay-element-word)
    (add-effect :ground-deposit #'ground-deposit)
    (add-effect :element-deposit #'element-deposit)
    (add-model :world-body #'body-model)
    (add-mesh :weather-funnel (leaf::with-baked-mesh-group :weather-funnel (vortex-funnel-mesh)))
    (add-noun :nearest-object "Nearest loose stone, crate, barrel or pot within reach." (lambda (ctx) (body-noun ctx nil)))
    (add-noun :all-objects "Movable objects within reach." (lambda (ctx) (body-noun ctx t)))
    (add-word :conjure-boulder 1 "(CONJURE-BOULDER self) Create and launch powerful arcane matter. Rank 5, 6 ink."
              (word-lambda (ctx subject) (body-conjure ctx subject)))
    (add-noun :air "The local atmospheric cell around your brush." (lambda (ctx) (declare (ignore ctx)) (make-ref :id 0)))
    (add-word :conjure-vortex 1 "(CONJURE-VORTEX air) Arcane storm, even in calm air. Rank 5, 6 ink."
              (word-lambda (ctx target) (air-conjure ctx target)))
    (add-word :inspect 1 "(INSPECT subject) shows the actual readable fields of a world sentence."
              (word-lambda (ctx subject) (reply (script-inspect ctx subject))))
    (add-word :fields 1 "(FIELDS subject) returns a list of typed field values for programmatic iteration."
              (word-lambda (ctx subject) (reply (script-readable-fields ctx subject))))
    (add-word :editable? 2 "(EDITABLE? subject field) asks if this revision is supported and learned."
              (word-lambda (ctx subject field) (reply (truth (script-editable-p ctx subject field)))))
    (add-word :read 2 "(READ subject field) returns the current value of a world clause."
              (word-lambda (ctx subject field) (reply (script-read ctx subject field))))
    (add-word :draft 3 "(DRAFT subject field value) makes an inert revision with the old value captured."
              (word-lambda (ctx subject field value) (reply (script-draft ctx subject field value))))
    (add-word :commit 1 "(COMMIT revision) rechecks the old value and applies a legal change; costs ink."
              (word-lambda (ctx revision) (script-commit ctx revision)))
    (add-word :adjust 3 "(ADJUST subject field delta) changes a numeric clause relative to its current value; same costs and laws as REWRITE."
              (word-lambda (ctx subject field delta)
                (unless (integerp delta) (glyph-fail :type "ADJUST needs a whole-number change."))
                (script-commit ctx (script-draft ctx subject field (+ (script-read ctx subject field) delta)))))
    (add-word :rewrite 3 "(REWRITE subject field value) drafts and commits one typed world change."
              (word-lambda (ctx subject field value) (script-commit ctx (script-draft ctx subject field value))))
    (add-word :seal-clause 3 "Cross-mastery compiler target: edit a clause after weaving."
              (word-lambda (ctx subject field value)
                (unless (and (progression-cross-master-p (spell-ctx-world ctx)) (active-weaves (spell-ctx-world ctx)))
                  (glyph-fail :locked "SEAL requires both schools and an active field."))
                (script-commit ctx (script-draft ctx subject field value))))))

(defun script-field-rank (name)
  (or (third (assoc name +world-fields+)) 1))

;; A small compiler-side check supplements general arity/name diagnostics.
;; Runtime checking remains authoritative for computed field and value inputs.
(defun script-literal-errors (tokens &optional (permit (constantly t)))
  (let ((errors nil))
    (labels ((issue (node message)
               (push (make-diag :start (tnode-start node) :end (tnode-end node) :message message) errors))
             (walk (node)
               (when (ring-node-p node)
                 (let* ((kids (tnode-kids node)) (head (and kids (tnode-token (first kids))))
                        (field (third kids)) (value (fourth kids))
                        (spec (and field (eq (tnode-kind field) :atom) (assoc (tnode-token field) +world-fields+))))
                   (when (and (member head '(:rewrite :draft)) spec value)
                     (cond ((null (fourth spec)) (issue field "That clause is read-only."))
                           ((and (not (eq (fourth spec) :vigor)) (not (funcall permit (fourth spec))))
                            (issue field "Restore the corresponding shrine before editing this clause."))
                           ((and (eq (fourth spec) :vigor)
                                 (eq (tnode-kind (second kids)) :atom)
                                 (not (funcall permit (if (eq (tnode-token (second kids)) :self) :mend :strike)))
                                 ;; A local variable could refer to oneself or a foe.
                                 (member (tnode-token (second kids)) '(:self :nearest-foe)))
                            (issue field "This VIGOR revision is locked at your rank."))
                           ((and (eq (tnode-kind value) :atom) (numberp (tnode-token value))
                                 (eq (fourth spec) :air))
                            (unless (integerp (tnode-token value)) (issue value "Air laws accept whole numbers; bounds depend on local climate.")))
                           ((and (eq (tnode-kind value) :atom) (numberp (tnode-token value))
                                 (eq (fourth spec) :physics))
                            (unless (physics-valid-write-p (first spec) (tnode-token value))
                              (let ((law (physics-law-spec (first spec))))
                                (issue value (format nil "Use a whole number from ~D to ~D." (second law) (third law))))))
                           ((and (eq (tnode-kind value) :atom) (numberp (tnode-token value))
                                 (not (and (integerp (tnode-token value)) (>= (tnode-token value) 0)
                                           (or (eq (first spec) :vigor) (= (tnode-token value) 1)))))
                            (issue value "Use 1 for an inscription; VIGOR accepts bounded whole hearts."))))
                   (mapc #'walk kids)))))
      (mapc #'walk (token-nodes tokens)))
    (nreverse errors)))

;; Playable patterns are actual source, never a canned animation or a bypass.
;; Early lessons use the same source as the five earned slots. More advanced
;; examples deliberately use variables, branching, immutable patches, and code
;; as data rather than merely assigning a new skin to the old attacks.
(defparameter +world-script-patterns+
  '(("First Sentence" "Read a lantern and restore only a dark flame."
      (:let :x :nearest-lantern (:when (:= (:read :x :radiance) 0) (:rewrite :x :radiance 1))))
    ("Inspect Self" "Read the fields the world actually exposes, without spending ink." (:inspect :self))
    ("Moon Vector" "One low-cost aimed impulse; no guaranteed hit."
      (:rewrite :self :impulse 1))
    ("Green Covenant" "Iterate over sprouts and restore the missing life."
      (:each :x :all-sprouts (:when (:= (:read :x :growth) 0) (:rewrite :x :growth 1))))
    ("Measured Mend" "Read your hearts and draft an exact two-heart revision."
      (:let :n (:read :self :vigor) (:commit (:draft :self :vigor (:min (:read :self :heart-limit) (:+ :n 2))))))
    ("Read the Margin" "Emit a bolt only when the opponent is not shielded."
      (:let :x :nearest-foe (:when (:= (:read :x :guard-state) 0) (:rewrite :self :impulse 1))))
    ("Guarded Revision" "If a foe is shielded, pierce only two hearts at the expensive direct-write rate."
      (:let :x :nearest-foe (:when (:= (:read :x :guard-state) 1) (:commit (:draft :x :vigor (:max 0 (:- (:read :x :vigor) 2)))))))
    ("Steam Clause" "Read the water state; either ignite wet ink or prepare it for a later reaction."
      (:let :x :nearest-foe (:if (:= (:read :x :wetness) 1) (:rewrite :x :heat 1) (:rewrite :x :wetness 1))))
    ("Frost Interpreter" "Branch on wet or frozen ink. Pay only for the selected action."
      (:let :x :nearest-foe (:cond ((:= (:read :x :frost-state) 1) (:rewrite :x :fracture 1))
                                  ((:= (:read :x :wetness) 1) (:rewrite :x :frost-state 1))
                                  (:else (:rewrite :x :wetness 1)))))
    ("Witness Counter" "Inspect the four historical pigments without rewriting history."
      (:say (:read :self :pigments)))
    ("Lighter Gravity" "Change gravity relative to current state, no READ or DRAFT needed." (:adjust :self :gravity -30))
    ("Featherfall" "Reduce gravity for higher jumps. Rank 2, 2 ink."
      (:rewrite :self :gravity 65))
    ("Stone Stance" "Increased inertia resists knockback. Rank 3, 3 ink."
      (:rewrite :self :mass 160))
    ("Ice Skates" "Reduced traction coasts past a stopped input. Rank 3, 2 ink."
      (:rewrite :self :friction 30))
    ("Kinetic Step" "Channeled momentum along the brush's aim. Rank 4, 3 ink."
      (:rewrite :self :momentum 8))
    ("Pushback" "Rewrite an ordinary enemy's outward momentum. Rank 4, 3 ink."
      (:rewrite :nearest-foe :momentum 8))
    ("Draw Near" "Pull an ordinary enemy toward you. Rank 4, 3 ink."
      (:rewrite :nearest-foe :momentum -8))
    ("Read the Sky" "Inspect local atmospheric conditions and available vortex energy. Rank 4."
      (:seq (:say (:read :air :pressure)) (:say (:read :air :humidity)) (:say (:read :air :wind-shear)) (:say (:read :air :vorticity))))
    ("Borrowed Storm" "Use surrounding moisture, lower pressure and shear. 2-3 ink if the local air cooperates."
      (:if (:or (:= (:read :air :vortex-active) 1) (:< (:+ (:read :air :ambient-humidity) 20) 55))
           (:say (:read :air :vorticity))
           (:seq (:when (:< (:read :air :humidity) 55) (:rewrite :air :humidity (:min 95 (:+ (:read :air :ambient-humidity) 20))))
                 (:rewrite :air :pressure (:- (:read :air :ambient-pressure) 20))
                 (:when (:= (:read :air :vortex-active) 0) (:rewrite :air :wind-shear (:min 20 (:+ (:read :air :ambient-shear) 8)))))))
    ("Arcane Vortex" "Create a stronger storm directly without weather conditions. Rank 5, 6 ink."
      (:conjure-vortex :air))
    ("Water Patch" "Place a water dose in nearby ground. Rank 2, 2 ink." (:lay :water))
    ("Cold Patch" "Freeze an existing water patch. Rank 4, 2 ink." (:lay :cold))
    ("Fire Patch" "Place a flame dose on nearby ground. Rank 2, 2 ink." (:lay :fire))
    ("Fire Dart" "Aim a 2-ink fire dose at a foe, object or moving air. Rank 2." (:throw :fire))
    ("Water Dart" "Quench fire or soak matter and wind. Rank 2, 2 ink." (:throw :water))
    ("Cold Dart" "Freeze wet matter; icy surfaces slide. Rank 4, 2 ink." (:throw :cold))
    ("Charge Dart" "Conduct through wet matter and wind. Rank 4, 3 ink." (:throw :charge))
    ("Lift Matter" "Borrow momentum to lift a nearby loose object. Rank 3, 2 ink."
      (:rewrite :nearest-object :lift 6))
    ("Rolling Stone" "Reuse local matter; launch an existing object. Rank 4, 2 ink."
      (:rewrite :nearest-object :momentum 8))
    ("Arcane Boulder" "Create and launch a heavier-hitting temporary boulder. Rank 5, 6 ink."
      (:conjure-boulder :self))
    ("Borrowed Attraction" "Shape local air to gather objects and enemies. Rank 2+, available wind limits strength." (:borrow-field :attract :disc 3 3 2 2))
    ("Spiral Flame" "Borrow an orbit field and throw fire into it. The finite dose travels with the field. Rank 4." (:seq (:borrow-field :orbit :disc 3 3 3 4) (:throw :fire)))
    ("Rising Debris" "Lift loose bodies using a natural updraft, then gravity takes over." (:borrow-field :updraft :disc 4 3 3 3))
    ("Ink Ray" "Manifest a directional beam from costly pure ink." (:manifest-field :jet :beam 4 4 6 3))
    ("Ink Repulsion" "Manifest a powerful outward ring without weather prerequisites." (:manifest-field :repel :ring 0 4 5 3))))
(defparameter +weave-lessons+
  '(("Wind Needle" "One-ink natural moving pulse. Aim; no guaranteed hit. Rank 1." (:send-field :natural :jet :disc 1 1 1 8))
    ("Breathing Room" "A short repulsion field. Rank 1, 1 ink." (:borrow-field :repel :disc 0 2 1 1))
    ("Guided Current" "Create a field, then send it along your aim. Rank 2+." (:let :f (:borrow-field :jet :disc 2 2 2 2) (:launch-field :f 8 0)))
    ("Spinning Ember" "Weave wind, feed it fire with a thrown dose. Rank 3+." (:seq (:borrow-field :orbit :disc 3 3 3 3) (:throw :fire)))
    ("Inkwell Ray" "Pure ink moving beam; strength is limited by rank and budget." (:send-field :pure-ink :jet :beam 3 3 2 12))
    ("Rose of Repulsion" "An expanding field of ink, expensive but potent." (:manifest-field :repel :ring 0 4 5 3))
    ("Attraction and Release" "Hold an attraction field's handle, then release it early." (:let :f (:borrow-field :attract :disc 3 3 2 3) (:release-field :f)))))
(defparameter +small-school-patterns+
  '(("Light clause" "Scribe: write a lantern's existing radiance." (:rewrite :nearest-lantern :radiance 1))
    ("Living spring" "Scribe: restore a sleeping sprout." (:rewrite :nearest-sprout :growth 1))
    ("Moonbolt" "Scribe: change your own impulse." (:rewrite :self :impulse 1))
    ("Measure" "Scribe: inspect which properties a subject exposes." (:inspect :nearest-object))
    ("Observe ink" "Scribe: read a field without paying ink." (:say (:read :self :ink-level)))
    ("Weightless leap" "Scribe: reduce your own gravity." (:rewrite :self :gravity 65))
    ("Lift a stone" "Scribe: borrow momentum from loose matter." (:rewrite :nearest-object :lift 3))
    ("Hearth" "Scribe: restore your vigor." (:rewrite :self :mending 1))
    ("Wind Needle" "Margin: aim a thin moving natural volume." (:warp 1 1 2 :thread :wind :flow :jet 1 :hold 1 :slide 8 :bind))
    ("Breathing Room" "Margin: stationary outward volume." (:warp 0 2 2 :flow :repel 1 :bind))
    ("Rising Debris" "Margin: height-limited updraft." (:warp 2 2 3 :flow :updraft 2 :hold 2 :bind))
    ("Spinning Threads" "Margin: a rotating region that can be dyed." (:warp 2 2 3 :flow :orbit 2 :hold 2 :bind))
    ("Ink Beam" "Margin: pure ink moving directional volume." (:warp 2 3 3 :thread :ink :form :beam :flow :jet 3 :hold 2 :slide 12 :bind))
    ("Dye Flame" "Margin: add a paid fire dose to an existing field." (:dye :ink :fire))
    ("Release" "Margin: end the nearest field." (:cut))))
(defun script-patterns (w)
  (if *chapter-release*
      (append +small-school-patterns+
              (loop for (name doc form) in +world-script-patterns+
                    unless (or (find name +small-school-patterns+ :key #'first :test #'string=)
                               (scribe-surface-error form))
                      collect (list name doc form))
              '(("Water Patch" "Margin: dye a volume from available water." (:dye :wind :water))
                ("Ink Flame" "Margin: supply fire using ink rather than local matter." (:warp 1 1 2 :flow :orbit 1 :hold 2 :bind :dye :ink :fire))
                ("Guided Current" "Margin: launch a stationary woven volume." (:cast-off 8 0))
                ("Turn Thread" "Margin: turn the nearest active field." (:turn 90))))
      (if (magic-balanced-p w) (append +weave-lessons+ +world-script-patterns+)
          (append +spell-patterns+ +weave-lessons+))))
(defun script-page-name (tokens)
  (let ((form (nth-value 0 (if (fboundp 'compile-spell-source) (compile-spell-source tokens) (parse-tokens tokens)))))
    (when (and (consp form) (eq (first form) :weave-grid))
      (return-from script-page-name (format nil "~A ~A" (if (eq (second form) :pure-ink) "Ink" "Wind") (string-capitalize (symbol-name (third form))))))
    (when (and (consp form) (member (first form) '(:borrow-field :manifest-field :send-field)))
      (return-from script-page-name (format nil "~A ~A" (if (or (eq (first form) :manifest-field) (eq (second form) :pure-ink)) "Ink" "Wind") (string-capitalize (symbol-name (if (eq (first form) :send-field) (third form) (second form)))))))
    (when (and (consp form) (eq (first form) :rewrite))
      (case (third form)
        (:radiance "Light clause") (:growth "Growth clause") (:impulse "Moonbolt")
        (:pulse "Moon ring") (:mending "Mend clause") (:protection "Ward clause")
        (:heat "Fire clause") (:wetness "Water clause") (:vigor "Vigor revision")
        (:gravity "Gravity clause") (:mass "Mass clause") (:friction "Friction clause") (:momentum "Momentum clause") (:lift "Lift clause")))))
