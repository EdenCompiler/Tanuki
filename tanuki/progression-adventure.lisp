;;;; R45: authored local problems across the fixed atlas. Mission state is
;;;; persistent and independent of combat rank; discovery, physical magic,
;;;; combat, trading and the local economy are real shared systems.
(in-package :tanuki)

(defparameter +adventure-risks+
  '((:quoted-valley 1 "Gentle paths" :imp :comma)
    (:moonpetal-marches 2 "Wandering ink" :lantern-moth :briar-maw)
    (:amber-steppe 3 "Exposed roads" :dash :spitter)
    (:whitepine-crown 4 "Winter watch" :glass-wisp :paper-mantis)
    (:lotus-fen 2 "Flooded paths" :imp :lantern-moth)
    (:golden-basin 2 "Grain country" :briar-maw :comma)
    (:ironwood-reach 4 "Broken foundries" :shell :paper-mantis)
    (:jade-coast 3 "Tidal ruins" :glass-wisp :spitter)
    (:sable-reach 5 "Deep ink" :red-sentinel :paper-mantis)
    (:crownlands 5 "Ancient wardens" :archive-warden :glass-wisp)))
(defun adventure-region-tier (id) (or (second (assoc id +adventure-risks+)) 1))
(defun adventure-region-label (id) (or (third (assoc id +adventure-risks+)) "Wilds"))
(defun adventure-region-foes (id)
  (or (cdddr (assoc id +adventure-risks+)) '(:imp :comma)))

;;; id region contact (index of local resident, or authored named NPC)
;;; title task point town request resolution. The same economic towns retain
;;; their resource ledgers when the player explores the wider atlas.
(defparameter +adventure-requests+
  '((:ume-road :quoted-valley :ume "A Light for the Neighbors" :light (-16f0 -12f0) :petalbrook
     "The path below my house has gone dark. I can hear neighbors stumbling on the stones. Will you restore the two little road lamps? Look for the pair of dark lanterns beyond the tea wall."
     "The road glows again. I have asked the orchard to send its spare fruit to the travelers. Thank you for helping without waiting to be ordered.")
    (:orchard-water :moonpetal-marches 1 "A Thirsty Orchard" :bloom (-75f0 -48f0) :petalbrook
     "The next harvest depends on the two withered seedlings near the old channel. Bring the growth glyph to them. The roots know their own way to the water."
     "New leaves! The harvest will feed our lanternmakers and their families. Take these fibers from the pruning basket.")
    (:steppe-wagons :amber-steppe 2 "The Quiet Caravan" :foes (95f0 -65f0) :sunreed
     "Two ink creatures have blocked a stranded courier wagon. It is east of the gate. Clear them; the merchant can carry flour through again."
     "The courier's route is open. He has paid the town its debt in repair tools.")
    (:frost-kindling :whitepine-crown 1 "A Hearth for Winter" :material nil :whitepine
     "The watch is frozen. Our woodwright can repair the shrine with three folded-paper charms. Bring them from your satchel."
     "The kindling seals will hold through another storm. We can spare some moon glass from the workshop.")
    (:reed-lights :lotus-fen 1 "Lights Above the Reeds" :light (62f0 -80f0) :lotus-landing
     "The evening ferries can't see their moorings. Two abandoned lantern floats sit in the reeds. Light both and recover the ferry's token."
     "Even in fog we can follow the lights now. The fishermen have offered the village a share of their catches.")
    (:grain-relief :golden-basin 2 "Warm Bowls" :rice nil :goldgrain
     "Children from the farms arrive hungry each morning. If you can spare two rice balls, our cook can keep the communal bowls warm."
     "The bowls are full. I put your contribution in the granary book, not the council's list of orders.")
    (:forge-charms :ironwood-reach 1 "The Smith's Apprentices" :material nil :ironvale
     "We have apprentices but no spare protective charms. Three folded-paper pieces would help us restart a small forge."
     "The apprentices have begun work. We can share the tools and spare some iron scales.")
    (:jade-ward :jade-coast 1 "A Light Through the Salt" :light (70f0 64f0) :lotus-landing
     "Salt wind has put out the lamps beside the quay. Rather than curse the sea, restore the lights. Ships must know where the shore starts."
     "The quay is safe. My brother's boat came home before the fog closed. Here is a little glass from the tide.")
    (:sable-courier :sable-reach 2 "The Courier's Debt" :foes (-88f0 60f0) :sunreed
     "A courier owes us a shipment. He abandoned it beside a ruin when ink wardens appeared. If you clear them we can return his goods without taking his pay."
     "The shipment is recovered and the courier still has a livelihood. Not every mistake deserves a punishment.")
    (:crown-garden :crownlands 1 "A Garden for Everyone" :bloom (-80f0 65f0) :whitepine
     "The old council garden has separate paths for people of different origins. Wake the two trees by the common entrance, and leave that gate unmarked."
     "The common path is open. The scribe recorded both families tending the same trees. I will preserve that page.")))
