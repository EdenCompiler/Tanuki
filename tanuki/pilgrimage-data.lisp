;;;; The Colors of the Covenant — curated demo route. Every chapter stop is a
;;;; physical destination, a real spell challenge, encounter, or lore exchange.
(in-package :tanuki)
;; ID, action, title, x, z, color, narrative (two or three conversational lines),
;; and for battles a list of real wave specifications. These are world paces.
(defparameter +pilgrimage-stages+
 '((:pilgrim-awake :talk "The world without ink" 0.0 5.1 :gold
    ("Look at the meadow, Poko. The ink did not merely darken it. Someone scraped the pigments out of the Moon Scribe's first sentence."
     "The old bells carried four colors between human and animal villages. If we find their memories, we can paint the valley again. The first light is at the Lantern Court."
     "Reality is a program. Every lantern has a RADIANCE field. Press 1 to run (rewrite nearest-lantern radiance 1). Press E then F1 to inspect the actual source. Aim and press 3 to send a moving warp. F3 opens the separate Margin language: WARP anchors space, FLOW shapes force, BIND commits it."
     "There are two schools. The Covenant Scribes may read and edit existing clauses. The Margin Weavers compose new fields, which the Covenant forbade after the Blankstorm. Even borrowing wind is forbidden if you weave a field. Practice away from witnesses; help villagers to regain their trust."
     "Scribes draw circular mandalas. Margin Weavers tie a lattice of ink threads, the Loom of the Margin. A woven knot is an instruction, and the thread carries the force."))
   (:pilgrim-court :shrine "Wake the Lantern Court" -30.0 18.0 :gold
    ("Three little flames. Gold is the promise that a traveler will find a road home. READ inspects a clause; REWRITE changes only lawful fields. Margin Weavers use the separate flat thread script; weave shape and force in a spatial grid. The closing parenthesis makes a whole sentence."
     "On the western trail the ink has gathered into creatures. They are not the villagers who mistrust one another; they are the things that feed on that mistrust."))
   (:pilgrim-crossing :battle "Clear the west crossing" -73.0 -22.0 :gold
    ("These blots were tearing the lantern thread. Bunbuku's receipt tells us that someone has been collecting old promises."
     "The Moss Archive stands beyond the crossing. Its walls are older than either village. Even the stone remembers what the king ordered erased.")
    (((:imp . 2)) ((:shell . 1) (:spitter . 1))))
   (:pilgrim-archive :talk "Read the archivist's stone" -112.0 -69.0 :leaf
    ("A human mason made the first bell's frame and an animal scribe inscribed it. Neither could finish the work alone. Their names have been scratched from the stone. The margin holds a forbidden field diagram; the licensed Scribes tried to erase it."
     "The king commissioned a Redactor after a granary fire. It was meant to remove dangerous spells from old records. Fear taught it to erase people instead."
     "The western groves have lost the green of living things. Restore the sprouts and see if the old covenant responds."))
   (:pilgrim-grove :bloom "Bring green to the grove" -187.0 -90.0 :leaf
    ("Green is a living promise, not a command. Use (rewrite nearest-sprout growth 1). With EACH, READ and WHEN you can loop through the grove without touching plants already awake."
     "Petalbrook's lanternmakers taught this glyph to all travelers before mistrust split the villages. Follow the next road into the orchard."))
   (:pilgrim-orchard :battle "Defend the orchard road" -235.0 -94.0 :leaf
    ("The Briar Maw was a flower that forgot it could open without biting. The orchard is remembering spring."
     "The lanternmakers' old witness is at Petalbrook's square. Show them that a living glyph can heal as well as harm.")
    (((:briar-maw . 1) (:imp . 2)) ((:lantern-moth . 1) (:shell . 1)) ((:paper-mantis . 1) (:briar-maw . 1))))
   (:pilgrim-petal :talk "Petalbrook's green promise" -296.0 -91.0 :leaf
    ("Momo's lantern guild kept this stone when the king's soldiers took the records. Its carving shows a blossom and a human hand sharing the same brush."
     "The animals still remember the axes, traps and burned homes. They will not forgive simply because somebody says they should. They want to see the people who harmed them make a different choice."
     "Our next witness watched the snowy road to Whitepine. Take the repaired lantern north, and return the colors that made the road recognizable."))
   (:pilgrim-petal-gate :light "Relight the blossom gate" -355.0 5.0 :gold
    ("The orchard petals are pink again. Their light is a signal: a courier who sees it knows that somebody will be waiting at the next hearth."
     "Past the gate the road curves north. The erased marks have learned to mimic the wardens that once protected these caravans."))
   (:pilgrim-northwood :battle "Protect the northwood" -337.0 100.0 :leaf
    ("A guard is supposed to protect a home, not decide who deserves one. The gatekeepers forgot that distinction when the Redactor stole their colors."
     "Look for the pale cairns on the snowy approach. They mark the place where a lanternmaker last saw a human astronomer.")
    (((:shell . 1) (:paper-mantis . 2)) ((:dash . 1) (:lantern-moth . 2)) ((:archive-warden . 1))))
   (:pilgrim-cairns :light "Light the northern cairns" -273.0 186.0 :frost
    ("Whitepine's people count the moon by watching glass prisms on these stones. Without color, they can no longer tell the seasons apart."
     "Each restored cairn reflects a different shade. The astronomers' notes say that even a difference of color can teach a truth that a single color cannot."))
   (:pilgrim-watch :talk "Hear the watchkeeper" -213.0 247.0 :frost
    ("The watchkeeper left a letter here when travelers stopped coming. His family suffered in the granary fire, and he was told that all animal magic was responsible."
     "Yet the last person to save his daughter was a fox with healing ink. He wrote that name in his ledger. The Redactor tried to cut it out."
     "The frost road still carries the astronomers' memory. Bring its light back before the guardian mistakes you for a word it must erase."))
   (:pilgrim-frost :battle "Free the frost guardian" -153.0 315.0 :frost
    ("The Hollow Astronomer counts the stars because the king commanded it to watch for forbidden magic. Now it can count the same stars that belonged to both peoples."
     "The white light holds every color together. Whitepine will remember that no one owns the moon.")
    (((:glass-wisp . 2) (:paper-mantis . 1)) ((:hollow-astronomer . 1) (:comma . 1))))
   (:pilgrim-whitepine :talk "Whitepine's shared moon" -76.0 313.0 :frost
    ("The astronomers' stone carries two signatures. One human, one owl. They learned DRAFT makes a revision without changing reality; COMMIT checks that the original value has not changed."
     "Whitepine's keeper has agreed to reopen the winter road. It is a small act, not a sudden cure for an old fear. The colors give people something they can see changing."
     "The Amber Steppe's wind has buried the next witness. Our route turns east through the high country and down to Sunreed."))
   (:pilgrim-ridge :bloom "Wake the ridge herbs" 16.0 378.0 :leaf
    ("Even among snow and rock, little herbs hold a green that the Redactor could never understand. The ridge's color is returning."
     "The next valley is colored by the sun, not the moon. But these are still the same roads, leading to the same people."))
   (:pilgrim-east :battle "Break the ridge blockade" 109.0 324.0 :frost
    ("The Redactor's servants cannot cross a truthful sentence. They try to block every road carrying a witness to another village."
     "We have opened the pass. On the steppe, gold belongs to both the grain the humans grow and the lanterns the animals make.")
    (((:dash . 1) (:glass-wisp . 2)) ((:dagger . 1) (:shell . 1)) ((:red-sentinel . 1))))
   (:pilgrim-sunmarks :light "Restore the sun markers" 187.0 235.0 :gold
    ("The travelers painted the sandstone markers in the color of ripe grain. Each marker used to point toward a water trough or a safe place to sleep."
     "The first agreement was not about who could use ink. It was a promise that a stranger would never be left thirsty."))
   (:pilgrim-dunes :battle "Drive ink from the dunes" 268.0 205.0 :fire
    ("The Red Sentinel was made from the fear that every stranger is dangerous. Its charges could have broken the gate into Sunreed."
     "The caravan captain can see the restored stones from the road. Perhaps she will believe the witness now.")
    (((:dash . 1) (:spitter . 2)) ((:paper-mantis . 1) (:red-sentinel . 1))))
   (:pilgrim-sunreed :talk "Sunreed's amber promise" 304.0 95.0 :fire
    ("Sunreed's keeper remembers the lost granary. No one should ask him to pretend it did not happen. But blaming every animal has cost his village years of medicine, music and trade."
     "The recovered stone bears the seal of his own ancestor, alongside the lanternmaker's. The Redactor rubbed away the second name and left only the fear."
     "The keeper promises to share the restored colors with Petalbrook. The final records were carried into Lotus Fen. We will follow the old southern trade road."))
   (:pilgrim-oasis :bloom "Revive the oasis" 344.0 -5.0 :leaf
    ("Water and green life are what make a road possible in the steppe. The oasis belonged to no king and no guild."
     "The lotus gatherers kept the last pages. They hid them here and then fled to the water, where the Redactor's servants could not follow."))
   (:pilgrim-canyon :battle "Clear the southern canyon" 329.0 -113.0 :fire
    ("These servants have no names of their own. They are fragments of orders that have been repeated so often that they forgot who gave them."
     "The way south is open. Look for the blue lantern's reflection on the marsh; it leads to Lotus Landing.")
    (((:briar-maw . 1) (:paper-mantis . 2)) ((:glass-wisp . 2) (:spitter . 1)) ((:archive-warden . 1) (:imp . 1))))
   (:pilgrim-fen-light :light "Light the marsh causeway" 276.0 -214.0 :tide
    ("Blue is the color of a memory that survives the rain. The causeway carried both fishers and farmers, and the lanterns kept their feet on dry ground."
     "The people of Lotus Landing guarded the old records because the Redactor could not tell water from ink. Follow their lanterns."))
   (:pilgrim-lotus :talk "Lotus Landing's blue promise" 175.0 -298.0 :tide
    ("The lotus keeper saved the pages by folding them into little boats. A human child and an otter child sailed them through the dark, away from the soldiers."
     "Their parents called them foolish. The books they saved are the only reason we know that the four villages had once shared a covenant."
     "The last page names the Redactor. It mistook a command for permission to erase any name. You can READ the four PIGMENTS, never overwrite them. History is not a mutable variable."))
   (:pilgrim-reeds :battle "Defend the reed crossing" 100.0 -350.0 :tide
    ("The marsh guardians were supposed to protect the little boats. The Redactor has twisted their vigil into an attack on anything that carries a name."
     "We have freed the crossing. The four pigments are ready, but the final bell will need a living witness to ring it.")
    (((:lantern-moth . 2) (:glass-wisp . 2)) ((:briar-maw . 1) (:paper-mantis . 2)) ((:red-sentinel . 1))))
   (:pilgrim-willow :bloom "Revive the willow path" 21.0 -264.0 :tide
    ("The willow's leaves hang like unfinished words. A living sentence can bend without breaking; the Redactor cannot understand why."
     "Cho has found a last inscription among the roots. It says we do not need to erase the painful parts of history to write something better."))
   (:pilgrim-return :light "Light the returning road" -58.0 -171.0 :gold
    ("The returning road is full of colors that once seemed impossible to mix. A traveler can see the restored regions from here."
     "The final guardians guard the hill below the Hollow. We will open the way for the witnesses to meet again.")
    )
   (:pilgrim-last-guard :battle "Open the road to the Hollow" -60.0 -70.0 :gold
    ("The last wardens are free. They were written to preserve a covenant, not to destroy its witnesses."
     "Poko, the Redactor is not the Moon Scribe. It is a servant that was given an impossible order. We can stop it without becoming another author of fear.")
    (((:paper-mantis . 2) (:shell . 1)) ((:glass-wisp . 2) (:dagger . 1)) ((:archive-warden . 1)) ((:red-sentinel . 1))))
   (:pilgrim-reunion :talk "Remember the four pigments" 4.0 -21.0 :gold
    ("Gold for a road home. Green for a living spring. White for the shared moon. Blue for the memory that survives. The four pigments belong together."
     "We learned the truth not by guessing who was guilty, but by listening. The bell can carry every name, even the names the Redactor cut out."
     "Bell Court lies beyond the lake. Follow the lakeside trail, and prepare your spells before confronting the guardian."))
   (:pilgrim-redactor :battle "Confront the Redactor" 23.0 43.0 :ink
    ("The Redactor's mask breaks. Beneath it is not a monster's face, but an empty page on which someone wrote a terrible command."
     "No one should be erased for being human or animal. The guardian has fallen, and the last color is free. Take it to the bell.")
    (((:paper-mantis . 2) (:lantern-moth . 2)) ((:glass-wisp . 2) (:shell . 2)) ((:redactor . 1))))
   (:pilgrim-finale :talk "Ring the restored covenant" 23.0 47.0 :gold
    ("Poko rings the bell, and the colors answer. Four distant villages look up together. In the sky the Moon Scribe's sentence is still unfinished, but the valley no longer looks forgotten."
     "The covenant does not promise that people will never quarrel. It promises that nobody will be written out of the world merely for belonging to the other people."
     "Cho lands gently on Poko's scroll. One chapter is complete. The closing parenthesis still waits somewhere beyond the horizon."))))
