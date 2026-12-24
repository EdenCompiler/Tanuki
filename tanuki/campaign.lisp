;;;; The Unfinished Covenant — canonical-world adventure. Authored regional
;;;; stories are freely ordered, but causal major acts have explicit gates.
;;;; Persistent flags contain only stable IDs, choices and completed objectives.
(in-package :tanuki)

(defparameter +campaign-arcs+
  '((:petalbrook :moonpetal-marches "Keeper" :bloom (420f0 280f0) :leaf "The Names Beneath the Roots"
     "My sister carved the lanterns for our grove before the fence went up. The ash in my paws isn't a reason to hate every human. I need those roots awake before I can trust a witness mark."
     "The roots have taken hold. There are names under them, human and animal both. We could speak them in public, or preserve them privately until the families can choose."
     "Wake the three scattered grove sprouts before returning to the keeper.")
    (:whitepine :whitepine-crown "Keeper" :battle (280f0 -420f0) :frost "The Watchkeeper's Ledger"
     "My father stood on the winter watchtower when it fell. I have spent a lifetime telling myself the fire was deliberate. Clear the corrupted guardians from his ledger cairn, and perhaps I will learn whether I was wrong."
     "The guardian let the ledger go. It says a fox carried my father out before the tower collapsed. I don't know how to tell my family. But I won't burn this page."
     "Clear the corrupted watch guardians at the northern cairn, then return.")
    (:sunreed :amber-steppe "Keeper" :battle (-470f0 230f0) :gold "The Road of Empty Wagons"
     "My mother burned in the granary fire. A guard said a weaver caused it. I've repeated that story for twenty years. Bring back the courier's record from the sandstone crossing, and I'll read what it actually says."
     "The courier's mark says a weaver tried to contain the fire. Another command prevented the rescue. I can condemn that command without pretending my mother didn't die."
     "Defeat the ink sentinels blocking the sandstone crossing, then return.")
    (:lotus-landing :lotus-fen "Keeper" :light (-430f0 310f0) :tide "Letters That Float"
     "Our ancestors hid the children's names in boats when soldiers searched the reeds. Some names were taken by the Redactor. Light the three causeway lanterns, and I can copy what the water kept."
     "These letters carry the names that were cut from the archives. If we share them, they could protect families; or make those families targets again. Let the people choose what is remembered."
     "Light all three causeway lanterns before returning to the reed keeper.")
    (:goldgrain :golden-basin "Keeper" :supplies nil :gold "Bread Before Banners"
     "Our mill's workers are sharing a single sack of flour. The companies demand more grain for the border. Will you bring two rice balls to the storehouse? Or the same food to the ration clerk?"
     "There are two empty baskets here. One feeds the families who run the mill. The other goes to soldiers who have been standing hungry in the rain. Two rice balls will help whichever you choose."
     "Bring two rice balls to Goldgrain's keeper. Choose civilian relief or guarded military rations.")
    (:ironvale :ironwood-reach "Smith" :battle (-380f0 -250f0) :fire "The Forge Without a Seal"
     "My forge hammers have stopped. The Redactor's scraps gather by the old quarry. The ore belongs to a craftsperson, not a uniform. Clear them so I can decide where our next tools go."
     "You've freed the quarry. The metal can rebuild our own workshop or help a human granary repair its mill. I can only pay for one shipment today."
     "Clear the ink creatures at Ironvale's abandoned quarry, then decide where the tools go.")))

