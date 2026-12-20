;;;; Tests for the fighting update: the eight new spells, the visual effects, hit-stop, and the duel. Same style as
;;;; tanuki-tests.lisp, whose helpers it uses.

(in-package :tanuki-tests)

;;; --- Helpers -----------------------------------------------------------------------------------------------------------------------

(defun fight-world (&rest foes)
  "The quiet game's world with each of FOES, (kind x z), standing in it. (values world ids)."
  (let ((world (world-of (fresh-game))) (ids '()))
    (dolist (spec foes)
      (setf world (apply #'spawn world spec))
      (push (tk-call "ENTITY-ID" (first (last (remove (first spec) (tk-call "LIVING-FOES" (registry) world) :key (tk "ENTITY-KIND") :test-not #'eq)))) ids))
    (values world (nreverse ids))))

(defun hp-of (world id) (prop world id :hp))
(defun cast-in (world form &key (pos (v3 0.0 0.0 0.0)))
  (nth-value 1 (run-form form :world world :pos pos)))
(defun blot-of (world form) (tk-call "VM-BLOT" (run-form form :world world)))
(defun vfx-kinds-in (world) (mapcar (tk "VFX-KIND") (tk-call "WORLD-VFX" world)))
(defun at-clock (world seconds) (tk-call "WORLD-WITH" world :clock seconds))
(defun hurt (world id amount) (tk-call "APPLY-EFFECT" (registry) world (list :damage id amount 0.0 0.0 :pierce t)))
(defun dry (world) (tk-call "WORLD-WITH" world :hero (tk-call "HERO-WITH" (tk-call "WORLD-HERO" world) :ink 0.0)))

(defun test-lens ()
  (tk-call "MAKE-LENS" :ground (lambda (x z) (declare (ignore x z)) 0.0) :project (lambda (p) (declare (ignore p)) (list 100.0 100.0))))

;;; --- The new spells -----------------------------------------------------------------------------------------------------------------

(deftest the-arsenal-has-eight-new-verbs
  (dolist (name '(:kindle :flare :mark :leech :chain :quake :shatter :mirror))
    (check (tk-call "REGISTRY-WORD" (registry) name)))
  (dolist (name '(:all-burning :nearest-burning :all-marked :nearest-marked :all-stunned :nearest-stunned))
    (check (tk-call "REGISTRY-NOUN" (registry) name))))

(deftest the-new-words-are-earned-at-shrines
  (let ((closed (tk-call "UNLOCKED-NAMES" (registry) '())))
    (dolist (name '(:kindle :mark :shatter :leech :chain :quake :mirror :flare)) (check (not (funcall closed name)))))
  (loop for (shrine . names) in (symbol-value (tk "+ARSENAL-LESSONS+"))
        do (let ((open (tk-call "UNLOCKED-NAMES" (registry) (list shrine))))
             (dolist (name names) (check (funcall open name)) (check (or (tk-call "REGISTRY-WORD" (registry) name) (tk-call "REGISTRY-NOUN" (registry) name)))))))

(deftest every-new-verb-costs-ink-and-blots-when-the-brush-is-dry
  (let ((world (dry (fight-world '(:imp 3.0 0.0)))))
    (dolist (form '((:kindle :nearest-foe) (:flare :nearest-foe) (:mark :nearest-foe) (:leech :nearest-foe) (:chain :nearest-foe)
                    (:quake :nearest-foe) (:shatter :nearest-foe) (:mirror :self)))
      (check= :ink (tk-call "BLOT-KIND" (blot-of world form))))))

(deftest kindle-burns-a-foe-one-point-a-second-without-making-it-flinch
  (multiple-value-bind (world ids) (fight-world '(:imp 3.0 0.0))
    (let* ((id (first ids)) (lit (cast-in world '(:kindle :nearest-foe))) (e (tk-call "WORLD-ENTITY" lit id)))
      (check (> (prop lit id :burn-until) (tk-call "WORLD-CLOCK" lit)))
      (check (tk-call "BURNING-P" e (tk-call "WORLD-CLOCK" lit)))
      ;; before the first beat is due nothing burns; once it is, one point goes and the foe keeps its stride
      (check= (hp-of lit id) (hp-of (tk-call "APPLY-EFFECTS" (registry) lit (tk-call "BURN-EFFECTS" (registry) lit (tk-call "WORLD-CLOCK" lit))) id))
      (let* ((later (at-clock lit (+ 1.1 (tk-call "WORLD-CLOCK" lit))))
             (ticked (tk-call "APPLY-EFFECTS" (registry) later (tk-call "BURN-EFFECTS" (registry) later (tk-call "WORLD-CLOCK" later)))))
        (check= (1- (hp-of lit id)) (hp-of ticked id))
        (check (not (eq :stunned (prop ticked id :phase))))
        ;; and the next tick is a second further on
        (check (> (prop ticked id :burn-next) (tk-call "WORLD-CLOCK" later))))
      ;; a foe whose fire has burnt out takes nothing
      (let ((out (at-clock lit 99.0))) (check (null (tk-call "BURN-EFFECTS" (registry) out 99.0)))))))

(deftest a-mark-makes-every-blow-hurt-two-more
  (multiple-value-bind (world ids) (fight-world '(:imp 3.0 0.0) '(:imp 6.0 0.0))
    (let* ((a (first ids)) (b (second ids)) (marked (cast-in world '(:mark (:first :all-imps))))
           (hp-a (hp-of world a)))
      (declare (ignorable b))
      (check (> (prop marked a :mark-until) (tk-call "WORLD-CLOCK" marked)))
      (check= (- hp-a 3) (hp-of (hurt marked a 1) a))             ; one damage and two more for the mark
      (check= (- hp-a 1) (hp-of (hurt world a 1) a)))))

(deftest shatter-needs-a-foe-that-cannot-move
  (multiple-value-bind (world ids) (fight-world '(:shell 3.0 0.0))
    (let* ((id (first ids)) (hp (hp-of world id))
           (loose (cast-in world '(:shatter :nearest-foe)))
           (rooted (cast-in world '(:seq (:snare :nearest-foe) (:shatter :nearest-foe)))))
      (check= (- hp 1) (hp-of loose id))
      (check= (- hp 6) (hp-of rooted id))
      (check (search "SNARE" (first (tk-call "WORLD-NOTES" loose)))))))

(deftest leech-heals-the-caster-and-hurts-the-foe
  (multiple-value-bind (world ids) (fight-world '(:shell 3.0 0.0))
    (let* ((id (first ids)) (weak (tk-call "WORLD-WITH" world :hero (tk-call "HERO-WITH" (tk-call "WORLD-HERO" world) :hp 3)))
           (after (cast-in weak '(:leech :nearest-foe))))
      (check= 4 (tk-call "HERO-HP" (tk-call "WORLD-HERO" after)))
      (check= (- (hp-of world id) 2) (hp-of after id))            ; a shell's guard does not stop it
      (check (member :beam (vfx-kinds-in after))))))

(deftest chain-lightning-jumps-from-foe-to-foe
  (multiple-value-bind (world ids) (fight-world '(:shell 3.0 0.0) '(:shell 7.0 0.0) '(:shell 11.0 0.0) '(:shell 30.0 0.0))
    (let* ((after (cast-in world '(:chain :nearest-foe))) (hps (mapcar (lambda (id) (hp-of world id)) ids)))
      (check= (- (first hps) 3) (hp-of after (first ids)))
      (check= (- (second hps) 2) (hp-of after (second ids)))
      (check= (- (third hps) 2) (hp-of after (third ids)))
      (check= (fourth hps) (hp-of after (fourth ids)))            ; too far to be reached
      (check= 3 (count :bolt (vfx-kinds-in after))))))

(deftest a-chain-follows-the-nearest-unvisited-foe
  (let* ((e (lambda (id x) (tk-call "MAKE-ENTITY" :id id :kind :imp :pos (v3 x 0.0 0.0))))
         (a (funcall e 1 0.0)) (b (funcall e 2 5.0)) (c (funcall e 3 9.0)) (far (funcall e 4 40.0)))
    (check= '(1 2 3) (mapcar (tk "ENTITY-ID") (tk-call "CHAIN-PATH" a (list far c b) 6.0 3)))
    (check= '(1 2) (mapcar (tk "ENTITY-ID") (tk-call "CHAIN-PATH" a (list far c b) 6.0 1)))
    (check= '(1) (mapcar (tk "ENTITY-ID") (tk-call "CHAIN-PATH" a (list far) 6.0 3)))))

(deftest quake-hurts-everything-on-its-line-and-nothing-beside-it
  (multiple-value-bind (world ids) (fight-world '(:shell 5.0 0.0) '(:shell 9.0 0.6) '(:shell 5.0 6.0) '(:shell -5.0 0.0))
    (let ((after (cast-in world '(:quake :nearest-foe))) (hps (mapcar (lambda (id) (hp-of world id)) ids)))
      (check= (- (first hps) 3) (hp-of after (first ids)))
      (check= (- (second hps) 3) (hp-of after (second ids)))
      (check= (third hps) (hp-of after (third ids)))              ; off to the side
      (check= (fourth hps) (hp-of after (fourth ids)))            ; behind the caster
      (check (member :fissure (vfx-kinds-in after))))))

(deftest flare-splashes-and-sets-the-crowd-alight
  (multiple-value-bind (world ids) (fight-world '(:shell 4.0 0.0) '(:shell 5.0 2.0) '(:shell 20.0 0.0))
    (let ((after (cast-in world '(:flare :nearest-foe))) (hps (mapcar (lambda (id) (hp-of world id)) ids)))
      (check= (- (first hps) 2) (hp-of after (first ids)))
      (check= (- (second hps) 1) (hp-of after (second ids)))
      (check= (third hps) (hp-of after (third ids)))
      (check (prop after (first ids) :burn-until))
      (check (prop after (second ids) :burn-until))
      (check (not (prop after (third ids) :burn-until))))))

(deftest the-status-nouns-find-burning-marked-and-stunned-foes
  (multiple-value-bind (world ids) (fight-world '(:shell 3.0 0.0) '(:shell 6.0 0.0))
    (declare (ignorable ids))
    (check= :nothing (tk-call "BLOT-KIND" (blot-of world '(:strike :nearest-marked))))
    (let ((marked (cast-in world '(:mark :nearest-foe))))
      (check (not (tk-call "VM-BLOT" (run-form '(:strike :nearest-marked) :world marked))))
      (check (not (tk-call "VM-BLOT" (run-form '(:kindle :all-marked) :world marked)))))
    (let ((lit (cast-in world '(:kindle :nearest-foe))))
      (check (not (tk-call "VM-BLOT" (run-form '(:mark :all-burning) :world lit)))))
    (let ((rooted (cast-in world '(:snare :nearest-foe))))
      (check (not (tk-call "VM-BLOT" (run-form '(:shatter :nearest-stunned) :world rooted)))))))

(deftest the-mirror-turns-a-blow-back-on-whoever-threw-it
  (let* ((g (tk-call "GAME-WITH" (fresh-game) :player (tk-call "PLAYER-WITH" (tk-call "GAME-PLAYER" (fresh-game)) :pos (v3 1.5 0.0 0.0))))
         (world (spawn (world-of g) :shell 1.5 0.0)) (id (tk-call "ENTITY-ID" (foe-of world :shell)))
         (g (with-world g (cast-in world '(:mirror :self)))) (hp (hero-hp-of g)))
    (check (tk-call "MIRROR-UP-P" (world-of g)))
    (let ((after (tk-call "PLAYER-STRUCK" g 1.5 0.0 1.5 2)))
      (check= hp (hero-hp-of after))                                ; nothing hurt the tanuki
      (check (< (hp-of (world-of after) id) (hp-of (world-of g) id)))
      ;; and the same swing, landing again at once, is not turned back twice
      (check= (hp-of (world-of after) id) (hp-of (world-of (tk-call "PLAYER-STRUCK" after 1.5 0.0 1.5 2)) id)))
    ;; without a mirror the same blow hurts
    (let ((bare (tk-call "PLAYER-STRUCK" (with-world g (tk-call "WORLD-SET-FLAG" (world-of g) :mirror-until -1.0)) 1.5 0.0 1.5 2)))
      (check (< (hero-hp-of bare) hp)))))

(defun hero-hp-of (g) (tk-call "HERO-HP" (hero-of g)))

;;; --- Visual effects ------------------------------------------------------------------------------------------------------------------

(deftest effects-are-data-in-the-world
  (let* ((world (tk-call "WORLD-WITH" (world-of (fresh-game)) :time 1.0))
         (one (tk-call "APPLY-EFFECT" (registry) world (list :vfx :burst 3.0 4.0 :hue :fire :size 2.0 :life 0.5))))
    (check= '(:burst) (vfx-kinds-in one))
    (let ((v (first (tk-call "WORLD-VFX" one))))
      (check-approx 1.0 (tk-call "VFX-BORN" v)) (check= :fire (tk-call "VFX-HUE" v)) (check-approx 3.0 (tk-call "VFX-X" v)))
    ;; one that has run its course is dropped the next time something is added
    (let ((later (tk-call "WORLD-FLOURISH" (tk-call "WORLD-WITH" one :time 5.0) :ring 0.0 0.0)))
      (check= '(:ring) (vfx-kinds-in later)))
    ;; and there is a limit, so a long fight cannot pile them up forever
    (let ((crowded (reduce (lambda (w i) (tk-call "WORLD-FLOURISH" w :ring (float i 1.0) 0.0 :life 30.0)) (loop for i below 200 collect i) :initial-value world)))
      (check= (symbol-value (tk "+VFX-LIMIT+")) (length (tk-call "WORLD-VFX" crowded))))))

(deftest every-kind-of-effect-paints-items-at-every-age
  (let ((lens (test-lens)))
    (loop for (kind . painter) in (symbol-value (tk "+VFX-PAINTERS+"))
          do (let* ((world (tk-call "WORLD-FLOURISH" (tk-call "WORLD-WITH" (world-of (fresh-game)) :time 2.0) kind 5.0 6.0 :to-x 9.0 :to-z 3.0 :text "12" :life 1.0))
                    (v (first (tk-call "WORLD-VFX" world))) (registry-painter (tk-call "REGISTRY-PAINTER" (registry) kind)))
               (check (functionp registry-painter))
               (check (eq (symbol-function painter) registry-painter))
               (dolist (age '(0.0 0.25 0.5 0.99))
                 (dolist (item (funcall registry-painter v age lens))
                   (check (member (first item) '(:inst :spray :label)))))))))

(deftest items-become-batches-emitters-and-labels
  (let* ((registry (registry)) (world (tk-call "WORLD-WITH" (world-of (fresh-game)) :time 3.0))
         (world (reduce (lambda (w kind) (tk-call "WORLD-FLOURISH" w kind 2.0 2.0 :text "7")) '(:burst :ring :bolt :text :pillar) :initial-value world))
         (items (tk-call "VFX-ITEMS" registry world (test-lens) 3.1 (v3 0.0 0.0 0.0))))
    (check (plusp (length (tk-call "ITEMS->BATCHES" items (tk-call "REGISTRY-CATALOGUE" registry)))))
    (check (plusp (length (tk-call "ITEMS-OF" items :spray))))
    (check (= 1 (length (tk-call "ITEMS-OF" items :label))))
    ;; before it begins and after it ends an effect draws nothing
    (check (null (tk-call "VFX-ITEMS" registry world (test-lens) 2.0 (v3 0.0 0.0 0.0))))
    (check (null (tk-call "VFX-ITEMS" registry world (test-lens) 9.0 (v3 0.0 0.0 0.0))))))

(deftest a-blow-makes-sparks-and-a-number
  (multiple-value-bind (world ids) (fight-world '(:shell 3.0 0.0))
    (let* ((id (first ids)) (hit (hurt world id 2)) (texts (remove :text (tk-call "WORLD-VFX" hit) :key (tk "VFX-KIND") :test-not #'eq)))
      (check (member :burst (vfx-kinds-in hit))) (check (member :slash (vfx-kinds-in hit)))
      (check= "2" (tk-call "VFX-TEXT" (first texts)))
      ;; a marked foe's number is bigger and gold
      (let* ((marked (cast-in world '(:mark :nearest-foe))) (hit (hurt marked id 2)) (text (find :text (tk-call "WORLD-VFX" hit) :key (tk "VFX-KIND"))))
        (check= "4" (tk-call "VFX-TEXT" text)) (check= :gold (tk-call "VFX-HUE" text))))))

(deftest a-guard-that-holds-says-so
  (multiple-value-bind (world ids) (fight-world '(:shell 3.0 0.0))
    (let ((blocked (damage world (first ids) 2)))
      (check (find "BLOCKED" (tk-call "WORLD-VFX" blocked) :key (tk "VFX-TEXT") :test #'string=)))))

(deftest a-kill-is-felt-as-hit-stop
  (multiple-value-bind (world ids) (fight-world '(:imp 3.0 0.0))
    (let* ((killed (hurt world (first ids) 99)) (events (tk-call "WORLD-EVENTS" killed)))
      (check (find :freeze events :key #'first))
      (check (member :ring (vfx-kinds-in killed))))))

(deftest hit-stop-holds-the-world-still-for-a-moment
  (let* ((g (fresh-game)) (still (tk-call "GAME-WITH" g :freeze-until (+ 0.3 (tk-call "GAME-TIME" g)))))
    (check (tk-call "FROZEN-P" still))
    (let ((after (idle still 0.1 0.1)))
      (check-approx (tk-call "WORLD-CLOCK" (world-of still)) (tk-call "WORLD-CLOCK" (world-of after)))      ; the clock held
      (check (> (tk-call "GAME-TIME" after) (tk-call "GAME-TIME" still))))                                  ; but time went by
    (let ((later (idle still 0.5)))
      (check (not (tk-call "FROZEN-P" later)))
      (check (> (tk-call "WORLD-CLOCK" (world-of later)) (tk-call "WORLD-CLOCK" (world-of still)))))))

(deftest the-freeze-event-obeys-the-screen-shake-setting
  (let* ((g (fresh-game)) (on (tk-call "REACT-TO-EVENT" g '(:freeze 0.1)))
         (off (tk-call "REACT-TO-EVENT" (tk-call "GAME-WITH" g :settings (tk-call "SETTINGS-WITH" (tk-call "GAME-SETTINGS" g) :shake nil)) '(:freeze 0.1))))
    (check (tk-call "FROZEN-P" on))
    (check (not (tk-call "FROZEN-P" off)))))

(deftest burning-marked-and-winding-up-foes-show-it
  (multiple-value-bind (world ids) (fight-world '(:imp 3.0 0.0) '(:imp 8.0 0.0))
    (let* ((registry (registry)) (lens (test-lens))
           (burning (cast-in world '(:kindle (:first :all-imps))))
           (marked (cast-in world '(:mark (:first :all-imps))))
           (winding (tk-call "WORLD-UPDATE" world (first ids) (lambda (e) (tk-call "ENTITY-WITH-PROPS" e (list :phase :windup :phase-at 0.0 :t-windup 0.5)))))
           (count-at (lambda (w kind) (length (tk-call "ITEMS-OF" (tk-call "VFX-ITEMS" registry (at-clock w 0.3) lens 9.0 (v3 0.0 0.0 0.0)) kind)))))
      (check= 0 (funcall count-at world :spray))
      (check= 1 (funcall count-at burning :spray))
      (check (> (funcall count-at marked :inst) 0))
      (check (> (funcall count-at winding :inst) 0)))))

(deftest the-ward-and-the-mirror-circle-the-tanuki
  (let* ((registry (registry)) (world (world-of (fresh-game))) (pp (v3 0.0 0.0 0.0)) (lens (test-lens))
         (plain (length (tk-call "VFX-ITEMS" registry world lens 1.0 pp)))
         (warded (cast-in world '(:ward :self))) (mirrored (cast-in world '(:mirror :self))))
    (check (> (length (tk-call "VFX-ITEMS" registry warded lens 1.0 pp)) plain))
    (check (> (length (tk-call "VFX-ITEMS" registry mirrored lens 1.0 pp)) plain))))

(deftest a-flash-brightens-the-picture-and-fades
  (let* ((world (tk-call "WORLD-WITH" (world-of (fresh-game)) :time 1.0)) (lit (tk-call "WORLD-FLOURISH" world :flash 0.0 0.0 :size 0.5 :life 1.0 :hue :gold)))
    (multiple-value-bind (strength hue) (tk-call "VFX-FLASH" lit 1.0)
      (check-approx 0.5 strength) (check= :gold hue))
    (check (< (tk-call "VFX-FLASH" lit 1.5) (tk-call "VFX-FLASH" lit 1.1)))
    (check-approx 0.0 (tk-call "VFX-FLASH" lit 3.0))
    (check-approx 0.0 (tk-call "VFX-FLASH" world 1.0))))

(deftest the-frame-draws-the-effects
  (let* ((g (fresh-game)) (plain (tk-call "GAME-FRAME" g)) (pp (tk-call "PLAYER-POS" (tk-call "GAME-PLAYER" g)))
         (busy (with-world g (reduce (lambda (w kind) (tk-call "WORLD-FLOURISH" w kind (v3-x pp) (v3-z pp) :text "9" :to-x (+ 3.0 (v3-x pp)) :to-z (v3-z pp)))
                                     '(:burst :ring :bolt :pillar :text) :initial-value (tk-call "WORLD-WITH" (world-of g) :time (tk-call "GAME-TIME" g)))))
         (frame (tk-call "GAME-FRAME" (tk-call "GAME-WITH" busy :time (+ 0.1 (tk-call "GAME-TIME" busy))))))
    (check (> (length (frame-batches frame)) (length (frame-batches plain))))
    (check (> (length (frame-emitters frame)) (length (frame-emitters plain))))
    (check (> (length (frame-ui frame)) (length (frame-ui plain))))))

(deftest a-mod-can-add-its-own-kind-of-effect
  (let* ((painter (lambda (v age lens) (declare (ignore v age lens)) (list (list :spray (make-emitter)))))
         (registry (funcall (tk-call "ADD-VFX" :confetti painter) (registry))) (world (tk-call "WORLD-FLOURISH" (world-of (fresh-game)) :confetti 0.0 0.0)))
    (check (eq painter (tk-call "REGISTRY-PAINTER" registry :confetti)))
    (check= 1 (length (tk-call "ITEMS-OF" (tk-call "VFX-ITEMS" registry world (test-lens) 0.1 (v3 0.0 0.0 0.0)) :spray)))
    ;; the base registry is untouched
    (check (not (tk-call "REGISTRY-PAINTER" (registry) :confetti)))))

;;; --- The Moon Dojo: the rivals ------------------------------------------------------------------------------------------------------

(defparameter +rival-kinds+ '(:rival-gama :rival-kon :rival-fukuro :rival-daruma))

(defun in-the-dojo (&optional (rival :rival-gama) (g (fresh-game))) (tk-call "START-DUEL" g rival))
(defun duel-of (g) (tk-call "GAME-DUEL" g))
(defun phase-of (g) (tk-call "DUEL-PHASE" (duel-of g)))
(defun wins-of (g) (tk-call "DUEL-WINS" (duel-of g)))
(defun losses-of (g) (tk-call "DUEL-LOSSES" (duel-of g)))
(defun hearts-of (g) (tk-call "HERO-HP" (hero-of g)))
(defun rival-in (g)
  "The rival standing in the ring, if it has risen yet (looked up in the game's own registry, which a mod may have added to)."
  (find (tk-call "DUEL-RIVAL" (duel-of g)) (tk-call "LIVING-FOES" (tk-call "GAME-REGISTRY" g) (world-of g)) :key (tk "ENTITY-KIND")))
(defun record-against (g kind) (tk-call "DUEL-RECORD" (tk-call "GAME-SETTINGS" g) kind))

(defun until (g test &key (limit 20.0) (dt 0.05))
  "G stepped in small steps until (TEST g) holds, or LIMIT seconds of real time have gone by."
  (loop repeat (round limit dt) until (funcall test g) do (setf g (idle g dt dt)))
  g)

(defun in-the-fight (&optional (rival :rival-gama) (g (fresh-game)))
  (until (in-the-dojo rival g) (lambda (g) (eq :fight (phase-of g)))))

(defun knocked-out (g)
  "G with the rival struck dead on the spot."
  (let ((e (rival-in g)))
    (with-world g (damage (world-of g) (tk-call "ENTITY-ID" e) 999 :pierce t))))

(defun topped-up (g)
  "G with all six hearts back, so that a long fight is only ever about what the rival does."
  (tk-call "GAME-WITH" g :world (tk-call "WORLD-WITH" (world-of g) :hero (tk-call "HERO-WITH" (hero-of g) :hp 6))))

(defun in-the-knock-out (g) (until (knocked-out g) (lambda (g) (eq :ko (phase-of g))) :limit 3.0))
(defun beaten-down (g) (tk-call "GAME-WITH" g :world (tk-call "WORLD-WITH" (world-of g) :hero (tk-call "HERO-WITH" (hero-of g) :hp 0))))

(defun the-whole-record (&rest entries)
  "Settings holding a record per (kind won) entry."
  (reduce (lambda (s entry) (tk-call "NOTE-DUEL-RESULT" s (first entry) t 60.0 nil)) entries :initial-value (tk-call "MAKE-SETTINGS")))

(deftest the-dojo-has-four-rivals-each-a-foe-a-model-and-a-set-of-moves
  (check= +rival-kinds+ (mapcar (tk "RIVAL-KIND") (tk-call "REGISTRY-RIVALS" (registry))))
  (dolist (kind +rival-kinds+)
    (let ((rival (tk-call "REGISTRY-RIVAL" (registry) kind)))
      (check (tk-call "REGISTRY-FOE" (registry) kind))
      (check (tk-call "REGISTRY-MODEL" (registry) kind))
      (check (plusp (length (tk-call "RIVAL-NAME" rival))))
      (check (plusp (length (tk-call "RIVAL-TAUNT" rival))))
      (check (>= (length (tk-call "RIVAL-MOVES" rival)) 3))
      (dolist (name (tk-call "RIVAL-MOVES" rival))
        (let ((move (tk-call "RESOLVE-MOVE" name)))
          (check (tk-call "DUEL-MOVE-P" move))
          (check= name (tk-call "DUEL-MOVE-NAME" move))
          (check (plusp (tk-call "DUEL-MOVE-WINDUP" move)))
          (check (< (tk-call "DUEL-MOVE-NEAR" move) (tk-call "DUEL-MOVE-FAR" move)))))))
  (check (tk-call "REGISTRY-RIVAL" (registry) :rival-daruma))
  (check= '(:rival-gama :rival-kon :rival-fukuro) (tk-call "RIVAL-NEEDS" (tk-call "REGISTRY-RIVAL" (registry) :rival-daruma))))

(deftest a-mod-can-add-a-rival
  (let* ((registry (funcall (tk-call "ADD-RIVAL" :kind :rival-test :name "Test" :moves '(:lunge)) (registry))))
    (check= "Test" (tk-call "RIVAL-NAME" (tk-call "REGISTRY-RIVAL" registry :rival-test)))
    (check= 5 (length (tk-call "REGISTRY-RIVALS" registry)))
    (check (not (tk-call "REGISTRY-RIVAL" (registry) :rival-test)))))

(deftest the-small-geometry-of-the-ring
  (multiple-value-bind (x z) (tk-call "ROTATE-XZ" 1.0 0.0 (/ pi 2))
    (check-approx 0.0 x) (check-approx 1.0 z))
  (let ((e (tk-call "ENTITY-WITH-PROPS" (foe-of (spawn (world-of (fresh-game)) :rival-gama 0.0 0.0) :rival-gama) '(:arena-x 10.0 :arena-z 0.0 :arena-r 5.0))))
    (multiple-value-bind (x z) (tk-call "ARENA-CLAMP" e 10.5 0.0 0.5) (check-approx 10.5 x) (check-approx 0.0 z))
    (multiple-value-bind (x z) (tk-call "ARENA-CLAMP" e 30.0 0.0 0.5) (check-approx 14.5 x) (check-approx 0.0 z))
    (multiple-value-bind (x z) (tk-call "ARENA-CLAMP" e 10.0 -30.0 0.5) (check-approx 10.0 x) (check-approx -4.5 z))))

(deftest a-rival-picks-a-move-that-reaches-and-changes-it-up
  (let* ((moves (mapcar (tk "RESOLVE-MOVE") '(:lunge :slam :sweep :volley :nova :rain :blink)))
         (e (foe-of (spawn (world-of (fresh-game)) :rival-gama 0.0 0.0) :rival-gama)))
    (dolist (dist '(1.0 4.0 8.0 14.0))
      (let ((m (tk-call "CHOOSE-MOVE" moves e dist)))
        (when m (check (<= (tk-call "DUEL-MOVE-NEAR" m) dist (tk-call "DUEL-MOVE-FAR" m))))))
    (check (null (tk-call "CHOOSE-MOVE" moves e 500.0)))
    ;; the same foe in the same place chooses the same; having just used a move it takes another one if it can
    (check (eq (tk-call "CHOOSE-MOVE" moves e 4.0) (tk-call "CHOOSE-MOVE" moves e 4.0)))
    (let* ((first-move (tk-call "CHOOSE-MOVE" moves e 4.0))
           (again (tk-call "CHOOSE-MOVE" moves (tk-call "ENTITY-WITH-PROP" e :last-move (tk-call "DUEL-MOVE-NAME" first-move)) 4.0)))
      (check (not (eq first-move again))))))

(deftest every-rival-is-drawn-in-every-pose
  (dolist (kind +rival-kinds+)
    (let* ((world (spawn (world-of (fresh-game)) kind 0.0 0.0)) (e (foe-of world kind)))
      (dolist (phase '(:chase :windup :strike :recover :stunned :dying))
        (let* ((e (tk-call "ENTITY-WITH-PROPS" e (list :phase phase :phase-at 0.0)))
               (parts (funcall (tk-call "REGISTRY-MODEL" (registry) kind) e (tk-call "MAT4-IDENTITY") 0.3 0.1)))
          (check (> (length parts) 4)))))))

;;; --- The Moon Dojo: a match ---------------------------------------------------------------------------------------------------------

(deftest the-dojo-is-a-side-trip-not-part-of-the-valley
  (check (member :moon-dojo (symbol-value (tk "+SIDE-REGION-IDS+"))))
  (check (tk-call "REGISTRY-REGION" (registry) :moon-dojo))
  (check (not (member :moon-dojo (mapcar (tk "REGION-ID") (tk-call "VALLEY-REGIONS" (registry))))))
  (check= (1- (length (tk-call "REGISTRY-REGIONS" (registry))) ) (length (tk-call "VALLEY-REGIONS" (registry)))))

(deftest a-duel-starts-in-a-ring-with-six-hearts-and-a-book
  (let* ((g (in-the-dojo)) (world (world-of g)))
    (check= :intro (phase-of g))
    (check= :explore (mode-of g))
    (check= 1 (tk-call "DUEL-ROUND" (duel-of g)))
    (check= 6 (hearts-of g))
    (check-approx 8.0 (hero-ink-of world))
    (check (tk-call "DUELING-P" g))
    (check (tk-call "SIDE-TRIP-P" g))
    (check (tk-call "ACTIVE-ARENA" world))
    ;; only the ring itself stands in the world; the rival is still to come
    (check= '(:dojo) (mapcar (tk "ENTITY-KIND") (tk-call "WORLD-ENTITY-LIST" world)))
    (check (null (rival-in g)))
    ;; the tanuki brings five spells, and every word is already known
    (check= 5 (count-if #'identity (tk-call "SPELLBOOK" world)))
    (check= (length (tk-call "REGISTRY-ALL-SHRINES" (registry))) (length (tk-call "GAME-SOLVED" g)))
    ;; it stands inside the ring, on the near side
    (multiple-value-bind (cx cz) (tk-call "DOJO-CENTRE")
      (let ((p (tk-call "PLAYER-POS" (tk-call "GAME-PLAYER" g))))
        (check (< (tk-call "XZ-DISTANCE" p (v3 cx 0.0 cz)) 15.0))
        (check (> (v3-z p) cz))))))

(deftest the-adventures-own-spellbook-and-difficulty-come-to-the-ring
  (let* ((book (list (tk-call "FORM-TOKENS" '(:strike :nearest-foe)) '() '() '() (tk-call "FORM-TOKENS" '(:ward :self))))
         (adventure (with-world (fresh-game) (tk-call "WORLD-SET-FLAG" (tk-call "WORLD-SET-FLAG" (world-of (fresh-game)) :spellbook book) :difficulty :fierce)))
         (g (in-the-dojo :rival-kon adventure)))
    (check (equal book (tk-call "SPELLBOOK" (world-of g))))
    (check= :fierce (tk-call "DIFFICULTY-OF" (world-of g)))))

(deftest the-count-in-raises-the-rival-and-then-says-fight
  (let ((g (in-the-dojo)))
    (check= :intro (phase-of g))
    (let ((g (until g (lambda (g) (rival-in g)) :limit 3.0)))
      (check (rival-in g))
      (check= :intro (phase-of g))
      (check (< (tk-call "WORLD-CLOCK" (world-of g)) 2.4))
      (let ((g (until g (lambda (g) (eq :fight (phase-of g))) :limit 4.0)))
        (check= :fight (phase-of g))
        (check (<= 2.4 (tk-call "WORLD-CLOCK" (world-of g))))
        (check (tk-call "DUEL-RIVAL-ALIVE-P" g))))))

(deftest pausing-stops-the-count-in
  (let* ((g (idle (in-the-dojo) 0.5 0.05)) (paused (press g 256)) (clock (tk-call "WORLD-CLOCK" (world-of paused))))
    (check= :menu (mode-of paused))
    (check-approx clock (tk-call "WORLD-CLOCK" (world-of (idle paused 3.0))))
    (check= :intro (phase-of (idle paused 3.0)))))

(deftest the-rival-is-at-its-end-of-the-ring-and-the-tanuki-is-confined
  (let ((g (in-the-fight)))
    (multiple-value-bind (cx cz) (tk-call "DOJO-CENTRE")
      (check (< (v3-z (tk-call "ENTITY-POS" (rival-in g))) (+ cz 1.0)))
      ;; run for the hills for a few seconds: the ring keeps the tanuki in
      (let ((fled (hold g '(#\w) 8.0)))
        (check (< (tk-call "XZ-DISTANCE" (tk-call "PLAYER-POS" (tk-call "GAME-PLAYER" fled)) (v3 cx 0.0 cz)) 16.0))))))

(deftest a-rival-always-warns-before-it-strikes
  (dolist (kind +rival-kinds+)
    (let* ((g (in-the-fight kind (with-world (fresh-game) (tk-call "WORLD-SET-FLAG" (world-of (fresh-game)) :difficulty :normal))))
           (warned nil) (warned-before-hurt nil) (start (hearts-of g)))
      (loop repeat 600
            until (< (hearts-of g) start)
            do (setf g (idle g 0.05 0.05))
               (let ((e (rival-in g)))
                 (when (and e (eq :windup (tk-call "ENTITY-PROP" e :phase)))
                   (setf warned t))))
      (setf warned-before-hurt warned)
      (check (< (hearts-of g) start))
      (check warned-before-hurt))))

(deftest the-last-blow-starts-the-knock-out-and-the-score
  (let ((g (in-the-knock-out (in-the-fight))))
    (check= :ko (phase-of g))
    (check= 1 (wins-of g))
    (check= 0 (losses-of g))
    (check= :you (tk-call "DUEL-WINNER" (duel-of g)))
    (check (> (tk-call "GAME-SHAKE" g) 0.5))))

(deftest the-knock-out-runs-in-slow-motion-and-holds-the-keys-back
  (let ((g (in-the-knock-out (in-the-fight))))
    (check-approx 0.35 (tk-call "DUEL-TIME-SCALE" g))
    (check-approx 1.0 (tk-call "DUEL-TIME-SCALE" (in-the-fight)))
    ;; 0.1 of a second goes by at 0.35 of the speed
    (let ((before (tk-call "GAME-TIME" g)) (after (tk-call "GAME-TIME" (idle g 0.1 0.1))))
      (check-approx 0.035 (- after before)))
    ;; moving keys are swallowed, escape is not
    (let ((moved (hold g '(#\w) 0.3)))
      (check-approx (v3-z (tk-call "PLAYER-POS" (tk-call "GAME-PLAYER" g))) (v3-z (tk-call "PLAYER-POS" (tk-call "GAME-PLAYER" moved)))))
    (check= :menu (mode-of (press (idle g 0.6 0.05) 256)))))

(deftest after-the-knock-out-the-next-round-begins-fresh
  (let* ((g (in-the-knock-out (in-the-fight))) (hurt (tk-call "GAME-WITH" g :world (tk-call "WORLD-WITH" (world-of g) :hero (tk-call "HERO-WITH" (hero-of g) :hp 2 :ink 1.0))))
         (next (until hurt (lambda (g) (eq :intro (phase-of g))) :limit 6.0)))
    (check= :intro (phase-of next))
    (check= 2 (tk-call "DUEL-ROUND" (duel-of next)))
    (check= 1 (wins-of next))
    (check= 6 (hearts-of next))
    (check-approx 8.0 (hero-ink-of (world-of next)))
    (check (null (rival-in next)))
    (check= '(:dojo) (mapcar (tk "ENTITY-KIND") (tk-call "WORLD-ENTITY-LIST" (world-of next))))
    (check-approx 1.0 (tk-call "DUEL-TIME-SCALE" next))))

(deftest losing-the-last-heart-gives-the-rival-the-round
  (let ((g (until (beaten-down (in-the-fight)) (lambda (g) (eq :ko (phase-of g))) :limit 2.0)))
    (check= :ko (phase-of g))
    (check= 0 (wins-of g))
    (check= 1 (losses-of g))
    (check= :rival (tk-call "DUEL-WINNER" (duel-of g)))))

(deftest if-both-fall-together-the-tanuki-takes-the-round
  (let* ((g (in-the-fight)) (g (beaten-down (knocked-out g))) (g (until g (lambda (g) (eq :ko (phase-of g))) :limit 2.0)))
    (check= :you (tk-call "DUEL-WINNER" (duel-of g)))))

(deftest two-wins-end-the-match-and-open-the-results
  (let* ((g (in-the-knock-out (in-the-fight)))
         (g (in-the-knock-out (until g (lambda (g) (eq :fight (phase-of g))) :limit 8.0)))
         (done (until g (lambda (g) (eq :over (phase-of g))) :limit 6.0)))
    (check= 2 (wins-of g))
    (check= :over (phase-of done))
    (check= :menu (mode-of done))
    (check= :duel-done (screen-of done))
    (check= '("Rematch" "Choose Rival" "Back to the Adventure") (subseq (menu-labels done) 0 3))
    (let ((record (record-against done :rival-gama)))
      (check= 1 (getf record :won)) (check= 0 (getf record :lost)) (check (getf record :best)) (check (getf record :flawless)))
    (check (member '(:settings) (outbox-of done) :test #'equal))
    (let ((lines (tk-call "DUEL-SUMMARY-LINES" done)))
      (check= 4 (length lines))
      (check (search "You beat Gama" (first lines)))
      (check (search "Flawless" (fourth lines))))))

(deftest two-defeats-lose-the-match-and-are-recorded
  (let* ((g (until (beaten-down (in-the-fight)) (lambda (g) (eq :ko (phase-of g))) :limit 2.0))
         (g (until g (lambda (g) (eq :fight (phase-of g))) :limit 8.0))
         (g (until (beaten-down g) (lambda (g) (eq :ko (phase-of g))) :limit 2.0))
         (done (until g (lambda (g) (eq :over (phase-of g))) :limit 6.0)))
    (check= :over (phase-of done))
    (check= 2 (losses-of done))
    (let ((record (record-against done :rival-gama)))
      (check= 0 (getf record :won)) (check= 1 (getf record :lost)) (check (null (getf record :best))) (check (null (getf record :flawless))))
    (check (search "wins the match" (first (tk-call "DUEL-SUMMARY-LINES" done))))
    (check (search "lesson" (fourth (tk-call "DUEL-SUMMARY-LINES" done))))))

(deftest a-rematch-starts-from-the-first-round-and-keeps-the-way-back
  (let* ((adventure (fresh-game)) (g (in-the-knock-out (in-the-fight :rival-gama adventure)))
         (g (in-the-knock-out (until g (lambda (g) (eq :fight (phase-of g))) :limit 8.0)))
         (done (until g (lambda (g) (eq :over (phase-of g))) :limit 6.0))
         (again (choose done "Rematch")))
    (check= :intro (phase-of again))
    (check= 1 (tk-call "DUEL-ROUND" (duel-of again)))
    (check= 0 (wins-of again))
    (check= :explore (mode-of again))
    ;; leaving goes back to the game the very first duel began from, with the new record in its settings
    (check (eq (world-of adventure) (world-of (tk-call "DUEL-BACK" (duel-of again)))))))

(deftest the-record-book-counts-wins-losses-and-the-fastest-win
  (let* ((s (tk-call "MAKE-SETTINGS"))
         (s (tk-call "NOTE-DUEL-RESULT" s :rival-kon t 90.0 nil))
         (s (tk-call "NOTE-DUEL-RESULT" s :rival-kon t 70.0 t))
         (s (tk-call "NOTE-DUEL-RESULT" s :rival-kon nil 20.0 nil))
         (s (tk-call "NOTE-DUEL-RESULT" s :rival-gama nil 20.0 nil))
         (kon (tk-call "DUEL-RECORD" s :rival-kon)))
    (check= 2 (getf kon :won)) (check= 1 (getf kon :lost)) (check-approx 70.0 (getf kon :best)) (check (getf kon :flawless))
    (check= 0 (getf (tk-call "DUEL-RECORD" s :rival-gama) :won))
    (check (tk-call "DUEL-BEATEN-P" s :rival-kon))
    (check (not (tk-call "DUEL-BEATEN-P" s :rival-gama)))
    (check (null (tk-call "DUEL-RECORD" s :rival-fukuro)))
    (check= "Not faced yet." (tk-call "FORMAT-RECORD" nil))
    (check (search "Won 2, lost 1" (tk-call "FORMAT-RECORD" kon)))
    (check (search "Flawless" (tk-call "FORMAT-RECORD" kon)))
    ;; a loss never takes a win's flawless mark away, and a fast loss is not a fast win
    (check (getf (tk-call "DUEL-RECORD" (tk-call "NOTE-DUEL-RESULT" s :rival-kon nil 1.0 nil) :rival-kon) :flawless))
    (check-approx 70.0 (getf (tk-call "DUEL-RECORD" (tk-call "NOTE-DUEL-RESULT" s :rival-kon nil 1.0 nil) :rival-kon) :best))))

(deftest the-record-book-survives-being-saved
  (with-temp-directory (dir)
    (let* ((s (tk-call "NOTE-DUEL-RESULT" (tk-call "MAKE-SETTINGS") :rival-fukuro t 55.5 t))
           (g (tk-call "GAME-WITH" (fresh-game) :settings s :outbox '((:settings))))
           (saved (tk-call "PERFORM-REQUESTS" g dir))
           (read (tk-call "READ-SETTINGS-FILE" dir)))
      (check (null (outbox-of saved)))
      (check (equal (tk-call "SETTINGS-DUELS" s) (tk-call "SETTINGS-DUELS" read))))))

(deftest the-champion-waits-for-the-other-three
  (let* ((registry (registry)) (daruma (tk-call "REGISTRY-RIVAL" registry :rival-daruma))
         (gama (tk-call "REGISTRY-RIVAL" registry :rival-gama))
         (g (fresh-game)))
    (check (tk-call "RIVAL-UNLOCKED-P" g gama))
    (check (not (tk-call "RIVAL-UNLOCKED-P" g daruma)))
    (flet ((with-record (&rest kinds)
             (tk-call "GAME-WITH" g :settings (reduce (lambda (s kind) (tk-call "NOTE-DUEL-RESULT" s kind t 60.0 nil)) kinds :initial-value (tk-call "MAKE-SETTINGS")))))
      (check (not (tk-call "RIVAL-UNLOCKED-P" (with-record :rival-gama :rival-kon) daruma)))
      (check (tk-call "RIVAL-UNLOCKED-P" (with-record :rival-gama :rival-kon :rival-fukuro) daruma)))))

;;; --- The Moon Dojo: the menus -------------------------------------------------------------------------------------------------------

(deftest the-title-screen-opens-the-hall-of-rivals
  (let* ((g (idle (title-game :settings (seen-tutorial)) 0.1)) (hall (via g "Training" "Moon Dojo")))
    (check= :duels (screen-of hall))
    (check= '("Gama" "Kon" "Fukuro" "Daruma") (subseq (menu-labels hall) 0 4))
    ;; Daruma is behind a shut door
    (check (not (tk-call "MENU-ROW-ENABLED" (nth 3 (tk-call "MENU-ROWS" hall)))))
    (check (tk-call "MENU-ROW-ENABLED" (nth 0 (tk-call "MENU-ROWS" hall))))
    (check (equal "locked" (tk-call "MENU-ROW-VALUE" (nth 3 (tk-call "MENU-ROWS" hall)))))
    (check (equal "the Toad Scribe" (tk-call "MENU-ROW-VALUE" (nth 0 (tk-call "MENU-ROWS" hall)))))
    ;; Escape backs out to Practice, and again to the title screen
    (check= :practice (screen-of (press hall 256)))
    (check= :title (screen-of (press (press hall 256) 256)))
    (let ((ring (choose hall "Gama")))
      (check (tk-call "DUELING-P" ring))
      (check= :intro (phase-of ring))
      (check= :explore (mode-of ring)))))

(deftest the-hall-opens-the-champions-door-after-three-wins
  (let* ((g (tk-call "GAME-WITH" (idle (title-game :settings (seen-tutorial)) 0.1)
                     :settings (tk-call "NOTE-DUEL-RESULT" (tk-call "NOTE-DUEL-RESULT" (tk-call "NOTE-DUEL-RESULT" (seen-tutorial) :rival-gama t 60.0 nil) :rival-kon t 60.0 nil) :rival-fukuro t 60.0 nil)))
         (hall (via g "Training" "Moon Dojo")))
    (check (tk-call "MENU-ROW-ENABLED" (nth 3 (tk-call "MENU-ROWS" hall))))
    (check= "the Wishing Doll" (tk-call "MENU-ROW-VALUE" (nth 3 (tk-call "MENU-ROWS" hall))))))

(deftest the-paused-adventure-can-visit-the-dojo-and-come-back-unchanged
  (let* ((g (idle (fresh-game) 0.3)) (paused (press g 256)) (hall (via paused "Training" "Moon Dojo")) (ring (choose hall "Gama")))
    (check= :duels (screen-of hall))
    (check (tk-call "DUELING-P" ring))
    ;; the ring's pause menu
    (let ((menu (press (idle ring 0.2) 256)))
      (check= '("Resume" "Restart Match" "Choose Rival" "Settings" "Leave the Dojo") (menu-labels menu))
      (check= :explore (mode-of (choose menu "Resume")))
      ;; leaving asks first, then gives back the adventure exactly as it was
      (let* ((asked (choose menu "Leave the Dojo")) (home (choose asked "Yes")))
        (check= :confirm (screen-of asked))
        (check (not (tk-call "DUELING-P" home)))
        (check= :explore (mode-of home))
        (check= (tk-call "HERO-HP" (hero-of paused)) (hearts-of home))
        (check= (tk-call "HERO-MAX-HP" (hero-of paused)) (tk-call "HERO-MAX-HP" (hero-of home)))
        (check-approx (v3-x (tk-call "PLAYER-POS" (tk-call "GAME-PLAYER" paused))) (v3-x (tk-call "PLAYER-POS" (tk-call "GAME-PLAYER" home))))
        (check-approx (v3-z (tk-call "PLAYER-POS" (tk-call "GAME-PLAYER" paused))) (v3-z (tk-call "PLAYER-POS" (tk-call "GAME-PLAYER" home))))
        (check (equal (tk-call "GAME-SOLVED" paused) (tk-call "GAME-SOLVED" home)))
        (check (not (tk-call "ACTIVE-ARENA" (world-of home))))))))

(deftest leaving-keeps-the-record-and-the-requests-made-in-the-ring
  (let* ((adventure (idle (title-game :settings (seen-tutorial)) 0.1))
         (g (in-the-knock-out (in-the-fight :rival-gama adventure)))
         (g (in-the-knock-out (until g (lambda (g) (eq :fight (phase-of g))) :limit 8.0)))
         (done (until g (lambda (g) (eq :over (phase-of g))) :limit 6.0))
         (home (choose done "Back to the Title")))
    (check (not (tk-call "DUELING-P" home)))
    (check= :title (getf (tk-call "GAME-SCENE" home) :base))
    (check (tk-call "DUEL-BEATEN-P" (tk-call "GAME-SETTINGS" home) :rival-gama))
    (check (member '(:settings) (outbox-of home) :test #'equal))))

(deftest nothing-in-the-ring-is-saved-or-counted
  (let ((g (until (in-the-fight) (lambda (g) (>= (tk-call "WORLD-CLOCK" (world-of g)) 6.0)) :limit 10.0)))
    (check (null (remove-if-not (lambda (r) (eq :save (first r))) (outbox-of g))))
    (check (notany (lambda (a) (tk-call "DEED-EARNED-P" (world-of g) a)) (tk-call "REGISTRY-ACHIEVEMENTS" (registry))))))

;;; --- Mods: a rival, a move and an effect of a mod's own ---------------------------------------------------------------------------

(defun paper-crane-mods ()
  (tk-call "LOAD-MOD-FILE" (merge-pathnames "mods/paper-crane/mod.lisp" (asdf:system-source-directory :tanuki))))

(deftest a-mod-can-bring-a-rival-a-move-and-an-effect
  (let* ((mods (paper-crane-mods)) (registry (tk-call "MAKE-REGISTRY-WITH" mods)) (tsuru (tk-call "REGISTRY-RIVAL" registry :rival-tsuru)))
    (check= 5 (length (tk-call "REGISTRY-RIVALS" registry)))
    (check= "Tsuru" (tk-call "RIVAL-NAME" tsuru))
    (check= '(:blink :volley :gale-fold) (tk-call "RIVAL-MOVES" tsuru))
    (check= '(:rival-gama) (tk-call "RIVAL-NEEDS" tsuru))
    (check (tk-call "REGISTRY-FOE" registry :rival-tsuru))
    (check (tk-call "REGISTRY-MODEL" registry :rival-tsuru))
    ;; the new effect paints six feathers, and they fade away
    (let* ((painter (tk-call "REGISTRY-PAINTER" registry :feather))
           (vfx (tk-call "MAKE-VFX" :kind :feather :x 1.0 :z 2.0 :size 3.0 :life 0.9 :hue :moon)))
      (check= 6 (length (funcall painter vfx 0.3 (tk-call "MAKE-LENS"))))
      (check (every (lambda (item) (eq :inst (first item))) (funcall painter vfx 0.3 (tk-call "MAKE-LENS")))))
    ;; the rival is drawn in every pose
    (let* ((world (tk-call "BUILD-WORLD" registry))
           (world (tk-call "APPLY-EFFECT" registry world (tk-call "FOE-SPAWN-EFFECT" registry :rival-tsuru 0.0 0.0 0.0)))
           (e (find :rival-tsuru (tk-call "LIVING-FOES" registry world) :key (tk "ENTITY-KIND"))))
      (check (> (length (funcall (tk-call "REGISTRY-MODEL" registry :rival-tsuru) e (tk-call "MAT4-IDENTITY") 0.4 0.1)) 8)))))

(deftest a-modded-rival-fights-with-a-move-of-its-own-and-waits-for-the-first-win
  (let* ((mods (paper-crane-mods))
         (g (tk-call "NEW-GAME" :cells 16 :intro nil :mods mods))
         (hall (via (press (idle g 0.3) 256) "Training" "Moon Dojo")))
    (check= '("Gama" "Kon" "Fukuro" "Daruma" "Tsuru") (subseq (menu-labels hall) 0 5))
    ;; Tsuru wants Gama beaten first
    (check (not (tk-call "MENU-ROW-ENABLED" (nth 4 (tk-call "MENU-ROWS" hall)))))
    (let ((ring (in-the-fight :rival-tsuru (tk-call "GAME-WITH" g :settings (tk-call "NOTE-DUEL-RESULT" (tk-call "MAKE-SETTINGS") :rival-gama t 60.0 nil))))
          (moves-seen '()) (feathers nil))
      ;; she fights on, never tiring the tanuki's hearts: every move she knows turns up, and her own leaves feathers where it landed
      (loop repeat 1600
            do (setf ring (topped-up (idle ring 0.05 0.05)))
               (let ((e (rival-in ring)))
                 (when (and e (eq :windup (tk-call "ENTITY-PROP" e :phase))) (pushnew (tk-call "ENTITY-PROP" e :move) moves-seen)))
               (when (find :feather (tk-call "WORLD-VFX" (world-of ring)) :key (tk "VFX-KIND")) (setf feathers t)))
      (check= '(:blink :gale-fold :volley) (sort (copy-list moves-seen) #'string<))
      (check feathers))))

(deftest every-spell-effect-can-be-drawn
  (dolist (kind '(:burst :ring :shock :pillar :bolt :beam :slash :text :embers :heal :sigil :fissure :dome :flash))
    (let* ((painter (tk-call "REGISTRY-PAINTER" (registry) kind))
           (vfx (tk-call "MAKE-VFX" :kind kind :x 0.0 :z 0.0 :to-x 4.0 :to-z 1.0 :size 2.0 :life 0.8 :hue :fire :text "7")))
      (check painter)
      (dolist (age '(0.0 0.2 0.5 0.79))
        (check (listp (funcall painter vfx age (tk-call "MAKE-LENS"))))))))

;;; --- Effects built from effect geometry --------------------------------------------------------------------------------------------------

(defun painted-insts (kind age &rest options)
  "The (:inst ...) items the painter of KIND makes at AGE, for an effect begun at (5 6) and aimed at (9 3)."
  (let* ((world (apply (tk "WORLD-FLOURISH") (tk-call "WORLD-WITH" (world-of (fresh-game)) :time 2.0) kind 5.0 6.0 :to-x 9.0 :to-z 3.0 :life 1.0 options))
         (items (funcall (tk-call "REGISTRY-PAINTER" (registry) kind) (first (tk-call "WORLD-VFX" world)) age (test-lens))))
    (remove :inst items :key #'first :test-not #'eq)))

(defun inst-pairs (insts) (mapcar (lambda (item) (cons (second item) (third item))) insts))
(defun finite-number-p (x) (and (realp x) (= x x) (< (abs x) 1e6)))

(deftest effects-are-built-from-effect-geometry
  (let ((all-kinds '(:burst :ring :shock :pillar :bolt :beam :slash :embers :heal :sigil :fissure :dome :runes)))
    ;; the effect meshes are in the game's catalogue, and every effect draws only meshes that exist, with sane numbers
    (let ((catalogue (tk-call "REGISTRY-CATALOGUE" (registry))))
      (dolist (key '(:fx-ring :fx-disc :fx-lane :fx-crescent :fx-orb :fx-dome :fx-shaft :fx-knot :fx-crystal :fx-bolt-0 :fx-beam-0 :fx-helix :fx-rays :fx-sector-0))
        (check (pmap-get catalogue key) (format nil "~A is in the catalogue" key)))
      (dolist (kind all-kinds)
        (dolist (age '(0.0 0.05 0.2 0.5 0.8 0.99))
          (dolist (item (painted-insts kind age))
            (destructuring-bind (mesh material inst) (rest item)
              (check (pmap-get catalogue mesh) (format nil "~A draws ~A at ~A" kind mesh age))
              (check (member material '(:glow :ribbon :toon :shell :energy :spell-volume)))
              (check (every #'finite-number-p (coerce (draw-inst-matrix inst) 'list)) (format nil "~A matrix at ~A" kind age))
              (check (every #'finite-number-p (list (v4-x (draw-inst-params inst)) (v4-y (draw-inst-params inst)) (v4-z (draw-inst-params inst)) (v4-w (draw-inst-params inst)))))
              (when (member material '(:shell :energy))
                (check (<= 0.0 (v4-y (draw-inst-params inst)) 1.0) (format nil "~A melts between 0 and 1" kind))
                (check (>= (v4-x (draw-inst-params inst)) 0.0))
                (check (>= (v4-w (draw-inst-params inst)) 0.0))))))))
    ;; each effect is made of the shapes that suit it
    (let ((bolt (inst-pairs (painted-insts :bolt 0.1))))
      (check (<= (length bolt) 6) "a bolt is a few ribbons, not thirty rods")
      (check (find-if (lambda (pair) (and (member (car pair) (coerce (symbol-value (tk "+BOLT-MESHES+")) 'list)) (eq :energy (cdr pair)))) bolt)))
    (check (<= 2 (count '(:fx-crescent . :shell) (inst-pairs (painted-insts :slash 0.1)) :test #'equal)) "two crossed crescents")
    (check (member '(:fx-orb . :shell) (inst-pairs (painted-insts :dome 0.3)) :test #'equal))
    (let ((pillar (inst-pairs (painted-insts :pillar 0.4))))
      (check (member '(:fx-shaft . :shell) pillar :test #'equal))
      (check (member '(:fx-helix . :energy) pillar :test #'equal)))
    (check (member '(:fx-crystal . :toon) (inst-pairs (painted-insts :fissure 0.4)) :test #'equal) "stone crystals jump out of the ground")
    (check (member '(:fx-helix . :energy) (inst-pairs (painted-insts :heal 0.4)) :test #'equal))
    (check (member '(:fx-ring . :shell) (inst-pairs (painted-insts :ring 0.3)) :test #'equal))))

(deftest a-bolt-flickers-between-shapes-and-fades
  (let ((shapes (remove-duplicates (loop for age in '(0.0 0.05 0.1 0.15 0.2 0.25 0.3)
                                         collect (car (find-if (lambda (pair) (member (car pair) (coerce (symbol-value (tk "+BOLT-MESHES+")) 'list))) (inst-pairs (painted-insts :bolt age)))))))
        (glow (lambda (age) (reduce #'max (mapcar (lambda (item) (v4-x (draw-inst-params (fourth item)))) (painted-insts :bolt age))))))
    (check (>= (length shapes) 2) "the shape changes as it flickers")
    (check (> (funcall glow 0.1) (funcall glow 0.9)) "and it dims as it dies")))

(deftest every-telegraph-is-drawn-in-light-on-the-ground
  (multiple-value-bind (world ids) (fight-world '(:shell 3.0 0.0))
    (let ((clock (tk-call "WORLD-CLOCK" world)) (catalogue (tk-call "REGISTRY-CATALOGUE" (registry))))
      (dolist (spec '((:circle :fx-ring) (:ring :fx-ring) (:line :fx-lane) (:fan :fx-sector-5)))
        (destructuring-bind (kind mesh) spec
          (let* ((armed (tk-call "WORLD-UPDATE" world (first ids)
                                 (lambda (e) (reduce (lambda (e pair) (tk-call "ENTITY-WITH-PROP" e (car pair) (cdr pair)))
                                                     `((:phase . :windup) (:phase-at . ,(- clock 0.3)) (:t-windup . 1.0) (:tele-kind . ,kind)
                                                       (:tele-x . 3.0) (:tele-z . 0.0) (:tele-r . 0.9) (:aim-x . 1.0) (:aim-z . 0.0))
                                                     :initial-value e))))
                 (items (tk-call "VFX-ITEMS" (registry) armed (test-lens) 1.0 (v3 0.0 0.0 0.0)))
                 (pairs (inst-pairs (remove :inst items :key #'first :test-not #'eq))))
            (check (member (cons mesh :shell) pairs :test #'equal) (format nil "a ~A warning is drawn with ~A" kind mesh))
            (check (every (lambda (pair) (pmap-get catalogue (car pair))) pairs))))))))

(deftest a-painter-naming-a-missing-mesh-draws-nothing
  (let ((catalogue (tk-call "REGISTRY-CATALOGUE" (registry))))
    (check= nil (tk-call "ITEMS->BATCHES" (list (list :inst :no-such-mesh :glow (make-draw-inst))) catalogue))
    (check= 1 (length (tk-call "ITEMS->BATCHES" (list (list :inst :no-such-mesh :glow (make-draw-inst)) (list :inst :fx-ring :shell (make-draw-inst))) catalogue)))))

(deftest a-mod-may-use-the-effect-tools
  (dolist (name '("SHELL-INST" "RIBBON-INST" "STRAND-MATRIX" "AIM-ROTATION" "FX-RING-MESH" "FX-LIGHTNING-MESH" "FX-TORUS-KNOT-MESH" "RIBBON-MESH"))
    (check (tk-call "API-SYMBOL-P" (find-symbol name :tanuki-api)) (format nil "~A is in the mod API" name))))

(deftest moon-arena-menus-and-loadouts
  (let* ((title (title-screen))
         (m (via title "Extras" "Arena Trials")))
    (check= :trials (screen-of m))
    (check= '("Lantern Gauntlet" "Moon Rush" "Rival Circuit" "Endless Ink" "Back") (menu-labels m))
    (let ((loads (choose m "Moon Rush")))
      (check= :trial-loadout (screen-of loads))
      (check= '("Weave Architect" "Storm Scribe" "Foxfire" "Tide Weaver" "Moon Guard" "Character race" "Back") (menu-labels loads))
      (let ((g (choose loads "Moon Guard")))
        (check (tk-call "TRIAL-P" g))
        (check= :rush (tk-call "ARENA-RUN-KIND" (tk-call "GAME-TRIAL" g)))
        (check= 10 (tk-call "HERO-HP" (hero-of g)))
        (check= 12 (tk-call "HERO-MAX-INK" (hero-of g)))
        (check= 5 (length (tk-call "TRIAL-BOOK" :guard)))
        (check (frame-batches (tk-call "GAME-FRAME" g)))))))

(deftest moon-arena-verifies-real-rush-victory
  (load (asdf:system-relative-pathname :tanuki "bin/arena-driver.lisp"))
  (let* ((g (tk-call "ARENA-DRIVE" (tk-call "GAME-WITH" (title-game :settings (seen-tutorial)) :selected-race :tanuki)))
         (run (tk-call "GAME-TRIAL" g))
         (s (tk-call "GAME-SETTINGS" g))
         (record (tk-call "TRIAL-RECORD" s :rush :normal)))
    (check= :trial-results (screen-of g))
    (check= :victory (tk-call "ARENA-RUN-OUTCOME" run))
    (check= 3 (tk-call "ARENA-RUN-CLEARED" run))
    (check (> (tk-call "ARENA-RUN-SCORE" run) 3000))
    (check= 1 (getf record :wins))
    (check= :gold (getf record :medal))
    (check= (tk-call "ARENA-RUN-SCORE" run) (getf record :best-score))
    (check (member '(:settings) (outbox-of g) :test #'equal))
    (check (not (member '(:save :auto) (outbox-of g) :test #'equal)))
    (let* ((s2 (tk-call "PLIST->SETTINGS" (tk-call "SETTINGS->PLIST" s))))
      (check= record (tk-call "TRIAL-RECORD" s2 :rush :normal)))
    (check (not (tk-call "TRIAL-P" (tk-call "LEAVE-TRIAL" g))))))

(deftest moon-arena-pause-and-isolation
  (let* ((base (fresh-game)) (w (world-of base))
         (g (tk-call "START-TRIAL" (tk-call "OPEN-SCREEN" base :pause) :endless :foxfire))
         (g (idle g 2.5 .05))
         (run (tk-call "GAME-TRIAL" g)))
    (check= :fight (tk-call "ARENA-RUN-PHASE" run))
    (let* ((p (press g 256)) (later (idle p 2.5 .05)))
      (check= :menu (mode-of later))
      (check-approx (tk-call "ARENA-RUN-ELAPSED" (tk-call "GAME-TRIAL" p)) (tk-call "ARENA-RUN-ELAPSED" (tk-call "GAME-TRIAL" later))))
    (let ((back (tk-call "LEAVE-TRIAL" g)))
      (check (eq w (world-of back)))
      (check-approx (tk-call "HERO-HP" (hero-of base)) (tk-call "HERO-HP" (hero-of back))))))

(deftest moon-arena-spellcasting-slows-instead-of-freezing-world
  (let* ((g (idle (tk-call "START-TRIAL" (title-game) :rush :storm) 2.6 .05))
         (draw (press g #\e))
         (w (tk-call "WORLD-CLOCK" (world-of draw)))
         (time (tk-call "ARENA-RUN-ELAPSED" (tk-call "GAME-TRIAL" draw)))
         (after (idle draw 1.0 .05)))
    (check= :draw (mode-of after))
    (check-approx .35 (- (tk-call "WORLD-CLOCK" (world-of after)) w) .06)
    (check-approx 1.0 (- (tk-call "ARENA-RUN-ELAPSED" (tk-call "GAME-TRIAL" after)) time) .06)))

(deftest moon-arena-timeout-and-endless-wave-specs
  (let* ((g (idle (tk-call "START-TRIAL" (title-game) :rush :storm) 2.5 .05))
         (run (tk-call "ARENA-RUN-WITH" (tk-call "GAME-TRIAL" g) :elapsed 89.99))
         (g (tk-call "GAME-WITH" g :trial run))
         (after (idle g .05 .05)))
    (check= :trial-results (screen-of after))
    (check= :timeout (tk-call "ARENA-RUN-OUTCOME" (tk-call "GAME-TRIAL" after))))
  (check= 5 (tk-call "TRIAL-TOTAL" :gauntlet))
  (check= 4 (tk-call "TRIAL-TOTAL" :circuit))
  (check= 0 (tk-call "TRIAL-TOTAL" :endless))
  (dotimes (i 40)
    (let ((spec (tk-call "TRIAL-WAVE-SPEC" :endless (1+ i))))
      (check (<= 1 (reduce #'+ spec :key #'cdr) 8))
      (when (zerop (mod (1+ i) 5)) (check (assoc :head spec))))))

(deftest moon-arena-endless-actually-advances
  (load (asdf:system-relative-pathname :tanuki "bin/arena-driver.lisp"))
  (let* ((g (tk-call "ARENA-DRIVE" (title-game :settings (seen-tutorial)) :kind :endless :stop-after 2))
         (r (tk-call "GAME-TRIAL" g)))
    (check= 2 (tk-call "ARENA-RUN-CLEARED" r))
    (check= 2000 (tk-call "ARENA-RUN-SCORE" r))
    (check= :intermission (tk-call "ARENA-RUN-PHASE" r))
    (check (null (tk-call "TRIAL-TIME-LEFT" g)))
    (check (null (tk-call "TRIAL-RECORD" (tk-call "GAME-SETTINGS" g) :endless :normal)))))

(deftest moon-arena-camera-stays-inside-the-gallery
  (let* ((g (tk-call "START-TRIAL" (title-game) :gauntlet :storm))
         (camera (make-camera :eye (v3 96 5 166) :target (v3 96 1 150)))
         (fixed (tk-call "ARENA-VIEW-CAMERA" camera)))
    (check (< (distance-xz (camera-eye fixed) (v3 96 0 140)) 15.0))
    (check= (camera-target camera) (camera-target fixed) :test #'equalp)
    (check (frame-batches (tk-call "GAME-FRAME" g)))))