(defun adventure-request (id) (assoc id +adventure-requests+))
(defun adventure-stage (w id) (world-flag w (list :adventure-stage id) :unheard))
(defun adventure-stage-set (w id stage) (world-set-flag w (list :adventure-stage id) stage))
(defun adventure-site-kind (task) (case task (:light :lantern) (:bloom :sprout)))
(defun adventure-site-prop (task) (case task (:light :lit) (:bloom :bloom)))
(defun adventure-contact-id (record)
  (if (integerp (third record)) (campaign-atlas-npc-id (second record) (third record)) (third record)))
(defun adventure-record-for-contact (w nid)
  (find-if (lambda (r) (and (eq (second r) (campaign-atlas-region-id w))
                            (eq (adventure-contact-id r) nid))) +adventure-requests+))
(defun adventure-name (w nid)
  (or (first (campaign-atlas-npc-info w nid)) (if (eq nid :ume) "Ume" "Neighbor")))
(defun adventure-objective-ready-p (w r)
  (let* ((id (first r)) (task (fifth r)) (kind (adventure-site-kind task)))
    (case task
      (:rice (>= (hero-rice (world-hero w)) 2))
      (:material (>= (material-count w :folded-paper) 3))
      ((:light :bloom)
       (let ((items (remove-if-not (lambda (e) (eq (entity-prop e :adventure-object) id)) (world-of-kind w kind))))
         (and (= (length items) 2) (every (lambda (e) (entity-prop e (adventure-site-prop task))) items))))
      (:foes
       (and (world-flag w (list :adventure-spawned id))
            (notany (lambda (e) (and (eq (entity-prop e :adventure-object) id) (foe-alive-p e))) (world-entity-list w)))))))
(defun adventure-accept (w id)
  (if (eq (adventure-stage w id) :unheard)
      (chronicle-add (world-note (adventure-stage-set w id :accepted)
                                (format nil "Local request: ~A" (fourth (adventure-request id))))
                     (format nil "Poko offered to help with ~A." (fourth (adventure-request id))))
      w))