;;;; R49 — the surviving people's accounts. Each district owns an authored
;;;; inquiry, two named speakers, a physical source, a meaningful decision and
;;;; a lasting consequence. Existing witness arcs and archival dungeons remain.
;;; id title sponsor-index witness-index site point task town other start
;;; testimony proof decision [label hint answer consequence food tools trust other-trust accord] x2.
(defparameter +regional-chapters+
 '((:moonpetal-marches "An Orchard Between Two Homes" 2 1 "The Boundary Stone" (-92f0 78f0) :search :petalbrook :goldgrain
    "Ren is being asked to uproot the orchard. The new road survey puts half the trees on someone else's land. I carried the old boundary record before the ink came; I can't remember whose names were on it."
    "My grandmother didn't plant those trees alone. The miller's family watered them through a dry summer. The original stone stood above the southern bank. Find it before the surveyors arrive."
    "Two families signed the old carving, in different inks. Neither granted the other ownership of the spring."
    "The stone settles the old claim, but not tomorrow's work. How shall the orchard be tended?"
    ("Hold the orchard in common" "Petalbrook gains food; both families gain trust." "Then we'll hang two names on the orchard gate, not one." "A shared orchard feeds Petalbrook and welcomes the mill families." 12 0 5 4 3)
    ("Compensate the mill family" "Tools go to Petalbrook; stronger trust across the road." "I'll pay for their lost work from our pruning season, and put their name back." "The orchard remains local, with compensation and fair trade." 4 4 2 6 1))
   (:amber-steppe "The Price of a Road" 2 1 "The Abandoned Toll Ledger" (118f0 76f0) :battle :sunreed :goldgrain
    "My brother's last caravan never reached the mill. The charge sheet accuses his drivers of stealing grain, but there was an unmarked toll at the crossing. Can you find who collected it?"
    "I drew water for them. They paid twice, once at the official gate and once to a patrol with no seal. The abandoned toll chest is east of the market road; ink creatures guard it now."
    "The ledger lists the same cargo twice. Neither entry names the drivers as thieves. A confiscation order was added after the cargo vanished."
    "The evidence clears my brother. We can spend it on restitution or build a safe crossing for everyone who follows."
    ("Repay the caravan families" "Food and trust for Sunreed; moderate reconciliation." "My brother won't come home, but his children won't carry the debt." "The caravan families receive restitution rather than another unpaid promise." 13 1 6 2 2)
    ("Establish a shared crossing" "Repair tools and stronger trust with Goldgrain." "A toll anyone can read, and two keepers who must agree before collecting it." "Sunreed and Goldgrain share responsibility for the repaired crossing." 4 7 3 5 4))
   (:whitepine-crown "The Empty Winter Watch" 2 1 "The Frost Cairn Roll" (83f0 88f0) :light :whitepine :ironvale
    "Three names are missing from the watch roll. Their families receive no winter allotment. Everybody says they deserted. I don't think a person should vanish from a book because a bell stops ringing."
    "I found a frozen lantern near the cairn. The watch engraved names beneath its light so a traveler could read them at night. Restore it; the missing line may still be there."
    "The names appear under the frost. They were ordered to escort refugees, not to abandon their posts. The seal of that order is still legible."
    "The families know the truth. Should our first winter funds shelter travelers or repair the watch that failed them?"
    ("Open a winter shelter" "Food and local trust; reconciliation with Ironvale." "We'll keep a place at the hearth for a stranger, not just a keeper." "The missing watchkeepers' families receive a winter allotment and travelers gain shelter." 14 2 5 3 3)
    ("Repair the public watch" "Tools and trust; the watch roll remains public." "No names scratched away this time. Every order will be read before it is obeyed." "The renovated watch keeps a public roster and invests in road upkeep." 3 8 4 4 1))
   (:lotus-fen "The Boats That Carried Names" 2 1 "The Reed Signal Lamp" (-92f0 93f0) :light :lotus-landing :petalbrook
    "People ask why I won't write an ordinary passenger list. In the old raids, a name in a boat book could get an entire family hurt. Someone has started asking for those books again."
    "We hid a copy in a reed signal, marked by a lamp on the inland bank. Bring back the light, not the book itself. The river should be allowed to hold its memories."
    "The signal records the boats used to evacuate families. It contains a coded tally; the private names were intentionally kept elsewhere."
    "A tally can prove what happened without naming the people. But perhaps some want their families' courage remembered."
    ("Publish the anonymous tally" "More cross-town trust; provisions for the landing." "The boats will be counted. The children will not." "The evacuation is publicly acknowledged without releasing vulnerable names." 10 1 4 6 4)
    ("Let each family choose" "Greater local trust and food for the landing." "I can bring the pages home privately. They can decide what goes on the wall." "The ferry families preserve their own accounts without forced disclosure." 13 1 6 2 2))
   (:golden-basin "The Mill's Second Bell" 1 2 "The Empty Ration Basket" (-98f0 74f0) :relief :goldgrain :sunreed
    "A second bell rings at the mill before dawn, but the children waiting by the back door receive nothing. The ration count says we're feeding twice as many people as we are."
    "I left a basket at the old field marker for the families who can't stand in the queue. Two rice balls would feed the first group; look under the basket for the canceled ration slips."
    "The slips reserve food for absent officials while workers' households are uncounted. The donated meal has reached people excluded from the list."
    "If we amend the ledger, do we let the workers vote on distribution or publish a set of fair rations for every household?"
    ("Give the workers a voice" "More food and strong household trust." "I can keep the stones turning, but I can't pretend the mill belongs only to the council." "A workers' committee shares responsibility for mill supplies." 18 1 6 2 3)
    ("Publish equal household rations" "Food, trade tools and stronger cross-border trust." "We'll post the weights by the door. No more second list." "Public ration weights let travelers and families compare their treatment." 10 5 3 5 3))
   (:ironwood-reach "The Apprentice's Mark" 2 1 "The Seized Tool Chest" (105f0 -78f0) :battle :ironvale :goldgrain
    "The old forge has apprentices but no guild marks. A seized tool chest is gathering rust while the company argues that a worker's new name isn't valid."
    "The chest still holds their apprenticeships, each signed by a smith. Ink scraps have made a nest around it. Bring back the signatures; a person isn't a forgery just because a clerk misfiled a page."
    "The chest contains six completed apprenticeship marks. A later company stamp crossed out the signatures without hearing the smiths."
    "Now the apprentices can have a forge or an exchange contract that gives them work in the grain towns. Either way, their names must remain theirs."
    ("Reopen the apprentices' forge" "More tools and stronger local trust." "They'll hammer their own marks into the first finished tools." "Ironvale opens the apprentice workshop under the original smiths." 3 9 6 2 2)
    ("Negotiate independent trade" "Repair supplies and trust with Goldgrain." "A contract with their own names, not a company stamp." "The apprentices establish a fair trade account with the mills." 7 5 3 6 4))
   (:jade-coast "The Boat Without a Name" 2 1 "The Stranded Logbook" (112f0 90f0) :search :lotus-landing :goldgrain
    "A mixed crew came ashore in a boat with its register scratched off. Both harbors call it a smuggler's ship. If they lose the right to land, they'll have nowhere to go."
    "I helped the crew ashore. Their logbook washed up at the stone bank. The names were removed by a harbor order, but the tides and supplies are recorded. That book is evidence, not contraband."
    "The dates prove the boat delivered rescue supplies before its name was struck out. Human and animal hands signed the same log."
    "We can restore their right to dock immediately, or make the harbor order public so no other crew has to defend itself alone."
    ("Give the crew a protected berth" "Harbor provisions and strong local trust." "I'll offer them a berth under my own seal. They'll sail when they're ready." "The unnamed crew gains a protected berth and a right to resume trade." 13 3 6 2 2)
    ("Publish the harbor order" "Cross-road trust, repair materials, transparent rules." "Then no clerk will claim they never saw it. I'll read it at both harbors." "The harbor order becomes public evidence considered by the Witness Council." 6 6 3 6 4))
   (:sable-reach "The Census of Ash" 2 1 "The Lantern of the Uncounted" (-104f0 78f0) :light :sunreed :whitepine
    "There are families who won't answer when anyone takes a census. Their names were once used to decide which doors to close. Now people claim the uncounted don't exist."
    "I carved a memorial with a hidden counting line. A dark lamp guards its reading stone. Restore the light and you'll find a record of houses, without the people being exposed."
    "The count is larger than the official register. The names are preserved in the families' hands, but the total proves the omissions."
    "We can set a memorial apart for the families, or use the count to make the salt road recognize their rights."
    ("Protect the memorial" "Food and local trust for the uncounted." "They will not have to surrender a name to have a place here." "Families gain a protected memorial and assistance without forced registration." 12 2 6 2 2)
    ("Demand equal road access" "Tools for the crossing and greater shared trust." "An uncounted person still has feet and a right to walk." "The salt road recognizes unregistered travelers under shared protection." 6 7 3 6 4))
   (:crownlands "The Last Petition" 2 1 "The Unsealed Petition" (-110f0 -78f0) :search :whitepine :petalbrook
    "The High Council displays the first Covenant as if everybody signed it. A petition was omitted from the display. People who were children at the time are grandparents now, and their objections are still missing."
    "I copied the petition when my teacher was too afraid to sign it. I hid the duplicate at the stone marker below Moonwatch. The old handwriting is uncertain; the requests themselves are clear."
    "The petition asks that a law never erase a name, that families be heard, and that magical restrictions be reviewed in public. The last reply is blank."
    "The Witness Council can hear these demands as written. Shall the petition be kept in every settlement, or shall an independent scribe review complaints against the new law?"
    ("Distribute copies to every town" "Local and cross-border trust; community record." "No single archive will be able to hide what was asked again." "The petition survives in distributed copies held by the settlements." 10 3 5 5 4)
    ("Create an independent review" "Tools, strong public trust and a shared appeals process." "Let a frightened person challenge an order without first trusting its writer." "An independent scribe will hear complaints about the Covenant." 5 6 4 6 4))))

(defvar +dungeon-sites+)
(defparameter +regional-chapter-aftermath+
  '((:moonpetal-marches "The miller's children came with pruning shears. I wasn't sure they'd return." "We can disagree about the trees and still share the water.")
    (:amber-steppe "The caravan families finally stopped receiving collection notices." "Two keepers are harder to bribe than one. Let's see if the crossing stays honest.")
    (:whitepine-crown "A stranger arrived after dark. We had a bed ready." "The first thing I engraved was the names the old watch had lost.")
    (:lotus-fen "Nobody asked me for the passenger names after the tally went up." "One family brought me a page yesterday. They were ready.")
    (:golden-basin "The workers showed up to the first meeting with flour on their sleeves." "I weighed the first basket while the children watched. Nothing was hidden.")
    (:ironwood-reach "The apprentice who never spoke above a whisper signed her first tool." "The miller's order came with the makers' names written on it.")
    (:jade-coast "The captain asked whether the harbor would remember her next winter. I said yes." "Two other crews came to read the order. They had the same story.")
    (:sable-reach "A family left a cup of tea at the memorial. No census clerk followed them." "The first traveler without a registration passed the gate without being turned away.")
    (:crownlands "A copy reached my old teacher. I think he cried when he read the signatures." "A complaint was submitted yesterday. This time it received a reply.")))
(defun regional-chapter-aftermath-line (c choice)
  (nth (if (eq choice :a) 1 2) (assoc (first c) +regional-chapter-aftermath+)))
