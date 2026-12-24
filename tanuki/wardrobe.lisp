;;;; wardrobe.lisp — what the tanuki wears: three places to dress, a few things for each, every one earned.
;;;;
;;;; The wardrobe is plain data. Each slot lists its items as (id name description deed): a DEED is the achievement of the ledger that
;;;; unlocks the item (NIL for what the tanuki owns from the start). What the tanuki is wearing is three world flags, so it is saved with
;;;; the rest of the adventure and rewinds with it, and OUTFIT-OF turns them into the plist the model reads: (:head :kasa :neck :scarf :hip :gourd).

(in-package :tanuki)

(defparameter +wardrobe+
  '((:head "Headwear" :leaf
     (:leaf "Magic leaf" "The leaf every tanuki wears; it glows when a spell is cast." nil)
     (:kasa "Straw hat" "A wide kasa for long walks in the rain. The leaf rides on top." :first-blot)
     (:band "Hachimaki" "A white headband with the rising sun, as worn by festival drummers." :do-drum)
     (:mask "Fox mask" "A kitsune mask pushed up at the side of the head, red-marked for the festival." :ring-breaker))
    (:neck "Neckwear" :none
     (:none "Bare fur" "Nothing round the neck." nil)
     (:scarf "Vermilion scarf" "A long scarf of vermilion cloth that trails and flutters behind." :spell-slinger)
     (:bell "Golden bell" "A little gold bell on a red cord. It has never been heard to ring." :best-customer))
    (:hip "At the hip" :gourd
     (:gourd "Sake gourd" "The gourd every Shigaraki tanuki carries. It swings as you walk." nil)
     (:lantern "Paper lantern" "A small lantern that glows warmly and swings with the gourd's old rhythm." :spell-keeper)
     (:none "Nothing" "Travelling light." nil)))
  "The wardrobe: (slot title default item...), each item (id name description deed).")

(defun wardrobe-slots () (mapcar #'first +wardrobe+))
(defun wardrobe-title (slot) (second (assoc slot +wardrobe+)))
(defun wardrobe-items (slot) (cdddr (assoc slot +wardrobe+)))
(defun wardrobe-default (slot) (third (assoc slot +wardrobe+)))
(defun item-id (item) (first item))
(defun item-name (item) (second item))
(defun item-doc (item) (third item))
(defun item-deed (item) (fourth item))

(defun item-unlocked-p (world item)
  "PURE: has the tanuki earned ITEM? Free items always are; the others come with a deed of the ledger."
  (or (null (item-deed item)) (and (world-flag world (list :deed (item-deed item))) t)))

(defun worn-id (world slot)
  "PURE: the id of what the tanuki wears in SLOT."
  (world-flag world (list :outfit slot) (wardrobe-default slot)))

(defun worn-item (world slot) (find (worn-id world slot) (wardrobe-items slot) :key #'item-id))

(defun outfit-of (world)
  "PURE: what the tanuki wears, as the plist the model reads."
  (mapcan (lambda (slot) (list slot (worn-id world slot))) (wardrobe-slots)))

(defun wear (world slot id)
  "PURE: WORLD with ID worn in SLOT, if the tanuki has earned it; otherwise unchanged."
  (let ((item (find id (wardrobe-items slot) :key #'item-id)))
    (if (and item (item-unlocked-p world item)) (world-set-flag world (list :outfit slot) id) world)))

(defun wear-next (world slot direction)
  "PURE: WORLD with the next earned item of SLOT worn, going forward (DIRECTION 1) or back (-1) and wrapping round."
  (let* ((owned (remove-if-not (lambda (item) (item-unlocked-p world item)) (wardrobe-items slot)))
         (i (or (position (worn-id world slot) owned :key #'item-id) 0)))
    (wear world slot (item-id (nth (mod (+ i direction) (length owned)) owned)))))

(defun item-deed-title (registry item)
  "PURE: the name of the deed that unlocks ITEM, for the hint under a locked item."
  (let ((a (find (item-deed item) (registry-achievements registry) :key #'achievement-id))) (if a (achievement-title a) "a deed")))

(defun wardrobe-hint (registry world slot)
  "PURE: what to say under SLOT's row: what is worn, and which things are still to be earned and how."
  (let ((locked (remove-if (lambda (item) (item-unlocked-p world item)) (wardrobe-items slot))))
    (message-format "~A~@[  Still to earn: ~{~A~^; ~}.~]" (item-doc (worn-item world slot))
            (mapcar (lambda (item) (message-format "~A (deed: ~A)" (item-name item) (item-deed-title registry item))) locked))))

(defun wardrobe-open-p (g)
  "True while the Wardrobe screen is showing."
  (and (eq (game-mode g) :menu) (eq (getf (game-scene g) :screen) :wardrobe)))

(defun wardrobe-camera (pos yaw time)
  "PURE: the turntable: the camera circles the tanuki at POS, starting in front of it (YAW is the way it faces), aiming a little to one side so it
stands clear of the menu on the left."
  (let* ((a (+ yaw (* 0.45 time))) (s (sin a)) (c (cos a)) (right (v3 c 0.0 (- s))) (aim (v3+ (v3 (v3-x pos) (+ (v3-y pos) 0.6) (v3-z pos)) (v3* right -1.15))))
    (make-camera :eye (v3 (+ (v3-x pos) (* 4.8 s)) (+ (v3-y pos) 1.5) (+ (v3-z pos) (* 4.8 c))) :target aim :fov 0.7)))
