;;;; deeds.lisp — the ledger: counters kept as world flags, and the achievements built on them (a mod made of data).
;;;;
;;;; Counters are ordinary flags (:casts :slashes :drums :rewinds :deaths) bumped by the game with COUNT-UP; the
;;;; kill count lives in the world itself. The ledger page of the journal and every achievement read only these.

(in-package :tanuki)

(defun count-up (world key &optional (n 1))
  "PURE: world with the counter flag KEY increased by N."
  (world-set-flag world key (+ n (world-flag world key 0))))

(defun campaign-encounters (registry world)
  (if (world-flag world :demo-campaign) (registry-encounters registry)
      (remove :demo-loose-bracket (registry-encounters registry) :key #'encounter-id)))

(defun rings-cleared (registry world)
  (count-if (lambda (e) (world-flag world (list :cleared (encounter-id e)))) (campaign-encounters registry world)))

(defun things-bought (registry world)
  (reduce #'+ (registry-offers registry) :key (lambda (o) (world-flag world (list :bought (offer-id o)) 0))))

(defun trees-awake (world)
  (let ((trees (world-of-kind world :withered))) (values (count-if (lambda (e) (entity-prop e :bloom)) trees) (length trees))))

(defun format-playtime (seconds)
  "SECONDS as '1h 07m' or '12m 05s'."
  (let* ((s (floor seconds)) (h (floor s 3600)) (m (floor (mod s 3600) 60)))
    (if (plusp h) (format nil "~Dh ~2,'0Dm" h m) (format nil "~Dm ~2,'0Ds" m (mod s 60)))))

(defun ledger-rows (registry world solved time)
  "(label value) pairs for the ledger page: what the tanuki has done so far."
  (multiple-value-bind (awake trees) (trees-awake world)
    (list (list "Time in the Hollow" (format-playtime time))
          (list "Foes defeated" (format nil "~D" (world-kills world)))
          (list "Spells cast" (format nil "~D" (world-flag world :casts 0)))
          (list "Spells in the spellbook" (format nil "~D / ~D" (book-count world) +book-slots+))
          (list "Cast from the spellbook" (format nil "~D" (world-flag world :book-casts 0)))
          (list "Claw swings" (format nil "~D" (world-flag world :slashes 0)))
          (list "Belly drums" (format nil "~D" (world-flag world :drums 0)))
          (list "Times the moon turned back" (format nil "~D" (world-flag world :rewinds 0)))
          (list "Times fallen" (format nil "~D" (world-flag world :deaths 0)))
          (list "Ink rings cleared" (format nil "~D / ~D" (rings-cleared registry world) (length (campaign-encounters registry world))))
          (list "Shrines restored" (format nil "~D / ~D" (length solved) (length (registry-shrine-order registry))))
          (list "Trees in bloom" (format nil "~D / ~D" awake trees))
          (list "Scraps of lore" (format nil "~D / ~D" (length (world-found world)) (length (registry-fragments registry))))
          (list "Valley charted" (format nil "~D%" (round (* 100 (charted-fraction world))))))))

(defun foe-kinds-met (registry world)
  "(met . total) over the kinds of foe in the field guide (training dummies are not in it)."
  (let ((kinds (remove-if #'foe-hidden (pmap-values (registry-foes registry)))))
    (cons (count-if (lambda (def) (plusp (defeated-count world (foe-kind def)))) kinds) (length kinds))))

(defun deed-earned-p (world achievement) (world-flag world (list :deed (achievement-id achievement))))

(defun new-deeds (registry world solved)
  "PURE: the achievements whose test holds now and that are not yet in the ledger."
  (remove-if-not (lambda (a) (and (not (deed-earned-p world a)) (funcall (achievement-test a) registry world solved)))
                 (registry-achievements registry)))

(defun record-deed (world achievement)
  "PURE: write the achievement into the ledger and pay its praise."
  (handle-gain (world-set-flag world (list :deed (achievement-id achievement)) t) (list :gain :praise (achievement-praise achievement))))

(defparameter +deeds-mod+
  (define-mod deeds (:author "Dev" :version "1.0" :requires (core combat lore)
                     :doc "The ledger: counters and the achievements built on them.")
    (add-achievement :id :first-blot :title "First Blot" :doc "Defeat a foe."
                     :test (lambda (r w s) (declare (ignore r s)) (>= (world-kills w) 1)))
    (add-achievement :id :spell-slinger :title "Spell-slinger" :doc "Cast twenty spells."
                     :test (lambda (r w s) (declare (ignore r s)) (>= (world-flag w :casts 0) 20)))
    (add-achievement :id :do-drum :title "Do Drum" :doc "Strike the belly drum fifteen times."
                     :test (lambda (r w s) (declare (ignore r s)) (>= (world-flag w :drums 0) 15)))
    (add-achievement :id :ring-breaker :title "Ring-breaker" :doc "Clear three ink rings."
                     :test (lambda (r w s) (declare (ignore s)) (>= (rings-cleared r w) 3)))
    (add-achievement :id :margin-master :title "Margin Master" :doc "Clear every ink ring in the valley." :praise 2
                     :test (lambda (r w s) (declare (ignore s)) (= (rings-cleared r w) (length (campaign-encounters r w)))))
    (add-achievement :id :restorer :title "Sentence Restorer" :doc "Restore every shrine." :praise 2
                     :test (lambda (r w s) (declare (ignore w)) (every (lambda (id) (member id s)) (registry-shrine-order r))))
    (add-achievement :id :green-paw :title "Green Paw" :doc "Wake every withered tree." :praise 1
                     :test (lambda (r w s) (declare (ignore r s)) (multiple-value-bind (awake trees) (trees-awake w) (and (plusp trees) (= awake trees)))))
    (add-achievement :id :bookworm :title "Bookworm" :doc "Find every scrap of the Scribe's writing." :praise 1
                     :test (lambda (r w s) (declare (ignore s)) (>= (length (world-found w)) (length (registry-fragments r)))))
    (add-achievement :id :cartographer :title "Cartographer" :doc "Chart half of the valley." :praise 1
                     :test (lambda (r w s) (declare (ignore r s)) (>= (charted-fraction w) 0.5)))
    (add-achievement :id :best-customer :title "Teapot's Best Customer" :doc "Buy five things from Bunbuku."
                     :test (lambda (r w s) (declare (ignore s)) (>= (things-bought r w) 5)))
    (add-achievement :id :moon-turns-back :title "The Moon Turns Back" :doc "Rewind the world three times."
                     :test (lambda (r w s) (declare (ignore r s)) (>= (world-flag w :rewinds 0) 3)))
    (add-achievement :id :hearty :title "Full-hearted" :doc "Hold twelve hearts."
                     :test (lambda (r w s) (declare (ignore r s)) (>= (hero-max-hp (world-hero w)) 12)))
    (add-achievement :id :hundred-blots :title "A Hundred Blots" :doc "Defeat one hundred foes." :praise 1
                     :test (lambda (r w s) (declare (ignore r s)) (>= (world-kills w) 100)))
    (add-achievement :id :imp-bane :title "Imp-bane" :doc "Defeat twenty imps."
                     :test (lambda (r w s) (declare (ignore r s)) (>= (defeated-count w :imp) 20)))
    (add-achievement :id :naturalist :title "Naturalist" :doc "Defeat every kind of foe in the field guide." :praise 1
                     :test (lambda (r w s) (declare (ignore s)) (let ((met (foe-kinds-met r w))) (and (plusp (cdr met)) (= (car met) (cdr met))))))
    (add-achievement :id :spell-keeper :title "Spell-keeper" :doc "Keep three spells in the spellbook."
                     :test (lambda (r w s) (declare (ignore r s)) (>= (book-count w) 3)))
    (add-achievement :id :quick-draw :title "Quick Draw" :doc "Cast five spells straight from the spellbook."
                     :test (lambda (r w s) (declare (ignore r s)) (>= (world-flag w :book-casts 0) 5)))
    (add-achievement :id :sentence-whole :title "The Sentence Is Whole" :doc "Close the Serpent's eight mouths." :praise 0
                     :test (lambda (r w s) (declare (ignore r s)) (world-flag w :won)))
    (add-achievement :id :not-a-hair :title "Not a Hair Out of Place" :doc "Close the sentence without ever falling." :praise 3
                     :test (lambda (r w s) (declare (ignore r s)) (and (world-flag w :won) (zerop (world-flag w :deaths 0)))))))