(defun adventure-finish (w id)
  (let* ((r (adventure-request id)) (task (fifth r)) (town (seventh r)))
    (unless (and r (eq (adventure-stage w id) :accepted)
                 (if (sixth r) (world-flag w (list :adventure-token id))
                     (adventure-objective-ready-p w r)))
      (return-from adventure-finish w))
    (setf w (case task
              (:rice (world-hero-update w (lambda (h) (hero-with h :rice (- (hero-rice h) 2)))))
              (:material (material-add w :folded-paper -3))
              (otherwise w)))
    (setf w (change-reputation w town 6))
    (setf w (if (member task '(:light :bloom :rice))
                (civic-adjust-food w town 10)
                (civic-update w town (lambda (s) (incf (getf s :tools) 3) s))))
    (setf w (gear-gain-xp (material-add w
                (case task (:bloom :briar-fiber) (:light :glass-shard) (:material :iron-scale)
                  (:rice :rice-grain) (otherwise :ink-shard)) 2) 3))
    (setf w (world-hero-update w (lambda (h) (hero-with h :mon (+ 12 (hero-mon h)) :praise (1+ (hero-praise h))))))
    (campaign-log (world-note (adventure-stage-set w id :done)
                              (format nil "~A resolved. Local trust +6." (fourth r)))
                  (ninth r) town)))
(defun adventure-effect (w fx)
  (case (second fx) (:accept (adventure-accept w (third fx))) (:finish (adventure-finish w (third fx))) (otherwise w)))
(defun adventure-talk (w nid)
  (let* ((r (adventure-record-for-contact w nid)) (id (first r)) (name (adventure-name w nid)))
    (cond ((null r) (values nil nil nil nil))
          ((eq (adventure-stage w id) :unheard)
           (values t (append (when (eq nid :ume) (nth-value 0 (ume-talk w nil))) (list (list name (eighth r)))) (list (list :adventure :accept id)) t))
          ((eq (adventure-stage w id) :accepted)
           (if (if (sixth r) (world-flag w (list :adventure-token id)) (adventure-objective-ready-p w r))
               (values t (list (list name (ninth r))) (list (list :adventure :finish id)) t)
               (values t (list (list name (eighth r))) nil t)))
          (t (values nil nil nil nil)))))
(defun adventure-ensure-request (g r)
  (let* ((w (game-world g)) (id (first r)) (point (sixth r)) (task (fifth r)))
    (when (and point (eq (adventure-stage w id) :accepted) (eq (second r) (campaign-atlas-region-id w))
               (not (world-flag w (list :adventure-spawned id))))
      (let ((x (first point)) (z (second point)))
        (dotimes (i 2)
          (let* ((dx (if (zerop i) -3f0 3f0)) (dz 0f0) (kind (adventure-site-kind task)))
            (setf w (if kind (world-add w kind (v3 (+ x dx) 0f0 (+ z dz)) :adventure-object id)
                        (let ((foe (nth i (adventure-region-foes (second r)))))
                          (apply-effects (game-registry g) w
                            (list (foe-spawn-effect (game-registry g) foe (+ x dx) (+ z dz) (world-clock w)
                                                    :adventure-object id)))))))))
      (setf w (world-set-flag w (list :adventure-spawned id) t)))
    (if (eq w (game-world g)) g (game-with g :world w))))

;;; Small fixed magical discoveries are separate from requests. They use the
;;; same physical lantern/sprout model and the ordinary magic VM, not a menu.
(defparameter +adventure-secrets+
  '((:circle-memento :quoted-valley "An Old Road Mark" :light (19f0 -12f0) :ink-shard)
    (:petal-hidden :moonpetal-marches "Petal Seed Cache" :bloom (42f0 64f0) :briar-fiber)
    (:copper-hidden :amber-steppe "Copper Traveler's Mark" :light (-45f0 75f0) :folded-paper)
    (:pine-hidden :whitepine-crown "Star Lantern Cache" :light (62f0 72f0) :glass-shard)
    (:fen-hidden :lotus-fen "Reed Seed Cache" :bloom (-52f0 -65f0) :rice-grain)
    (:grain-hidden :golden-basin "Millstone Seed Cache" :bloom (55f0 68f0) :rice-grain)
    (:iron-hidden :ironwood-reach "Lost Furnace Mark" :light (-52f0 68f0) :iron-scale)
    (:coast-hidden :jade-coast "Sea-Glass Mark" :light (52f0 -68f0) :glass-shard)
    (:sable-hidden :sable-reach "Night Traveler's Mark" :light (-55f0 -72f0) :ruin-stone)
    (:crown-hidden :crownlands "First Garden Seed Cache" :bloom (52f0 -68f0) :folded-paper)))
(defun adventure-secret-near-p (g r radius)
  (and (eq (second r) (campaign-atlas-region-id (game-world g)))
       (< (xz-distance (player-pos (game-player g)) (v3 (first (fifth r)) 0f0 (second (fifth r)))) radius)))
(defun adventure-secret-ready-p (w r)
  (let* ((task (fourth r)) (id (first r))
         (items (remove-if-not (lambda (e) (eq (entity-prop e :adventure-secret) id)) (world-of-kind w (adventure-site-kind task)))))
    (and (= (length items) 2) (every (lambda (e) (entity-prop e (adventure-site-prop task))) items))))
(defun adventure-secret-spawn (g r)
  (let* ((w (game-world g)) (id (first r)) (point (fifth r)))
    (when (and (adventure-secret-near-p g r 42f0) (not (world-flag w (list :adventure-secret-spawned id))))
      (loop for dx in '(-2.5f0 2.5f0) do
        (setf w (world-add w (adventure-site-kind (fourth r))
                           (v3 (+ (first point) dx) 0f0 (second point)) :adventure-secret id)))
      (setf w (world-set-flag w (list :adventure-secret-spawned id) t)))
    (if (eq w (game-world g)) g (game-with g :world w))))
(defun adventure-active-p (g)
  (and (campaign-p (game-world g)) (not (side-trip-p g)) (not (dungeon-active-p (game-world g)))
       (eq (game-mode g) :explore)))
