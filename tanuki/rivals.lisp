;;;; rivals.lisp — the Moon Dojo and the four casters who wait in it.
;;;;
;;;; A rival is an ordinary foe whose brain is built from a list of MOVES. A move is data: how far it reaches, how long the
;;;; warning lasts, three functions (what the warning on the ground looks like, what happens the instant the blow is let go,
;;;; what happens every frame of it) and one for how it ends. The brain (DUELIST-BRAIN) only chooses between moves and walks;
;;;; every blow is a warning drawn on the ground, a moment to get out of it, and then a hit. The same warning is what the
;;;; telegraph painter (vfx.lisp) draws, so a rival is never unfair: what the floor shows is what will hurt.
;;;;
;;;; The duel itself (rounds, scores, menus) lives in duel.lisp; this file is only the arena and the opponents, as a mod.

(in-package :tanuki)

;;; --- The arena ---------------------------------------------------------------------------------------------------------------

(defparameter +dojo+ '(:x 96.0 :z 140.0 :radius 15.0)
  "Where the Moon Dojo lies, out beyond the Hollow's lip, between the dunes and the peaks, where the ground is flat, and how wide its fighting floor is.")

(defun dojo-centre () (values (getf +dojo+ :x) (getf +dojo+ :z)))

(define-model dojo-lantern-post (clock lit)
  (:let ((jade (rgb .22 .38 .40)) (gold (rgb .92 .70 .32))))
  (part base :mesh :sculptor-stone-base :surface :stone :scale (.83 .82 .83) :color (rgb .58 .59 .66))
  (part timber :mesh :cylinder :surface :timber :at (0 .22 0) :scale (.16 2.15 .16) :color jade)
  (part band :mesh :torus :surface :gold :at (0 1.12 0) :scale (.21 .06 .21) :color gold)
  (part lantern :mesh :egg :surface :paper :at (0 2.56 0) :scale (.33 .37 .33)
        :color (rgb 1 .78 .38) :emissive (+ .6 (* lit 1.5) (* .14 (sin (* clock 4.0)))))
  (part cage :mesh :foundry-lantern-cage :surface :timber :at (0 2.56 0) :color jade)
  (part petals :mesh :foundry-lotus :surface :glaze :at (0 2.08 0) :color (rgb .46 .68 .64))
  (part cap :mesh :sculptor-lantern-cap :surface :glaze :at (0 2.92 0) :color (rgb .88 .72 .38))
  (part finial :mesh :sculptor-finial :at (0 3.4 0) :scale (.33 .33 .33) :color gold :surface :gold))

(define-model dojo-gallery ()
  (part base :mesh :box :surface :stone :at (0 .13 0) :scale (2.95 .14 1.3) :color (rgb .54 .52 .63))
  (part step :mesh :box :surface :stone :at (0 .36 -.36) :scale (2.85 .23 .94) :color (rgb .64 .61 .66))
  (part seat :mesh :box :surface :timber :at (0 .80 -.75) :scale (2.76 .19 .56) :color (rgb .35 .25 .36))
  (part rail :mesh :box :surface :timber :at (0 1.10 -1.12) :scale (2.82 .16 .12) :color (rgb .25 .38 .42))
  (part post-l :mesh :cylinder :surface :timber :at (2.60 .38 -.95) :scale (.15 1.17 .15) :color (rgb .31 .43 .46) :mirror (post-r))
  (part crest :mesh :sculptor-moon-relief :surface :gold :at (0 .81 -.12) :scale (.31 .31 .31) :color (rgb .91 .73 .40)))

(define-model dojo-portal ()
  (part arch :mesh :foundry-gate :surface :timber :scale (.62 .60 .62) :color (rgb .28 .43 .44))
  (part facing :mesh :foundry-arch-trim :surface :gold :at (0 0 .24) :scale (.62 .60 .62) :color (rgb .90 .73 .39))
  (part crest :mesh :sculptor-moon-relief :surface :glaze :at (0 4.62 .28) :scale (.67 .67 .67) :color (rgb .91 .77 .49)))

