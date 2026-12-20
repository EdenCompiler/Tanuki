;;;; animal-history.lisp — shared historical canon for animal body plans.
;;;; A lineage describes inherited body form, never intelligence or aptitude.
(in-package :tanuki)

(defun animal-lineage (species form)
  (cond ((eq species :human) :human)
        ((member form '(:biped :serpentfolk)) :handborn)
        (t :firstborn)))
(defun lineage-name (lineage)
  (case lineage (:human "Human") (:firstborn "Firstborn") (:handborn "Handborn") (otherwise "Unknown")))
(defparameter +animal-history+
  '((:first-speaking "Year 1 AS — The First Speaking"
     "Moon rain washed through the first sentence. Some beasts woke into language, memory and Glyphcraft while retaining their birth shapes. Their descendants are called Firstborn. Ordinary wildlife did not awaken.")
    (:winter-of-hands "Year 216 AS — The Winter of Hands"
     "After three failed harvests, animal Scribes and Firstborn volunteers wrote the Shape Accord. Some kin grew upright bodies and grasping hands, so they could build shelters and record spells. Serpent kin grew arms but kept their long lower bodies. Their children inherited the new forms: the Handborn.")
    (:concord-of-kin "Year 299 AS — The Concord of Kin"
     "Firstborn and Handborn signed the same citizenship charter. Each body could speak, own property, learn Glyphcraft and hold office. Shared buildings used low thresholds, broad ramps and tables at several heights. Humans joined trade but could not cast the awakening script. Their engineers learned to operate imported sealed artifacts.")
    (:blankstorm-prohibition "Year 412 AS — The Blankstorm"
     "The Redactor's predecessors tried to change unwilling bodies with unbound fields. The catastrophe erased names and land. The Covenant prohibited new body rewriting and independent fields, but the inherited shapes of both peoples remained lawful. The ruling Firstborn clans also feared a two-handed loom they could not use. Humans reject independent casting but trade for sealed artifacts.")))
(defun lineage-history-line (profile)
  (let ((lineage (getf profile :lineage)) (id (getf profile :village)))
    (case lineage
      (:firstborn (case id
          (:lotus-landing "I am Firstborn. My family kept the water-road shapes our ancestors had before the First Speaking. We share the reed market with Handborn cousins.")
          (otherwise "I am Firstborn. Our ancestors gained speech, not hands. We keep the old ground paths, and we learn the same spells as our Handborn kin.")))
      (:handborn (if (eq (getf profile :body-form) :serpentfolk)
                     "I am Handborn, one of the serpent families. The Shape Accord gave our ancestors arms, not legs. Our bodies are inherited, not a forbidden spell."
                     "I am Handborn. Our ancestors chose hands in the famine of Year 216. Our Firstborn cousins chose to keep their shapes. Neither choice gives us more right to this land."))
      (:human "Our records distinguish the Firstborn from the Handborn. Neither is an animal without a mind. We distrust independent magic. An imported artifact is different: its spell is already written, and a human can operate it."))))

;;; Seats remain formally open to either lineage, but the ancient clan
;;; franchise makes the existing political class predominantly Firstborn.
(defparameter +council-seats+
  '(("Keeper" . :speaker) ("Watch" . :warden) ("Smith" . :quartermaster)
    ("Scribe" . :archivist) ("Teacher" . :delegate)))
(defun resident-office (role) (cdr (assoc role +council-seats+ :test #'equal)))
(defun village-government-name (id)
  (if (eq (village-culture id) :human) "Trade assembly" "Old-shape council"))
(defun lineage-political-line (profile world met score)
  "Official policy is public. The personal motive emerges with familiarity,
   and should not be attributed to every Firstborn citizen."
  (let ((lineage (getf profile :lineage)) (office (getf profile :office))
        (role (getf profile :role)))
    (cond
      ((eq lineage :human)
       (when (or office (member role '("Merchant" "Carpenter" "Miller") :test #'equal))
         "We cannot cast a glyph, but an artifact carries a spell already written by someone else. Our mills, winches and lanterns run on imported seals and our own engineering. A sealed tool is safer than a spell in the street. Our railways carry grain and iron, not sorcerers' promises."))
      ((and (eq lineage :firstborn) office)
       (if (and met (>= score 10))
           "Between us: the mandala can be drawn with a brush held in the mouth. A Margin loom needs two working hands to tension and weave its living threads. The old clans fear losing the offices their families held since the First Speaking. They call human machines an ugly imitation of life."
           "The council forbids independent fields after the Blankstorm. We uphold the licensed mandala, whose brush can be held without hands."))
      ((and (eq lineage :handborn) (or met (>= score 0)))
       "The loom needs both hands. The Firstborn elders call it dangerous, but some simply resent a school they cannot operate. The council has kept the old clans' seats since before the Shape Accord. We prefer glyph-lit streets and self-moving water to the humans' soot and gears.")
      ((eq lineage :firstborn)
       (if (and met (>= score 20)) "I dislike the smoke and noise, but our villages trade for their tools. Maybe we could learn from each other."
           "The human rail line cuts the hills like a scar. Why dirty the world with machines when a glyph can do the work?"))
      (t nil))))