(defparameter +regional-chapter-main+ '(:jade-coast :sable-reach :crownlands))
(defun regional-chapter (id) (assoc id +regional-chapters+))
(defun regional-chapter-key (c key) (list :regional-chapter (first c) key))
(defun regional-chapter-state (w c key) (world-flag w (regional-chapter-key c key)))
(defun regional-chapter-set (w c key value) (world-set-flag w (regional-chapter-key c key) value))
(defun regional-chapter-done-p (w c) (regional-chapter-state w c :decision))
(defun regional-chapter-active (w)
  (and (campaign-p w) (world-flag w :campaign-briefed) (world-flag w :campaign-light-restored)
       (not (dungeon-active-p w)) (regional-chapter (campaign-atlas-region-id w))))
(defun regional-chapter-sponsor (c) (campaign-atlas-npc-id (first c) (third c)))
(defun regional-chapter-witness (c) (campaign-atlas-npc-id (first c) (fourth c)))
(defun regional-chapter-options (c) (subseq c 13 15))
(defun regional-chapter-ready-p (w c)
  (and (regional-chapter-state w c :started) (regional-chapter-state w c :interview)
       (regional-chapter-state w c :evidence) (not (regional-chapter-done-p w c))))
(defun regional-chapter-option (c choice)
  (nth (if (eq choice :a) 0 1) (regional-chapter-options c)))
(defun campaign-council-ready-p (w)
  (and (campaign-witness-ready-p w)
       (or (not (world-flag w :campaign-extended-v1))
           (every (lambda (id) (regional-chapter-done-p w (regional-chapter id))) +regional-chapter-main+))))
(defun regional-chapter-alternative (w c)
  (cond ((world-flag w (list :regional-recovery (first c) :restored)) :refuge)
        ((let ((d (find (first c) +dungeon-sites+ :key #'second)))
           (and d (dungeon-state w d :treasure))) :reliquary)))
(defun regional-chapter-effect (w fx)
  (let* ((kind (second fx)) (c (regional-chapter (third fx))))
    (unless (and c (eq c (regional-chapter-active w))) (return-from regional-chapter-effect w))
    (case kind
      (:start (if (regional-chapter-state w c :started) w
                  (campaign-log (regional-chapter-set w c :started t)
                                (format nil "Opened inquiry: ~A." (second c)))))
      (:interview (if (or (not (regional-chapter-state w c :started)) (regional-chapter-state w c :interview)) w
                      (regional-chapter-set w c :interview t)))
      (otherwise w))))
(defun regional-chapter-dialogue (w nid)
  "Append personal conversations without taking over the original regional
   request or preventing the existing dialogue system's other options."
  (let* ((c (regional-chapter-active w)) (info (and c (campaign-atlas-npc-info w nid)))
         (name (first info)) (done (and c (regional-chapter-done-p w c))))
    (unless info (return-from regional-chapter-dialogue (values nil nil)))
    (cond
      ((eq nid (regional-chapter-sponsor c))
       (cond (done (values (list (list name (fourth (regional-chapter-option c done)))) nil))
             ((not (regional-chapter-state w c :started))
              (values (list (list name (nth 9 c))) (list (list :regional-chapter :start (first c)))))
             ((regional-chapter-ready-p w c)
              (values (list (list name (nth 12 c))) nil))
             (t (values (list (list name (if (regional-chapter-state w c :interview)
                                       (format nil "You can check ~A, or bring back a trusted record through the refuge or reliquary." (fifth c))
                                       (format nil "Talk with ~A. They were there when the old record was lost."
                                               (first (campaign-atlas-npc-info w (regional-chapter-witness c))))))) nil))))
      ((eq nid (regional-chapter-witness c))
       (cond (done (values (list (list name (regional-chapter-aftermath-line c done))) nil))
             ((and (regional-chapter-state w c :started) (not (regional-chapter-state w c :interview)))
              (values (list (list name (nth 10 c))) (list (list :regional-chapter :interview (first c)))))
             ((regional-chapter-state w c :interview)
              (values (list (list name (if (regional-chapter-state w c :evidence)
                                          "You have the evidence. Tell them what you found." (nth 10 c)))) nil))))
      (t (values nil nil)))))
(defun regional-chapter-point (w c)
  (or (regional-chapter-state w c :point) (sixth c)))
(defun regional-chapter-targets (w c)
  (remove-if-not (lambda (e) (eq (entity-prop e :regional-chapter) (first c))) (world-entity-list w)))
(defun regional-chapter-prepare (g c)
  (let* ((w (game-world g)) (point (sixth c)))
    (unless (regional-chapter-state w c :point)
      (let ((found (regional-recovery-point g (first point) (second point))))
        (when found (setf w (regional-chapter-set w c :point found)))))
    (setf point (regional-chapter-point w c))
    (when (and (regional-chapter-state w c :point) (not (regional-chapter-state w c :spawned))
               (< (xz-distance (player-pos (game-player g)) (v3 (first point) 0f0 (second point))) 55f0))
      (destructuring-bind (x z) point
        (case (seventh c)
          (:light (setf w (world-add w :lantern (terrain-point (game-terrain g) x (+ z 2f0))
                               :regional-chapter (first c))))
          (:battle
           (loop for kind in (adventure-region-foes (first c)) for off in '(-4f0 4f0) do
             (setf w (apply-effects (game-registry g) w
                       (list (foe-spawn-effect (game-registry g) kind (+ x off) (+ z 3f0) (world-clock w)
                                               :regional-chapter (first c))))))))
        (setf w (regional-chapter-set w c :spawned t))))
    (if (eq w (game-world g)) g (game-with g :world w))))
(defun regional-chapter-evidence (w c how)
  (if (regional-chapter-state w c :evidence) w
      (campaign-log (regional-chapter-set w c :evidence how)
                    (format nil "~A: ~A" (second c)
                            (if (and (eq (seventh c) :relief) (not (eq how :site)))
                                "The recovered copy contains the ration slips that reserved food for absent officials while workers' households were uncounted."
                                (nth 11 c))) (eighth c))))
(defun regional-chapter-tick (g)
  (let* ((w (game-world g)) (c (regional-chapter-active w)))
    (unless (and c (regional-chapter-state w c :started) (regional-chapter-state w c :interview)
                 (not (regional-chapter-state w c :evidence)) (eq (game-mode g) :explore)
                 (not (side-trip-p g)))
      (return-from regional-chapter-tick g))
    (let ((alternate (regional-chapter-alternative w c)))
      (if alternate
          (let ((next (regional-chapter-evidence w c alternate)))
            ;; A restored refuge or recovered archive supplies a trusted copy.
            ;; Unneeded spawned hostiles are not removed from the living world.
            (game-request (game-say (game-with g :world next)
               (format nil "~A: ~A Return to the witness." (second c)
                       (if (eq alternate :refuge) "The recovered refuge's keepers brought you the missing copy."
                           "The reliquary contains a copy of the original account.")) 6f0) '(:save :auto)))
          (regional-chapter-prepare g c)))))
(defun regional-chapter-site-near (g &optional (radius 3.5f0))
  (let* ((w (game-world g)) (c (regional-chapter-active w)) (p (and c (regional-chapter-point w c))))
    (and c (regional-chapter-state w c :interview) (not (regional-chapter-state w c :evidence))
         (regional-chapter-state w c :spawned) (not (side-trip-p g))
         (< (xz-distance (player-pos (game-player g)) (v3 (first p) 0f0 (second p))) radius)
         c)))
(defun regional-chapter-proof-ready-p (w c)
  (and (regional-chapter-state w c :spawned)
       (case (seventh c)
         (:search t)
         (:light (some (lambda (e) (and (eq (entity-kind e) :lantern) (entity-prop e :lit))) (regional-chapter-targets w c)))
         (:battle (notany #'foe-alive-p (regional-chapter-targets w c)))
         (:relief (>= (hero-rice (world-hero w)) 2)))))
(defun regional-chapter-prompt (g)
  (let ((c (regional-chapter-site-near g)) (w (game-world g)))
    (when c (if (regional-chapter-proof-ready-p w c)
                (if (eq (seventh c) :relief) "Share 2 rice and read the ration slips" (format nil "Examine ~A" (fifth c)))
                (case (seventh c) (:light "Restore the record's signal lamp") (:battle "Clear the ink creatures guarding the record")
                  (:relief "Bring 2 rice balls to the basket"))))))
(defun regional-chapter-interact (g)
  (let* ((w (game-world g)) (c (regional-chapter-site-near g)))
    (unless c (return-from regional-chapter-interact g))
    (if (not (regional-chapter-proof-ready-p w c)) (game-say g (regional-chapter-prompt g) 4f0)
        (let* ((w (if (eq (seventh c) :relief) (world-hero-update w (lambda (h) (hero-with h :rice (- (hero-rice h) 2)))) w))
               (w (regional-chapter-evidence w c :site)))
          (game-request (game-say (game-with g :world w) (nth 11 c) 8f0) '(:save :auto))))))
(defun regional-chapter-choice-rows (g)
  (let* ((w (game-world g)) (c (regional-chapter-active w)) (nid (getf (game-scene g) :npc)))
    (when (and c (eq nid (regional-chapter-sponsor c)) (regional-chapter-ready-p w c))
      (loop for option in (regional-chapter-options c) for action in '(:regional-chapter-a :regional-chapter-b)
            collect (list action (first option) (second option) t)))))
(defun regional-chapter-choice-select (g action)
  (unless (find action (regional-chapter-choice-rows g) :key #'first)
    (return-from regional-chapter-choice-select nil))
  (let* ((w (game-world g)) (c (regional-chapter-active w))
         (choice (if (eq action :regional-chapter-a) :a :b)) (option (regional-chapter-option c choice))
         (town (eighth c)) (other (ninth c)))
    (destructuring-bind (label hint response consequence food tools trust other-trust accord) option
      (declare (ignore hint))
      (setf w (regional-chapter-set w c :decision choice)
            w (regional-chapter-set w c :consequence consequence)
            w (change-reputation (change-reputation w town trust) other other-trust)
            w (if (civic-closed-p w town) w (civic-adjust-food w town food))
            w (if (civic-closed-p w town) w
                  (civic-update w town (lambda (ledger)
                    (setf (getf ledger :tools) (max (getf ledger :tools) (min 120 (+ tools (getf ledger :tools))))) ledger)))
            w (world-set-flag w (list :social-accord town) (min 24 (+ accord (social-accord w town))))
            w (world-hero-update w (lambda (h) (hero-with h :mon (+ 12 (hero-mon h)) :praise (1+ (hero-praise h)))))
            w (campaign-log w consequence town))
      (let ((next (social-response g w response)))
        (game-request (game-with next :scene
                        (list* :chapter-receipt (list :choice label :consequence consequence)
                               (game-scene next))) '(:save :auto))))))
(defun regional-chapter-quest-id (c)
  (intern (format nil "CHAPTER-~A" (symbol-name (first c))) :keyword))
(defun regional-chapter-npc-point (w nid)
  (let ((e (find nid (world-of-kind w :frontier-folk) :key (lambda (e) (entity-prop e :npc)))))
    (if e (let ((p (entity-pos e))) (list (v3-x p) (v3-z p))) '(0f0 8f0))))
(defun regional-chapter-quest-list (g)
  (let ((w (game-world g)))
    (when (campaign-open-p w (game-solved g))
      (loop for c in +regional-chapters+
            for id = (first c)
            for main = (and (world-flag w :campaign-extended-v1) (member id +regional-chapter-main+))
            for here = (eq id (campaign-atlas-region-id w))
            for done = (regional-chapter-done-p w c)
            collect
            (multiple-value-bind (desc point)
                (cond (done (values (regional-chapter-state w c :consequence) nil))
                      ((not here) (values (format nil "Travel to ~A to continue the inquiry." (campaign-atlas-title id)) '(0f0 8f0)))
                      ((not (regional-chapter-state w c :started))
                       (values "Speak to the local road, trade or mill keeper." (regional-chapter-npc-point w (regional-chapter-sponsor c))))
                      ((not (regional-chapter-state w c :interview))
                       (values "Interview the second witness to find the original record." (regional-chapter-npc-point w (regional-chapter-witness c))))
                      ((not (regional-chapter-state w c :evidence))
                       (values (format nil "Investigate ~A. ~A; a restored refuge or recovered reliquary also yields a trusted copy."
                                       (fifth c) (case (seventh c) (:search "Read the record") (:light "Light the lamp") (:battle "Clear the ink creatures") (:relief "Share two rice balls")))
                               (regional-chapter-point w c)))
                      (t (values "Return to the keeper. Choose how the evidence will be used." (regional-chapter-npc-point w (regional-chapter-sponsor c)))))
              (cons (make-quest :id (regional-chapter-quest-id c) :title (second c) :text desc :at point :side (not main)) (not (null done))))))))
(defvar *regional-chapter-batch-cache* (make-hash-table :test #'eq :weakness :key))
(defun regional-chapter-batches (g)
  (let* ((c (regional-chapter-site-near g 85f0)) (terrain (game-terrain g)))
    (when c
      (let* ((point (regional-chapter-point (game-world g) c)) (x (first point)) (z (second point))
             (key (list (first c) point)) (old (gethash terrain *regional-chapter-batch-cache*)))
        (when (equal (car old) key) (return-from regional-chapter-batches (cdr old)))
        (let* ((h (terrain-height terrain x z)) (gold (rgb .8 .62 .33)) (stone (rgb .57 .54 .48))
               (parts (list (dungeon-box x (+ h .19f0) z .75f0 .19f0 .6f0 stone)
                            (dungeon-box x (+ h .65f0) z .56f0 .4f0 .35f0 stone)
                            (dungeon-box x (+ h 1.09f0) z .68f0 .09f0 .43f0 gold)
                            (dungeon-box x (+ h 1.21f0) z .50f0 .04f0 .32f0 (rgb .91 .82 .59) 0f0 :paper)
                            (dungeon-box x (+ h 1.26f0) z .33f0 .02f0 .03f0 (rgb .28 .20 .24))
                            (dungeon-box x (+ h 1.26f0) (+ z .15f0) .25f0 .02f0 .03f0 (rgb .28 .20 .24))))
               (batches (model-parts->batches key (game-meshes g) parts :surfaces (game-surfaces g) :outline 1f0)))
          (setf (gethash terrain *regional-chapter-batch-cache*) (cons key batches)) batches)))))
(defun regional-chapter-epilogue (w)
  (let ((pages (loop for c in +regional-chapters+ when (regional-chapter-done-p w c)
                     collect (regional-chapter-state w c :consequence))))
    (when pages
      (cons "The Roads After the Moon" (cons "The Covenant is not only the words of a council. These were the choices made in the settlements." pages)))))

(defparameter +campaign-primary-towns+ '(:petalbrook :whitepine :sunreed :lotus-landing))
(defun campaign-p (w) (world-flag w :campaign-v1))
(defun campaign-arc (id) (assoc id +campaign-arcs+))
(defun campaign-region (arc) (second arc))
(defun campaign-contact-role (arc) (third arc))
(defun campaign-task (arc) (fourth arc))
(defun campaign-coordinates (arc) (fifth arc))
(defun campaign-hue (arc) (sixth arc))
(defun campaign-title (arc) (seventh arc))
(defun campaign-opening-line (arc) (eighth arc))
(defun campaign-return-line (arc) (ninth arc))
(defun campaign-task-line (arc) (tenth arc))
(defun campaign-arc-state (w id) (world-flag w (list :campaign-arc id) :unheard))
(defun campaign-arc-choice (w id) (world-flag w (list :campaign-choice id)))
(defun campaign-witnesses (w) (count-if (lambda (id) (eq (campaign-arc-state w id) :complete)) +campaign-primary-towns+))
(defun campaign-witness-ready-p (w) (>= (campaign-witnesses w) (length +campaign-primary-towns+)))
(defun campaign-encounter-id (id) (intern (format nil "CAMPAIGN-~A" (symbol-name id)) :keyword))
(defun campaign-contact (w id)
  "Prefer the authored founder. If the living world loses that person, a
   surviving neighbor inherits the testimony rather than breaking the quest."
  (let* ((arc (campaign-arc id))
         (preferred (village-npc-id id (campaign-contact-role arc)))
         (residents (remove-if-not
                     (lambda (e) (and (eq id (npc-village-id (entity-prop e :npc)))
                                      (civic-resident-present-p w e)
                                      (not (member (entity-prop e :life-status) '(:dead :departed)))))
                     (world-of-kind w :frontier-folk))))
    (or (find preferred residents :key (lambda (e) (entity-prop e :npc)))
        (first residents))))
(defun campaign-contact-id (w id)
  (let ((e (campaign-contact w id))) (and e (entity-prop e :npc))))
(defun campaign-contact-point (w id)
  (let ((e (campaign-contact w id)) (v (village-by-id id)))
    (if e (let ((p (entity-pos e))) (list (v3-x p) (v3-z p))) (list (third v) (fourth v)))))
(defun campaign-contact-arc (w nid)
  (and nid (find-if (lambda (arc)
             (or (eq nid (campaign-contact-id w (first arc)))
                 (and (eq (campaign-region arc) (campaign-atlas-region-id w))
                      (eq nid (campaign-atlas-npc-id (campaign-region arc) 0)))))
           +campaign-arcs+)))
(defun campaign-witness-name (w nid)
  (or (first (campaign-atlas-npc-info w nid))
      (resident-name (resident-of nid)) "Keeper"))
(defun campaign-remote-contact-point (w arc)
  (let ((e (find (campaign-atlas-npc-id (campaign-region arc) 0) (world-of-kind w :frontier-folk)
                 :key (lambda (e) (entity-prop e :npc)))))
    (if e (list (v3-x (entity-pos e)) (v3-z (entity-pos e))) '(-6f0 5f0))))
(defun campaign-open-p (w solved)
  (and (campaign-p w) (world-flag w :campaign-briefed) (member :lantern-court solved)))
(defun campaign-color (w id &optional complete)
  (let* ((arc (campaign-arc id)) (v (village-by-id id))
         (region (campaign-region arc))
         (remote (eq (campaign-atlas-region-id w) region))
         (site (if remote (or (campaign-coordinates arc) '(0f0 0f0)) (list (third v) (fourth v)))))
    (setf w (campaign-restore-color w (if remote region :quoted-valley)
                                  (first site) (second site) (if remote 22f0 35f0)))
    (when complete
      (if remote
          (setf w (campaign-restore-color w region 0f0 0f0 2600f0 :complete t))
          (let* ((snapshots (world-flag w :campaign-atlas-snapshots))
                 (saved (cdr (assoc region snapshots))))
            (when saved
              (let ((copy (copy-list saved)))
                (setf (getf copy :zones) (cons (v4 0f0 (world-time w) 0f0 2600f0) (getf saved :zones))
                      w (world-set-flag w :campaign-atlas-snapshots
                                        (acons region copy (remove region snapshots :key #'car)))
                      w (world-set-flag w (list :campaign-color region) :complete)))))))
    w))
(defun campaign-supplies (w)
  (world-hero-update w (lambda (h) (hero-with h :hp (hero-max-hp h)
       :ink (float (hero-max-ink h) 1f0) :rice (max 2 (hero-rice h)) :pots (max 2 (hero-pots h))))))
(defun campaign-log (w text &optional town)
  (let ((w (chronicle-add w text)))
    (if town (history-player-record w town :campaign text) w)))
(defun campaign-accept (w id)
  (unless (and (campaign-p w) (eq (campaign-arc-state w id) :unheard)) (return-from campaign-accept w))
  (let* ((arc (campaign-arc id))
         (w (world-set-flag w (list :campaign-arc id) :accepted)))
    (campaign-log (world-note w (format nil "Quest started: ~A" (campaign-title arc)))
                  (format nil "Accepted ~A's request." (second (village-by-id id))) id)))
(defun campaign-ensure-task (w arc)
  (let* ((id (first arc)) (site (campaign-coordinates arc)))
    (unless (and (eq (campaign-arc-state w id) :accepted)
                 (eq (campaign-region arc) (campaign-atlas-region-id w))
                 site (not (world-flag w (list :campaign-task-spawned id))))
      (return-from campaign-ensure-task w))
    (case (campaign-task arc)
      ((:bloom :light)
       (loop for (dx dz) in '((-3f0 -2f0) (4f0 1.5f0) (1f0 5f0))
             do (setf w (world-add w (if (eq (campaign-task arc) :bloom) :sprout :lantern)
                                (v3 (+ (first site) dx) 0f0 (+ (second site) dz)) :campaign-object id))))
      (:battle
       (setf w (world-add w :arena (v3 (first site) 0f0 (second site))
                      :encounter (campaign-encounter-id id) :state :idle :wave 0 :radius 10f0)
             w (world-set-flag w (list :campaign-active id) t))))
    (world-set-flag w (list :campaign-task-spawned id) t)))
(defun campaign-objective-ready-p (w arc)
  (let ((id (first arc)))
    (or (world-flag w (list :campaign-ready id))
      (case (campaign-task arc)
      (:supplies (>= (hero-rice (world-hero w)) 2))
      (:battle (world-flag w (list :cleared (campaign-encounter-id id))))
      ((:bloom :light)
       (let* ((items (remove-if-not (lambda (e) (eq id (entity-prop e :campaign-object))) (world-of-kind w (if (eq (campaign-task arc) :bloom) :sprout :lantern))))
              (prop (if (eq (campaign-task arc) :bloom) :bloom :lit)))
         (and (= (length items) 3) (every (lambda (e) (entity-prop e prop)) items))))))))

(defun campaign-complete-arc (w id choice)
  (let ((arc (campaign-arc id)))
    (unless (and arc (eq (campaign-arc-state w id) :accepted) (campaign-objective-ready-p w arc)
                 (member choice '(:public :protect :families :companies :local :trade)))
      (return-from campaign-complete-arc w))
    (let* ((valid (case id (:goldgrain (member choice '(:families :companies))) (:ironvale (member choice '(:local :trade)))
                                  (otherwise (member choice '(:public :protect)))))
           (rival (social-rival id)))
      (unless valid (return-from campaign-complete-arc w))
      (setf w (case id
                (:goldgrain
                 (let ((w (world-hero-update w (lambda (h) (hero-with h :rice (- (hero-rice h) 2))))))
                   (if (eq choice :families)
                       (civic-adjust-food (change-reputation w id 8) id 12)
                       (military-update (change-reputation (change-reputation w id 5) rival -4) id
                                        (lambda (s) (incf (getf s :weapons) 2) s)))))
                (:ironvale
                 (if (eq choice :local)
                     (civic-update (change-reputation w id 9) id (lambda (s) (incf (getf s :tools) 8) s))
                     (civic-update (change-reputation (change-reputation w id 5) :goldgrain 9)
                                   :goldgrain (lambda (s) (incf (getf s :tools) 8) s))))
                (otherwise
                 (if (eq choice :public)
                     (change-reputation (change-reputation w id 9) rival 6)
                     (change-reputation (change-reputation w id 12) rival 1)))))
      (setf w (world-set-flag (world-set-flag w (list :campaign-choice id) choice) (list :campaign-arc id) :complete)
            w (campaign-color w id t)
            w (world-hero-update w (lambda (h) (hero-with h :mon (+ (hero-mon h) (if (eq id :goldgrain) 0 8))
                                           :praise (+ (hero-praise h) 2)))))
      (when (member id +campaign-primary-towns+)
        (setf w (campaign-supplies (magic-promote w (min 4 (+ 2 (floor (campaign-witnesses w) 2)))))))
      (campaign-log (world-note w (format nil "Quest complete: ~A" (campaign-title arc)))
                    (format nil "~A completed. The record remembers ~A." (campaign-title arc) choice) id))))

(defun campaign-charter (w choice)
  (unless (and (campaign-council-ready-p w) (not (world-flag w :campaign-charter)) (member choice '(:open :regulated :local)))
    (return-from campaign-charter w))
  (let ((w (world-set-flag w :campaign-charter choice)))
    (dolist (v +frontier-villages+)
      (let* ((id (first v)) (law (case choice
                                  (:open :all)
                                  (:regulated :natural)
                                  (:local (if (eq (village-culture id) :animal) :natural :forbidden)))))
        (setf w (world-set-flag w (list :campaign-weaving-law id) law))
        (when (not (eq law :forbidden))
          (setf w (school-suspicion-set w id 0)))
        (setf w (change-reputation w id (case choice (:open (if (eq (village-culture id) :human) -4 12))
                                                       (:regulated 6) (:local 3))))))
    (dolist (f +border-fronts+)
      (let* ((id (first f)) (b (copy-list (border-state w id))))
        (setf (getf b :phase) :truce
              (getf b :truce) (case choice (:open 18) (:regulated 12) (:local 4))
              (getf b :tension) (max 0 (- (getf b :tension) (case choice (:open 24) (:regulated 20) (:local 8)))))
        (setf w (border-write w id b))))
    (setf w (world-set-flag (world-set-flag w :campaign-council t) :war-allegiance :neutral)
          w (campaign-supplies (magic-promote w 4))
          w (world-add w :arena (v3 23f0 0f0 43f0) :encounter :campaign-redactor :state :idle :wave 0 :radius 10f0))
    (campaign-log (world-note w "The Witness Council has agreed on a charter. Bell Court is open.")
                  (format nil "The council adopted the ~A charter. The companies stood down." choice) :petalbrook)))

(defun campaign-effect (w fx)
  (case (second fx)
    (:brief (if (world-flag w :campaign-briefed) w
               (campaign-log (world-set-flag (world-set-flag w :campaign-briefed t) :met-bunbuku t)
                             "Bunbuku entrusted Poko with the four missing witnesses.")))
    (:accept (campaign-accept w (third fx)))
    (otherwise w)))

(defun campaign-registry (registry)
  "Apply stable definitions on startup and load. Base encounters retain their
   old behavior outside campaign; the campaign's Kakko den adds a causal gate."
  (let ((r (funcall (add-effect :regional-chapter #'regional-chapter-effect)
                    (funcall (add-effect :adventure #'adventure-effect)
                    (funcall (add-effect :campaign #'campaign-effect) registry)))))
    (dolist (id '(:whitepine :sunreed :ironvale))
      (let* ((arc (campaign-arc id)) (p (campaign-coordinates arc)))
        (setf r (funcall (add-encounter :id (campaign-encounter-id id) :title (campaign-title arc) :pos (v3 (first p) 0f0 (second p))
                     :radius 10f0 :requires-flags (list (list :campaign-active id)) :mon 14 :praise 1 :heal 3
                     :waves (case id
                              (:whitepine '(((:glass-wisp . 2) (:imp . 1)) ((:hollow-astronomer . 1))))
                              (:sunreed '(((:dash . 1) (:spitter . 2)) ((:red-sentinel . 1))))
                              (:ironvale '(((:shell . 1) (:imp . 2)) ((:paper-mantis . 1) (:glass-wisp . 1)))))) r))))
    (setf r (funcall (add-encounter :id :campaign-redactor :title "The Redactor of the First Covenant" :pos (v3 23f0 0f0 43f0)
                      :radius 10f0 :requires-flags '(:campaign-council) :mon 30 :praise 3 :heal 8
                      :waves '(((:paper-mantis . 2) (:lantern-moth . 1)) ((:redactor . 1)))
                      :intro :campaign-redactor-intro :clear :campaign-redactor-clear) r))
    (let ((old (registry-encounter r :kakko-den)))
      (when old (setf r (registry-with r :encounters
                        (upsert-by-id (registry-encounters r)
                          (encounter-with old :requires-flags '(:ring-freed :campaign-final-ready)
                                         :intro :campaign-kakko-intro :clear nil) #'encounter-id)))))
    (dolist (story '((:campaign-opening "The Unfinished Covenant"
          "Before the first morning, the Moon Scribe wrote the Hollow as a single sentence. A small closing ring held every hill, stream and sleeping thing together."
          "The ring vanished. From the unfinished bracket crawled Yamata-no-Kakko, a serpent with eight mouths. Ink ran through the land: lanterns dimmed, trees forgot spring, and the world's pigments went away."
          "Poko wakes with a scroll, a gourd and a belly drum. Cho, an ink-moth who lives in the margins, believes they can make a difference. Find Bunbuku, the old teapot by the first stone circle."
          "The settlements still live, work and quarrel beneath the ink. The Scribes amend clauses; the Weavers shape fields. Their dispute and the lost witnesses are part of a deeper history. Restore the colors by writing magic, healing trees, and repairing the shrines. The roads are yours to take.")
          (:campaign-redactor-intro "The Bell Without Names"
          "The Bell Court's empty witness marks tremble. The Redactor unfolds the command burned into its mask: remove dangerous errors. It has mistaken living names for errors.")
          (:campaign-redactor-clear "What the Ink Remembered"
          "The mask cracks. Beneath it, the names appear on the page. The Redactor did not invent its order. It carried out a frightened ruler's command, and the Covenant failed to stop it."
          "Cho gathers the restored pigments. 'The names can be read again. But the world is still unfinished. Bunbuku knows why the last parenthesis was kept away.'")
          (:campaign-kakko-intro "The Eight Questions"
          "Eight mouths rise from the unfinished sentence. Each is a question that the old world refused to answer. Wear them down until they gape, then close each with SEAL. Closing a sentence need not silence a person.")
          (:campaign-ending-open "The Open Covenant"
          "The last mouth closes. Poko places the final parenthesis in the sky. Rain catches the colors of the valley one by one."
          "The new covenant permits fields and clauses under the same duty of care. In some human halls the debate is bitter; in Lotus Landing, apprentices unroll their family looms in daylight. The truce buys time, not unanimity."
          "Cho turns a page instead of closing the book. The people have a future they can write for themselves.")
          (:campaign-ending-regulated "A Covenant of Care"
          "The eighth mouth closes. The sky carries the completed sentence and all the names that the Redactor tried to erase."
          "The council permits borrowed natural fields, but reserves invented arcane fields for future debate. The Weavers have not won everything they hoped for. The Scribes have accepted that the law can change."
          "Merchants and couriers share the repaired roads. Cho waits to see what Poko will write next.")
          (:campaign-ending-local "Six Hearths, One Moon"
          "Poko returns the final parenthesis. Color reaches the water, trees and winter stones. The world no longer mistakes a living name for an error."
          "The settlements keep different rules and fragile truces. Animal councils make room for natural fields while human wardens continue their restrictions. Families can travel without giving up their memories."
          "The argument is not over. Neither is life. Cho settles against the scroll and watches the lights come on.")))
      (setf r (funcall (apply #'add-story story) r))) r))

(defun campaign-start (g &optional (difficulty :normal))
  (let* ((g (living-world-start g difficulty))
         (w (progression-initialize (world-set-flag (world-set-flag (game-world g) :campaign-v1 t) :campaign-extended-v1 t) :fresh t))
         (w (world-with w :zones nil))
         (w (if (serpent-p w) (world-set-flag (change-reputation (change-reputation w :lotus-landing 12) :sunreed -6)
                                              :race-origin :reed-exile) w))
         ;; The legacy Bell witness remains available in older sandbox saves.
         ;; Remove its competing arena only in this authored campaign.
         (w (reduce (lambda (w e) (if (member (entity-prop e :encounter) (cons :witness-redactor (cons :campaign-redactor (mapcar (lambda (a) (campaign-encounter-id (first a))) +campaign-arcs+)))) (world-remove w (entity-id e)) w))
                    (world-of-kind w :arena) :initial-value w)))
    (open-story (game-with g :world w :registry (campaign-registry (game-registry g))) :campaign-opening)))

(defun campaign-talk (w solved nid)
  "Dialogue agent invokes this before generic social dialogue. Effects are
   pure records committed by the ordinary conversation system."
  (unless (campaign-p w) (return-from campaign-talk (values nil nil nil nil)))
  (cond
    ((eq nid :bunbuku)
     (cond ((not (world-flag w :campaign-briefed))
            (values t (list (list "Bunbuku" "I found a torn courier ledger. Four town seals, and every witness's name scratched away. I think somebody tried to make a terrible command look like a natural disaster.")
                            (list "Cho" "First, restore the Lantern Court. Then we can travel safely. Find the four keepers in any order: Petalbrook, Whitepine, Sunreed and Lotus Landing. The people at Jade Coast, Sable Reach and Crownlands also hold testimony the Council must hear.")
                            (list "Bunbuku" (if (serpent-p w) "Reed-born, aren't you? Some elders will recognize your family's history. No one can tell you that your birth is a mistake." "You don't owe me a prophecy. Just listen to the people who live under this moon.")))
                    '((:campaign :brief)) nil))
           ((and (world-flag w (list :cleared :campaign-redactor)) (member :moon-pool solved) (not (world-flag w :ring-freed)))
            (values t '(("Bunbuku" "The Scribe did not lose the closing ring. The Scribe entrusted it to me, and I swallowed it. A teapot is the one shape no sentence ever notices. The Regent blamed the Weavers, and I let him. I am sorry.")
                        ("Poko" "Then let's finish it without erasing anybody.")
                        ("Bunbuku" "Stand close and strike your drum. Perhaps it will shake the mark loose.")) nil t))
           ((world-flag w :campaign-finished)
            (values t '(("Bunbuku" "The sky looks different today. Come and talk over tea. You have more life left to live than any quest can measure.")) nil t))
           (t (values nil nil nil nil))))
    ((not (campaign-open-p w solved)) (adventure-talk w nid))
    (t (let* ((arc (campaign-contact-arc w nid)) (id (and arc (first arc)))
              (name (and arc (campaign-witness-name w nid))) (state (and arc (campaign-arc-state w id))))
         (cond
           ((and (eq id :petalbrook) (not (campaign-atlas-remote-p w)) (campaign-council-ready-p w) (not (world-flag w :campaign-charter)))
            (values t (append (list (list name "The four original witnesses have sent their pages. They know that the Redactor's command was wrong. They disagree about what law should replace it."))
                              (loop for region in +regional-chapter-main+
                                    for chapter = (regional-chapter region)
                                    when (regional-chapter-done-p w chapter)
                                      collect (list name (regional-chapter-state w chapter :consequence)))
                              (list (list "Cho" "Choose openly. The villages will change their rules and the border companies' truce will reflect your decision."))) nil t))
           ((eq state :unheard) (values t (list (list name (campaign-opening-line arc))) (list (list :campaign :accept id)) t))
           ((eq state :accepted)
            (values t (list (list name (if (campaign-objective-ready-p w arc) (campaign-return-line arc) (campaign-task-line arc)))) nil t))
           ((eq state :complete)
            (values t (list (list name (case (campaign-arc-choice w id)
                       (:public "I keep the public copy of our record by the door. A stranger stopped to read it yesterday.")
                       (:protect "The families have the protected copy. They decide when their names are ready to be spoken.")
                       (:families "The mill workers brought their children to the table this morning.")
                       (:companies "The ration clerk sent word that the watch received food.")
                       (:local "We reopened the old forge with those tools.")
                       (:trade "Goldgrain sent a repaired millstone and a note of thanks.")))) nil t))
           (t (adventure-talk w nid)))))))

(defun campaign-choice-rows (g)
  (or (regional-chapter-choice-rows g)
  (let* ((w (game-world g)) (nid (getf (game-scene g) :npc)) (arc (and (campaign-p w) (campaign-contact-arc w nid))) (id (and arc (first arc))))
    (when arc
      (cond
        ((and (eq id :petalbrook) (not (campaign-atlas-remote-p w)) (campaign-council-ready-p w) (not (world-flag w :campaign-charter)))
         '((:campaign-open "Equal schools" "Legalize fieldcraft; stronger animal trust, cautious human backlash, longer truce." t)
           (:campaign-regulated "A shared safety charter" "Permit natural fields; restrict manifested arcane fields, improve both villages' trust." t)
           (:campaign-local "Local self-rule" "Let local traditions set field law; shorter armistice, separate customs." t)))
        ((and (eq (campaign-arc-state w id) :accepted) (campaign-objective-ready-p w arc))
         (case id
           (:goldgrain '((:campaign-families "Feed the mill families" "Spend 2 rice; food in the granary and local trust." t)
                         (:campaign-companies "Feed the border company" "Spend 2 rice; equipment and loyalty, the other side loses trust." t)))
           (:ironvale '((:campaign-local "Repair Ironvale's forge" "8 tools to the local economy; greater local trust." t)
                        (:campaign-trade "Send tools to Goldgrain" "8 tools to their mill; trust grows across the border." t)))
           (otherwise '((:campaign-public "Publish the record" "Give both villages the evidence, increase cross-border trust." t)
                        (:campaign-protect "Let the families decide" "Protect the names while preserving the account, stronger local trust." t))))))))))

(defun campaign-choice-select (g action)
  (when (member action '(:regional-chapter-a :regional-chapter-b))
    (return-from campaign-choice-select (regional-chapter-choice-select g action)))
  (let* ((w (game-world g)) (nid (getf (game-scene g) :npc))
         (arc (campaign-contact-arc w nid)) (id (and arc (first arc)))
         (chosen (find action (campaign-choice-rows g) :key #'first)))
    (unless chosen (return-from campaign-choice-select nil))
    (let* ((choice (case action (:campaign-public :public) (:campaign-protect :protect)
                          (:campaign-families :families) (:campaign-companies :companies)
                          (:campaign-local :local) (:campaign-trade :trade) (:campaign-open :open)
                          (:campaign-regulated :regulated)))
           (council (and (eq id :petalbrook) (not (campaign-atlas-remote-p w)) (campaign-council-ready-p w) (not (world-flag w :campaign-charter))))
           (next (if council (campaign-charter w choice) (campaign-complete-arc w id choice))))
      (if (eq next w) (social-response g w "We need to finish what we agreed before deciding.")
          (game-request (social-response g next
              (if council "I have written your charter. We will meet where the bells stand. I cannot promise everyone will agree, but these are our terms."
                  (case choice
                    (:public "I'll put a copy where both roads meet. They should hear the words themselves.")
                    (:protect "I'll carry the names to their families first. Thank you for giving them a choice.")
                    (:families "The food goes to the storehouse. I'll see that the mill families are fed.")
                    (:companies "I'll send the supplies to the watch. They need to eat too.")
                    (:local "Our tools can make a new hearth for our neighbors.")
                    (:trade "Let their mill turn. We can trade the next load fairly."))))
                        '(:save :auto))))))

(defun campaign-arc-objective (w arc)
  (let* ((id (first arc)) (state (campaign-arc-state w id))
         (ready (and (eq state :accepted) (campaign-objective-ready-p w arc)))
         (region (campaign-atlas-region-id w))
         (task-region (campaign-region arc))
         (task (and (eq state :accepted) (not ready) (not (eq (campaign-task arc) :supplies))))
         (contact-region :quoted-valley))
    (cond
      ((eq state :complete) (values "The testimony and your choice are recorded." nil))
      (task
       (if (eq region task-region)
           (values (campaign-task-line arc) (campaign-coordinates arc))
           (values (format nil "Travel by Atlas to ~A. ~A" (campaign-atlas-title task-region) (campaign-task-line arc)) '(0f0 8f0))))
      ((eq region task-region)
       (values (cond (ready "Return to the local witness. Hear the account and decide.")
                     ((eq state :accepted) (campaign-task-line arc))
                     (t "Speak to the local keeper by the road gate."))
               (campaign-remote-contact-point w arc)))
      ((not (eq region contact-region))
       (values "Travel by Atlas to the Quoted Valley and speak to the witness." '(0f0 8f0)))
      (ready (values "Return to the witness. Hear their account and choose in conversation." (campaign-contact-point w id)))
      ((eq state :accepted) (values (campaign-task-line arc) (campaign-contact-point w id)))
      (t (values (format nil "Speak to ~A's ~A." (second (village-by-id id)) (string-downcase (campaign-contact-role arc)))
                 (campaign-contact-point w id))))))
(defun campaign-quest-list (g)
  "Only relevant main beats are shown; all four regional arcs become available
   at the same time. Dynamic NPC markers follow citizens to home or work."
  (let* ((w (game-world g)) (solved (game-solved g)) (rows nil))
    (labels ((row (id title text point done &optional side)
               (when (and (campaign-atlas-remote-p w) (not done) (not (find id +campaign-arcs+ :key (lambda (a) (campaign-encounter-id (first a))))))
                 (setf text (format nil "Return to the Quoted Valley. ~A" text) point (list 0f0 8f0)))
               (push (cons (make-quest :id id :title title :text text :at point :side side) (not (null done))) rows))
             (arc-row (arc)
               (multiple-value-bind (text point) (campaign-arc-objective w arc)
                 (row (campaign-encounter-id (first arc)) (campaign-title arc) text point
                      (eq (campaign-arc-state w (first arc)) :complete)
                      (not (member (first arc) +campaign-primary-towns+))))))
      (row :campaign-brief "Meet Bunbuku" "Leave the stone circle toward the tea pavilion and speak with Bunbuku, the old teapot." '(5f0 3f0) (world-flag w :campaign-briefed))
      (row :campaign-first-light "A Light on the Road" "Restore all three lanterns of the Lantern Court. The brush edits radiance; stand within reach." '(-30f0 18f0) (member :lantern-court solved))
      (when (campaign-open-p w solved)
        (dolist (id +campaign-primary-towns+) (arc-row (campaign-arc id)))
        (when (campaign-council-ready-p w)
          (row :campaign-council "The Four Witnesses" "Return to Petalbrook's keeper. Choose what the Covenant will permit." (campaign-contact-point w :petalbrook) (world-flag w :campaign-charter)))
        (when (world-flag w :campaign-charter)
          (row :campaign-bell "The Bell Without Names" "Enter the Bell Court and overcome the Redactor. The ink ring seals until the fight ends." '(23f0 43f0) (world-flag w '(:cleared :campaign-redactor))))
        (when (world-flag w '(:cleared :campaign-redactor))
          (row :campaign-stones "The Scattered Sentence" "Return the stones to their plinths at the Stone Garden, using directional movement glyphs." '(30f0 20f0) (member :stone-garden solved))
          (when (member :stone-garden solved)
            (row :campaign-pool "The Moon's Memory" "Restore the Moon Pool. Carry light and growth across its water." '(-8f0 -38f0) (member :moon-pool solved)))
          (when (member :moon-pool solved)
            (row :campaign-mark "The Hidden Mark" "Speak to Bunbuku and strike your drum beside him (V) to free the closing parenthesis." '(5f0 3f0) (world-flag w :ring-freed)))
          (when (world-flag w :ring-freed)
            (row :campaign-heart "The Wound in the Sentence" "Restore the two clusters of the Blight Heart; light lanterns, wake sprouts and calm wisps." '(36f0 -40f0) (member :blight-heart solved)))
          (when (and (world-flag w :ring-freed) (member :blight-heart solved))
            (row :campaign-last "The Eight Questions" "Enter Yamata-no-Kakko's den, wear down all eight heads and close their open mouths with SEAL." '(64f0 -60f0) (world-flag w :campaign-finished))))
        (dolist (id '(:goldgrain :ironvale)) (arc-row (campaign-arc id))))
      (append (nreverse rows) (regional-chapter-quest-list g) (adventure-quest-list g) (regional-recovery-quest-list g)))))
(defun campaign-current-quest (g)
  (let* ((rows (campaign-quest-list g)) (tracked (world-flag (game-world g) :campaign-tracked))
         (entry (and tracked (find-if (lambda (r) (and (not (cdr r)) (eq tracked (quest-id (car r))))) rows))))
    (car (or entry (find-if (lambda (r) (and (not (cdr r)) (not (quest-side (car r))))) rows)))))
(defun campaign-tick (g)
  (let ((w (game-world g)) (solved (game-solved g)))
    (unless (and (campaign-p w) (not (side-trip-p g)) (eq (game-mode g) :explore))
      (return-from campaign-tick g))
    (let ((old w))
      (when (and (not (campaign-atlas-remote-p w)) (campaign-open-p w solved) (not (world-flag w :campaign-light-restored)))
        (setf w (campaign-restore-color (world-set-flag w :campaign-light-restored t) :quoted-valley -30f0 18f0 38f0)
              w (magic-promote w 3)))
      (dolist (arc +campaign-arcs+)
        (let ((id (first arc)))
          (setf w (campaign-ensure-task w arc))
          (when (and (eq (campaign-region arc) (campaign-atlas-region-id w)) (eq (campaign-arc-state w id) :accepted) (not (eq (campaign-task arc) :supplies))
                     (campaign-objective-ready-p w arc) (not (world-flag w (list :campaign-ready id))))
            (setf w (world-note (world-set-flag (campaign-color w id) (list :campaign-ready id) t)
                                (format nil "~A: return to the witness." (campaign-title arc)))))))
      (when (and (world-flag w '(:cleared :campaign-redactor)) (not (world-flag w :campaign-bell-restored)))
        (setf w (campaign-restore-color (world-set-flag (campaign-supplies (magic-promote w 5)) :campaign-bell-restored t)
                                        :quoted-valley 23f0 43f0 55f0)))
      (when (and (world-flag w :campaign-bell-restored) (world-flag w :ring-freed)
                 (member :blight-heart solved) (not (world-flag w :campaign-final-ready)))
        (setf w (world-set-flag (campaign-supplies w) :campaign-final-ready t)))
      (when (and (world-flag w :campaign-final-ready) (world-flag w '(:cleared :kakko-den))
                 (not (world-flag w :campaign-finished)))
        (setf w (campaign-log (campaign-restore-color (world-set-flag w :campaign-finished t) :quoted-valley 0f0 0f0 (if (game-terrain g) (+ (* 1.42f0 (world-radius (game-terrain g))) 20f0) 2600f0) :complete t)
                              "Poko closed the sentence. The charter remains in force; the world lives on."))
        (return-from campaign-tick
          (let* ((epilogue (regional-chapter-epilogue w))
                 (registry (if epilogue (funcall (apply #'add-story :campaign-regional-epilogue epilogue) (game-registry g)) (game-registry g)))
                 (next (game-with g :world w :registry registry
                                      :queue (if epilogue (list :campaign-regional-epilogue) nil))))
            (game-request (open-story next
                          (case (world-flag w :campaign-charter) (:open :campaign-ending-open)
                            (:regulated :campaign-ending-regulated) (otherwise :campaign-ending-local))) '(:save :auto)))))
      (if (eq old w) g (game-request (game-with g :world w) '(:save :auto))))))