(defun pilgrim-id (s) (first s))
(defun pilgrim-kind (s) (second s))
(defun pilgrim-title (s) (third s))
(defun pilgrim-x (s) (fourth s))
(defun pilgrim-z (s) (fifth s))
(defun pilgrim-hue (s) (sixth s))
(defun pilgrim-lines (s) (seventh s))
(defun pilgrim-waves (s) (eighth s))
(defun pilgrim-point (s) (v3 (pilgrim-x s) 0.0 (pilgrim-z s)))
(defun pilgrim-encounter-p (id) (find id +pilgrimage-stages+ :key #'pilgrim-id))
(defun pilgrim-approach (id)
  ;; Bends keep the signed track outside the old archive walls and the
  ;; authored whitepine climbing crag; the Bell Court is around the lake.
  (case id
    (:pilgrim-archive '((-108.0 -30.0) (-113.0 -51.0)))
    (:pilgrim-ridge '((-27.0 349.0) (-24.0 380.0)))
    (:pilgrim-redactor '((2.0 5.0) (8.0 13.0) (14.0 19.0) (17.5 25.0) (17.0 31.0) (22.0 40.0)))
    (otherwise nil)))
(defparameter +pilgrimage-route+
  (loop for s in +pilgrimage-stages+
        append (append (pilgrim-approach (pilgrim-id s)) (list (list (pilgrim-x s) (pilgrim-z s))))))
;; Pre-index nearby segments, so per-vertex and per-frame height queries are
;; independent of the total route length. Each segment is put in relevant cells.
(defparameter +pilgrimage-segment-grid+
  (let ((grid (make-hash-table :test #'equal)))
    (loop for (a b) on +pilgrimage-route+ while b do
      (loop for ix from (floor (- (min (first a) (first b)) 12.0) 32.0)
                  to (floor (+ (max (first a) (first b)) 12.0) 32.0) do
        (loop for iz from (floor (- (min (second a) (second b)) 12.0) 32.0)
                    to (floor (+ (max (second a) (second b)) 12.0) 32.0) do
          (push (list a b) (gethash (list ix iz) grid)))))
    grid))
(defun pilgrim-trail-distance (x z)
  (let ((segments (gethash (list (floor x 32.0) (floor z 32.0)) +pilgrimage-segment-grid+)))
    (if segments (loop for (a b) in segments minimize (opening-segment-distance x z a b)) 1000.0)))

(defparameter +pilgrimage-map-walk+
  (append
   (loop for (a b) on +pilgrimage-route+ while b
         for len = (sqrt (+ (expt (- (first a) (first b)) 2) (expt (- (second a) (second b)) 2)))
         for n = (max 1 (ceiling len 8.0))
         append (loop for i below n for f = (/ (float i) n)
                      collect (list (lerpf (first a) (first b) f) (lerpf (second a) (second b) f))))
   (last +pilgrimage-route+)))