(defun adventure-tick (g)
  (unless (adventure-active-p g) (return-from adventure-tick g))
  (let* ((before (game-world g)) (region (campaign-atlas-region-id before))
         (r (find region +adventure-requests+ :key #'second))
         (s (find region +adventure-secrets+ :key #'second)))
    (when r (setf g (adventure-ensure-request g r)))
    (when s (setf g (adventure-secret-spawn g s)))
    (if (eq before (game-world g)) g (game-request g '(:save :auto)))))
(defun adventure-near-request (g)
  (find-if (lambda (r)
             (let ((point (sixth r)) (w (game-world g)))
               (and point (eq (second r) (campaign-atlas-region-id w))
                    (eq (adventure-stage w (first r)) :accepted)
                    (not (world-flag w (list :adventure-token (first r))))
                    (< (xz-distance (player-pos (game-player g)) (v3 (first point) 0f0 (second point))) 4.2f0))))
           +adventure-requests+))
(defun adventure-near-secret (g)
  (find-if (lambda (r) (and (adventure-secret-near-p g r 4.2f0)
                            (not (world-flag (game-world g) (list :adventure-secret-found (first r))))))
           +adventure-secrets+))
(defun adventure-road-gates (w)
  "The physical threshold positions mirror each neighboring region's actual
   geographic bearing. A gate only links a directly adjoining named road."
  (let* ((id (campaign-atlas-region-id w)) (origin (campaign-atlas-region id)))
    (loop for (a b name) in +campaign-atlas-roads+
          for other = (cond ((eq id a) b) ((eq id b) a)) when other collect
          (let* ((target (campaign-atlas-region other))
                 (dx (float (- (third target) (third origin)) 1f0))
                 (dz (float (- (fourth origin) (fourth target)) 1f0))
                 (len (sqrt (+ (* dx dx) (* dz dz))))
                 (radius (if (eq id :quoted-valley) 115f0 58f0)))
            (list other name (* radius (/ dx len)) (* radius (/ dz len)) (atan dx dz))))))
(defun adventure-road-near (g)
  (when (adventure-active-p g)
    (let ((p (player-pos (game-player g))))
      (find-if (lambda (gate) (< (xz-distance p (v3 (third gate) 0f0 (fourth gate))) 4.5f0))
               (adventure-road-gates (game-world g))))))
(defun adventure-road-cross (g gate)
  (let* ((origin (campaign-atlas-region-id (game-world g)))
         (target (first gate)) (next (campaign-atlas-travel g target)))
    (if (not (eq target (campaign-atlas-region-id (game-world next)))) next
        (let* ((back (find origin (adventure-road-gates (game-world next)) :key #'first))
               (x (* .89f0 (third back))) (z (* .89f0 (fourth back))))
          ;; Step out on the town-side of the reciprocal gate, rather than
          ;; teleport to an unrelated spawn on the opposite side of town.
          (game-with next :player (make-player :pos (terrain-point (game-terrain next) x z)
                                              :yaw (+ (fifth back) 3.1415927f0))
                          :rig (rig-with (start-rig) :yaw (fifth back)
                                  :focus (v3 x (+ (terrain-height (game-terrain next) x z) 1.5f0) z)))))))
(defun adventure-road-batches (g)
  "Only nearby gates are submitted. The portal frame is a kit of shared
   geometry; no per-region meshes or resident world-scale arrays."
  (unless (or (not (campaign-p (game-world g))) (side-trip-p g) (dungeon-active-p (game-world g)))
    (let ((parts nil) (p (player-pos (game-player g))) (w (game-world g)))
      (dolist (gate (adventure-road-gates w))
        (destructuring-bind (other label x z yaw) gate
          (declare (ignore other label))
          (when (< (xz-distance p (v3 x 0f0 z)) 100f0)
            (let ((h (terrain-height (game-terrain g) x z)) (c (rgb .70 .60 .35)) (blue (rgb .45 .78 .96)))
              (dolist (off '(-2.2f0 2.2f0))
                (let ((px (+ x (* off (cos yaw)))) (pz (- z (* off (sin yaw)))))
                  (push (dungeon-box px (+ h 1.8f0) pz .45f0 1.8f0 .45f0 c yaw) parts)
                  (push (make-model-part :mesh :sphere :surface :gold
                          :inst (instance-at px (+ h 3.7f0) pz .3f0 .45f0 .3f0 blue :emissive .8f0 :corruptible 0f0)) parts)))
              (push (dungeon-box x (+ h 3.55f0) z 2.7f0 .20f0 .5f0 c yaw) parts)
              (push (dungeon-box x (+ h .08f0) z 2.5f0 .08f0 1.3f0 blue yaw) parts)))))
      (model-parts->batches (list :adventure-road-gates (campaign-atlas-region-id w))
                            (game-meshes g) parts :surfaces (game-surfaces g) :outline 1f0))))

(defun adventure-prompt (g)
  (when (adventure-active-p g)
    (let* ((w (game-world g)) (r (adventure-near-request g)) (s (adventure-near-secret g))
           (gate (adventure-road-near g)))
      (cond (gate (format nil "Cross ~A to ~A" (second gate) (campaign-atlas-title (first gate))))
            (r (if (adventure-objective-ready-p w r) "Recover the neighbor's token" nil))
            (s (if (adventure-secret-ready-p w s) "Discover the hidden cache"
                   (case (fourth s) (:light "Light the two old lamps") (:bloom "Wake the two withered seeds"))))))))
(defun adventure-interact (g)
  (let* ((w (game-world g)) (r (adventure-near-request g)) (s (adventure-near-secret g))
         (gate (adventure-road-near g)))
    (cond (gate (adventure-road-cross g gate))
          ((and r (adventure-objective-ready-p w r))
           (game-request (game-say (game-with g :world (world-set-flag w (list :adventure-token (first r)) t))
                                   "Token recovered. Return to your neighbor." 4f0) '(:save :auto)))
          ((and s (adventure-secret-ready-p w s))
           (let* ((id (first s)) (w (world-set-flag (material-add w (sixth s) 3) (list :adventure-secret-found id) t)))
             (game-request (game-say (game-with g :world (world-hero-update w (lambda (h) (hero-with h :praise (1+ (hero-praise h))))))
                                     (format nil "~A discovered. Materials +3." (third s)) 4f0) '(:save :auto))))
          (t (game-say g (or (adventure-prompt g) "The cache is not ready.") 3f0)))))
(defun adventure-quest-list (g)
  (let ((w (game-world g)))
    (loop for r in +adventure-requests+ for id = (first r) for stage = (adventure-stage w id)
      unless (eq stage :unheard) collect
      (let* ((same (eq (second r) (campaign-atlas-region-id w)))
             (contact (find (adventure-contact-id r) (world-entity-list w) :key (lambda (e) (entity-prop e :npc))))
             (p (and contact (entity-pos contact)))
             (point (if (and same (sixth r) (not (world-flag w (list :adventure-token id)))) (sixth r)
                        (if (and same p) (list (v3-x p) (v3-z p)) '(0f0 8f0))))
             (desc (cond ((not same) (format nil "Travel to ~A. ~A" (campaign-atlas-title (second r)) (eighth r)))
                         ((or (world-flag w (list :adventure-token id)) (and (null (sixth r)) (adventure-objective-ready-p w r)))
                          "Return to your neighbor.")
                         (t (eighth r)))))
        (cons (make-quest :id id :title (fourth r) :text desc :at point :side t) (eq stage :done))))))

;;; Recurring, data-driven relief is not a scripted mission; it appears only
;;; when the live settlement ledger reports a real problem, and can be
;;; explicitly selected once per village day. The simulation then consumes
;;; those donated resources like any other stockpile.
(defun adventure-aid-town (w nid)
  (or (npc-village-id nid)
      (when (campaign-atlas-npc-info w nid)
        (seventh (find (campaign-atlas-region-id w) +adventure-requests+ :key #'second)))))
(defun adventure-aid-need (w nid)
  (let ((town (adventure-aid-town w nid)))
    (when (and town (campaign-p w) (not (civic-closed-p w town))
               (not (eql (world-flag w (list :adventure-aid-day town) -1) (social-day w))))
      (let ((s (civic-state w town)))
        (cond ((or (member (getf s :status) '(:famine :shortage :low))
                   (< (getf s :food) (civic-demand s))) (list town :rice))
              ((< (getf s :tools) 5) (list town :mon)))))))
(defun adventure-aid-rows (g)
  (let* ((w (game-world g)) (need (adventure-aid-need w (getf (game-scene g) :npc))))
    (when need
      (let ((kind (second need)))
        (list (list :village-aid
                    (if (eq kind :rice) "Donate emergency food" "Help repair village tools")
                    (format nil "~A needs ~A. Local trust +3."
                            (second (village-by-id (first need))) (social-resource-label kind))
                    (social-resource-p w kind)))))))
(defun adventure-aid-select (g)
  (let* ((w (game-world g)) (nid (getf (game-scene g) :npc)) (need (adventure-aid-need w nid))
         (town (first need)) (kind (second need)))
    (unless (and need (social-resource-p w kind))
      (return-from adventure-aid-select (social-response g w "The village doesn't need that donation now.")))
    (let* ((next (social-pay w kind))
           (next (if (eq kind :rice) (civic-adjust-food next town 8)
                     (civic-update next town (lambda (s) (incf (getf s :tools) 2) s))))
           (next (world-set-flag (change-reputation next town 3) (list :adventure-aid-day town) (social-day w)))
           (next (if (social-resident-p nid) (social-change next nid 4) next)))
      (social-response g (chronicle-add next (format nil "Poko supplied ~A's ~A." (second (village-by-id town)) kind))
                       (if (eq kind :rice) "This will go straight into the communal pantry. Thank you."
                           "We can repair the worn tools before the next shift. Thank you.")))))