(defun dojo-parts (root radius time lit &optional (hue :moon))
  "Complete round ceremonial arena: solid stone floor, recessed-looking
   concentric inlay, radial moon marks, tiered galleries and lantern gates.
   All decoration beyond the combat radius is outside the playable boundary."
  (let* ((origin (mat4-position root)) (ox (v3-x origin)) (oy (v3-y origin)) (oz (v3-z origin))
         (glow (+ .55 (* 1.05 lit))) (accent (hue-rgb hue :a)))
    (labels ((flat (mesh material scale color power lift &optional surface)
               (make-model-part :mesh mesh :material material :surface surface
                    :inst (make-draw-inst :matrix (mat4-trs (v3 ox (+ oy lift) oz) (quat-identity) (v3 scale 1.0 scale))
                                          :color color :params (v4 power 0.0 0.0 0.0))))
             (root-at (r a &optional (y 0.0))
               (mat4-mul (mat4-translation (v3 (+ ox (* r (sin a))) (+ oy y) (+ oz (* r (cos a)))))
                         (mat4-rotation-y (+ a +pi+)))))
      (append
       (list (flat :disc :toon (+ radius 1.8) (rgb .38 .42 .51) 0.0 .023 :stone)
             (flat :disc :toon radius (rgb .67 .62 .59) 0.0 .032 :stone)
             (flat :disc :toon (* .70 radius) (rgb .59 .58 .60) 0.0 .043 :stone)
             (flat :ring :ribbon radius accent (* glow 1.2) .10)
             (flat :ring :ribbon (* radius .70) (rgb .75 .68 .50) .35 .09)
             (flat :ring :ribbon (* radius .36) accent (* glow .44) .085)
             (flat :disc :toon (* radius .22) (rgb .34 .39 .49) 0.0 .065 :stone)
             (flat :ring :ribbon (* radius .22) (rgb 1 .82 .46) .65 .10))
       ;; Raised tiled borders make the floor read as architecture, not terrain.
       (loop for i below 24 for a = (* +tau+ (/ (float i 1.0) 24))
             for p = (root-at (* radius .85) a .08)
             collect (make-model-part :mesh :box :material :toon :surface :stone
                      :inst (make-draw-inst :matrix (mat4-mul p (mat4-scaling (v3 .12 .025 .71)))
                                            :color (rgb .82 .72 .52) :params (v4 0.0 0.0 0.0 0.0))))
       (loop for i below 12 for a = (* +tau+ (/ (float i 1.0) 12)) when (not (member i '(0 6)))
             append (dojo-lantern-post (root-at (+ radius 1.25) a) (+ time (* .19 i)) lit))
       (loop for i below 8 for a = (* +tau+ (/ (+ (float i 1.0) .5) 8.0))
             append (dojo-gallery (root-at (+ radius 3.05) a)))
       (loop for a in (list 0.0 +pi+) append (dojo-portal (root-at (+ radius 2.8) a)))))))

;;; --- Moves ---------------------------------------------------------------------------------------------------------------------

(define-record duel-move (:export t)
  "One thing a rival can do. It is used when the tanuki is between NEAR and FAR paces away. The foe winds up for WINDUP seconds
(AIM writes where the warning stands and keeps updating it until TRACK of the wind-up has passed, after which it is fixed),
blows for STRIKE and recovers for RECOVER. RELEASE, ACT and LAND are what happens: (entity foe hue time) -> effects the instant the
blow is let go, (entity foe hue time age dt terrain colliders) -> effects every frame of it, and (entity foe hue time) -> effects as it
ends. AIM is (entity player-pos) -> plist of props. Any of the functions may be NIL."
  (name :move) (near 0.0) (far 99.0) (windup 0.7) (strike 0.4) (recover 0.9) (track 0.65)
  (aim nil) (release nil) (act nil) (land nil))

(defun rotate-xz (ux uz angle)
  "(values x z): the direction (UX, UZ) turned ANGLE radians about the vertical."
  (let ((c (cos angle)) (s (sin angle))) (values (- (* ux c) (* uz s)) (+ (* ux s) (* uz c)))))

(defun arena-clamp (e x z &optional (margin 1.0))
  "(values x z): the point (X, Z) pulled back inside the ring that E was set to fight in (its :arena-x :arena-z :arena-r props)."
  (let* ((cx (entity-prop e :arena-x 0.0)) (cz (entity-prop e :arena-z 0.0)) (r (- (entity-prop e :arena-r 1.0e6) margin))
         (dx (- x cx)) (dz (- z cz)) (d (sqrt (+ (* dx dx) (* dz dz)))))
    (if (<= d r) (values x z) (values (+ cx (* r (/ dx d))) (+ cz (* r (/ dz d)))))))

(defun rival-walk (e def ux uz speed dt terrain colliders)
  "A :MOVE effect one step along (UX, UZ), never out of the ring."
  (let ((step (foe-walk e def ux uz speed dt terrain colliders)))
    (when step
      (let ((p (third step)))
        (multiple-value-bind (x z) (arena-clamp e (v3-x p) (v3-z p))
          (list :move (entity-id e) (v3 (float x 1.0) 0.0 (float z 1.0))))))))

(defun foe-xz (e) (values (v3-x (entity-pos e)) (v3-z (entity-pos e))))
(defun aim-of (e) (values (entity-prop e :aim-x 0.0) (entity-prop e :aim-z 1.0)))

;;; Where the warning stands
(defun aim-on-player (kind r)
  (lambda (e pp)
    (multiple-value-bind (ux uz) (direction-to (entity-pos e) pp)
      (list :tele-kind kind :tele-x (v3-x pp) :tele-z (v3-z pp) :tele-r r :aim-x ux :aim-z uz))))

(defun aim-on-self (kind r)
  (lambda (e pp)
    (multiple-value-bind (ux uz) (direction-to (entity-pos e) pp)
      (multiple-value-bind (x z) (foe-xz e) (list :tele-kind kind :tele-x x :tele-z z :tele-r r :aim-x ux :aim-z uz)))))

(defun aim-along (kind len r)
  (lambda (e pp)
    (multiple-value-bind (ux uz) (direction-to (entity-pos e) pp) (list :tele-kind kind :tele-len len :tele-r r :aim-x ux :aim-z uz))))

(defun aim-behind (distance r)
  "The warning stands on the far side of the tanuki, DISTANCE paces beyond it: the place the foe will blink to."
  (lambda (e pp)
    (multiple-value-bind (ux uz) (direction-to (entity-pos e) pp)
      (multiple-value-bind (x z) (arena-clamp e (+ (v3-x pp) (* distance ux)) (+ (v3-z pp) (* distance uz)) 2.0)
        (list :tele-kind :circle :tele-x x :tele-z z :tele-r r :aim-x (- ux) :aim-z (- uz))))))

;;; What happens

(defun hit-at (def x z r) (list :hit x z r (foe-damage def)))

(defun burst-here (e hue &optional (size 1.3))
  (multiple-value-bind (x z) (foe-xz e) (fx-vfx :burst x z :lift 0.8 :hue hue :size size :life 0.4)))

(defun lunge-release (e def hue time)
  (declare (ignore def time))
  (list (burst-here e hue 1.2)))

(defun lunge-act (e def hue time age dt terrain colliders)
  (declare (ignore hue time age))
  (multiple-value-bind (ax az) (aim-of e)
    (multiple-value-bind (x z) (foe-xz e)
      (remove nil (list (rival-walk e def ax az (foe-lunge def) dt terrain colliders) (hit-at def x z 0.7))))))

(defun slam-release (e def hue time)
  (declare (ignore def time))
  (multiple-value-bind (x z) (foe-xz e) (list (fx-patch (entity-id e) :from-x x :from-z z) (burst-here e hue 1.5))))

(defun slam-act (e def hue time age dt terrain colliders)
  "The leap: along an arc from where the foe stood to where the warning is."
  (declare (ignore def hue time dt terrain colliders))
  (let* ((f (saturate (/ age (max 0.05 (entity-prop e :t-strike 0.5))))) (fx (entity-prop e :from-x 0.0)) (fz (entity-prop e :from-z 0.0))
         (tx (entity-prop e :tele-x fx)) (tz (entity-prop e :tele-z fz)))
    (list (list :move (entity-id e) (v3 (lerpf fx tx f) (* 12.0 f (- 1.0 f)) (lerpf fz tz f))))))

(defun slam-land (e def hue time)
  (declare (ignore time))
  (let ((tx (entity-prop e :tele-x 0.0)) (tz (entity-prop e :tele-z 0.0)))
    (list (list :move (entity-id e) (v3 tx 0.0 tz)) (hit-at def tx tz 2.2)
          (fx-vfx :shock tx tz :lift 0.2 :size 5.5 :hue hue :life 0.6) (fx-vfx :burst tx tz :lift 0.5 :size 2.0 :hue hue :life 0.5) (list :shake 0.7))))

(defun sweep-release (e def hue time)
  (declare (ignore def time))
  (multiple-value-bind (x z) (foe-xz e) (list (fx-vfx :shock x z :lift 0.3 :size 3.6 :hue hue :life 0.4) (list :shake 0.3))))

(defun sweep-act (e def hue time age dt terrain colliders)
  (declare (ignore hue time age dt terrain colliders))
  (multiple-value-bind (x z) (foe-xz e) (list (hit-at def x z 2.9))))

(defun volley-release (e def hue time)
  "Three ink blobs in a fan."
  (multiple-value-bind (ux uz) (aim-of e)
    (cons (burst-here e hue 1.1)
          (loop for k from -1 to 1
                collect (multiple-value-bind (dx dz) (rotate-xz ux uz (* k 0.32)) (blob-effect e def dx dz time))))))

(defun nova-release (e def hue time)
  (declare (ignore time))
  (multiple-value-bind (x z) (foe-xz e)
    (list (hit-at def x z 6.0) (fx-vfx :shock x z :lift 0.3 :size 7.0 :hue hue :life 0.7) (fx-vfx :flash x z :size 0.35 :hue hue :life 0.3)
          (fx-vfx :burst x z :lift 1.0 :size 2.5 :hue hue :life 0.5) (list :shake 0.8))))

(defun rain-release (e def hue time)
  (declare (ignore def hue time))
  (list (fx-patch (entity-id e) :rain-n 0)))

(defun rain-spot (e k)
  "Where the K-th pillar of a downpour falls: the middle of the warning, then two places 1.7 paces from it."
  (let ((tx (entity-prop e :tele-x 0.0)) (tz (entity-prop e :tele-z 0.0)))
    (if (zerop k)
        (values tx tz)
        (let ((angle (* +tau+ (unit-float (hash2 (entity-id e) (+ 3 (* 7 k) (entity-prop e :count 0)))))))
          (values (+ tx (* 1.7 (cos angle))) (+ tz (* 1.7 (sin angle))))))))

(defun rain-act (e def hue time age dt terrain colliders)
  "A pillar every 0.14 s, three in all; the counter in :rain-n says how many have fallen."
  (declare (ignore time dt terrain colliders))
  (let ((done (entity-prop e :rain-n 0)) (due (min 3 (floor (/ age 0.14)))))
    (when (> due done)
      (cons (fx-patch (entity-id e) :rain-n due)
            (loop for k from done below due
                  append (multiple-value-bind (x z) (rain-spot e k)
                           (list (hit-at def x z 1.7) (fx-vfx :pillar x z :size 1.6 :hue hue :life 0.5)
                                 (fx-vfx :burst x z :lift 0.4 :size 1.3 :hue hue :life 0.4) (list :shake 0.25))))))))

(defun blink-release (e def hue time)
  "The foe is gone from here and stands where the warning was, facing the tanuki."
  (declare (ignore def time))
  (let ((tx (entity-prop e :tele-x 0.0)) (tz (entity-prop e :tele-z 0.0)))
    (multiple-value-bind (ax az) (aim-of e)
      (list (burst-here e hue 1.6) (list :move (entity-id e) (v3 tx 0.0 tz)) (fx-patch (entity-id e) :yaw (atan ax az))
            (fx-vfx :burst tx tz :lift 0.8 :hue hue :size 1.6 :life 0.45) (fx-vfx :ring tx tz :lift 0.2 :hue hue :size 2.4 :life 0.5)))))

(defparameter +duel-moves+
  (mapcar (lambda (move) (cons (duel-move-name move) move))
          (list (make-duel-move :name :lunge :near 3.0 :far 11.0 :windup 0.60 :strike 0.45 :recover 0.80 :track 0.65
                                :aim (aim-along :line 7.4 2.4) :release #'lunge-release :act #'lunge-act)
                (make-duel-move :name :slam :near 0.0 :far 10.0 :windup 0.90 :strike 0.50 :recover 1.00 :track 0.55
                                :aim (aim-on-player :circle 2.7) :release #'slam-release :act #'slam-act :land #'slam-land)
                (make-duel-move :name :sweep :near 0.0 :far 4.2 :windup 0.60 :strike 0.40 :recover 0.90 :track 0.70
                                :aim (aim-on-self :circle 3.4) :release #'sweep-release :act #'sweep-act)
                (make-duel-move :name :volley :near 4.0 :far 22.0 :windup 0.70 :strike 0.10 :recover 1.10 :track 0.80
                                :aim (aim-along :fan 9.0 0.32) :release #'volley-release)
                (make-duel-move :name :nova :near 0.0 :far 7.0 :windup 1.00 :strike 0.20 :recover 1.20 :track 0.0
                                :aim (aim-on-self :ring 6.5) :release #'nova-release)
                (make-duel-move :name :rain :near 2.0 :far 18.0 :windup 0.95 :strike 0.55 :recover 1.00 :track 0.55
                                :aim (aim-on-player :circle 3.4) :release #'rain-release :act #'rain-act)
                (make-duel-move :name :blink :near 5.0 :far 22.0 :windup 0.50 :strike 0.12 :recover 0.35 :track 0.60
                                :aim (aim-behind 4.2 1.3) :release #'blink-release)))
  "Every move the base game's rivals know, by name: (name . DUEL-MOVE).")

(defun resolve-move (m) (if (duel-move-p m) m (cdr (assoc m +duel-moves+))))

;;; --- The brain ------------------------------------------------------------------------------------------------------------------

(define-record duel-sense
  "What a rival's brain needs to know this frame, bundled so the small functions that make up the brain need not each be given
nine arguments: the foe's definition, its MOVES, the HUE of its magic, the GAP it leaves between blows, where the tanuki is, the TIME
and DT, and the terrain and colliders it walks through."
  (def nil) (moves '()) (hue :moon) (gap 0.6) (pp nil) (time 0.0) (dt 0.0) (terrain nil) (colliders nil))

(defun current-move (s e) (find (entity-prop e :move) (duel-sense-moves s) :key #'duel-move-name))

(defun choose-move (moves e dist)
  "A move that reaches DIST, not the one E used last if there is another; which one is decided by a hash of E and how many blows it
has thrown, so a rival is varied but a replay of the same fight is the same fight. NIL if nothing reaches."
  (let* ((fit (remove-if-not (lambda (m) (<= (duel-move-near m) dist (duel-move-far m))) moves))
         (fresh (remove (entity-prop e :last-move) fit :key #'duel-move-name))
         (pool (or fresh fit)))
    (when pool
      (nth (mod (floor (* 997.0 (unit-float (hash2 (entity-id e) (entity-prop e :count 0))))) (length pool)) pool))))

(defun duelist-reposition (s e ux uz dist yaw)
  "Between blows: close in, back off or circle, to stay about KEEP paces from the tanuki."
  (let* ((def (duel-sense-def s)) (keep (foe-keep def)) (speed (foe-speed def)) (id (entity-id e)) (time (duel-sense-time s))
         (side (if (plusp (sin (+ (* 0.6 time) id))) 1.0 -1.0)))
    (multiple-value-bind (wx wz sp)
        (cond ((> dist (+ keep 1.0)) (values ux uz speed))
              ((< dist (- keep 1.5)) (values (- ux) (- uz) (* 0.9 speed)))
              (t (values (* side (- uz)) (* side ux) (* 0.55 speed))))
      (remove nil (list (fx-patch id :yaw yaw)
                        (rival-walk e def wx wz sp (duel-sense-dt s) (duel-sense-terrain s) (duel-sense-colliders s)))))))

(defun duelist-chase (s e)
  (let ((def (duel-sense-def s)) (pp (duel-sense-pp s)) (time (duel-sense-time s)))
    (multiple-value-bind (ux uz dist yaw) (direction-to (entity-pos e) pp)
      (let ((move (and (>= time (entity-prop e :ready-at 0.0)) (choose-move (duel-sense-moves s) e dist))))
        (if move
            (list (apply #'fx-phase def (entity-id e) :windup time
                         :yaw yaw :move (duel-move-name move) :last-move (duel-move-name move) :count (1+ (entity-prop e :count 0))
                         :t-windup (duel-move-windup move) :t-strike (duel-move-strike move) :t-recover (duel-move-recover move)
                         (funcall (duel-move-aim move) e pp)))
            (duelist-reposition s e ux uz dist yaw))))))

(defun duelist-windup (s e)
  "Face the tanuki and keep the warning on it until the move's TRACK fraction of the wind-up has passed; then it is fixed, and
what remains of the wind-up is the time to get out of it. At the end the blow is let go."
  (let* ((move (current-move s e)) (def (duel-sense-def s)) (id (entity-id e)) (time (duel-sense-time s)) (age (phase-age e time)))
    (cond ((null move) (list (fx-phase def id :recover time)))
          ((>= age (duel-move-windup move))
           (cons (fx-phase def id :strike time)
                 (and (duel-move-release move) (funcall (duel-move-release move) e def (duel-sense-hue s) time))))
          ((< age (* (duel-move-track move) (duel-move-windup move)))
           (multiple-value-bind (ux uz dist yaw) (direction-to (entity-pos e) (duel-sense-pp s))
             (declare (ignore ux uz dist))
             (list (apply #'fx-patch id :yaw yaw (funcall (duel-move-aim move) e (duel-sense-pp s))))))
          (t nil))))

(defun duelist-strike (s e)
  (let* ((move (current-move s e)) (def (duel-sense-def s)) (id (entity-id e)) (time (duel-sense-time s)) (age (phase-age e time)))
    (cond ((null move) (list (fx-phase def id :recover time)))
          ((>= age (duel-move-strike move))
           (cons (fx-phase def id :recover time)
                 (and (duel-move-land move) (funcall (duel-move-land move) e def (duel-sense-hue s) time))))
          ((duel-move-act move)
           (funcall (duel-move-act move) e def (duel-sense-hue s) time age (duel-sense-dt s) (duel-sense-terrain s) (duel-sense-colliders s)))
          (t nil))))

(defun duelist-step (s e)
  "One step of a rival's mind, by phase."
  (let* ((def (duel-sense-def s)) (id (entity-id e)) (time (duel-sense-time s)) (age (phase-age e time)))
    (ecase (foe-phase e)
      (:emerge (when (> age 0.9) (list (fx-phase def id :chase time :ready-at (+ time 0.4)))))
      ((:idle :chase) (duelist-chase s e))
      (:windup (duelist-windup s e))
      (:strike (duelist-strike s e))
      (:recover (when (>= age (entity-prop e :t-recover 0.9)) (list (fx-phase def id :chase time :ready-at (+ time (duel-sense-gap s))))))
      (:stunned (if (> time (entity-prop e :stun-until 0.0))
                    (list (fx-phase def id :chase time :ready-at (+ time (* 0.5 (duel-sense-gap s)))))
                    (list (fx-patch id :yaw (nth-value 3 (direction-to (entity-pos e) (duel-sense-pp s))))))))))

(defun duelist-brain (def moves hue)
  "A foe brain (world entity player-pos time dt terrain colliders) -> effects that fights with MOVES in the colour HUE. Fiercer
difficulties leave shorter gaps between blows."
  (lambda (world e pp time dt terrain colliders)
    (duelist-step (make-duel-sense :def def :moves moves :hue hue :gap (/ 0.6 (difficulty-factor world :damage))
                                   :pp pp :time time :dt dt :terrain terrain :colliders colliders)
                  e)))

;;; --- How the rivals look ------------------------------------------------------------------------------------------------------

(defun glow-part (mesh material matrix color power)
  (make-model-part :mesh mesh :material material
                   :inst (make-draw-inst :matrix matrix :color color :params (v4 (float power 1.0) 0.0 0.0 0.0))))

(defun rival-parts (e root time model hue &key (lift 0.0))
  "A rival: the character MODEL (root time talk -> parts) leaning back as it winds up and forward as it strikes, wobbling when stunned,
standing in a ring of its colour on the ground, with a light gathering over its head through the wind-up and a flash when it is hit."
  (let* ((look (foe-look e)) (cr (foe-look-crouch look)) (lu (foe-look-lunge look)) (rc (foe-look-recover look))
         (st (foe-look-stun look)) (fl (foe-look-flash look)) (walk (foe-look-walk look)) (dying (foe-look-dying look))
         (lean (- (* 0.55 lu) (* 0.2 cr) (* 0.1 rc)))
         (wobble (* 0.2 st (sin (* time 14.0))))
         (bob (+ lift (* 0.09 (abs (sin (* time 9.0))) walk) (* 0.12 (sin (* time 2.4)) (if (> lift 0.0) 1.0 0.0))))
         (body (mat4-mul (foe-root root look)
                         (mat4-mul (mat4-translation (v3 0.0 bob 0.0)) (mat4-mul (mat4-rotation-x lean) (mat4-rotation-z wobble)))))
         (height (entity-height e)) (origin (mat4-transform-point root (v3 0.0 0.0 0.0)))
         (ground (- (v3-y origin) (v3-y (entity-pos e)))) (alive (- 1.0 dying))
         (ring-r (* alive (+ 0.4 (* 0.5 height))))
         (colour (hue-rgb hue :a)))
    (append (funcall model body time 0.0)
            (list (glow-part :ring :ribbon (mat4-trs (v3 (v3-x origin) (+ ground 0.09) (v3-z origin)) (quat-identity) (v3 ring-r 1.0 ring-r))
                             colour (+ 0.6 (* 1.8 cr) (* 0.8 fl))))
            (when (> cr 0.03)
              (let ((s (* 0.55 cr alive)) (at (v3+ (v3 (v3-x origin) (+ (v3-y origin) height 0.5) (v3-z origin)) (v3 0.0 (* 0.2 cr) 0.0))))
                (list (glow-part :sphere :glow (mat4-trs at (quat-identity) (v3 s s s)) colour (+ 1.2 (* 2.0 cr))))))
            (when (> fl 0.05)
              (let ((s (* 1.0 (+ 0.8 (* 0.3 fl))))
                    (at (v3 (v3-x origin) (+ (v3-y origin) (* 0.5 height)) (v3-z origin))))
                (list (glow-part :sphere :glow (mat4-trs at (quat-identity) (v3 s (* 1.2 s) s)) (rgb 1.0 0.95 0.85) (* 1.6 fl)))))
            (when (> st 0.5)
              (loop for k below 3
                    for a = (+ (* 5.0 time) (* k (/ +tau+ 3.0)))
                    collect (glow-part :sphere :glow
                                       (mat4-trs (v3 (+ (v3-x origin) (* 0.6 (cos a))) (+ (v3-y origin) height 0.35) (+ (v3-z origin) (* 0.6 (sin a))))
                                                 (quat-identity) (v3 0.08 0.08 0.08))
                                       (hue-rgb :gold :a) 2.5))))))

;;; --- The rivals themselves, as data ------------------------------------------------------------------------------------------

(defparameter +duelists+
  '((:kind :rival-gama :name "Gama" :epithet "the Toad Scribe" :hue :leaf :moves (:lunge :slam :sweep) :needs ()
     :blurb "Gama writes the margin notes of the Comma Marsh and has never lost an argument. He treats a duel as an argument with more splashing."
     :taunt "Let us settle this by footnote!" :defeat "A fair correction. I shall amend the record."
     :foe (:hp 18 :speed 3.0 :radius 0.9 :keep 3.5 :damage 1 :lunge 16.0) :model gama-model :lift 0.0)
    (:kind :rival-kon :name "Kon" :epithet "the Fox Merchant" :hue :fire :moves (:lunge :volley :blink) :needs ()
     :blurb "Kon sells everything and wagers the rest. He fights the way he bargains: fast, shiny, and always with a way out."
     :taunt "Name your stake, tanuki. I'll name my price!" :defeat "Marked down, then. Take your winnings."
     :foe (:hp 16 :speed 4.6 :radius 0.6 :keep 6.0 :damage 1 :lunge 17.0) :model kon-model :lift 0.0)
    (:kind :rival-fukuro :name "Fukuro" :epithet "the Owl Professor" :hue :moon :moves (:rain :volley :blink :nova) :needs ()
     :blurb "A professor of the Quotation Wood who lectures from a stump that follows him everywhere. His spells are citations that land."
     :taunt "As I wrote in a footnote you never read..." :defeat "Fascinating. I shall need a new chapter."
     :foe (:hp 20 :speed 3.0 :radius 0.7 :keep 9.0 :damage 1 :lunge 12.0) :model fukuro-model :lift 0.45)
    (:kind :rival-daruma :name "Daruma" :epithet "the Wishing Doll" :hue :blood :moves (:sweep :nova :slam :rain :lunge)
     :needs (:rival-gama :rival-kon :rival-fukuro)
     :blurb "A doll of the Footnote Peaks with one eye painted in. Whoever beats the other three may paint in the second."
     :taunt "One eye open. Show me yours." :defeat "Both eyes open at last. Wish granted."
     :foe (:hp 30 :speed 2.6 :radius 1.0 :keep 4.0 :damage 2 :lunge 13.0 :poise t) :model daruma-model :lift 0.0))
  "The four casters of the Moon Dojo: the slots of a RIVAL, plus :FOE (the stats of the foe), :MODEL (a character model) and :LIFT
(how high the model floats). Daruma, the champion, steps into the ring only after the other three are beaten.")

(defun duelist-installer (spec)
  "The installer for one entry of +DUELISTS+: the foe with its brain, the rival, and the model."
  (destructuring-bind (&key kind name epithet hue moves needs blurb taunt defeat foe model lift) spec
    (let* ((base (apply #'make-foe :kind kind :title (format nil "~A ~A" name epithet) :mon 0 :ink-chance 0.0 :heart-chance 0.0 :hidden t
                                   :aggro 99.0 foe))
           (resolved (mapcar #'resolve-move moves))
           (brain (duelist-brain base resolved hue))
           (character (coerce model 'function)))
      (compose-installers
       (list (lambda (r) (registry-add-foe r (foe-with base :brain brain)))
             (add-rival :kind kind :name name :epithet epithet :hue hue :moves (mapcar #'duel-move-name resolved) :needs needs
                        :blurb blurb :taunt taunt :defeat defeat)
             (add-model kind (lambda (e root time since) (declare (ignore since))
                               (rival-parts e root time character hue :lift lift))))))))

(defun add-duelist (&rest spec)
  "Installer: a whole rival in one form. SPEC is :KIND :NAME :EPITHET :HUE :BLURB :TAUNT :DEFEAT :NEEDS (kinds that must be beaten first),
:MOVES (names from the base game's moves such as :LUNGE :SLAM :SWEEP :VOLLEY :NOVA :RAIN :BLINK, or moves of your own made with
MAKE-DUEL-MOVE), :FOE (a plist of foe stats: :hp :speed :radius :keep :damage :lunge ...), :MODEL (a model made with DEFINE-MODEL)
and :LIFT (how high it floats)."
  (duelist-installer spec))

;;; --- The mod --------------------------------------------------------------------------------------------------------------------

(defparameter +rivals-mod+
  (define-mod rivals (:author "Dev" :version "1.0" :requires (core combat visual-effects creatures margin-creatures)
                      :doc "The Moon Dojo and its four casters: Gama, Kon, Fukuro and the champion Daruma. Every move is a warning on the floor first.")
    (add-region :id :moon-dojo :title "The Moon Dojo" :blurb "A floor of pale light where rivals are made." :x (getf +dojo+ :x) :z (getf +dojo+ :z) :radius 38.0
                :lift 0.0 :hills 0.0 :ridge 0.0 :ground '(0.9 1.0) :fog '(0.28 0.32 0.55) :haze 0.7 :plants '()
                :motes '(:kind :firefly :a (0.7 0.85 1.0 1.0) :b (1.0 0.95 0.7 1.0) :count 40 :radius 14.0 :size 0.1 :speed 0.5 :height 1.6 :seed 23.0))
    (add-model :dojo (lambda (e root time since) (declare (ignore since))
                       (dojo-parts root (entity-prop e :radius (getf +dojo+ :radius)) time (entity-prop e :lit 0.0) (entity-prop e :trial-hue :moon))))
    (compose-installers (mapcar #'duelist-installer +duelists+))))
