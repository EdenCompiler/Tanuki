;;;; Chapter I: The Colors of the Covenant. No timers gate progress: each stop
;;;; advances only when a player really interacts, casts, solves or fights.
(in-package :tanuki)

(defun pilgrimage-p (w) (world-flag w :pilgrimage-demo))
(defun pilgrimage-index (w) (world-flag w :pilgrimage-index 0))
(defparameter +serpent-pilgrimage-stages+
  (mapcar (lambda (s)
    (case (pilgrim-id s)
      (:pilgrim-awake
       (list :pilgrim-awake :talk "The reed-born exile" 0f0 5.1f0 :gold
             (append '("Poko, you are a serpent from the reed settlements, driven out after the Covenant branded your family's weaving illegal."
                       "Cho found you curled beside the Hollow's moonstone. Prove that the ink can restore instead of erase. Your claw strikes and coil pulse can break ink creatures.")
                     (cddr (pilgrim-lines s)))))
      (:pilgrim-crossing
       (list :pilgrim-crossing :battle "The serpent's ambush" (pilgrim-x s) (pilgrim-z s) :gold
             '("The Redactor's scouts recognized the serpent mark and guarded the west crossing. Your trail is watched more closely than a Hollow native's."
               "You survived the ambush. The exile's witness lantern waits in the Moss Archive.")
             '(((:imp . 1) (:lantern-moth . 1)) ((:shell . 1) (:dash . 1)))))
      (:pilgrim-archive
       (list :pilgrim-archive :light "Restore the exiled weaver's lanterns" (pilgrim-x s) (pilgrim-z s) :leaf
             '("Your family's names were removed from the archive, and a forbidden diagram was sealed beside the record."
               "These three lanterns light the erased names. The Covenant cannot claim a person's identity as an error. Now the grove waits.")))
      (:pilgrim-lotus
       (list :pilgrim-lotus :talk "Return to the reed homeland" (pilgrim-x s) (pilgrim-z s) :tide
             '("The reed elders recognize the serpent who was sent away. They hid the family's ink loom to keep the wardens from burning it."
               "You return with witnesses from both cultures. The elders agree that neither school should own the truth."
               "The last page names the Redactor. You can READ the four PIGMENTS, never overwrite them.")))
      (otherwise s))) +pilgrimage-stages+))
(defun pilgrimage-stages-for (race)
  (if (eq race :serpent) +serpent-pilgrimage-stages+ +pilgrimage-stages+))
(defun pilgrimage-stage (w) (nth (pilgrimage-index w) (pilgrimage-stages-for (hero-race w))))
(defun pilgrimage-complete-p (w) (>= (pilgrimage-index w) (length +pilgrimage-stages+)))
(defun pilgrim-radius (s) (if (eq (pilgrim-id s) :pilgrim-redactor) 8.5 12.0))

(defun pilgrimage-registry (r &optional (race :tanuki))
  "Install campaign-only encounters on a per-adventure registry. The ordinary
   map, mod catalogue and original demo encounter definitions remain untouched."
  (let ((r (funcall (add-story :pilgrim-intro (if *chapter-release* "Chapter I: The Colors of the Covenant" "The Colors of the Covenant")
                               "Before the first morning, the Moon Scribe wrote the world inside parentheses. Then the closing parenthesis vanished."
                               "The First Speaking awakened some animals without changing their bodies. Centuries later the Shape Accord gave willing families inherited upright or hand-bearing forms. Both peoples can wield magic; neither is more sapient."
                               "Your brush knows two traditions: the licensed Covenant Scribes edit existing clauses, while outlawed Margin Weavers compose moving fields. Field weaving is forbidden under the Covenant. It holds four ink and cannot stop time in battle. The Redactor has scraped the colors out of the old covenant. The valley is turning into blank paper. Poko must reunite four pigments before the surviving promises disappear."
                               (if (eq race :serpent)
                                   "A Handborn serpent, descended from the Shape Accord rather than a forbidden transformation. A reed-born exile with a forbidden family name, you must follow the witnesses to discover why the Covenant erased your heritage. Your path starts with a different western ambush and archive ritual."
                                   "You are Firstborn: a tanuki with the old shape, speech and magic. Walk to the bell. Follow the paths, restore lost color and learn why the human and animal villages forgot their friendship.")) r)))
    (setf r (funcall (add-story :pilgrim-ending "A World of Color"
      "The four bells answer. The valley shines in colors that no king, guardian or scribe can own."
      "The closing parenthesis remains missing. Poko's journey is only beginning, but now the road is open for everyone."
      (if *chapter-release* "Chapter I is complete. The valley remains open. The missing parenthesis awaits beyond the covenant." "Thank you for playing the demo of Tanuki and the Quoted Moon.")) r))
    (dolist (s (pilgrimage-stages-for race) r)
      (when (eq (pilgrim-kind s) :battle)
        (setf r (funcall (add-encounter :id (pilgrim-id s) :title (pilgrim-title s)
                              :pos (pilgrim-point s) :radius (pilgrim-radius s)
                              :waves (pilgrim-waves s) :requires-flags (list (list :pilgrim-active (pilgrim-id s)))
                              :mon 16 :praise 2 :heal 5) r))))))

