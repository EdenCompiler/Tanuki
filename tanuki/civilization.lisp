;;;; civilization.lisp — persistent settlement production, shipment and damage.
;;;; One economy update every 20 live seconds, independent of render distance.
;;;; Food and tools move as cargo rather than respawning out of thin air.
(in-package :tanuki)

(defconstant +civic-period+ 20f0)
(defvar *city-terrain* nil) ; bound to live terrain for expansion site validation
;; id, sector, initial residents, initial food, background food, food per farm,
;; tools made per period. Population represents the households behind NPCs.
(defparameter +civic-profiles+
  '((:petalbrook "Lanterns and orchards" 48 28 2 4 0)
    (:sunreed "Textiles and commerce" 54 27 1 0 2)
    (:whitepine "Timber and mountain tools" 48 26 0 0 4)
    (:lotus-landing "Rice and fishing" 54 45 3 7 0)
    (:goldgrain "Grain and flour" 72 52 0 9 0)
    (:ironvale "Stone and metal tools" 60 28 0 0 9)))

;; Shipments arrive one economic turn after the source pays them.
(defparameter +civic-routes+
  '((:goldgrain :sunreed :food 12)
    (:goldgrain :whitepine :food 12)
    (:lotus-landing :ironvale :food 15)
    (:lotus-landing :petalbrook :food 5)
    (:ironvale :goldgrain :tools 3)
    (:ironvale :lotus-landing :tools 2)
    (:ironvale :petalbrook :tools 2)
    (:whitepine :goldgrain :tools 2)
    (:whitepine :lotus-landing :tools 1)
    (:sunreed :whitepine :tools 1)))

(defun civic-profile (id) (assoc id +civic-profiles+))
(defun civic-state (w id)
  (or (world-flag w (list :civic id))
      (let ((p (civic-profile id)))
        (list :population (or (third p) 0) :food (or (fourth p) 0) :tools 10
              :hunger 0 :refugees 0 :lost 0 :status :stable
              :produced 0 :consumed 0 :received 0 :sent 0))))

(defun civic-write (w id state) (world-set-flag w (list :civic id) state))
(defun civic-update (w id fn)
  (civic-write w id (funcall fn (copy-list (civic-state w id)))))
(defun civic-adjust-food (w id delta)
  (civic-update w id (lambda (s) (setf (getf s :food) (max 0 (min (history-storage-capacity w id) (+ (getf s :food) delta)))) s)))
(defun civic-closed-p (w id)
  (or (world-flag w (list :civic-ruined id))
      (zerop (getf (civic-state w id) :population))))
(defun civic-activate (w)
  (if (world-flag w :civic-active) w
      (world-set-flag (world-set-flag w :civic-active t) :civic-turn (floor (world-clock w) +civic-period+))))

(defun civic-structure-p (e)
  (and e (not (entity-prop e :civic-planned)) (member (entity-kind e) '(:frontier-house :frontier-stall :village-well :village-hall
                                  :village-gate :village-garden :frontier-lantern :civic-farm :artifact-workbench :history-invention :history-monument))))
(defun civic-destroyed-p (e) (and e (entity-prop e :civic-destroyed)))
(defun civic-health (e)
  (entity-prop e :civic-hp (case (entity-kind e)
                            (:history-invention 14) (:history-monument 15) (:village-hall 22) (:frontier-house 12) (:village-well 10)
                            (:village-gate 12) (:artifact-workbench 12) (:civic-farm 6) (:frontier-stall 6)
                            (:village-garden 4) (otherwise 4))))
(defun civic-radius (e)
  (case (entity-kind e)
    (:frontier-house (* (entity-prop e :size 1f0) (architect-house-radius
              (entity-prop e :theme :orchard) (entity-prop e :house-seed (entity-id e)) (entity-prop e :house-role :home))))
    (:village-hall (village-hall-radius (entity-prop e :theme :orchard))) (:village-well 1.7f0) (:frontier-stall 1.45f0)
    (:history-invention .90f0) (:history-monument .70f0) (:artifact-workbench 1.0f0) (:village-gate 4.8f0) (:village-garden 2.8f0) (:civic-farm 4.7f0) (otherwise .65f0)))

(defun civic-structure-circles (e)
  "Exact collision footprints used by FLORA's static scenery builder."
  (let* ((p (entity-pos e)) (x (v3-x p)) (z (v3-z p)) (yaw (entity-prop e :yaw 0f0)))
    (case (entity-kind e)
      ((:frontier-house :village-hall) (room-wall-circles e))
      ((:village-well :frontier-stall :history-monument :history-invention) (list (list x z (civic-radius e))))
      (:village-gate (loop for d in '(-4f0 4f0)
                           collect (list (+ x (* d (cos yaw))) (- z (* d (sin yaw))) .82f0)))
      (:village-garden (multiple-value-bind (xx zz) (around x z yaw 0f0 -1.1f0) (list (list xx zz .37f0))))
      (otherwise nil))))

