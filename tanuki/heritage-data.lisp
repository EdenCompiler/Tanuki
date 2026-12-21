;;;; The Covenant Threads: eight specific places, each with practical use,
;;;; material evidence of the old covenant, and a consequence of its loss.
;;;; Data lives ahead of terrain and resident routing. No generated text,
;;;; quests or economy changes are required to discover the main demo.
(in-package :tanuki)

(defparameter +heritage-sites+
  '((:id :split-spring :title "The Split Spring" :village :petalbrook :kind :spring
     :point (-152.0 -87.0) :radius 2.1 :witness 7
     :before ("A round animal-made lantern hangs beside a straight human fence post. The old spring marker has two dark gouges where the names were cut off."
              "The cut stump is not ancient: its pale rings record the years when the king's men fenced the springs. Animals remember the grove as a home, not a timber yard.")
     :after ("One new shoot grows between the old post and the stump. The lanternmakers have left both marks intact. Repair does not require forgetting the injury."))
    (:id :lantern-works :title "The Lantern Guild's Workbench" :village :petalbrook :kind :lantern
     :local (13.5 9.8) :worker "Potter" :good :lantern-dust :radius 1.8 :witness 7
     :before ("Wooden molds and uncolored paper lanterns wait on a workbench. A second stool has been left empty since the spring dispute."
              "The guild exchanges orchard pigments for Whitepine's glass and Sunreed's metal. A lamp made by only one village cannot weather the long winter.")
     :after ("A finished blossom lantern hangs on the second hook. The empty stool is not occupied by decree: it is an invitation to a future apprentice from across the road."))
    (:id :watch-shelter :title "The Watchkeeper's Empty Seat" :village :whitepine :kind :watch
     :point (-248.0 224.0) :radius 2.0 :witness 13
     :before ("Two stools face an old sighting instrument. The human seat bears a winter oath; beside it, the owl's seat has been scratched nearly smooth."
              "Beside the windbreak someone tucked a small jar of healing ink. The watchkeeper remembered the fox who saved his daughter, even when his orders forbade writing her name.")
     :after ("The watch still keeps its old oath, but a white reflector now signals toward the orchard road. Both seats are ready for the next winter."))
    (:id :prism-workshop :title "The Two-Handed Observatory" :village :whitepine :kind :prism
     :local (13.5 9.8) :worker "Carpenter" :good :moon-glass :radius 1.8 :witness 13
     :before ("A wooden transit stand surrounds a colorless glass prism. A human carpenter's ruler fits the crescent-shaped slot left by the owl's calculations."
              "The old partnership measured seasons to warn caravans about storms. Without green lantern dust, the instrument has been reading the same gray sky.")
     :after ("The prism carries white light again. One shadow becomes a rainbow, and the workshop can send its measurements to the other villages."))
    (:id :two-cups :title "The Two Cups at the Road Mark" :village :sunreed :kind :cups
     :point (229.0 230.0) :radius 2.0 :witness 19
     :before ("There are two clay cups beside a dry sandstone trough. One is large, one is small. A burnt grain sack lies where the welcome sign once stood."
              "Sunreed still remembers the granary fire; its people had no brush magic to protect the harvest. Their water oath was older than the fire.")
     :after ("There is water in the trough again. Neither cup has been removed. A traveler can drink before being asked for a name."))
    (:id :caravan-yard :title "The Caravan Compact's Repair Yard" :village :sunreed :kind :yard
     :local (13.5 9.8) :worker "Smith" :good :iron-scale :radius 1.8 :witness 19
     :before ("A spare wheel, iron scale plates and a burnt ledger lie on a caravan bench. The village replaces axles from Whitepine but no longer orders orchard lanterns."
              "The compact fears uncontrolled magic after the granary fire. Its members still repair the road carts, and argue over who may travel with them.")
     :after ("A new lantern hangs above the wheel. It is a small trial exchange, not a treaty that instantly erases everyone's fear."))
    (:id :little-boats :title "The Two Paper Boats" :village :lotus-landing :kind :boats
     :point (312.0 -171.0) :radius 2.1 :witness 22
     :before ("Two little folded boats rest in a shallow reed cradle. One has a human initial; the other carries the rounded mark of an otter."
              "When soldiers confiscated the records, two children hid the pages in waterproof folds. The adults who dismissed them now owe the valley's surviving history to those boats.")
     :after ("Blue ink shows through the folded paper again. The names remain separate, but both boats are pointed toward the same shore."))
    (:id :reed-archive :title "The Reed Archive's Drying Rack" :village :lotus-landing :kind :archive
     :local (13.5 9.8) :worker "Scribe" :good :briar-fiber :radius 1.8 :witness 22
     :before ("Reed bundles hold folded paper above a wet tray. A chain binds one erased book shut so the current cannot carry it away."
              "The fishers trade fiber and rice for dry paper and stone weights. They remember the human child who saved the ledger as carefully as the otter child.")
     :after ("Fresh blue signatures hang to dry. The repaired rack keeps the old pages and newly written promises side by side."))))

(defun heritage-id (s) (getf s :id))
(defun heritage-site (id) (find id +heritage-sites+ :key #'heritage-id))
(defun heritage-pos (s)
  (if (getf s :local)
      (apply #'village-world-point (village-by-id (getf s :village)) (getf s :local))
      (destructuring-bind (x z) (getf s :point) (v3 x 0 z))))
(defun heritage-worker-id (s)
  (when (getf s :worker) (village-npc-id (getf s :village) (getf s :worker))))
(defun heritage-work-site (nid)
  (find nid +heritage-sites+ :key #'heritage-worker-id :test #'eq))
(defun heritage-work-spot (nid)
  (let ((s (heritage-work-site nid)))
    (when (and nid s)
      (destructuring-bind (x z) (getf s :local)
        (list x (- z 2.4f0))))))

(defun heritage-workplace-label (profile)
  (let ((s (heritage-work-site (getf profile :id))))
    (when s
      (let ((title (getf s :title)))
        (string-downcase (if (and (> (length title) 4) (string-equal title "The " :end1 4))
                             (subseq title 4) title))))))