(defun pilgrimage-quest-list (g)
  (let* ((w (game-world g)) (n (pilgrimage-index w)))
    (loop for s in (pilgrimage-stages-for (hero-race w)) for i from 0
          collect (cons (make-quest :id (pilgrim-id s) :title (pilgrim-title s)
                             :at (list (pilgrim-x s) (pilgrim-z s))
                             :text (case (pilgrim-kind s)
                                     (:talk "Follow the painted trail to the witness stone. Press ENTER to read its memory.")
                                     (:shrine "At the Lantern Court, light all three lanterns. Use Light (1) on each dark lantern, or write your own spell with E.")
                                     (:light "Light the three lanterns in this station with quick cast 1. Move close to each lantern; the brush has limited reach.")
                                     (:bloom "Restore the three sleeping sprouts using quick cast 2 (BLOOM). Move close to each and watch the color return.")
                                     (:battle "Enter the sealed ink clearing and defeat every wave. F claws, C dodge, V drum; 3 SEND-FIELD (aim camera). Later ranks earn REPEL (4) and MEND (5). Q rice and Z ink."))
                             :done (let ((index i)) (lambda (world solved) (declare (ignore solved)) (> (pilgrimage-index world) index))))
                        (< i n)))))

(defun pilgrimage-current-quest (g)
  (car (find-if-not #'cdr (pilgrimage-quest-list g))))
(defun pilgrimage-near (g)
  (let* ((w (game-world g)) (s (and (pilgrimage-p w) (pilgrimage-stage w))))
    (and s (not (side-trip-p g)) (eq (pilgrim-kind s) :talk)
         (< (xz-distance (player-pos (game-player g)) (pilgrim-point s)) 3.4) s)))

(defun pilgrimage-supplies (w)
  (let ((supplies (if (>= (magic-rank w) 3) 2 1)))
    (world-hero-update w (lambda (h)
      (hero-with h :hp (hero-max-hp h) :ink (float (hero-max-ink h) 1.0)
                   :rice (max (if (>= (magic-rank w) 3) 3 2) (hero-rice h)) :pots (max supplies (hero-pots h)))))))

(defun pilgrimage-start (g &optional (difficulty :normal))
  (let* ((g (game-reset g :difficulty difficulty :intro nil))
         (r (pilgrimage-registry (game-registry g) (game-selected-race g)))
         ;; Only this campaign's fights spawn. No unrelated arena can capture
         ;; a first-time player crossing the rest of the world.
         (w (reduce (lambda (w e) (world-remove w (entity-id e))) (world-of-kind (game-world g) :arena)
                    :initial-value (game-world g)))
         (w (world-set-flag (world-set-flag w :pilgrimage-demo t) :pilgrimage-index 0)))
    (when (serpent-p w)
      (setf w (world-set-flag (world-set-flag (world-set-flag w :race-origin :reed-exile)
                     '(:reputation :lotus-landing) 12) '(:reputation :sunreed) -16)))
    (setf w (magic-start (if *chapter-release* (main-discipline-select (world-set-flag w :chapter 1) :covenant) w)))
    (open-story (body-install-world (game-with g :registry r :world (pilgrimage-supplies w))) :pilgrim-intro)))

(defun pilgrimage-activate (g s)
  (let* ((w (game-world g)) (id (pilgrim-id s)) (tag (list :pilgrim-active id)))
    (if (world-flag w tag) g
        (let ((w (world-set-flag w tag t)))
          (case (pilgrim-kind s)
            (:battle (setf w (world-add w :arena (pilgrim-point s) :encounter id :state :idle :wave 0 :radius (pilgrim-radius s))))
            ((:light :bloom)
             (loop for (dx dz) in '((-3.0 -2.0) (4.0 1.5) (1.0 5.0))
                   do (setf w (world-add w (if (eq (pilgrim-kind s) :light) :lantern :sprout)
                                         (v3 (+ (pilgrim-x s) dx) 0.0 (+ (pilgrim-z s) dz))
                                         :pilgrim id)))))
          (game-with g :world w)))))

(defun pilgrimage-complete-stage (g s)
  (let* ((w (game-world g)) (x (pilgrim-x s)) (z (pilgrim-z s))
         (n (1+ (pilgrimage-index w)))
         (radius (cond ((eq (pilgrim-id s) :pilgrim-awake) 8.0) ((member (pilgrim-id s) '(:pilgrim-petal :pilgrim-whitepine :pilgrim-sunreed :pilgrim-lotus)) 100.0) ((eq (pilgrim-kind s) :talk) 35.0) (t 65.0)))
         (w (world-set-flag (world-set-flag w :pilgrimage-index n) :pilgrimage-checkpoint (list x z)))
         (old-rank (magic-rank w))
         (w (magic-promote w (pilgrimage-magic-rank n)))
         (w (world-add-zone (pilgrimage-supplies w) x z radius))
         (w (world-flourish (world-flourish w :shock x z :size 18.0 :hue (pilgrim-hue s) :life 1.8)
                            :pillar x z :size 3.0 :hue (pilgrim-hue s) :life 2.2))
         (w (world-hero-update w (lambda (h) (hero-with h :praise (1+ (hero-praise h)) :mon (+ 5 (hero-mon h)))))))
    (when (and (serpent-p w) (eq (pilgrim-id s) :pilgrim-archive))
      (setf w (world-set-flag (change-reputation w :lotus-landing 8) :serpent-family-restored t)))
    (when (pilgrimage-complete-p w)
      (setf w (world-add-zone w 0.0 0.0 720.0)))
    ;; Dialogue describes the thing the player actually accomplished. The
    ;; checkpoint is committed before the conversation so a save is safe.
    (dialogue-start (game-request (game-with g :world w :mode :talk :snapshot nil
       :scene (list :npc :pilgrim-witness :lines (append (loop for line in (pilgrim-lines s) collect (list "Cho" line))
                         (when (> (magic-rank w) old-rank)
                           (list (list "Cho" (case (magic-rank w)
                             (2 "Apprentice: GROWTH (2), a REPEL field (4) and MENDING (5). Five ink. Learn to move, launch and feed fields.")
                             (3 "Scribe: learn RING and BEAM shapes and PURE-INK sources. Manifesting energy costs much more than borrowing the valley’s wind.")
                             (4 "Moonwright: combine material, shape and force. Fire reacts with water, cold with water, charge with wet ink. Seven ink.")
                             (5 "Covenant: strongest pure-ink fields and complex functions. The four villages grant knowledge, not permission to erase people."))))))
                    :line 0 :effects nil :shop nil)
       :player (player-with (game-player g) :vel (v3 0 0 0))) '(:save :auto)))))

(defun pilgrimage-interact (g)
  (let ((s (pilgrimage-near g))) (if s (pilgrimage-complete-stage g s) g)))
(defun pilgrimage-checkpoint-position (g)
  (let ((p (and (pilgrimage-p (game-world g)) (world-flag (game-world g) :pilgrimage-checkpoint))))
    (when p (terrain-point (game-terrain g) (first p) (second p)))))
(defun pilgrimage-tick (g)
  (let* ((w (game-world g)) (s (and (pilgrimage-p w) (pilgrimage-stage w))))
    (cond ((or (not (pilgrimage-p w)) (side-trip-p g) (not (eq (game-mode g) :explore))) g)
          ((and (null s) (not (world-flag w :pilgrimage-ending-seen)))
           (game-request (open-story (game-with g :world (world-set-flag w :pilgrimage-ending-seen t)) :pilgrim-ending) '(:save :auto)))
          ((null s) g)
          (t (let* ((g (pilgrimage-activate g s)) (w (game-world g))
                    (complete
                      (case (pilgrim-kind s)
                        (:shrine (member :lantern-court (game-solved g)))
                        (:battle (world-flag w (list :cleared (pilgrim-id s))))
                        ((:light :bloom)
                         (let ((items (remove-if-not (lambda (e) (eq (entity-prop e :pilgrim) (pilgrim-id s))) (world-entity-list w))))
                           (and (= 3 (length items))
                                (every (lambda (e) (entity-prop e (if (eq (pilgrim-kind s) :light) :lit :bloom))) items)))))))
               (if complete (pilgrimage-complete-stage g s) g))))))

(defun pilgrimage-batches (g)
  "Physical carved milestones clearly mark completed and current stations."
  (let* ((w (game-world g)) (idx (pilgrimage-index w)) (p (player-pos (game-player g))) (terrain (game-terrain g)))
    (when (and (pilgrimage-p w) (not (side-trip-p g)))
      (model-parts->batches :pilgrim-milestones (game-meshes g)
        (loop for s in (pilgrimage-stages-for (hero-race w)) for i from 0
              when (and (<= i idx) (not (eq (pilgrim-kind s) :battle)) (< (xz-distance p (pilgrim-point s)) 85.0))
              append (witness-marker (mat4-translation (terrain-point terrain (pilgrim-x s) (pilgrim-z s))) (game-time g)
                                     (if (eq (pilgrim-kind s) :talk) :record :bell)))
        :outline 1.5 :surfaces (game-surfaces g)))))