(defun civic-damage (w e amount &optional (cause :unknown))
  "Damage a physical structure. Ruins remain in the saved entity list, but
   stop producing supplies and lose the original intact collider."
  (unless (and (civic-structure-p e) (not (civic-destroyed-p e)) (plusp amount))
    (return-from civic-damage w))
  (let* ((w (civic-activate w)) (id (entity-id e)) (village (entity-prop e :village))
         (hp (max 0 (- (civic-health e) (ceiling amount)))) (at (entity-pos e))
         (next (world-update w id (lambda (q) (entity-with-props q (list :civic-hp hp :civic-destroyed (zerop hp)))))))
    (setf next (military-alarm next village))
    (setf next (world-flourish next :burst (v3-x at) (v3-z at) :lift .65 :hue :dust
                              :size (if (zerop hp) 2.7f0 .7f0) :life .7))
    (when (zerop hp)
      (setf next (world-set-flag next :civic-destroyed-circles
                     (append (civic-structure-circles e) (world-flag next :civic-destroyed-circles))))
      (when (entity-prop e :city-district) (setf next (city-refresh-colliders next)))
      (when (member (entity-kind e) '(:history-monument :history-invention))
        (setf next (history-refresh-colliders next)))
      (when village
        (setf next (history-record next :destruction village
                     (format nil "~A in ~A was destroyed~A."
                       (or (entity-prop e :history-title) (string-capitalize (string-downcase (symbol-name (entity-kind e)))))
                       (history-town-name village) (if (eq cause :player) " by the Wanderer" ""))
                     :actor (and (eq cause :player) :player) :subject id
                     :landmark (member (entity-kind e) '(:village-hall :history-monument :history-invention)))))
      (when village
        (unless (creative-world-p next) (setf next (change-reputation next village -9)))
        (when (and (eq (entity-kind e) :village-hall) (not (entity-prop e :city-district)))
          (setf next (world-set-flag next (list :civic-ruined village) t))
          ;; The central storehouse burns/collapses. Cargo already sent is unaffected.
          (setf next (civic-update next village
                       (lambda (s) (setf (getf s :food) 0 (getf s :tools) 0 (getf s :status) :ruined) s))))
        (setf next (world-note next (format nil "~A: ~A destroyed." (second (village-by-id village))
                                            (case (entity-kind e) (:civic-farm "field") (:village-hall "granary hall")
                                              (:frontier-house "house") (otherwise "structure")))))))
    next))

(defun civic-area-damage (w center radius amount &optional yaw)
  (reduce (lambda (state e)
            (if (and (or (and (civic-structure-p e) (not (civic-destroyed-p e))) (military-soldier-active-p state e) (eco-wild-p e))
                     (< (xz-distance center (entity-pos e)) (+ radius (if (or (military-soldier-p e) (eco-wild-p e)) .5f0 (civic-radius e))))
                     (or (null yaw) (in-cone-p (v3-x center) (v3-z center) yaw
                                               (v3-x (entity-pos e)) (v3-z (entity-pos e)) 1.3)))
                (cond ((eco-wild-p e) (eco-hit state e amount center)) ((military-soldier-p e) (military-damage state e amount)) (t (civic-damage state e amount :player))) state))
          (world-entity-list w) :initial-value w))

(defun civic-field-damage (w field damage)
  "Use the field volume (with a ground-level structure's center), not a global
   village switch. A stationary fire or arcane field damages local objects."
  (if (plusp damage)
      (reduce (lambda (state e)
                (if (and (or (and (civic-structure-p e) (not (civic-destroyed-p e))) (military-soldier-active-p state e) (eco-wild-p e))
                         (weave-contains-p field (entity-pos e)))
                    (cond ((eco-wild-p e) (eco-hit state e damage (entity-pos e))) ((military-soldier-p e) (military-damage state e damage)) (t (civic-damage state e damage :player))) state))
              (world-entity-list w) :initial-value w) w))

(defun civic-projectile-target (w p q)
  (let ((best nil) (time 2f0))
    (dolist (e (world-entity-list w) (values best time))
      (when (and (or (and (civic-structure-p e) (not (civic-destroyed-p e))) (military-soldier-active-p w e))
                 (< (xz-distance p (entity-pos e)) (+ (if (or (military-soldier-p e) (eco-wild-p e)) .5f0 (civic-radius e)) (xz-distance p q) 1f0)))
        (let ((u (projectile-circle-entry p q (entity-pos e) (+ (if (or (military-soldier-p e) (eco-wild-p e)) .5f0 (civic-radius e)) .15f0))))
          (when (and u (< u time)) (setf best e time u)))))))

(defun civic-farm-fraction (w id)
  (let ((n (length (village-farm-layout id))))
    (if (zerop n) 0f0
        (/ (count-if (lambda (e) (and (eq (entity-prop e :village) id) (not (civic-destroyed-p e)) (not (entity-prop e :civic-planned))))
                     (world-of-kind w :civic-farm))
           (float n 1f0)))))

(defun civic-demand (s) (ceiling (getf s :population 0) 6))
(defun civic-deliver-cargo (w)
  (let ((cargo (world-flag w :civic-cargo)))
    (dolist (shipment cargo)
      (destructuring-bind (from to kind amount) shipment
        (declare (ignore from))
        (unless (civic-closed-p w to)
          (setf w (civic-update w to
                     (lambda (s)
                       (incf (getf s kind 0) amount)
                       (when (eq kind :food) (incf (getf s :received 0) amount))
                       s))))))
    (world-set-flag w :civic-cargo nil)))

;;; Founding mode uses the preplanned lots as construction blueprints.
;;; The unbuilt lots have no rendering, damage, interaction or solid collision.
(defun civic-building-count (w id kind)
  (count-if (lambda (e) (and (eq (entity-prop e :village) id) (not (civic-destroyed-p e))
                            (not (entity-prop e :civic-planned)))) (world-of-kind w kind)))
(defun civic-unbuilt-circles (w)
  (world-set-flag w :civic-unbuilt-circles
    (loop for e in (world-entity-list w) when (entity-prop e :civic-planned)
          append (civic-structure-circles e))))
(defun civic-growth-p (w) (world-flag w :founding-world))
(defun civic-territory (w id)
  (if (civic-growth-p w)
      (min 180f0 (+ 12f0 (* 1.65f0 (getf (civic-state w id) :population))))
      56f0))
(defun civic-territory-owner (w pos)
  (let ((best nil) (score 1f0))
    (dolist (v +frontier-villages+ best)
      (unless (civic-closed-p w (first v))
        (let ((d (/ (village-distance v pos) (civic-territory w (first v)))))
          (when (< d score) (setf best (first v) score d)))))))
(defun civic-founded-world (w)
  (if (civic-growth-p w) w
      (let ((w (world-set-flag (civic-activate w) :founding-world t)))
        (dolist (id (mapcar #'first +civic-profiles+))
          (let* ((v (village-by-id id))
                 (houses (sort (remove-if-not (lambda (e) (and (eq (entity-prop e :village) id) (member (entity-prop e :house-role) '(:home :cottage))))
                                               (copy-list (world-of-kind w :frontier-house))) #'<
                               :key (lambda (e) (village-distance v (entity-pos e)))))
                 (index (position id +civic-profiles+ :key #'first))
                 (seed (world-flag w :world-seed 0))
                 (variation (if (zerop seed) 0 (mod (+ seed (* 97 index) (* seed (1+ index))) 7)))
                 (founders (+ 4 (mod (+ index variation) 3)))
                 (starter (mapcar #'entity-id (subseq houses 0 2))))
            (setf w (civic-write w id
                       (list :population founders :food (+ 18 variation) :tools 5 :wood (+ 8 (mod variation 3)) :stone 6
                             :hunger 0 :refugees 0 :refugee-stock 0 :lost 0 :births 0 :immigrants 0
                             :status :stable :produced 0 :consumed 0 :received 0 :sent 0 :growth-age 0))
                  w (military-write w id (list :troops 0 :weapons 2 :armor 0 :casualties 0 :recruits 0 :desertions 0)))
            (dolist (e (world-entity-list w))
              (when (and (eq (entity-prop e :village) id)
                         (or (and (eq (entity-kind e) :frontier-house) (not (member (entity-id e) starter)))
                             (and (eq (entity-kind e) :civic-farm) (> (entity-prop e :farm-index 0) 0))
                             (member (entity-kind e) '(:village-hall :village-gate :village-garden :frontier-stall :frontier-lantern :artifact-workbench))))
                (setf w (world-put w (entity-with-prop e :civic-planned t)))))))
        (history-initialize (life-initialize (civic-unbuilt-circles w))))))
(defun civic-home-count (w id)
  (count-if (lambda (e) (and (eq (entity-prop e :village) id) (member (entity-prop e :house-role) '(:home :cottage))
                            (not (entity-prop e :civic-planned)) (not (civic-destroyed-p e)))) (world-of-kind w :frontier-house)))
(defun civic-role-count (w id role)
  (count-if (lambda (e) (and (eq (entity-prop e :village) id) (eq (entity-prop e :house-role) role)
                            (not (entity-prop e :civic-planned)) (not (civic-destroyed-p e)))) (world-of-kind w :frontier-house)))
(defun civic-buildable (w id kind &optional roles)
  (let ((v (village-by-id id)))
    (first (sort (remove-if-not (lambda (e) (and (eq (entity-prop e :village) id) (entity-prop e :civic-planned) (or (null roles) (member (entity-prop e :house-role) roles))))
                               (copy-list (world-of-kind w kind))) #'<
                 :key (lambda (e) (village-distance v (entity-pos e)))))))
(defun civic-growth-step (w)
  "Resources and people drive expansion, never the player's proximity.
   Every completed building is a real existing blueprint with shared collision."
  (unless (civic-growth-p w) (return-from civic-growth-step w))
  (let ((changed nil))
    (dolist (id (mapcar #'first +civic-profiles+))
      (unless (civic-closed-p w id)
        (let* ((s (copy-list (civic-state w id))) (pop (getf s :population)) (age (incf (getf s :growth-age 0)))
               (home (civic-home-count w id)) (cap (* 4 home))
               (healthy (and (zerop (getf s :hunger)) (>= (getf s :food) (+ 3 (* 2 (civic-demand s))))))
               (farms (length (village-farm-layout id)))
               (kind (cond ((and (plusp farms) (< (civic-building-count w id :civic-farm) (min farms (max 1 (ceiling pop 7))))) :civic-farm)
                           ((and (>= pop (- cap 2)) (civic-buildable w id :frontier-house '(:home :cottage))) :residence)
                           ((and (>= pop 10) (zerop (civic-role-count w id :shop)) (civic-buildable w id :frontier-house '(:shop))) :shop)
                           ((and (>= pop 16) (zerop (civic-role-count w id :workshop)) (civic-buildable w id :frontier-house '(:workshop))) :workshop)
                           ((and (>= pop 20) (zerop (civic-role-count w id :storehouse)) (civic-buildable w id :frontier-house '(:storehouse))) :storehouse)
                           ((and (>= pop 12) (zerop (civic-building-count w id :frontier-stall))) :frontier-stall)
                           ((and (>= pop 18) (zerop (civic-building-count w id :village-hall))) :village-hall)
                           ((and (>= pop 15) (eq (village-culture id) :human)
                                 (zerop (civic-building-count w id :artifact-workbench))) :artifact-workbench)
                           ((>= pop 24) (find-if (lambda (k) (civic-buildable w id k))
                                                  '(:frontier-stall :village-garden :village-gate :frontier-lantern)))))
               (lot (and kind (case kind (:residence (civic-buildable w id :frontier-house '(:home :cottage)))
                                         ((:shop :workshop :storehouse) (civic-buildable w id :frontier-house (list kind)))
                                         (otherwise (civic-buildable w id kind))))))
          (when (and healthy (> pop 1))
            (incf (getf s :wood 0) (max 1 (floor pop 4)))
            (incf (getf s :stone 0) (max 1 (floor pop 6)))
            (when (and lot (>= (getf s :wood) 5) (>= (getf s :stone) 3) (plusp (getf s :tools)))
              (decf (getf s :wood) 5) (decf (getf s :stone) 3) (decf (getf s :tools))
              (setf w (world-put w (entity-with-prop lot :civic-planned nil)) changed t)
              (when (eq kind :residence) (incf cap 4))
              (setf w (world-note w (format nil "~A constructed a ~A." (second (village-by-id id)) (string-downcase (symbol-name kind))))))
            ;; Each new person consumes food and requires an available bed.
            (when (and (evenp age) (< pop cap) (< pop 96))
              (incf (getf s :population))
              ;; Every third growth opportunity is a birth; the others are
              ;; settlers from the surrounding frontier attracted by shelter.
              (if (zerop (mod age 6)) (incf (getf s :births 0)) (incf (getf s :settlers 0)))
              (decf (getf s :food) 2)))
          (setf (getf s :wood) (min 250 (getf s :wood 0)) (getf s :stone) (min 250 (getf s :stone 0)))
          (setf w (civic-write w id s)))))
    ;; Refugees seek a supplied village of their own culture and occupy a
    ;; real free bed. Each is moved exactly once; the source keeps history.
    (dolist (origin (mapcar #'first +civic-profiles+))
      (let* ((s (civic-state w origin))
             (dest (and (plusp (getf s :refugee-stock 0))
                        (find-if (lambda (id)
                                   (let ((d (civic-state w id)))
                                     (and (not (eq origin id)) (eq (village-culture origin) (village-culture id))
                                          (not (civic-closed-p w id)) (zerop (getf d :hunger))
                                          (> (getf d :food) 6)
                                          (< (getf d :population) (* 4 (civic-home-count w id))))))
                                 (mapcar #'first +civic-profiles+)))))
        (when dest
          (setf w (civic-update w origin (lambda (q) (decf (getf q :refugee-stock)) q))
                w (civic-update w dest (lambda (q) (incf (getf q :population)) (incf (getf q :immigrants 0)) q))))))
    (if changed (civic-unbuilt-circles w) w)))

(defun civic-tick (w)
  "Simultaneous production/consumption, then dispatch. Cargo conservation:
   every sent unit leaves its producer immediately and arrives next turn.
   Local production depends on actual surviving farm plots and tools."
  (let ((w (civic-activate w)))
    ;; Reset counters before receipt of real cargo.
    (dolist (p +civic-profiles+)
      (setf w (civic-update w (first p) (lambda (s) (setf (getf s :received) 0 (getf s :sent) 0) s))))
    (setf w (civic-deliver-cargo w))
    (dolist (p +civic-profiles+)
      (destructuring-bind (id sector initial reserve local per-farm tools) p
        (declare (ignore sector reserve))
        (let* ((s (copy-list (civic-state w id))) (was (getf s :status))
               (closed (civic-closed-p w id)) (pop (getf s :population))
               (factor (if (plusp (getf s :tools)) 1f0 .60f0))
               (weather (case (season-at (world-clock w)) (:winter .75f0) (:autumn 1.15f0) (otherwise 1f0)))
               (production (if closed 0 (floor (* (+ local (if (civic-growth-p w) (+ 2 (ceiling pop 6)) 0) (* per-farm (length (village-farm-layout id)) (civic-farm-fraction w id)))
                                                      factor weather (history-food-factor w id) (life-workforce-factor w id) (if (civic-growth-p w) (min 1f0 (/ (float pop 1f0) 5f0)) (min 1f0 (/ (* 1.1f0 pop) initial)))))))
               (need (civic-demand s))
               (harvest (min (history-storage-capacity w id) (+ (getf s :food) production)))
               (fed (min need harvest))
               (deficit (- need fed))
               (hunger (max 0 (+ (getf s :hunger) (if (plusp deficit) deficit -3)))))
          (setf (getf s :food) (- harvest fed)
                (getf s :tools) (if closed 0 (max 0 (min 60 (+ (getf s :tools) tools (history-tool-bonus w id) (if (civic-growth-p w) 2 0) (if (and (plusp per-farm) (plusp pop)) -1 0)))))
                (getf s :produced) production (getf s :consumed) fed
                (getf s :hunger) hunger)
          (when (and (plusp pop) (or closed (>= hunger 12)))
            (let* ((flee (min pop (if closed 4 2)))
                   (lost (if (and (>= hunger 24) (> pop flee)) 1 0)))
              (decf (getf s :population) (+ flee lost))
              (incf (getf s :refugees) flee)
              (when (civic-growth-p w) (incf (getf s :refugee-stock 0) flee))
              (incf (getf s :lost) lost)))
          (setf (getf s :status)
                (cond (closed :ruined) ((>= hunger 12) :famine) ((plusp deficit) :shortage)
                      ((< (getf s :food) need) :low) (t :stable)))
          (setf w (civic-write w id s))
          (when (and (not (eq was (getf s :status))) (member (getf s :status) '(:shortage :famine :ruined)))
            (setf w (world-note w (format nil "~A: ~A. Food ~D, population ~D."
                                         (second (village-by-id id)) (string-capitalize (symbol-name (getf s :status)))
                                         (getf s :food) (getf s :population))))))))
    (let ((cargo nil))
      (dolist (route +civic-routes+)
        (destructuring-bind (from to kind quota) route
          (unless (or (civic-closed-p w from) (civic-closed-p w to) (border-blocks-trade-p w from to))
            (let* ((s (civic-state w from)) (reserve (if (eq kind :food) (if (civic-growth-p w) (+ 5 (* 3 (civic-demand s))) (* 2 (civic-demand s))) 3))
                   (qty (max 0 (min (+ quota (history-trade-bonus w from)) (- (getf s kind) reserve)))))
              (when (plusp qty)
                (setf w (civic-update w from (lambda (s) (decf (getf s kind) qty)
                                                                (when (eq kind :food) (incf (getf s :sent) qty)) s)))
                (push (list from to kind qty) cargo))))))
      (setf w (world-set-flag w :civic-cargo (nreverse cargo))))
    (history-tick (civic-road-work-step (life-economy-step (border-war-step (artifact-economy-step (military-economy-step (city-growth-step (civic-growth-step w))))))))))

(defun civic-live-step (g)
  (if (or (and (side-trip-p g) (not (creative-p g))) (active-arena (game-world g))) g
      (let* ((w (civic-activate (game-world g))) (turn (floor (world-clock w) +civic-period+))
             (prev (world-flag w :civic-turn turn)))
        (when (> turn prev)
          (let ((*city-terrain* (game-terrain g)))
            (loop for i from (1+ prev) to turn do (setf w (civic-tick w))))
          (setf w (world-set-flag w :civic-turn turn)))
        (if (eq w (game-world g)) g (game-with g :world w)))))

(defun civic-resident-present-p (w e)
  ;; NPC population representatives become refugees/absent as population falls.
  (let* ((nid (entity-prop e :npc)) (id (and nid (npc-village-id nid))) (p (civic-profile id)))
    ;; Atlas contacts have authored persistent identities and their own
    ;; schedule, rather than valley population life-status records.
    (when (and (eq (entity-kind e) :frontier-folk)
               (atlas-npc-id-p nid) (fboundp 'campaign-atlas-npc-info) (campaign-atlas-npc-info w nid))
      (return-from civic-resident-present-p t))
    (when (and (eq (entity-kind e) :frontier-folk) (life-enabled-p w))
      (return-from civic-resident-present-p (life-alive-p e)))
    (or (null p) (not (world-flag w :civic-active))
        (< (getf (resident-of nid) :index) (if (civic-growth-p w) (getf (civic-state w id) :population) (ceiling (* 24 (/ (getf (civic-state w id) :population) (third p)))))))))

(defun civic-resident-line (w id)
  (when (and id (world-flag w :civic-active))
    (case (getf (civic-state w id) :status)
      (:ruined "Our hall is gone. Our people are leaving; the caravans cannot trade here.")
      (:famine "The imported grain never came. Families are hungry and some have fled.")
      (:shortage "The market has run short of meals. We are rationing food.")
      (:low "We are living on our last reserves until the next convoy."))))

;;; Procedural intact farm and wreckage. Individual models are immutable in
;;; the frame, and their physical collider disappears when the structure falls.
(define-model civic-farm-model (theme clock)
  (:let ((crop (if (eq theme :fen) (rgb .44 .65 .23) (rgb .84 .66 .27)))
         (growth (+ .28f0 (* .72f0 (smoothstep 0f0 17f0 (mod clock 20f0)))))
         (winter (if (eq (season-at clock) :winter) .68f0 1f0))))
  (part plot :mesh :box :surface :stone :at (0 .045 0) :scale (4.6 .05 3.1) :color (rgb .29 .18 .10))
  (each (i 6)
    (part row :mesh :box :surface :timber :at (0 .12 (- (* i .96) 2.4)) :scale (4.4 .075 .30) :color (rgb .41 .27 .15)))
  (each (i 54)
    (part stalk :mesh :tuft :surface :leaf :at ((- (* (mod i 9) .96) 3.84) .18 (- (* (floor i 9) .96) 2.4))
          :rot (0 (* .8 (mod i 5)) 0) :scale (.30 (* growth winter (+ .65 (* .07 (sin (+ i (* clock .6)))))) .30) :color crop :sway .24))
  (each (i 4)
    (part post :mesh :cylinder :surface :timber :at ((if (evenp i) -4.7 4.7) 0 (if (< i 2) -3.2 3.2))
          :scale (.08 .65 .08) :color (rgb .47 .29 .15))))

(define-model civic-ruin-model (size farm seed)
  (part scorch :mesh :disc :at (0 .075 0) :scale (size 1 size) :color (rgb .18 .12 .085) :surface :stone)
  (each (i 9)
    (part debris :mesh :box :surface :timber :at ((* size .65 (sin (+ (* i 2.4) seed))) .18 (* size .65 (cos (+ (* i 2.4) seed))))
          :rot ((* .15 (sin i)) (+ seed (* i 1.7)) (* .27 (cos i)))
          :scale ((if farm .23 (* size .32)) (if farm .05 .13) (if farm .3 .21))
          :color (if farm (rgb .28 .19 .08) (rgb .35 .25 .17)))))
(defun civic-ruin-parts (e root) (civic-ruin-model root (max .7 (min 5f0 (civic-radius e))) (eq (entity-kind e) :civic-farm) (float (mod (entity-id e) 17) 1f0)))

;; Collision arrays are cached per immutable destruction list. Existing
;; static scenery and protected quest/dungeon collision remain untouched.
(defvar *civic-collision-cache* (make-hash-table :test #'eq :weakness :key))
(defun destructible-colliders (g)
  (let* ((base (game-colliders g)) (w (game-world g))
         (destroyed (world-flag w :civic-destroyed-circles))
         (unbuilt (world-flag w :civic-unbuilt-circles)) (scars (world-flag w :land-scars))
         (open (world-flag w :open-building-doors))
         (city (world-flag w :city-colliders))
         (history (world-flag w :history-colliders))
         (prior (gethash base *civic-collision-cache*)))
    (if (and prior (eq (first prior) destroyed) (eq (second prior) scars)
             (eq (third prior) unbuilt) (eq (fourth prior) open) (eq (fifth prior) city) (eq (sixth prior) history))
        (seventh prior)
        (let ((keys (make-hash-table :test #'equal))
              (data (make-array (length base) :element-type 'single-float :fill-pointer 0 :adjustable t)))
          (labels ((key (x z r) (list (round (* x 1000)) (round (* z 1000)) (round (* r 1000)))))
            (dolist (c (append destroyed unbuilt)) (setf (gethash (apply #'key c) keys) t))
            (when scars
              (dolist (c (scenery-natural-colliders (game-scenery g)))
                (when (civic-scar-at-p scars (first c) (second c)) (setf (gethash (apply #'key c) keys) t))))
            (loop for i from 0 below (length base) by 3
                  unless (gethash (key (aref base i) (aref base (+ i 1)) (aref base (+ i 2))) keys)
                    do (dotimes (j 3) (vector-push-extend (aref base (+ i j)) data))))
          (dolist (circle (append city history))
            (dolist (value circle) (vector-push-extend (float value 1f0) data)))
          ;; A closed door is an independent small blocker. Walls remain
          ;; solid when open. Unbuilt or destroyed buildings have no doors.
          (dolist (e (world-entity-list w))
            (when (and (room-built-p e) (not (room-open-p w e)))
              (dolist (circle (room-door-circles e))
                (dolist (value circle) (vector-push-extend (float value 1f0) data)))))
          (let ((result (make-array (length data) :element-type 'single-float :initial-contents data)))
            (setf (gethash base *civic-collision-cache*) (list destroyed scars unbuilt open city history result)) result)))))

;;; Player facing ledger and sandbox-only simulation controls.
(defun civic-label (w id)
  (let ((s (civic-state w id)))
    (format nil "~A | Food ~D | Pop ~D" (string-capitalize (symbol-name (getf s :status)))
            (getf s :food) (getf s :population))))
(defun civic-supplier-text (id)
  (let ((sources (loop for (a b kind quota) in +civic-routes+ when (and (eq b id) (eq kind :food))
                       collect (format nil "~A (~D)" (second (village-by-id a)) quota))))
    (if sources (locale-format "Food from ~{~A~^, ~}" sources) "Local food production")))
(defun civilization-rows (g)
  (let ((w (game-world g)))
    (append (loop for id in (mapcar #'first +civic-profiles+)
                  collect (let ((id id))
                    (make-menu-row :label (second (village-by-id id))
                                   :value (locale-format "~A F~D" (string-capitalize (symbol-name (getf (civic-state w id) :status)))
                                                  (getf (civic-state w id) :food))
                                   :hint (locale-format "~A. ~A. Population ~D. F = food." (second (civic-profile id))
                                                 (civic-supplier-text id) (getf (civic-state w id) :population))
                                   :action (lambda (g) (push-screen g :civilization-detail :village id)))))
            (list (make-menu-row :label "World history" :hint "Chronicles, living legends and inventions." :action (lambda (g) (push-screen g :history-index)))
                  (make-menu-row :label "Wildlife ecosystem" :hint "Habitat populations, resources and migration records."
                                 :enabled (world-flag w :eco-initialized) :action (lambda (g) (push-screen g :ecosystem))) (back-row)))))
(defun civilization-detail-rows (g)
  (let* ((w (game-world g)) (id (getf (game-scene g) :village)) (s (civic-state w id))
         (cargo (world-flag w :civic-cargo)))
    (list (make-menu-row :label (second (village-by-id id)) :value (string-capitalize (symbol-name (getf s :status))) :hint (second (civic-profile id)))
          (make-menu-row :label "Population" :value (format nil "~D / ~D" (getf s :population) (if (civic-growth-p w) (* 4 (civic-home-count w id)) (third (civic-profile id))))
                         :hint (format nil "~D born; ~D settlers; ~D refugees received; ~D displaced; ~D lost." (getf s :births 0) (getf s :settlers 0) (getf s :immigrants 0) (getf s :refugees) (getf s :lost)))
          (make-menu-row :label "Homes / claim" :value (format nil "~D / ~Dm" (civic-building-count w id :frontier-house) (round (civic-territory w id)))
                         :hint (format nil "Wood ~D; stone ~D. A growing population claims more of the surrounding land." (getf s :wood 0) (getf s :stone 0)))
          (make-menu-row :label "Food reserves" :value (format nil "~D" (getf s :food))
                         :hint (format nil "~D needed each turn. ~D produced; ~D fed." (civic-demand s) (getf s :produced) (getf s :consumed)))
          (make-menu-row :label "Food imports / exports" :value (format nil "~D / ~D" (getf s :received) (getf s :sent))
                         :hint (civic-supplier-text id))
          (make-menu-row :label "Incoming cargo" :value (format nil "~D food" (loop for (a b kind qty) in cargo when (and (eq b id) (eq kind :food)) sum qty))
                         :hint "Dispatched cargo arrives at the next economic tick.")
          (make-menu-row :label "Tools / hunger" :value (format nil "~D / ~D" (getf s :tools) (getf s :hunger))
                         :hint "Tools sustain harvests. Prolonged missing meals drive displacement.")
          (let ((army (military-state w id)))
            (make-menu-row :label "Army/arms/armor"
                           :value (format nil "~D / ~D / ~D" (getf army :troops) (getf army :weapons) (getf army :armor))
                           :hint (format nil "Recruited ~D; casualties ~D; deserted ~D. Smiths need tools; troops need food."
                                         (getf army :recruits) (getf army :casualties) (getf army :desertions))))
          (let ((a (artifact-state w id)))
            (make-menu-row :label "Parts/seals" :value (format nil "~D / ~D" (getf a :parts) (getf a :seals))
                           :hint (if (eq (village-culture id) :human)
                                     (format nil "Human engineering. ~D imported seals operated; humans do not cast." (getf a :used))
                                     (format nil "Lawful Scribes made ~D seals; machinery parts arrive from human workshops." (getf a :made)))))
          (make-menu-row :label "Government" :value (if (eq (village-culture id) :human) "Trade" "Firstborn")
                         :hint (if (eq (village-culture id) :human)
                                   "Trade assembly: engineering and imported enchantments, no independent casting."
                                   "Old-shape council: four Firstborn seats, one Handborn delegate. The loom ban protects the old franchise."))
          (make-menu-row :label "Road construction"
                         :value (format nil "~D / ~D / ~D" (civic-road-count w id 1) (civic-road-count w id 2) (civic-road-count w id 3))
                         :hint (let ((job (world-flag w (list :road-project id))))
                                 (if job (format nil "Straw ~D. Building ~A: ~D/~D work." (getf s :straw 0) (road-stage-name (getf job :stage)) (getf job :work) (getf job :required))
                                     (format nil "Straw ~D. Built straw / stone / cultural road sections." (getf s :straw 0)))))
          (make-menu-row :label "History / research" :hint "Local historical events, inventions and research."
                         :action (lambda (g) (push-screen g :history-town :village id)))
          (make-menu-row :label "Districts / growth" :value (city-tier (getf s :population))
                         :hint "See completed districts and construction demand."
                         :action (lambda (g) (push-screen g :city-districts :village id)))
          (make-menu-row :label "Resident census" :hint "Households, work, child development, needs and savings."
                         :enabled (life-enabled-p w) :action (lambda (g) (push-screen g :life-census :village id)))
          (back-row))))
(defun civic-creative-advance (g)
  (if (not (creative-p g)) g
      (let* ((g (eco-time-skip g +civic-period+)) (w (civic-activate (game-world g))) (clock (+ (world-clock w) +civic-period+))
             (w (world-with w :clock clock))
             (w (let ((*city-terrain* (game-terrain g)))
                  (world-set-flag (civic-tick w) :civic-turn (floor clock +civic-period+)))))
        (road-game-sync (game-with g :world w)))))
(defun civic-creative-raze (g)
  (let ((v (settlement-at (player-pos (game-player g)) 68f0)))
    (if (and (creative-p g) v)
        (let ((w (game-world g)))
          (dolist (e (world-entity-list w))
            (when (and (civic-structure-p e) (eq (entity-prop e :village) (first v)))
              (setf w (civic-damage w e 100 :player))))
          (game-say (game-with g :world w) "Settlement razed. Trade routes will react at the next economy turn." 4f0))
        (game-say g "Travel to a settlement first." 3f0))))

(defvar *scar-index-cache* (make-hash-table :test #'eq :weakness :key))
(defun civic-scar-grid (scars)
  (or (gethash scars *scar-index-cache*)
      (setf (gethash scars *scar-index-cache*)
            (make-spatial-grid
             (loop for s in scars for (x z r) = s
                   collect (make-spatial-entry :min-x (- x r) :max-x (+ x r)
                              :min-z (- z r) :max-z (+ z r) :payload s))
             :cell-size 12f0))))
(defun civic-scar (w center radius)
  "A destructive fire/arcane field permanently clears a local vegetation patch.
   Repeated strikes within the same patch do not create duplicate records."
  (let* ((old (world-flag w :land-scars)) (x (v3-x center)) (z (v3-z center))
         (r (float radius 1f0)))
    (if (and old (some (lambda (s) (and (< (+ (expt (- x (first s)) 2) (expt (- z (second s)) 2)) .5625f0)
                                       (>= (third s) r)))
                       (spatial-grid-circle-query (civic-scar-grid old) x z .75f0)))
        w (world-set-flag w :land-scars (cons (list x z r) old)))))
(defun civic-scar-at-p (scars x z)
  (and scars
       (some (lambda (s) (< (+ (expt (- x (first s)) 2) (expt (- z (second s)) 2))
                             (expt (third s) 2)))
             (spatial-grid-query (civic-scar-grid scars) x z x z))))
(defun civic-vegetation-key-p (key)
  (and (consp key) (or (member :vegetation key) (some #'civic-vegetation-key-p key))))
(defvar *civic-vegetation-cache* (make-hash-table :test #'eq :weakness :key))
(defun civic-road-key (key)
  (when (consp key)
    (if (member (first key) '(:village-street :village-approach)) key
        (some #'civic-road-key key))))
(defun civic-road-open-p (w id index)
  (or (not (civic-growth-p w))
      (some (lambda (entry) (let ((key (first entry))) (and (eq (first key) :village-street) (eq (second key) id) (eql (third key) index)))) (civic-road-plan w))))
(defun civic-scenery-batches (g batches)
  (let* ((w (game-world g))
         (batches (if (civic-growth-p w)
                      (remove-if (lambda (b) (let ((key (civic-road-key (batch-key b))))
                                               key)) batches)
                      batches))
         (scars (world-flag w :land-scars))
         (plan (and (civic-growth-p w) (civic-road-plan w)))
         (grid (and plan (terrain-road-grid (game-terrain g)))))
    (if (not (or scars plan)) batches
        (loop for b in batches
              for out = (if (not (civic-vegetation-key-p (batch-key b))) b
                            (let ((prior (gethash b *civic-vegetation-cache*)))
                              (if (and prior (eq (first prior) scars) (eq (second prior) plan)) (third prior)
                                  (let* ((data (batch-data b))
                                         (kept (loop for i from 0 below (length data) by 24
                                                     unless (or (civic-scar-at-p scars (aref data (+ i 12)) (aref data (+ i 14)))
                                                                (and grid (> (roadbed-height-offset (aref data (+ i 12)) (aref data (+ i 14)) grid) .002f0)))
                                                       collect i))
                                         (out (cond ((= (length kept) (batch-count b)) b)
                                                    ((null kept) nil)
                                                    (t (let ((packed (make-array (* 24 (length kept)) :element-type 'single-float)))
                                                         (loop for off in kept for i from 0 by 24
                                                               do (replace packed data :start1 i :start2 off :end2 (+ off 24)))
                                                         (batch-with b :data packed :count (length kept)))))))
                                    (setf (gethash b *civic-vegetation-cache*) (list scars plan out)) out))))
              when out collect out))))
