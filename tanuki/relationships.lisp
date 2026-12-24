;;;; Kindred — individual memories and meaningful, bounded social choices.
;;;; All facts are immutable world flags, keyed by stable resident IDs. The
;;;; dialogue menu is just another state of the existing :talk mode.
(in-package :tanuki)

(defparameter +social-day-seconds+ 120.0)
(defun social-day (w) (floor (world-clock w) +social-day-seconds+))
(defun social-key (kind nid) (list :social kind nid))
(defun social-memory (w kind nid &optional default) (world-flag w (social-key kind nid) default))
(defun social-remember (w kind nid value) (world-set-flag w (social-key kind nid) value))
(defun social-resident-p (nid) (and nid (or (assoc nid +resident-profiles+) (and (npc-village-id nid) (life-citizen-index nid)))))
(defun social-score (w nid)
  (if (not (social-resident-p nid)) 0
      (let* ((p (resident-of nid)) (human (eq (getf p :species) :human))
             (temper (getf p :temperament)))
        (social-memory w :bond nid (+ (if human -5 0)
                                     (case temper ((:wary :reserved) -4) ((:warm :cheerful) 2) (t 0)))))))
(defun social-rank (score)
  (cond ((< score 0) "Guarded") ((< score 10) "Stranger") ((< score 25) "Acquaintance")
        ((< score 50) "Friend") (t "Confidant")))
(defun social-accord (w village) (world-flag w (list :social-accord village) 0))
(defun social-rival (id)
  (case id (:petalbrook :sunreed) (:sunreed :petalbrook)
    (:whitepine :lotus-landing) (:lotus-landing :whitepine) (:goldgrain :ironvale) (:ironvale :goldgrain)))

(defun social-change (w nid delta)
  "Return a new world with the same NPC's bounded friendship and once-only
milestones. No reward is granted for repeating a greeting or crossing a tier twice."
  (if (not (social-resident-p nid)) w
      (let* ((score (max -50 (min 100 (+ (social-score w nid) delta))))
             (w (social-remember w :bond nid score)))
        (dolist (tier '(25 50) w)
          (when (and (plusp delta) (>= score tier) (not (social-memory w tier nid)))
            (setf w (social-remember w tier nid t)
                  w (world-hero-update w (lambda (h)
                      (hero-with h :mon (+ (hero-mon h) (if (= tier 25) 3 5))
                                 :pots (min 9 (+ (hero-pots h) (if (= tier 25) 1 0)))
                                 :rice (min 9 (+ (hero-rice h) (if (= tier 50) 1 0)))))))
            (setf w (world-note w (format nil "~A became your ~A and shared a gift." (resident-name (resident-of nid)) (social-rank score)))))))))

(defun social-introduce (w nid)
  (if (or (not (social-resident-p nid)) (social-memory w :met nid)) w
      (social-change (social-remember (world-set-flag w (list :known-resident nid) t) :met nid t) nid 6)))

(defun social-connections (nid)
  "Stable personal ties: a nearby neighbor and a coworker in the same village.
IDs are chosen from the generated profiles, not random frame state."
  (let* ((p (resident-of nid)) (v (getf p :village)) (index (getf p :index))
         (neighbors (remove nid (loop for (id . profile) in +resident-profiles+
                         when (eq v (getf profile :village)) collect id)))
         (near (village-npc-id v (nth (mod (1+ index) 24) +village-resident-roles+)))
         (coworker (find-if (lambda (id) (and (not (eq id near))
                            (eq (getf p :job) (getf (resident-of id) :job)))) neighbors)))
    (remove-duplicates (remove nil (list near coworker)))))

(defun social-share-good-news (w nid)
  "A completed favor spreads to the resident's own two contacts only."
  (reduce (lambda (w other)
            (social-change (social-remember w :heard other nid) other 2))
          (social-connections nid) :initial-value w))

(defun social-preference (nid)
  "Jobs determine helpful gifts; independent temperament determines reactions."
  (case (getf (resident-of nid) :job)
    (:hall :ink) (:workshop :mon) (:gate :rice) (t :rice)))
(defun social-favor-kind (nid)
  (case (getf (resident-of nid) :job)
    (:gate :raid) (:hall :ink) (:workshop :mon) (t :rice)))
(defun social-resource-label (kind)
  (case kind (:rice "1 rice ball") (:ink "1 ink pot") (:mon "3 mon") (:raid "clear a frontier raid") (t "supplies")))
(defun social-resource-p (w kind)
  (let ((h (world-hero w)))
    (case kind (:rice (plusp (hero-rice h))) (:ink (plusp (hero-pots h))) (:mon (>= (hero-mon h) 3)) (t nil))))
(defun social-pay (w kind)
  (world-hero-update w (lambda (h)
    (ecase kind (:rice (hero-with h :rice (1- (hero-rice h))))
      (:ink (hero-with h :pots (1- (hero-pots h)))) (:mon (hero-with h :mon (- (hero-mon h) 3)))))))

(defun social-favor-ready-p (w nid)
  (let ((kind (social-favor-kind nid)) (v (npc-village-id nid)))
    (and (eq (social-memory w :favor nid) :accepted)
         (if (eq kind :raid)
             (> (world-flag w (list :raid-clears v) 0) (social-memory w :raid-baseline nid 0))
             (social-resource-p w kind)))))
(defun social-favor-description (nid)
  (case (social-favor-kind nid)
    (:raid "Ink raiders haunt our outer road. Clear a new raid at the village beacon, then tell me what happened.")
    (:ink "I have been copying old maps. Could you spare an ink pot for my work?")
    (:mon "My tools need repairing. Three mon would buy a new handle.")
    (t "I've missed my meal while working. A rice ball would mean a great deal.")))

(defun social-daily-chat (w nid)
  (if (eql (social-memory w :chat-day nid -1) (social-day w))
      (values w "We have already talked today. Let's catch up tomorrow.")
      (let* ((p (resident-of nid)) (rank (social-rank (social-score w nid)))
             (delta (case (getf p :temperament) ((:warm :cheerful :curious) 7) ((:reserved :wary) 4) (t 6)))
             (w (social-change (social-remember w :chat-day nid (social-day w)) nid delta))
             (h (world-hero w))
             (help (and (member rank '("Friend" "Confidant") :test #'equal)
                        (cond ((<= (hero-hp h) (- (hero-max-hp h) 2)) :hp)
                              ((<= (hero-ink h) (- (hero-max-ink h) 2)) :ink)))))
        (when help (setf w (handle-gain w (list :gain help 2))))
        (values w (format nil "~A ~A ~A"
                          (case (getf p :temperament)
                            (:warm "It is good to have company.")
                            (:curious "What have you learned on your travels?")
                            (:reserved "Thank you for listening without rushing me.")
                            (:dutiful "A little conversation makes the work easier.")
                            (:bold "Tell me about the roads beyond our gates.")
                            (:wary "You came back. Perhaps I judged too quickly.")
                            (:cheerful "I saved a funny story for you!")
                            (t "The seasons give us things worth remembering."))
                          (cond ((and (social-memory w :forbidden-magic nid) (plusp (weaving-suspicion w (npc-village-id nid))))
                               "I saw you compose a forbidden field. Help us safely and perhaps I can trust you again.")
                              ((social-memory w :heard nid) "My neighbor told me about your help. Kindness travels quickly.")
                              (t (getf p :voice)))
                          
                          (case help (:hp "Here, eat with me. (+2 hearts)")
                            (:ink "Take a little of my ink. (+2 ink)")
                            (t (if (member rank '("Friend" "Confidant") :test #'equal) "Come back anytime, Poko." ""))))))))

(defun social-give (w nid)
  (let ((kind (social-preference nid)))
    (cond ((eql (social-memory w :gift-day nid -1) (social-day w))
           (values w "You've already given me something today. Keep your supplies."))
          ((not (social-resource-p w kind))
           (values w (format nil "You don't have ~A to spare." (social-resource-label kind))))
          (t (values (social-change (social-remember (social-pay w kind) :gift-day nid (social-day w)) nid 9)
                     (case kind (:ink "Ink! Now I can finish the page I began yesterday. Thank you, Poko.")
                       (:mon "This will help replace my worn tools. You remembered my work.")
                       (t "A meal shared with a neighbor tastes much better. Thank you!")))))))

(defun social-favor (w nid)
  (let ((state (social-memory w :favor nid)) (v (npc-village-id nid)) (kind (social-favor-kind nid)))
    (cond ((eq state :complete) (values w "You've already helped me. I won't forget it."))
          ((null state)
           (values (social-remember (social-remember w :favor nid :accepted) :raid-baseline nid
                                     (world-flag w (list :raid-clears v) 0))
                   (social-favor-description nid)))
          ((not (social-favor-ready-p w nid)) (values w (social-favor-description nid)))
          (t
           (let* ((w (if (eq kind :raid) w (social-pay w kind)))
                  (w (social-change (social-remember w :favor nid :complete) nid 14))
                  (w (social-share-good-news (change-reputation w v 6) nid)))
             (values (world-hero-update w (lambda (h) (hero-with h :mon (+ (hero-mon h) 7))))
                     "You kept your word! I'll tell my neighbors what you did. Please take these seven mon."))))))

(defun social-history (v)
  (case v
    (:petalbrook "The humans cut our elder grove and fenced the springs. We still remember the lost homes.")
    (:sunreed "A magical fire burned our granary. We cannot cast spells ourselves; that power frightened our families.")
    (:whitepine "Magic brought down our winter watchtower. We learned to fear what we could not defend against.")
    (:lotus-landing "Human hunters trapped our families in these reeds. We fled to the islands; some never came home.")))

(defun social-choose-stance (w nid choice)
  "The resident remembers a single position. Explicit faction choices are
the only social action that intentionally changes the paired village too."
  (if (social-memory w :stance nid)
      (values w "I remember what you told me before.")
      (let* ((v (npc-village-id nid)) (rival (social-rival v))
             (temper (getf (resident-of nid) :temperament))
             (w (social-remember w :stance nid choice)))
        (multiple-value-bind (bond local other accord response)
            (ecase choice
              (:bridge (values (if (member temper '(:wary :reserved)) 5 9) 3 2 1
                               "You did not excuse what happened, but you didn't blame every neighbor for it either. Perhaps we could speak across the road again."))
              (:side (values (if (member temper '(:wary :bold)) 9 -3) 5 -6 -1
                             (if (member temper '(:wary :bold))
                                 "You understand why I want our people to stand apart. The other village will hear what we said."
                                 "I know that some are afraid, but blaming everyone will hurt innocent people.")))
              (:dismiss (values -8 -4 0 -1 "It matters to us, Poko. Calling our pain unimportant will not make it disappear.")))
          (let* ((w (social-change w nid bond))
                 (w (change-reputation (change-reputation w v local) rival other))
                 (k (list :social-accord v)))
            (values (world-set-flag w k (max -24 (min 24 (+ (social-accord w v) accord)))) response))))))

(defun social-witness-magic (w pp village)
  "Only nearby civilian witnesses remember alarming magic; village law still
handles the public reputation penalty independently."
  (let ((next w))
    (dolist (e (world-of-kind w :frontier-folk) next)
      (let ((nid (entity-prop e :npc)))
        (when (and (eq (npc-village-id nid) village) (< (xz-distance pp (entity-pos e)) 7.0))
          (setf next (social-change next nid (if (> (getf (resident-of nid) :courage) .7) -1 -3))))))))

(defun social-row-y (g index)
  (+ (if (eq (getf (game-scene g) :social-stage) :stance) 500 470) (* 36 index)))
(defun social-menu-p (g) (member (getf (game-scene g) :social-stage) '(:hub :stance)))
(defun social-options (g)
  "Rows: (action label detail enabled). Index zero is always the safe exit."
  (let* ((scene (game-scene g)) (nid (getf scene :npc)) (w (game-world g))
         (state (social-memory w :favor nid)) (kind (social-preference nid)))
    (if (eq (getf scene :social-stage) :stance)
        (list (list :hub "Back" "No position chosen." t)
              (list :bridge "We can heal the road together" "Local +3 / other village +2" t)
              (list :side "Your village should stand apart" "Local +5 / other village -6" t)
              (list :dismiss "Forget the past" "Local -4 / friendship -8" t))
        (list (list :leave (if (getf scene :shop) "Trade / finish" "Say goodbye") "Return to the village." t)
              (list :chat "Get to know them" (if (eql (social-memory w :chat-day nid -1) (social-day w)) "Talked today." "Listen to their story.") t)
              (list :favor (case state (:complete "Favor completed") (:accepted (if (social-favor-ready-p w nid) "Complete favor" "Review favor")) (t "Ask how to help"))
                    (if (eq state :complete) "They remember your help." (social-resource-label (social-favor-kind nid))) t)
              (list :gift "Give a thoughtful gift" (format nil "~A~A" (social-resource-label kind)
                         (if (eql (social-memory w :gift-day nid -1) (social-day w)) " / given today" "")) t)
              (list :stance "Discuss the two peoples" (if (social-memory w :stance nid) "Your choice is remembered." "Take a position on the old conflict.") t)))))

(defun social-hub (g)
  (game-with g :menu 0 :scene (list :npc (getf (game-scene g) :npc) :shop (getf (game-scene g) :shop)
                                   :social-stage :hub :effects nil)))
(defun social-apply-base (g)
  "Finish the ordinary dialogue exactly once before offering optional choices."
  (let* ((scene (game-scene g)) (nid (getf scene :npc))
         (w (apply-effects (game-registry g) (game-world g) (getf scene :effects)))
         (w (social-introduce w nid)))
    (social-hub (game-with g :world w))))
(defun social-response (g w text)
  (let* ((nid (getf (game-scene g) :npc)) (old (game-world g))
         (tier (find-if (lambda (n) (and (not (social-memory old n nid)) (social-memory w n nid))) '(25 50)))
         (text (if tier (format nil "~A ~A" text (if (= tier 25)
                    "Friendship earned! (+3 mon, +1 ink pot)" "Confidant earned! (+5 mon, +1 rice ball)")) text))
         (w (if (and (not (eq old w)) (not (side-trip-p g))) (world-set-flag w :social-save-pending t) w)))
    (dialogue-start (game-with g :world w :menu 0
      :scene (list :npc nid :shop (getf (game-scene g) :shop) :effects nil :social-stage :response
                   :lines (list (list (resident-name (resident-of nid)) text)) :line 0)))))

(defun social-flush-save (g)
  (if (and (eq (game-mode g) :explore) (world-flag (game-world g) :social-save-pending))
      (game-request (game-with g :world (world-set-flag (game-world g) :social-save-pending nil)) '(:save :auto))
      g))

(defun social-select (g index)
  (let* ((row (nth index (social-options g))) (action (first row))
         (w (game-world g)) (nid (getf (game-scene g) :npc)))
    (when (and row (fourth row))
      (case action
        (:leave (end-talk g))
        (:hub (social-hub g))
        (:stance (if (social-memory w :stance nid)
                     (social-response g w (format nil "I remember your position: ~A." (case (social-memory w :stance nid)
                         (:bridge "you believed both villages could heal") (:side "you asked us to stand apart") (t "you dismissed our history"))))
                     (game-with g :menu 0 :scene (list :npc nid :shop (getf (game-scene g) :shop) :social-stage :stance :effects nil))))
        (otherwise
         (multiple-value-bind (next response)
             (case action (:chat (social-daily-chat w nid)) (:gift (social-give w nid)) (:favor (social-favor w nid))
               ((:bridge :side :dismiss) (social-choose-stance w nid action)))
           (social-response g next response)))))))

(defun social-talk-advance (g)
  (let* ((scene (game-scene g)) (line (getf scene :line 0)) (stage (getf scene :social-stage)))
    (cond ((social-menu-p g) (or (social-select g (game-menu g)) g))
          ((not (dialogue-complete-p g)) (dialogue-reveal g))
          ((eq stage :response) (social-hub g))
          ((< (1+ line) (length (getf scene :lines)))
           (dialogue-start (game-with g :scene (list* :line (1+ line) (remove-key scene :line)))))
          ((social-resident-p (getf scene :npc)) (social-apply-base g))
          (t (end-talk g)))))

(defun social-journal-text (w nid)
  (format nil "~A (~@D). ~A~A Close to: ~{~A~^, ~}."
    (social-rank (social-score w nid)) (social-score w nid)
    (case (social-memory w :favor nid) (:accepted (format nil "Favor: ~A. " (social-resource-label (social-favor-kind nid))))
      (:complete "Favor fulfilled. ") (t ""))
    (case (social-memory w :stance nid) (:bridge "Supports reconciliation.") (:side "Remembers your faction choice.")
      (:dismiss "Remembers your dismissal.") (t ""))
    (mapcar (lambda (id) (resident-name (resident-of id))) (social-connections nid))))

(defun social-view-clearance (packed focus eye)
  "The worst clearance of the sightline against scenery footprints.
   A camera inside a pillar or house loses to the opposite shoulder."
  (let ((score 5.0))
    (loop for i from 0 below (length packed) by 3
          for x = (aref packed i) for z = (aref packed (+ i 1)) for r = (aref packed (+ i 2))
          for obstacle = (v3 x 0 z)
          when (and (< (xz-distance obstacle focus) (+ 7.0 r)) (> (xz-distance obstacle focus) .3))
            do (let* ((near (segment-nearest-xz focus eye obstacle))
                      (clear (- (xz-distance near obstacle) r .14)))
                 (setf score (min score clear))))
    score))
(defun social-camera (g)
  "Frame both speakers above the dialogue folio. Choose a short, collision-
   checked shoulder view; use the opposite side when scenery is in the way."
  (let* ((nid (getf (game-scene g) :npc))
         (e (find nid (world-of-kind (game-world g) :frontier-folk) :key (lambda (e) (entity-prop e :npc)))))
    (when e
      (let* ((p (player-pos (game-player g))) (ep (entity-pos e))
             (terrain (game-terrain g)) (q (terrain-point terrain (v3-x ep) (v3-z ep)))
             (d (v3- q p)) (len (max .25 (xz-distance p q)))
             (ux (/ (v3-x d) len)) (uz (/ (v3-z d) len))
             (center (v3+ (v3* (v3+ p q) .5) (v3 0 .9 0)))
             (best nil) (best-score -1000.0))
        (dolist (candidate '((3.6 -.70 1.35) (-3.6 -.70 1.35) (3.1 .55 1.55) (-3.1 .55 1.55)
                             (2.7 -1.25 2.0) (-2.7 -1.25 2.0) (2.1 1.4 2.3) (-2.1 1.4 2.3)))
          (destructuring-bind (side along height) candidate
            (let* ((x (+ (v3-x center) (* side uz) (* along ux)))
                   (z (+ (v3-z center) (* (- side) ux) (* along uz)))
                   (eye (v3 x (max (+ (v3-y center) height) (+ 1.0 (terrain-height terrain x z))) z))
                   (score (social-view-clearance (destructible-colliders g) center eye)))
              (when (> score best-score) (setf best eye best-score score))
              (when (> score .18) (return)))))
        (make-camera :eye best :target (v3+ center (v3 0 -.38 0)) :fov .92)))))
