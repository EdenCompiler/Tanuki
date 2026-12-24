;;;; ui.lisp — the HUD as a pure function: game -> list of UI items (rects and text in a virtual
;;;; 1280x720 space). The renderer draws whatever list it is given.

(in-package :tanuki)

(defun text-block (x y scale lines color &key (line-height (* 9.5 scale)))
  (loop for line in lines for i from 0 collect (ui-text x (+ y (* i line-height)) scale line color)))

(defun panel (x y w h) (ui-rect x y w h +ui-ink+))

;;; --- The spell as a line of tokens -------------------------------------------------------------------------------------------

(defun token-line (registry tokens x y scale max-x &key focus-range)
  "Tokens laid out left to right (wrapping), brackets coloured by nesting depth, the tokens of
FOCUS-RANGE (start . end) brightest. Returns (values items next-y)."
  (let ((items '()) (cx x) (cy y) (depths (token-depths tokens)))
    (loop for token in tokens for depth in depths for i from 0
          do (let* ((text (case token (:open "(") (:close ")") (t (string-downcase (token-text token)))))
                    (w (let ((leaf:*ui-text-transform* nil)) (ui-text-width text scale)))
                    (hot (and focus-range (<= (car focus-range) i) (< i (cdr focus-range))))
                    (color (cond ((member token '(:open :close)) (hsv->rgb (+ 0.10 (* 0.07 depth)) 0.5 1.0))
                                 (t (token-color registry token)))))
               (when (> (+ cx w) max-x) (setf cx x cy (+ cy (* 10 scale))))
               (when hot (push (ui-rect (- cx 2) (- cy 2) (+ w 4) (+ (* 8 scale) 4) (v4 1.0 1.0 1.0 0.28)) items))
               (push (let ((leaf:*ui-text-transform* nil)) (ui-text cx cy scale text (if hot (v4 1.0 1.0 1.0 1.0) color))) items)
               (incf cx (+ w (* 3 scale)))))
    (values (nreverse items) (+ cy (* 10 scale)))))

;;; --- Pieces of HUD ------------------------------------------------------------------------------------------------------------------

(defparameter +ui-heart+ (v4 0.81 0.32 0.35 1.0))
(defparameter +ui-heart-empty+ (v4 0.30 0.12 0.18 0.9))
(defparameter +ui-ink-pip+ (v4 0.45 0.60 1.0 1.0))
(defparameter +ui-ink-empty+ (v4 0.15 0.18 0.32 0.9))

(defun pips (x y count filled w h gap on off &optional (partial 0.0))
  "A row of COUNT small bars, the first FILLED lit (the next one partly, by PARTIAL 0..1)."
  (loop for i below count
        append (let ((px (+ x (* i (+ w gap)))))
                 (cond ((< i filled) (list (ui-rect px y w h on)))
                       ((and (= i filled) (> partial 0.0))
                        (list (ui-rect px y w h off) (ui-rect px y (* w partial) h on)))
                       (t (list (ui-rect px y w h off)))))))

(defun fade (color alpha)
  "COLOR with its opacity multiplied by ALPHA (0..1)."
  (v4 (v4-x color) (v4-y color) (v4-z color) (* alpha (v4-w color))))

(defun chip (cx y text scale color)
  "A panel just wide enough for TEXT, centred on CX with its top at Y, and the text on it. Returns a list of items."
  (let* ((w (+ 24 (ui-text-width text scale))) (h (+ 14 (* 8 scale))))
    (list (panel (- cx (/ w 2)) y w h) (ui-text (- cx (/ (ui-text-width text scale) 2)) (+ y 7 (/ scale 2.0)) scale text color))))

(defun heart-color (g)
  "The colour of a lit heart: white-hot for half a second after a hit, and beating slowly while only one or two hearts remain."
  (let* ((time (game-time g)) (hp (hero-hp (game-hero g)))
         (flash (saturate (- 1.0 (/ (- time (game-hurt-at g)) 0.5))))
         (beat (if (<= 1 hp 2) (* 0.5 (+ 1.0 (sin (* time 7.0)))) 0.0)) (glow (lerpf 0.72 1.0 beat)))
    (flet ((channel (c) (lerpf (* glow c) 1.0 flash)))
      (v4 (channel (v4-x +ui-heart+)) (channel (v4-y +ui-heart+)) (channel (v4-z +ui-heart+)) 1.0))))

(defun hud-status-full (g)
  "A compact health and ink card with real quantities, currency and supplies."
  (let* ((h (game-hero g)) (ink (hero-ink h)) (total (length (registry-shrine-order (game-registry g))))
         (maxhp (hero-max-hp h)))
    (append (list (panel 18 16 322 129))
            (poko-stamp 43 40 17 (hero-race (game-world g)))
            (list (ui-text 66 24 2.5 "Poko" +ui-white+)
                  (ui-text 218 31 1.45 (format nil "HP ~D/~D" (max 0 (hero-hp h)) maxhp) +ui-dim+))
            (heart-icon 37 65 12 (heart-color g))
            (meter 54 60 264 10 (/ (float (max 0 (hero-hp h))) maxhp) (heart-color g))
            (ink-icon 37 85 12 +ui-ink-pip+)
            (meter 54 81 212 9 (/ ink (hero-max-ink h)) (v4 0.35 0.49 0.72 1.0))
            (list (ui-text 272 78 1.35 (if (creative-infinite-ink-p (game-world g)) "INF" (format nil "~D/~D" (floor ink) (hero-max-ink h))) +ui-dim+)
                  (rule 30 99 298))
            (coin-icon 39 115 6 +ui-gold+)
            (list (ui-text 50 108 1.55 (format nil "~D mon" (hero-mon h)) +ui-gold+)
                  (ui-text 137 108 1.5 (format nil "Praise ~D" (hero-praise h)) +ui-dim+)
                  (ui-text 30 128 1.45 (format nil "SHRINES ~D/~D  LORE ~D/~D  Q~D Z~D" (length (game-solved g)) total
                                                      (length (world-found (game-world g))) (length (registry-fragments (game-registry g)))
                                                      (hero-rice h) (hero-pots h)) +ui-dim+)))))

(defun compact-hud-p (g) (not (settings-full-hud (game-settings g))))

(defun hud-status (g)
  "Only survival-critical numbers in the default HUD. Full detail is optional."
  (if (not (compact-hud-p g)) (hud-status-full g)
      (let* ((h (game-hero g)) (hp (max 0 (hero-hp h))) (maxhp (hero-max-hp h))
             (ink (hero-ink h)))
        (append (list (panel 16 16 252 78))
                (poko-stamp 42 43 19 (hero-race (game-world g)))
                (list (ui-text 69 23 1.6 (if (magic-balanced-p (game-world g)) (format nil "Poko R~D" (magic-rank (game-world g))) "Poko") +ui-white+)
                      (ui-text 186 24 1.65 (format nil "~D/~D" hp maxhp) +ui-dim+))
                (heart-icon 77 48 12 (heart-color g))
                (meter 92 43 158 9 (/ (float hp) maxhp) (heart-color g))
                (ink-icon 77 69 12 +ui-ink-pip+)
                (meter 92 65 103 8 (/ ink (hero-max-ink h)) (v4 0.35 0.49 0.72 1.0))
                (list (ui-text 202 62 1.55 (if (creative-infinite-ink-p (game-world g)) "INF" (format nil "~D/~D" (floor ink) (hero-max-ink h))) +ui-dim+))))))

(defun compact-shrine (g)
  "A single actionable line instead of permanent lore paragraphs."
  (when (and (campaign-p (game-world g)) (not (world-flag (game-world g) :campaign-briefed))
             (not (dungeon-active-p (game-world g))))
    (return-from compact-shrine
      (append (folio-card 18 104 247 45 :r 9)
              (list (ui-text 30 112 1.55 "The Stone Circle" +ui-gold+)
                    (ui-text 30 132 1.28 "Speak to the teapot elder." +ui-paper+)))))
  (when (dungeon-active-p (game-world g))
    (let ((d (dungeon-current g)) (q (dungeon-objective g)))
      (return-from compact-shrine
        (append (folio-card 18 104 247 45 :r 9)
                (list (ui-text 30 112 1.55 (clip-text (third d) 26) +ui-gold+)
                      (ui-text 30 132 1.30 (clip-text (quest-title q) 30) +ui-paper+))))))
  (multiple-value-bind (shrine distance) (nearest-shrine g)
    (when (and shrine (< distance 32.0) (not (member (shrine-id shrine) (game-solved g))))
      (let ((locked (notevery (lambda (r) (member r (game-solved g))) (shrine-requires shrine)))
            (asked (cho-asked g shrine)) (rungs (length (ladder-rungs shrine))))
        (append (list (panel 16 102 252 42))
                (list (ui-text 27 107 1.6 (clip-text (shrine-title shrine) 24) +ui-white+)
                      (ui-text 27 124 1.45
                               (if locked "Restore another shrine first"
                                   (format nil "Stuck? H asks Cho~:[~; (~D/~D)~]" (plusp asked) (min asked rungs) rungs)) +ui-gold+)))))))

;; Shared button bounds are also used by UI-CLICK; the drawn label is the hit region.
(defun quick-links (g)
  (let ((h (game-hero g)))
    (list (list 16 671 116 33 "E" "Spells" :mandala)
          (list 136 671 119 33 "J" "Journal" :journal)
          (list 259 671 93 33 "M" "Map" :map)
          (list 356 671 119 33 "F9" "Help" :controls)
          (list 479 671 111 33 "Esc" "Pause" :pause)
          (list 610 671 108 33 "Q" (format nil "Rice ~D" (hero-rice h)) :rice)
          (list 722 671 104 33 "Z" (format nil "Ink ~D" (hero-pots h)) :ink)
          (list 836 671 128 33 "I" "Satchel" :satchel)
          (list 974 671 145 33 "K" "Grimoire" :grimoire))))

(defun action-button (x y w h key label &optional (accent nil))
  (let* ((lx (+ x 12 (ui-text-width key 1.55)))
         (label (localized label))
         (scale (if (eq *ui-language* :pt-br)
                    (min 1.55 (/ (max 12 (- (+ x w) lx 7)) (max 1 (ui-text-width label 1)))) 1.55)))
    (append (folio-card x y w h :r 5 :fill (if accent +ui-accent+ +ui-muted+))
            (list (ui-text (+ x 8) (+ y 8) 1.55 key +ui-gold+)
                  (ui-text lx (+ y 8) scale label +ui-white+)))))

(defun hud-quick-links (g)
  "One quick-access strip and one short supply strip, with distinct clickable cells."
  (append (folio-card 16 671 574 33 :r 6)
          (folio-card 610 671 216 33 :r 6 :fill +ui-muted+)
          (folio-card 836 671 128 33 :r 6 :fill +ui-muted+)
          (folio-card 974 671 145 33 :r 6 :fill +ui-muted+)
          (loop for (x y w h key label action) in (quick-links g)
                append (append (when (member action '(:journal :map :controls :pause :ink))
                                 (list (ui-rect x (+ y 6) 1 (- h 12) (v4 0.39 0.24 0.25 0.55))))
                               (list (ui-text (+ x 8) (+ y 8) 1.55 key +ui-gold+)
                                     (ui-text (+ x 12 (ui-text-width key 1.55)) (+ y 8) 1.55 label +ui-white+))))))
(defun compact-spell-slots (g)
  (loop for n from 1 to +book-slots+
        for tokens = (book-slot (game-world g) n) when (or tokens (magic-balanced-p (game-world g)))
          collect (list n tokens)))

(defun compact-spellbook (g)
  (let ((w (game-world g)))
    (loop for (n tokens) in (compact-spell-slots g) for i from 0 for x = (+ 16 (* i 160))
          for label = (if (null tokens)
                          (case n (2 (if (pilgrimage-p w) "R2 Bloom" "R3 Bloom")) (4 "R2 Burst") (5 (if (pilgrimage-p w) "R2 Mend" "R3 Mend")) (otherwise "Empty"))
                          (case (second tokens) (:lance "Lance 1 ink") (:burst "Burst 2 ink") (:strike "Strike 5 ink")
                            (:mend (if (magic-balanced-p w) (format nil "Mend ~D ink" (magic-mend-price w)) "Mend 2 ink"))
                            (otherwise (grimoire-display-name w tokens))))
          append (action-button x 630 154 33 (format nil "~D" n) (clip-text label 12) (and tokens (magic-ready-p w))))))

(defun compact-map (g)
  (let* ((pos (player-pos (game-player g))) (region (terrain-region (game-terrain g) (v3-x pos) (v3-z pos)))
         (name (let ((d (and (not (side-trip-p g)) (ruin-near g)))) (if d (getf d :name) (if region (region-title region) "The Wilds"))))
         (v (settlement-at pos +village-radius+)) (map-p (settings-minimap (game-settings g))))
    (append (folio-card 1036 16 228 (if map-p 208 53) :r 9)
            (list (ui-text 1048 22 1.55 (clip-text name 23) +ui-white+)
                  (ui-text 1048 39 1.35 (let ((clock (world-clock (game-world g)))) (if (life-enabled-p (game-world g)) (format nil "~A D~D | ~A" (season-name clock) (1+ (life-day (game-world g))) (life-clock-label clock)) (format nil "~A D~D | ~A" (season-name clock) (season-day clock) (clip-text (moon-name clock) 12)))) +ui-dim+))
            (when map-p
              (append (minimap-illustration g 1150 125 70)
                      (minimap-caption g 1047 205)))
            (when v
              (let ((y (if map-p 230 75)) (score (village-reputation (game-world g) (first v))))
                (append (folio-card 1036 y 228 40 :r 7)
                        (list (ui-text 1048 (+ y 5) 1.4 (second v) +ui-white+)
                              (ui-text 1048 (+ y 20) 1.3 (format nil "~A ~@D  J" (reputation-name score) score) (rep-color score)))))))))

(defun compact-explore (g)
  (append (hud-quick-links g) (compact-spellbook g)
          (compact-map g)
          (when (settings-hints (game-settings g))
            (when (or (active-arena (game-world g)) (< (hero-hp (game-hero g)) (hero-max-hp (game-hero g))))
              (append (folio-card 16 590 285 32 :r 6)
                      (list (ui-text 25 598 1.45 "F Claw   C Dodge   V Drum" +ui-dim+)))))
          (unless (or (settings-minimap (game-settings g)) (coaching-p g) (guide-state g) (active-arena (game-world g))) (hud-compass g))
          (hud-prompt g)))

(defun hud-objective (g)
  (let ((q (current-quest g)))
    (when q
      (let ((text (clip-text (chapter-objective-label g q) 40)))
        (append (list (panel 430 16 420 38) (diamond 450 35 5 +ui-gold+))
                (list (centered text 25 2 +ui-white+)))))))

(defun hud-chapter-tip (g)
  (let ((tip (chapter-context-tip g)))
    (when tip
      (let ((y (if (compact-hud-p g) 102 154)))
        (append (folio-card 16 y 294 45 :r 7 :fill +ui-muted+)
                (list (ui-text 26 (+ y 6) 1.45 (if (pilgrimage-p (game-world g)) (format nil "COLOR ~D/~D    H / J" (pilgrimage-index (game-world g)) (length +pilgrimage-stages+)) "CHO'S GUIDE   H / J") +ui-gold+)
                      (ui-text 26 (+ y 24) 1.45 tip +ui-white+)))))))

(defun hud-combat-cue (g)
  "One compact, readable callout, with a shape-independent timing bar.
   Do not compete with the dialogue, mandala or permanently pinned guidance."
  (when (and (settings-hints (game-settings g)) (eq (game-mode g) :explore)
             (not (coaching-p g)))
    (multiple-value-bind (wave total left lull) (current-arena-progress g)
      (let* ((cue (combat-cue g))
             (y (if (compact-hud-p g) 102 154))
             (col (if (and cue (third cue)) (rgb .90 .49 .32) +ui-gold+)))
        (when (or wave cue)
          (append (folio-card 16 y 294 (if cue 76 34) :r 7 :fill +ui-muted+)
                  (when wave
                    (list (ui-text 26 (+ y 5) 1.45
                                   (if lull
                                       (format nil "WAVE ~D/~D  CLEAR" wave total)
                                       (format nil "WAVE ~D/~D   ~D LEFT" wave total left)) +ui-gold+)))
                  (when cue
                    (destructuring-bind (title instruction fraction) cue
                      (append (list (ui-text 26 (+ y 25) 1.55 title col)
                                    (ui-text 26 (+ y 44) 1.48 instruction +ui-white+))
                              (when fraction
                                (list (ui-round 26 (+ y 64) 274 5 2 (rgb .23 .15 .20))
                                      (ui-round 26 (+ y 64) (* 274 (max .008 fraction)) 5 2 col))))))))))))

(defun hud-compass (g)
  "A thin compass arc with bearing ticks and a diamond quest needle."
  (let* ((yaw (rig-yaw (game-rig g))) (cx 640.0) (half 172.0) (y 65.0)
         (q (current-quest g)) (target (and q (quest-target q (game-world g)))) (pos (player-pos (game-player g))))
    (flet ((place (bearing) (+ cx (* half (/ (clampf bearing -1.5708 1.5708) 1.5708)))))
      (append (list (ui-rect (- cx half) (+ y 15) (* 2 half) 1.4 +ui-edge+))
              (loop for i from -8 to 8 collect (ui-rect (+ cx (* i (/ half 8))) (+ y 12) 1.0 (if (zerop (mod i 4)) 8.0 4.0) +ui-dim+))
              (loop for (letter bearing) in (compass-marks yaw) when (< (abs bearing) 1.5)
                    collect (ui-text (- (place bearing) 5) y 1.45 letter (if (string= letter "N") +ui-gold+ +ui-white+)))
              (when target
                (let* ((dx (- (first target) (v3-x pos))) (dz (- (second target) (v3-z pos)))
                       (x (place (bearing-of yaw dx dz))) (label (format nil "~D m" (round (sqrt (+ (* dx dx) (* dz dz)))))))
                  (list (diamond x (+ y 15) 5 +ui-gold+)
                        (ui-text (- x (* 0.5 (ui-text-width label 1.25))) (+ y 25) 1.25 label +ui-gold+))))))))

(defun hud-place (g)
  (let* ((p (player-pos (game-player g))) (r (terrain-region (game-terrain g) (v3-x p) (v3-z p)))
         (name (clip-text (if r (region-title r) "The Wilds") 24)))
    (append (list (panel 1040 465 220 39))
            (moon-seal 1056 484 10)
            (list (ui-text 1071 469 1.5 name +ui-white+)
                  (ui-text 1071 486 1.15 (moon-name (world-clock (game-world g))) +ui-dim+)))))

(defun world->screen (g point)
  "The virtual-screen (x y) of the world POINT, or NIL when it is behind the camera."
  (multiple-value-bind (proj view) (camera-projection-view (game-camera g) (/ 1280.0 720.0))
    (when (< (v3-z (mat4-transform-point view point)) -0.5)
      (let ((p (mat4-transform-point (mat4-mul proj view) point)))
        (list (* 640.0 (+ 1.0 (v3-x p))) (* 360.0 (- 1.0 (v3-y p))))))))


(defun hud-lance-aim (g)
  "Reticle is projected from the straight ground-plane shot heading.
   Never highlights an enemy or adjusts the heading automatically."
  (when (and (eq (game-mode g) :explore) (active-arena (game-world g))
             (some (lambda (tokens) (or (member :lance tokens) (member :impulse tokens) (member :send-field tokens))) (spellbook (game-world g))))
    (let* ((p (player-pos (game-player g))) (yaw (spell-aim-yaw g))
           (ux (sin yaw)) (uz (cos yaw)) (terrain (game-terrain g)))
      (loop for d in '(3.0 5.0 7.0)
            for x = (+ (v3-x p) (* d ux)) for z = (+ (v3-z p) (* d uz))
            for at = (world->screen g (v3 x (+ (terrain-height terrain x z) .92) z))
            when (and at (< 20 (first at) 1260) (< 100 (second at) 570))
            append (if (= d 7.0)
                       (list (diamond (first at) (second at) 5 (v4 .92 .85 .63 .85))
                             (ui-disc (first at) (second at) 2 (v4 .13 .14 .23 .95)))
                       (list (ui-disc (first at) (second at) 2 (v4 .89 .89 .79 .55))))))))

(defun hud-foes (g)
  "Health bars over the foes near the tanuki, projected through the camera; GAPING heads say so."
  (let ((registry (game-registry g)) (pp (player-pos (game-player g))) (terrain (game-terrain g)))
    (loop for e in (living-foes registry (game-world g))
          for def = (entity-foe registry e) for p = (entity-pos e)
          when (and (not (eq (entity-kind e) :redactor)) (< (xz-distance p pp) 24.0)
                    (or (not (compact-hud-p g)) (< (xz-distance p pp) 10.0)
                        (wet-p e (world-clock (game-world g))) (icebound-p e (world-clock (game-world g)))
                        (entity-prop e :shield) (eq (foe-phase e) :gaping)
                        (< (entity-prop e :hp 0) (entity-prop e :max-hp (foe-hp def)))))
            append (let ((s (world->screen g (v3 (v3-x p) (+ (terrain-height terrain (v3-x p) (v3-z p)) (entity-height e)) (v3-z p)))))
                     (when s
                       (let* ((w (if (eq (entity-kind e) :head) 64.0 44.0)) (x (- (first s) (/ w 2))) (y (second s))
                              (frac (saturate (/ (float (entity-prop e :hp 0)) (max 1 (entity-prop e :max-hp (foe-hp def)))))))
                         (if (eq (foe-phase e) :gaping)
                             (list (ui-text (- (first s) 44) (- y 6) 2 (cond ((trial-p g) "SEAL! (5)") ((demo-p (game-world g)) "SEAL! (3)") (t "SEAL IT!")) (v4 1.0 0.9 0.4 1.0)))
                             (append (list (ui-rect (- x 2) (- y 2) (+ w 4) 9 (if (entity-prop e :shield) (v4 1.0 0.85 0.4 0.95) (v4 0.0 0.0 0.0 0.7)))
                                           (ui-rect x y w 5 (v4 0.15 0.05 0.12 1.0))
                                           (ui-rect x y (* w frac) 5 (v4 0.85 0.3 0.55 1.0)))
                                     (let* ((clock (world-clock (game-world g)))
                                            (ice (icebound-p e clock)) (wet (wet-p e clock))
                                            (label (cond (ice (format nil "ICE ~,1F" (- (entity-prop e :frozen-until) clock)))
                                                         (wet (format nil "WET ~D" (ceiling (- (entity-prop e :wet-until) clock)))))))
                                       (when label
                                         (let* ((tw (ui-text-width label 1.2)) (tx (- (first s) (/ tw 2))))
                                           (list (ui-round (- tx 4) (- y 19) (+ tw 8) 15 4 (v4 .08 .18 .24 .85))
                                                 (ui-text tx (- y 17) 1.2 label (hue-rgb (if ice :frost :tide) :a))))))))))))))

(defun hud-boss (g)
  "Encounter-wide phase and health gauge, independent from ordinary enemies."
  (let ((e (active-redactor g)))
    (when e
      (let* ((hp (entity-prop e :hp)) (max-hp (entity-prop e :max-hp 42))
             (frac (saturate (/ (float hp) max-hp)))
             (phase (beast-stage e))
             (label (if (eq (foe-phase e) :windup)
                        (beast-attack-name (entity-prop e :attack))
                        (if (member (foe-phase e) '(:recover :stunned)) "EXPOSED" "Guardian of erased names"))))
        (return-from hud-boss
          (append (folio-card 296 15 688 59 :r 8 :fill (v4 .10 .055 .12 .96))
                  (list (ui-text 312 20 1.72 "THE REDACTOR" +ui-paper+)
                        (ui-text 598 21 1.45 (redactor-phase-title phase) +ui-gold+)
                        (ui-round 312 44 656 12 4 (rgb .25 .12 .24))
                        (ui-round 312 44 (* 656 (max .002 frac)) 12 4 (rgb .85 .24 .43))
                        (ui-rect (+ 312 (* 656 .25)) 44 2 12 +ui-paper+)
                        (ui-rect (+ 312 (* 656 .60)) 44 2 12 +ui-paper+)
                        (ui-text 312 57 1.15 label +ui-paper+)))))))
  (let* ((registry (game-registry g)) (arena (find-if (lambda (a) (and (eq (entity-prop a :state) :active) (eq (entity-prop a :encounter) :kakko-den)))
                                                      (world-of-kind (game-world g) :arena))))
    (when arena
      (let* ((enc (registry-encounter registry :kakko-den)) (total (reduce #'+ (encounter-waves enc) :key (lambda (w) (reduce #'+ w :key #'cdr))))
             (alive (length (arena-foes registry (game-world g) :kakko-den)))
             (left (+ alive (loop for w from (entity-prop arena :wave 1) below (length (encounter-waves enc))
                                  sum (reduce #'+ (nth w (encounter-waves enc)) :key #'cdr)))))
        (append (list (panel 400 52 480 44) (ui-text 420 58 2 "YAMATA-NO-KAKKO" (v4 0.85 0.55 1.0 1.0)))
                (pips 420 78 total left 22 10 6 (v4 0.85 0.45 1.0 1.0) (v4 0.2 0.1 0.28 0.9)))))))

(defun hud-prompt (g)
  (let ((prompt (dungeon-interaction g)))
    (when prompt
      (return-from hud-prompt
        (append (folio-card 394 568 492 38 :r 9) (keycap 407 576 "ENTER" 1.25)
                (list (ui-text 480 579 1.55 (clip-text prompt 41) +ui-paper+))))))
  (when (dungeon-active-p (game-world g)) (return-from hud-prompt nil))
  (let ((action (room-action g)))
    (when action (return-from hud-prompt
                   (append (folio-card 394 568 492 38 :r 9) (keycap 407 576 "ENTER" 1.25)
                           (list (ui-text 480 579 1.65 (third action) +ui-paper+))))))
  (when (ocean-near g) (return-from hud-prompt (append (folio-card 394 568 492 38 :r 9) (keycap 407 576 "ENTER" 1.25) (list (ui-text 480 579 1.65 "Ferry to another continent" +ui-paper+)))))
  (when (cavern-near g) (return-from hud-prompt (append (folio-card 394 568 492 38 :r 9) (keycap 407 576 "ENTER" 1.25) (list (ui-text 480 579 1.65 "Collect cavern crystals" +ui-paper+)))))
  (when (history-near g) (return-from hud-prompt (append (folio-card 394 568 492 38 :r 9) (keycap 407 576 "ENTER" 1.25) (list (ui-text 480 579 1.65 "Read local history" +ui-paper+)))))
  (when (religion-near g) (return-from hud-prompt (append (folio-card 394 568 492 38 :r 9) (keycap 407 576 "ENTER" 1.25) (list (ui-text 480 579 1.65 "Visit the sacred shrine" +ui-paper+)))))
  (when (war-front-near g) (return-from hud-prompt (append (folio-card 394 568 492 38 :r 9) (keycap 407 576 "ENTER" 1.25) (list (ui-text 480 579 1.65 "Speak at the border camp" +ui-paper+)))))
  (when (railway-near g) (return-from hud-prompt (append (folio-card 394 568 492 38 :r 9) (keycap 407 576 "ENTER" 1.25) (list (ui-text 480 579 1.65 "Rail station: buy ticket" +ui-paper+)))))
  (when (pilgrimage-near g) (return-from hud-prompt (append (folio-card 394 568 492 38 :r 9) (keycap 407 576 "ENTER" 1.25) (list (ui-text 480 579 1.65 "Read the witness stone" +ui-paper+)))))
  (when (witness-near g)
    (return-from hud-prompt
      (append (folio-card 394 568 492 38 :r 9)
              (keycap 407 576 "ENTER" 1.25)
              (list (ui-text 480 579 1.65 (witness-prompt (witness-near g)) +ui-paper+)))))
  (let ((r (caravan-near g)))
    (when r
      (let* ((id (first r)) (kind (getf (caravan-state (game-world g) id) :active))
             (label (case kind (:ambush "Defend the caravan!") (:repair "Repair wagon: 2 fiber or 1 scale")
                          (otherwise (format nil "Trade with ~A" (second (village-by-id id)))))))
        (return-from hud-prompt (append (folio-card 385 568 510 38 :r 9)
                                         (keycap 397 576 "ENTER" 1.25)
                                         (list (ui-text 471 579 1.55 label +ui-white+)))))))
  (let ((record (heritage-near g)))
    (when record
      (return-from hud-prompt
        (append (folio-card 394 568 492 38 :r 9) (keycap 407 576 "ENTER" 1.25)
                (list (ui-text 480 579 1.55 (format nil "Read: ~A" (getf (heritage-site (entity-prop record :heritage)) :title)) +ui-paper+))))))
  (when (and (gear-near-node g) (not (nearby-npc g))) (return-from hud-prompt (hud-gear-harvest g)))
  (let ((npc (nearby-npc g)))
    (when npc
      (let* ((nid (entity-prop npc :npc))
             (title (npc-prompt-title g nid))
             (w (+ 106 (ui-text-width title 1.8))) (x (- 640 (/ w 2))))
        (return-from hud-prompt
          (append (folio-card x 568 w 38 :r 9)
                  (keycap (+ x 9) 576 "ENTER" 1.25)
                  (list (ui-text (+ x 68) 579 1.8 title +ui-white+)))))))
  (let ((e (eco-near g)))
    (when e (append (folio-card 394 568 492 38 :r 9) (keycap 407 576 "ENTER" 1.25)
                    (list (ui-text 480 579 1.65 (format nil "Observe wild ~A (~A)" (eco-name e)
                                                       (string-downcase (symbol-name (entity-prop e :eco-state :wander)))) +ui-paper+))))))

(defun hud-shrine-hint (g)
  (when (and (campaign-p (game-world g)) (not (world-flag (game-world g) :campaign-briefed))
             (not (dungeon-active-p (game-world g)))) (return-from hud-shrine-hint nil))
  (when (dungeon-active-p (game-world g))
    (let* ((d (dungeon-current g)) (q (dungeon-objective g))
           (lines (wrap-text (quest-text q) 31)))
      (return-from hud-shrine-hint
        (append (list (panel 18 154 322 (+ 36 (* 15 (length lines))))
                      (ui-text 30 164 1.8 (clip-text (third d) 25) +ui-gold+))
                (text-block 30 186 1.5 lines +ui-white+ :line-height 15)))))
  (multiple-value-bind (shrine distance) (nearest-shrine g)
    (when (and shrine (< distance 32.0))
      (let* ((locked (notevery (lambda (r) (member r (game-solved g))) (shrine-requires shrine)))
             (done (member (shrine-id shrine) (game-solved g)))
             (all (wrap-text (cond (done (shrine-lore shrine))
                                   (locked "The way here is sealed. Restore another shrine first.")
                                   (t (shrine-hint shrine))) 31))
             (lines (subseq all 0 (min 4 (length all))))
             (h (+ 57 (* 15 (length lines)))))
        (append (list (panel 18 154 322 h) (ui-text 30 164 1.8 (clip-text (shrine-title shrine) 25) +ui-gold+))
                (text-block 30 186 1.5 lines +ui-white+ :line-height 15)
                (unless (or done locked)
                  (let ((rungs (length (ladder-rungs shrine))) (asked (cho-asked g shrine)))
                    (list (ui-text 30 (+ 191 (* 15 (length lines))) 1.3
                                   (format nil "Stuck? H asks Cho~:[~; (~D/~D)~]" (plusp asked) (min asked rungs) rungs) +ui-dim+)))))))))

(defun hud-notes (g)
  "Keep one compact event notification instead of stacking permanent debug text."
  (let* ((notes (world-notes (game-world g))) (lines (and notes (wrap-text (first notes) 36))))
    (when (and lines (or (not (compact-hud-p g))
                         (and (< (- (game-time g) (game-note-at g)) 6.0)
                              (>= (game-time g) (game-toast-until g)))))
      (let ((lines (subseq lines 0 (min 3 (length lines)))))
        (if (and (compact-hud-p g) (eq (game-mode g) :explore))
            (let ((w 346) (x 467) (y 118))
              (append (list (panel x y w (+ 14 (* 17 (length lines)))))
                      (text-block (+ x 11) (+ y 7) 1.5 lines +ui-white+ :line-height 17)))
            (append (list (panel 914 16 346 (+ 23 (* 16 (length lines)))) (ui-text 927 24 1.2 "VALLEY NOTES" +ui-gold+))
                    (text-block 927 39 1.5 lines +ui-white+ :line-height 16)))))))

(defun toast-alpha (g)
  "0..1: a toast eases in over a fifth of a second and fades out over its last half second."
  (let ((time (game-time g)))
    (* (smoothstep 0.0 0.18 (- time (game-toast-at g))) (smoothstep 0.0 0.5 (- (game-toast-until g) time)))))

(defun hud-toast (g)
  "A message from the game, in a panel that hugs its words, centred low on the screen (above the mandala's page while that is open). It rises a little as it appears and fades as it goes."
  (let ((alpha (toast-alpha g)))
    (when (> alpha 0.0)
      (let* ((lines (wrap-text (game-toast g) 64)) (widest (reduce #'max lines :key #'length :initial-value 0))
             (w (+ 32 (* 12 widest))) (h (+ 18 (* 19 (length lines))))
             (rise (* 10.0 (- 1.0 (smoothstep 0.0 0.18 (- (game-time g) (game-toast-at g))))))
             (bottom (if (eq (game-mode g) :draw) 401 548))     ; the mandala's page and its spellbook tabs fill the bottom of the screen: keep above them
             (x (- 640 (/ w 2))) (y (+ (- bottom h) rise)))
        (append (list (ui-rect x y w h (fade +ui-ink+ alpha)) (ui-rect x y 3 h (fade +ui-gold+ alpha)))
                (text-block (+ x 16) (+ y 9) 2 lines (fade +ui-gold+ alpha)))))))

(defun hud-explore-help ()
  "Compact action legend, with keycaps apportioned around the lower-left."
  (append (list (panel 18 583 274 119) (ui-text 30 591 1.4 "TRAVEL & COMBAT" +ui-dim+))
          (keycap 30 613 "WASD" 1.4) (list (ui-text 86 617 1.5 "Move" +ui-white+))
          (keycap 164 613 "C" 1.4) (list (ui-text 191 617 1.5 "Dodge" +ui-white+))
          (keycap 30 640 "SHIFT" 1.4) (list (ui-text 94 644 1.5 "Run" +ui-white+))
          (keycap 164 640 "F" 1.4) (list (ui-text 191 644 1.5 "Claw" +ui-white+))
          (keycap 30 667 "SPACE" 1.4) (list (ui-text 94 671 1.5 "Jump" +ui-white+))
          (keycap 164 667 "V" 1.4) (list (ui-text 191 671 1.5 "Drum" +ui-white+))))

(defun hud-spellbook (g)
  "Five centered spell cards and clearly separated exploration controls."
  (let ((w (game-world g)))
    (when (or (plusp (book-count w)) (settings-hints (game-settings g)) (coaching-p g))
      (append (loop for n from 1 to +book-slots+
                    for x = (+ 315 (* (1- n) 128)) for tokens = (book-slot w n)
                    append (append (folio-card x 610 120 65 :r 10 :fill (if tokens (nth (1- n) (list +paper-petal+ +paper-frost+ +paper-moss+ +paper-ochre+ +paper-petal+)) +ui-ink+))
                                   (talisman-seal (+ x 87) 632 tokens)
                                   (list (ui-disc (+ x 24) 632 13 +brush-ink+)
                                         (ui-disc (+ x 24) 632 11 (v4 0.92 0.78 0.60 1))
                                         (centered (format nil "~D" n) 625 1.8 (if tokens +ui-gold+ +ui-dim+) (+ x 24))
                                         (centered (if tokens (clip-text (grimoire-display-name w tokens) 13) "Unwritten") 651 1.35
                                                   (if tokens +ui-white+ +ui-dim+) (+ x 60)))))
              (append (folio-card 323 681 634 26 :r 5 :fill +ui-muted+) (list (centered "E  Glyphcraft     J  Journal     M  Map     Q  Rice     Z  Ink     Esc  Menu" 686 1.35 +ui-dim+)))))))

(defparameter +pin-colors+
  '((:circle . (1.0 1.0 1.0 1.0)) (:shrine . (0.75 0.5 1.0 1.0)) (:shrine-done . (1.0 0.82 0.45 1.0))
    (:ring . (0.95 0.35 0.5 1.0)) (:ring-done . (0.6 0.5 0.35 1.0)) (:folk . (0.4 0.95 0.85 1.0)) (:village . (1.0 0.75 0.25 1.0)) (:village-new . (0.65 0.53 0.37 1.0))))

(defun pin-color (kind) (apply #'v4 (cdr (assoc kind +pin-colors+))))

(defun chart-runs (world chart row from to)
  "PURE: the charted cells of ROW between columns FROM and TO as runs of one tile: a list of (column count tile)."
  (let ((runs '()))
    (loop for col from from to to
          when (charted-p world col row)
            do (let ((tile (svref chart (chart-index col row))) (last (first runs)))
                 (if (and last (eql tile (third last)) (= col (+ (first last) (second last))))
                     (setf (first runs) (list (first last) (1+ (second last)) tile))
                     (push (list col 1 tile) runs))))
    (nreverse runs)))

(defun chart-shadow-runs (world chart row from to)
  "Unvisited terrain silhouettes are subdued; only charted cells have full color."
  (let ((runs '()))
    (loop for col from from to to unless (charted-p world col row)
          do (let ((tile (svref chart (chart-index col row))) (last (first runs)))
               (if (and last (eql tile (third last)) (= col (+ (first last) (second last))))
                   (incf (second last)) (push (list col 1 tile) runs))))
    (nreverse runs)))

(defun chart-items (g x0 y0 cell &key (columns +chart-cells+) (center nil) (radius nil))
  "Continuous north-up world atlas; actual heightfield and roads, soft fog,
   consistent vector icons. Old chart cell bitset is used only for discovery."
  (declare (ignore center radius columns))
  (let* ((pos (player-pos (game-player g))) (terrain (game-terrain g))
         (span (* +chart-cells+ cell)) (size (terrain-size terrain)) (scale (/ span size))
         (cx (+ x0 (* 0.5 span))) (cy (+ y0 (* 0.5 span))))
    (append (list (ui-rect (- x0 4) (- y0 4) (+ 8 span) (+ 8 span) +atlas-parchment+))
            (atlas-overview-terrain g cx cy span)
            ;; Political claims grow as residents and armies expand.
            (when (civic-growth-p (game-world g))
              (loop for (id name x z theme) in +frontier-villages+
                    for xy = (map-project x z 0 0 cx cy scale)
                    for r = (* scale (civic-territory (game-world g) id))
                    unless (civic-closed-p (game-world g) id)
                    collect (ui-disc (first xy) (second xy) (max 4f0 r)
                                     (if (eq (village-culture id) :human) (v4 .83 .35 .16 .48) (v4 .19 .63 .42 .48)))))
            (loop for (id name x z rx rz) in +continents+
                  for xy = (map-project x z 0 0 cx cy scale)
                  collect (ui-text (- (first xy) 30) (- (second xy) 20) 1.2 name +atlas-ink+))
            (atlas-roads g cx cy (* 0.5 span) (* 0.5 size) :overview t)
            (atlas-opening-paths g cx cy (* 0.5 span) (* 0.5 size) :overview t)
            (atlas-village-streets g cx cy (* 0.5 span) (* 0.5 size) :overview t)
            (atlas-railway g cx cy (* 0.5 span) (* 0.5 size) :overview t)
            (loop for (kind x z) in (atlas-landmarks g :overview t)
                  for xy = (map-project x z 0 0 cx cy scale)
                  append (atlas-icon kind (first xy) (second xy) (case kind ((:folk :foe) 2.4) (t 5.0))))
            (loop for (id name x z theme) in +frontier-villages+
                  for xy = (map-project x z 0 0 cx cy scale)
                  collect (ui-text (+ (first xy) 8) (+ (second xy) 8) 1.20 name +atlas-ink+))
            (when (atlas-quest g)
              (let* ((target (atlas-quest g)) (xy (map-project (first target) (second target) 0 0 cx cy scale)))
                (atlas-icon :quest (first xy) (second xy) 6.0)))
            (multiple-value-bind (px py) (map-world->point (v3-x pos) (v3-z pos) 0 0 cx cy scale)
              (atlas-arrow px py (player-yaw (game-player g)) 7.0 +atlas-parchment+))
            (append (list (ui-text (+ x0 9) (+ y0 9) 1.8 "N" +atlas-ink+))
                    (atlas-arrow (+ x0 14) (+ y0 36) 0.0 7.0 +atlas-parchment+)))))

(defun hud-minimap (g)
  (when (settings-minimap (game-settings g))
    (append (folio-card 1040 508 220 194 :r 11)
            (minimap-illustration g 1150 595 72)
            (minimap-caption g 1047 681))))

(defun clampf-int (x lo hi) (max lo (min hi x)))

(defparameter +ui-bad+  (v4 1.0 0.45 0.45 1.0))
(defparameter +ui-warn+ (v4 1.0 0.85 0.4 1.0))

(defun entry-kind-label (kind) (ecase kind (:form "form") (:verb "verb") (:noun "noun") (:mine "mine") (:name "name") (:number "number") (:other "")))

(defun diag-color (severity) (ecase severity (:error +ui-bad+) (:warn +ui-warn+) (:note +ui-dim+)))

(defun active-recipe (g)
  "The spell the mandala is being shown how to draw: the current lesson step's recipe, or Cho's guide at a shrine. NIL if neither."
  (let ((step (coach-step-of g)))
    (or (and step (lesson-step-recipe step)) (guide-spell g))))

(defun coach-palette-target (g)
  "The word of the palette that the lesson step or the guide points at, or NIL."
  (let ((recipe (active-recipe g)))
    (when recipe
      (multiple-value-bind (matched next extra) (page-progress recipe (game-editor g))
        (declare (ignore next))
        (unless extra (recipe-target recipe matched))))))

(defun hud-tabs (editor x y)
  "The tabs of the palette: ALL FORMS VERBS NOUNS MINE, the open one lit."
  (let ((cx x))
    (loop for category in +palette-categories+
          append (let* ((label (ecase category (:all "ALL") (:form "FORMS") (:verb "VERBS") (:noun "NOUNS") (:mine "MINE")))
                        (w (+ 12 (ui-text-width label 1))) (open (eq category (editor-category editor))))
                   (prog1 (list (ui-rect cx y w 16 (if open (v4 1.0 0.82 0.45 0.9) (v4 1.0 1.0 1.0 0.08)))
                                (ui-text (+ cx 6) (+ y 4) 1 label (if open (v4 0.1 0.06 0.02 1.0) +ui-dim+)))
                     (incf cx (+ w 4)))))))

(defun hud-search-box (editor x y w time)
  (let ((query (editor-query editor)))
    (list (ui-rect x y w 22 (v4 1.0 1.0 1.0 0.10)) (ui-rect x (+ y 20) w 2 +ui-gold+)
          (ui-text (+ x 8) (+ y 5) 2 ">" +ui-gold+)
          (if (zerop (length query))
              (ui-text (+ x 28) (+ y 5) 2 "type to search" (v4 0.7 0.7 0.82 0.55))
              (let ((leaf:*ui-text-transform* nil)) (ui-text (+ x 28) (+ y 5) 2 query +ui-white+)))
          (ui-rect (+ x 28 (* 12 (length query))) (+ y 3) 2 16 (v4 1.0 1.0 1.0 (if (< (mod time 1.0) 0.6) 0.9 0.15))))))

(defun hud-palette (g view)
  "The palette column: tabs, the search box and a window of seven entries around the chosen one."
  (let* ((editor (game-editor g)) (n (length view)) (sel (mod (editor-selected editor) (max 1 n)))
         (start (clampf-int (- sel 3) 0 (max 0 (- n 7)))) (target (coach-palette-target g)) (items '())
         (pulse (+ 0.65 (* 0.35 (sin (* 7.0 (game-time g)))))))
    (loop for entry in (subseq view start (min n (+ start 7))) for i from start for row from 0
          do (let ((y (+ 502 (* row 21))))
               (when (= i sel) (push (ui-rect 16 y 316 16 (v4 1.0 1.0 1.0 0.18)) items))
               (when (and target (eql (first entry) target))
                 (push (ui-rect 16 y 316 16 (v4 1.0 0.82 0.45 (* 0.30 pulse))) items)
                 (push (ui-text 4 (+ y 3) 2 ">" (v4 1.0 0.82 0.45 pulse)) items))
               (push (let ((*ui-language* :en) (leaf:*ui-text-transform* nil)) (ui-text 24 (+ y 3) 2 (clip-text (name-text (first entry)) 20) (kind-color (second entry)))) items)
               (push (ui-text 280 (+ y 6) 1 (entry-kind-label (second entry)) +ui-dim+) items)))
    (append (hud-tabs editor 20 448) (hud-search-box editor 20 472 312 (game-time g))
            (nreverse items)
            (when (zerop n) (list (ui-text 24 507 2 "nothing matches" +ui-dim+)))
            (when (> n 7) (list (ui-text 270 451 1 (format nil "~D of ~D" (1+ sel) n) +ui-dim+))))))

(defparameter +code-x+ 348)
(defparameter +code-y+ 472)
(defparameter +code-rows+ 11)
(defparameter +code-row-height+ 19)

(defun hud-code (g)
  "The code pane: the spell as lines of words, brackets coloured by depth, the node the next command acts on lit, what the
checker objects to underlined, and the cursor as a bar between two words."
  (let* ((editor (game-editor g)) (tokens (editor-tokens editor)) (at (cursor-of editor)) (registry (game-registry g))
         (mine (mapcar #'first (library (game-world g)))) (diags (game-diagnostics g))
         (lines (if (loom-source-p tokens) (loom-pretty-lines tokens) (pretty-lines tokens))) (node (node-at-cursor tokens at)) (n (length lines)))
    (multiple-value-bind (cursor-line cursor-column) (cursor-spot lines at)
      (let* ((start (clampf-int (- cursor-line (floor +code-rows+ 2)) 0 (max 0 (- n +code-rows+)))) (items '()))
        (loop for line in (subseq lines start (min n (+ start +code-rows+))) for row from 0
              do (let ((y (+ +code-y+ (* row +code-row-height+))))
                   (dolist (seg line)
                     (destructuring-bind (text index token depth column) seg
                       (let* ((x (+ +code-x+ (* 12 column))) (w (* 12 (length text))) (diag (diag-at diags index))
                              (lit (and node (<= (car node) index) (< index (cdr node)))))
                         (when lit (push (ui-rect (- x 1) (- y 1) (+ w 2) 17 (v4 1.0 1.0 1.0 0.13)) items))
                         (push (let ((leaf:*ui-text-transform* nil)) (ui-text x y 2 text (if (member token '(:open :close)) (hsv->rgb (+ 0.10 (* 0.07 depth)) 0.5 1.0) (if (and (loom-source-p tokens) (assoc token +loom-dsl-ops+)) (kind-color :verb) (token-color registry token mine))))) items)
                         (when (and diag (not (eq (diag-severity diag) :note)))
                           (push (ui-rect x (+ y 15) w 2 (diag-color (diag-severity diag))) items)))))))
        (append (list (ui-text +code-x+ 449 1.6 (if (and (school-dsl-active-p g) (margin-apparatus-p g)) "THREAD SCRIPT" "THE CLAUSE") +ui-gold+)
                      (ui-text (+ +code-x+ 158) 451 1.2 (let ((words (count-if-not (lambda (tok) (member tok '(:open :close))) tokens)))
                                                       (if (and (school-dsl-active-p g) (margin-apparatus-p g)) (format nil "~D tokens" words) (format nil (if (eq *ui-language* :pt-br) "~D palavra~:P, ~D círculo~:P" "~D word~:P, ~D ring~:P") words (count :open tokens)))) +ui-dim+))
                (nreverse items)
                (when (null tokens)
                  (loop for line in (wrap-text (if (and (school-dsl-active-p g) (margin-apparatus-p g)) "Choose WARP to anchor a volume; write commands without parentheses. Enter inserts tokens." "An empty page. Write an instruction, select a subject and a property. Press [ to open a clause.") 41)
                        for row from 0 collect (ui-text +code-x+ (+ +code-y+ 4 (* row +code-row-height+)) 2 line +ui-dim+)))
                (list (ui-rect (+ +code-x+ (* 12 cursor-column) -2) (+ +code-y+ (* (- cursor-line start) +code-row-height+) -1) 2 17
                               (v4 0.27 0.13 0.21 (if (< (mod (game-time g) 1.0) 0.65) 1.0 0.35))))
                (when (> n +code-rows+) (list (ui-text (+ +code-x+ 465) 450 1 (format nil "line ~D of ~D" (1+ cursor-line) n) +ui-dim+))))))))

(defun ghost-lines (ghost fuel)
  "What a trial cast came to, as lines of (text color)."
  (let ((status (getf ghost :status)))
    (case status
      (:nothing (list (list (getf ghost :message) +ui-dim+)))
      (:blot (list (list "It would blot:" +ui-bad+) (list (getf ghost :message) +ui-white+)
                   (list (format nil "after ~D steps" (getf ghost :steps)) +ui-dim+)))
      (:exhausted (list (list "It would run out of moonlight." +ui-bad+) (list (format nil "~D steps were not enough." fuel) +ui-dim+)))
      (t (append (list (list (format nil "It comes to ~A" (let ((v (getf ghost :value))) (if v (value-text v) "nothing"))) +ui-green+)
                       (list (format nil "~D of ~D steps of moonlight, ~D effect~:P, ~,1F ink"
                                     (getf ghost :steps) fuel (getf ghost :effects) (getf ghost :ink)) +ui-dim+))
                 (loop for note in (getf ghost :notes) for i below 2 collect (list (format nil "said: ~A" (clip-text note 50)) +ui-white+)))))))

(defun hud-inspector (g view)
  "The right-hand column: the chosen entry's help, the checker's verdict, the trial cast's result."
  (let* ((editor (game-editor g)) (entry (editor-selected-entry editor view)) (diags (game-diagnostics g))
         (x 910) (y 449) (items '()))
    (flet ((say (text color &optional (scale 1.35) (width 41))
             (dolist (line (wrap-text text width))
               (push (ui-text x y scale line color) items)
               (incf y (if (< scale 1.8) 14 19)))))
      (when entry
        (push (let ((*ui-language* :en) (leaf:*ui-text-transform* nil)) (ui-text x y 2 (clip-text (name-text (first entry)) 18) (kind-color (second entry)))) items)
        (push (ui-text (+ x 220) (+ y 5) 1 (entry-kind-label (second entry)) +ui-dim+) items)
        (incf y 20)
        (say (or (third entry) "") +ui-white+))
      (incf y 5)
      (push (ui-text x y 1 "CHECK" +ui-gold+) items) (incf y 11)
      (if (null (remove :note diags :key #'diag-severity))
          (say (if (editor-tokens editor) "Syntax and known fields accepted." "The page is empty.") +ui-green+)
          (loop for d in (remove :note diags :key #'diag-severity) for i below 3
                do (say (diag-message d) (diag-color (diag-severity d)))))
      (incf y 5)
      (push (ui-text x y 1 "TRIAL  CTRL+T" +ui-gold+) items) (incf y 11)
      (let ((ghost (editor-ghost editor)) (fuel (fuel-for (game-registry g) (player-pos (game-player g)))))
        (if ghost
            (loop for (text color) in (ghost-lines ghost fuel) for i below 4 do (say text color))
            (say (format nil (if (eq *ui-language* :pt-br) "Testa a página numa cópia do mundo e mostra o resultado. Luz lunar: ~D passos." "Casts the page on a copy of the world and says what would happen. Moonlight here: ~D steps.") fuel) +ui-dim+))))
    (remove-if (lambda (item) (and (eq (first item) :text) (> (third item) 665))) (nreverse items))))

(defun hud-book-strip (g)
  "The five slots of the spellbook, over the workbench: F1-F5 call one back, SHIFT+F1-F5 write the page into it."
  (let ((world (game-world g)))
    (loop for n from 1 to +book-slots+
          append (let* ((x (+ 8 (* (1- n) 254))) (tokens (book-slot world n)))
                   (list (ui-rect x 415 250 22 (if tokens +ui-ink+ (v4 0.04 0.03 0.08 0.45)))
                         (ui-rect x 415 3 22 (if tokens +ui-gold+ (v4 1.0 0.82 0.45 0.3)))
                         (ui-text (+ x 10) 421 1.35 (format nil "F~D" n) (if tokens +ui-gold+ +ui-dim+))
                         (ui-text (+ x 39) 421 1.35 (if tokens (clip-text (grimoire-display-name world tokens) 24) "empty") (if tokens +ui-white+ +ui-dim+)))))))

(defun editor-buttons ()
  (list (list 12 680 155 34 "Ctrl+T" "Test" :trial)
        (list 171 680 173 34 "Ctrl+S" "Keep word" :keep)
        (list 348 680 155 34 "SPACE" "Cast" :cast)
        (list 507 680 116 34 "ESC" "Close" :close)
        (list 627 680 168 34 "Ctrl+Z" "Undo" :undo)
        (list 799 680 168 34 "Ctrl+Y" "Redo" :redo)
        (list 971 680 296 34 "Ctrl+K" "Grimoire" :grimoire)))
(defun hud-workbench-help ()
  (append (loop for (x y w h key label action) in (editor-buttons)
                append (action-button x y w h key label (eq action :cast)))
          ))

(defun hud-draw (g)
  (let ((view (game-shown g)))
    (append (unless (or (coaching-p g) (guide-state g))
              (if (or (alternate-hud-p g) (trial-p g) (dueling-p g))
                  (append (folio-card 413 130 454 42 :r 7 :fill +paper-cream+)
                          (list (centered (if (margin-apparatus-p g) "MARGIN LOOM" "GLYPHCRAFT") 134 1.85 +ui-white+)
                                (centered (cond ((trial-p g) "Enemies remain active. ESC to cancel.") ((magic-threat-p g) "Danger continues. ESC to cancel.") (t "ESC returns to play.")) 153 1.35 +ui-dim+)))
                  (list (centered (if (margin-apparatus-p g) "MARGIN LOOM" (if (creative-p g) "CREATIVE GLYPHCRAFT" (if (magic-balanced-p (game-world g)) (format nil "~A R~D: ~A" (localized "Glyphcraft") (magic-rank (game-world g)) (localized (magic-rank-name (game-world g)))) "Glyphcraft"))) 16 3.0 +ui-paper+) (centered (if (magic-threat-p g) "Danger continues while writing. ESC to evade." (if (margin-apparatus-p g) (let ((spec (loom-focus-spec g))) (if spec (format nil "WARP  ~Dx~D  /  ~D paces ahead" (* 2 (getf spec :size)) (getf spec :height) (getf spec :distance)) "ANCHOR  /  WEAVE  /  BIND")) "READ a clause  /  DRAFT a revision  /  COMMIT safely")) 47 1.6 +ui-dim+))))
            (folio-card 8 440 1264 277 :r 12)
            (list (ui-round 14 444 322 235 8 +ui-muted+)
                  (ui-round 342 444 552 235 8 +ui-muted+)
                  (ui-round 902 444 364 235 8 +ui-muted+)
                  (rule 16 683 1248))
            (hud-book-strip g)
            (hud-palette g view)
            (hud-code g)
            (hud-inspector g view)
            (hud-workbench-help))))

;;; --- The tutorial coach ---------------------------------------------------------------------------------------------------------------


(defun key-chips (keys x y)
  "KEYS as little key caps in a row from (X, Y)."
  (let ((cx x))
    (loop for key in keys
          append (let ((w (+ 14 (ui-text-width key 2))))
                   (prog1 (list (ui-rect cx y w 24 (v4 0.95 0.95 1.0 0.16)) (ui-rect cx (+ y 22) w 3 +ui-gold+)
                                (ui-text (+ cx 7) (+ y 5) 2 key +ui-white+))
                     (incf cx (+ w 8)))))))

(defun recipe-items (registry recipe editor x y max-x)
  "The spell to draw as a line of tokens: those already on the page bright, the next one boxed, the rest dim.
Returns (values items next-y extra-p); EXTRA-P says the page holds something that does not belong."
  (multiple-value-bind (matched next extra) (page-progress recipe editor)
    (let ((items '()) (cx x) (cy y) (depths (token-depths recipe)))
      (loop for token in recipe for depth in depths for i from 0
            do (let* ((text (case token (:open "(") (:close ")") (t (string-downcase (token-text token)))))
                      (w (ui-text-width text 2))
                      (color (if (member token '(:open :close)) (hsv->rgb (+ 0.10 (* 0.07 depth)) 0.5 1.0) (token-color registry token)))
                      (hot (or (= i matched) (and (eq next :open) (= i (1+ matched))))))
                 (when (> (+ cx w) max-x) (setf cx x cy (+ cy 22)))
                 (cond ((< i matched) (push (ui-text cx cy 2 text color) items))
                       (t (when hot (push (ui-rect (- cx 3) (- cy 3) (+ w 6) 22 (v4 1.0 1.0 1.0 0.28)) items))
                          (push (ui-text cx cy 2 text (v4 (v4-x color) (v4-y color) (v4-z color) (if hot 1.0 0.45))) items)))
                 (incf cx (+ w 8))))
      (values (nreverse items) (+ cy 24) extra))))

(defun recipe-advice (g recipe)
  "One line saying what to do next to draw RECIPE: type the word and press ENTER, or leave the ring."
  (let* ((editor (game-editor g)) (query (string-downcase (editor-query editor))))
    (multiple-value-bind (matched next extra) (page-progress recipe editor)
      (let* ((target (and (not extra) (recipe-target recipe matched))) (name (and target (name-text target))))
        (cond (extra nil)
              ((null next) "The spell is whole.")
              ((eq next :close) "NEXT  press ] to step out of the ring")
              ((null target) nil)
              ((and (plusp (length query)) (not (prefix-p query name))) (format nil "NEXT  ~A  (BACKSPACE takes back what you typed)" name))
              ((let ((entry (editor-selected-entry editor (game-shown g)))) (and entry (eql (first entry) target)))
               (format nil "NEXT  ~A  (press ENTER to write it)" name))
              ((plusp (length query)) (format nil "NEXT  ~A  (keep typing, then ENTER)" name))
              (t (format nil "NEXT  type  ~A  and press ENTER" name)))))))

(defun hud-coach (g)
  "The lesson panel where the objective usually is: lesson and step, what to do, the keys, and a spell to draw if it asks for one."
  (let* ((coach (game-coach g)) (lesson (coach-lesson-of g)) (step (coach-step-of g)))
    (when (and lesson step)
      (let* ((x 376) (w 516) (y 14) (n (length (lesson-steps lesson))) (i (coach-step coach))
             (lines (wrap-text (lesson-step-text step) 40)) (cy (+ y 34 (* 19 (length lines)) 6))
             (body (append (list (ui-text (+ x 14) (+ y 9) 2 (format nil "~A ~D  ~A" (localized "LESSON") (1+ (coach-lesson coach)) (string-upcase (localized (lesson-title lesson)))) +ui-gold+)
                                 (ui-text (- (+ x w 14) (ui-text-width (format nil "~D/~D" (1+ i) n) 2) 28) (+ y 9) 2 (format nil "~D/~D" (1+ i) n) +ui-dim+))
                           (text-block (+ x 14) (+ y 34) 2 lines +ui-white+)))
             (keys (when (lesson-step-keys step) (prog1 (key-chips (lesson-step-keys step) (+ x 14) cy) (incf cy 32))))
             (recipe (when (lesson-step-recipe step)
                       (multiple-value-bind (items next-y extra)
                           (recipe-items (game-registry g) (lesson-step-recipe step) (game-editor g) (+ x 14) cy (+ x w -14))
                         (setf cy next-y)
                         (let ((advice (recipe-advice g (lesson-step-recipe step))))
                           (append items
                                   (when extra (prog1 (list (ui-text (+ x 14) cy 2 "Take back what does not belong (BACKSPACE, CTRL+Z)." (v4 1.0 0.55 0.55 1.0))) (incf cy 22)))
                                   (when advice (prog1 (list (ui-text (+ x 14) cy 2 advice +ui-gold+)) (incf cy 22))))))))
             (h (+ (- cy y) 10)) (age (- (game-time g) (coach-done-at coach))))
        (append (list (panel x y w h) (ui-rect x y w 3 +ui-gold+))
                body keys recipe
                (list (ui-rect x (+ y h -4) w 4 (v4 1.0 1.0 1.0 0.12)) (ui-rect x (+ y h -4) (* w (/ (float i) n)) 4 +ui-gold+))
                (when (and (< age 1.8) (plusp (length (coach-cheer coach))))
                  (list (panel x (+ y h 6) w 28)
                        (ui-text (+ x 14) (+ y h 13) 2 (format nil "DONE  ~A" (string-upcase (coach-cheer coach))) (v4 0.55 1.0 0.7 (- 1.0 (smoothstep 1.2 1.8 age))))))))))) 

(defun guide-advice (g recipe)
  "One line for Cho's guide: open the mandala, draw the next word, or cast the finished spell."
  (let ((mode (game-mode g)))
    (cond ((eq mode :cast) nil)
          ((equal (editor-tokens (game-editor g)) recipe) (if (eq mode :draw) "The spell is whole. Press SPACE to cast it." "The page is ready: press E, then SPACE."))
          ((eq mode :explore) "Press E to open the mandala.")
          (t (recipe-advice g recipe)))))

(defun hud-guide (g)
  "Cho's guide at a shrine: which play of the answer this is, what it is for, and the spell to draw with the next word lit."
  (let ((state (guide-state g)))
    (when state
      (let* ((play (getf state :play)) (recipe (getf play :spell)) (total (getf state :total)) (index (getf state :index))
             (x 376) (w 516) (y 14) (lines (wrap-text (getf play :note) 40)) (cy (+ y 34 (* 19 (length lines)) 6))
             (count (format nil "~D/~D" (1+ index) total))
             (head (list (ui-text (+ x 14) (+ y 9) 2 (format nil "CHO'S GUIDE  ~A" (string-upcase (shrine-title (getf state :shrine)))) +ui-gold+)
                         (ui-text (- (+ x w 14) (ui-text-width count 2) 28) (+ y 9) 2 count +ui-dim+)))
             (body (text-block (+ x 14) (+ y 34) 2 lines +ui-white+))
             (spell (multiple-value-bind (items next-y extra) (recipe-items (game-registry g) recipe (game-editor g) (+ x 14) cy (+ x w -14))
                      (setf cy next-y)
                      (let ((advice (if extra nil (guide-advice g recipe))))
                        (append items
                                (when extra (prog1 (list (ui-text (+ x 14) cy 2 "Take back what does not belong (BACKSPACE, CTRL+Z)." (v4 1.0 0.55 0.55 1.0))) (incf cy 22)))
                                (when advice (prog1 (list (ui-text (+ x 14) cy 2 advice +ui-gold+)) (incf cy 22)))))))
             (h (+ (- cy y) 10)))
        (append (list (panel x y w h) (ui-rect x y w 3 +ui-gold+)) head body spell)))))

(defun active-marker (g)
  "(x z) where a glowing marker stands: where the lesson step or Cho's guide wants the tanuki to go, or NIL."
  (or (coach-marker g) (guide-marker g)))

(defun marker-arrow (sx sy dist time)
  "A gold arrow, bobbing, pointing down at (SX, SY), with the distance above it."
  (let ((bob (* 6.0 (sin (* 5.0 time)))))
    (append (loop for k below 6
                  collect (ui-rect (- sx (- 16 (* 2.6 k))) (+ sy -40 bob (* 5 k)) (- 32 (* 5.2 k)) 5 (v4 1.0 0.82 0.45 1.0)))
            (list (ui-rect (- sx 5) (+ sy -64 bob) 10 24 (v4 1.0 0.82 0.45 1.0))
                  (ui-text (- sx (/ (ui-text-width (format nil "~D M" (round dist)) 2) 2)) (+ sy -88 bob) 2 (format nil "~D M" (round dist)) +ui-white+)))))

(defun hud-coach-marker (g)
  "The glowing marker's arrow over the place the lesson or the guide wants the tanuki to go; at the edge of the screen, pointing, when it is out of view."
  (let ((m (active-marker g)))
    (when m
      (multiple-value-bind (proj view) (camera-projection-view (game-camera g) (/ 1280.0 720.0))
        (let* ((point (v3 (first m) (+ (terrain-height (game-terrain g) (first m) (second m)) 3.2) (second m)))
               (dist (xz-distance (player-pos (game-player g)) (v3 (first m) 0.0 (second m))))
               (seen (mat4-transform-point view point)) (pulse (+ 0.7 (* 0.3 (sin (* 6.0 (game-time g)))))))
          (if (< (v3-z seen) -0.5)
              (let* ((p (mat4-transform-point (mat4-mul proj view) point)) (sx (* 640.0 (+ 1.0 (v3-x p)))) (sy (* 360.0 (- 1.0 (v3-y p)))))
                (if (and (< 40 sx 1240) (< 110 sy 640) (not (and (< 340 sx 930) (< sy 260))))     ; (not under the panel at the top)
                    (marker-arrow sx sy dist (game-time g))
                    (edge-arrow (> sx 640) dist pulse)))
              (edge-arrow (> (v3-x seen) 0.0) dist pulse)))))))

(defun edge-arrow (right dist pulse)
  "An arrow at the left or right edge of the screen: turn that way to find the marker."
  (let ((x (if right 1232 20)) (color (v4 1.0 0.82 0.45 pulse)))
    (list (ui-text x 300 6 (if right ">" "<") color)
          (ui-text (if right 1180 20) 352 2 (format nil "~D M" (round dist)) color))))

(defun hud-cast (g)
  (let* ((cast (main-cast g)) (vm (cast-vm cast)) (registry (game-registry g))
         (focus-range (and (vm-focus vm) (find-token-range (cast-tokens cast) (vm-focus vm))))
         (fuel (/ (float (vm-fuel vm)) (max 1 (cast-fuel cast)))))
    (append (list (panel 10 560 1260 150))
            (token-line registry (cast-tokens cast) 24 568 2 1240 :focus-range focus-range)
            ;; the moonlight left in the spell
            (list (ui-text 24 650 2 (format nil "~A  ~D steps used" (if (margin-apparatus-p g) "THREADS" "MOONLIGHT") (vm-steps vm)) +ui-dim+)
                  (ui-rect 24 672 400 10 (v4 1 1 1 0.15))
                  (ui-rect 24 672 (* 400 fuel) 10 (if (< fuel 0.25) (v4 1.0 0.4 0.4 1.0) +ui-gold+))
                  (ui-text 460 650 1.7
                           (if (magic-balanced-p (game-world g))
                               (format nil "R~D ~A | ~D/~D paid glyphs | ~A"
                                       (magic-rank (game-world g)) (magic-rank-name (game-world g))
                                       (world-flag (game-world g) :glyph-uses 0) (magic-budget (game-world g))
                                       (if (< (game-time g) (cast-release-at cast)) "CHANNELING" "WRITING"))
                               (format nil "TIME: ~A" (ecase (game-pace g) (:normal "NORMAL") (:slow "MOON TIME (slow)") (:paused "PAUSED - N steps one beat")))) +ui-white+)
                  (ui-text 460 672 1.65 (cond ((trial-p g) "Arena clock and foes continue. ESC cancel; no rewind.") ((magic-threat-p g) "Danger continues. A hit interrupts you. ESC cancel.") (t "M pace   N step   ESC let go; puzzle rewind only.")) +ui-dim+))
            (when (main-blotted-p g)
              (let* ((blot (vm-blot vm)) (lines (wrap-text (blot-message blot) 60)))
                (append (list (ui-rect 300 250 680 (+ 70 (* 19 (length lines))) (v4 0.02 0.0 0.05 0.88))
                              (ui-text 316 262 3 "INK BLOT" (v4 0.8 0.55 1.0 1.0)))
                        (text-block 316 292 2 lines +ui-white+)
                        (list (ui-text 316 (+ 298 (* 19 (length lines))) 2
                                       (format nil "R retry   S skip~:[~; ~:*   U use ~A~]"
                                               (and (member :substitute (blot-restarts blot)) (value-text (blot-substitute-value blot))))
                                       +ui-gold+))))))))

(defun hud-ending (g)
  (when (and (game-won g) (eq (game-mode g) :explore))
    (let ((age (- (game-time g) (game-won g))))
      (if (< age 14.0)
          (list (ui-rect 0 270 1280 150 (v4 0.02 0.01 0.06 (* 0.8 (smoothstep 0.0 2.0 age))))
                (ui-text 330 292 4 "THE SENTENCE IS WHOLE AGAIN" +ui-gold+)
                (ui-text 610 340 6 ")" (v4 1.0 0.9 0.5 1.0))
                (ui-text 360 392 2 "The Moon Scribe restores the closing parenthesis. The valley wakes." +ui-white+))
          (list (ui-text 520 700 2 "THE VALLEY IS AWAKE" +ui-gold+))))))

;;; --- Full-screen and boxed screens ----------------------------------------------------------------------------------------------

(defun centered (text y scale color &optional (x-center 640))
  (ui-text (- x-center (/ (ui-text-width text scale) 2)) y scale text color))

(defun demo-story-p (id)
  (member id '(:demo-intro :demo-court :demo-boss :demo-boss-win :demo-ending)))

(defun hud-demo-story (g story page)
  (let ((lines (wrap-text (nth page (story-pages story)) 66))
        (id (story-id story)))
    (append (list (ui-rect 0 0 1280 64 (v4 .035 .055 .075 .90))
                  (ui-rect 0 704 1280 16 (v4 .035 .055 .075 .90)))
            (moon-seal 48 31 19 +ui-gold+ +ui-paper+)
            (list (ui-text 80 16 3.1 (string-upcase (story-title story)) +ui-paper+)
                  (ui-text 900 24 1.7 (format nil "CHAPTER ~A  /  ~D OF ~D" (case id (:demo-intro "I") (:demo-court "I") (:demo-boss "III") (:demo-boss-win "III") (t "EPILOGUE")) (1+ page) (length (story-pages story))) +ui-gold+))
            (folio-card 110 450 1060 229 :r 16 :fill +ui-paper+ :edge +ui-gold+)
            (list (rule 150 470 980 (v4 .45 .34 .24 .7)))
            (loop for line in lines for i from 0 collect (centered line (+ 489 (* i 27)) 2.25 +ui-paper-ink+))
            (list (rule 150 626 980 (v4 .45 .34 .24 .7))
                  (centered "ENTER continue     ESC skip" 641 1.75 +ui-paper-ink+)))))

(defun hud-story (g)
  "A warm paper page with a chapter seal, page number and readable story text."
  (let* ((scene (game-scene g)) (story (registry-story (game-registry g) (getf scene :story))) (page (getf scene :page 0)))
    (when story
      (when (demo-story-p (story-id story)) (return-from hud-story (hud-demo-story g story page)))
      (let ((lines (wrap-text (nth page (story-pages story)) 62)))
        (append (list (ui-rect 0 0 1280 720 (v4 0.02 0.06 0.08 0.84)))
                (folio-card 140 102 1000 516 :r 18 :fill +ui-paper+ :edge +ui-gold+)
                (moon-seal 640 151 26 +ui-paper-ink+ +ui-paper+)
                (list (centered (string-upcase (story-title story)) 187 4 +ui-paper-ink+)
                      (rule 260 237 760 (v4 0.42 0.37 0.23 0.7)))
                (loop for line in lines for i from 0 collect (centered line (+ 270 (* i (if (> (length lines) 9) 24 30))) (if (> (length lines) 9) 2.25 2.5) +ui-paper-ink+))
                (list (rule 260 552 760 (v4 0.42 0.37 0.23 0.7))
                      (centered (format nil "PAGE ~D / ~D" (1+ page) (length (story-pages story))) 567 1.7 +ui-paper-ink+)
                      (centered "ENTER continue     ESC skip" 590 1.7 +ui-paper-ink+)))))))

(defun social-color (score)
  (cond ((< score 0) (v4 .93 .50 .48 1.0)) ((>= score 25) (v4 .52 .92 .76 1.0)) (t +ui-gold+)))

(defun hud-social-menu (g)
  (let* ((scene (game-scene g)) (nid (getf scene :npc)) (named (speech-character nid))
         (profile (when (social-resident-p nid) (resident-of nid)))
         (w (game-world g)) (score (speech-bond w nid)) (stance (eq (getf scene :social-stage) :stance))
         (rows (social-options g)))
    (append (folio-card 110 389 1060 302 :r 16)
            (petal-stamp 149 421 21)
            (list (ui-text 188 401 2.65 (speech-name g nid) +ui-paper+)
                  (ui-text 188 426 1.4 (if named (format nil "~A / ~A" (second named) (third named)) (format nil "~A / ~A" (getf profile :role) (getf profile :temperament-label))) +ui-dim+)
                  (ui-text 885 406 1.85 (format nil "~A ~@D" (social-rank score) score) (social-color score))
                  (ui-rect 885 431 242 7 +ui-muted+)
                  (ui-rect 885 431 (max 1.0 (* 242 (/ (float (+ score 50)) 150.0))) 7 (social-color score))
                  (rule 132 453 1016))
            (when stance (text-block 145 457 1.65 (wrap-text (social-history (getf profile :village)) 87) +ui-paper+ :line-height 17))
            (loop for (action label detail enabled) in rows for i from 0
                  for y = (social-row-y g i)
                  append (list (ui-round 140 y 1000 32 6 (if (= i (game-menu g)) +ui-accent+ +ui-muted+))
                               (ui-text 154 (+ y 7) 1.65 (format nil "~D" (1+ i)) +ui-gold+)
                               (ui-text 187 (+ y 6) 1.88 (clip-text label (if (zerop (length detail)) 66 44)) (if enabled +ui-paper+ +ui-dim+))
                               (ui-text 752 (+ y 7) 1.36 (clip-text detail 49) +ui-dim+)))
            (list (centered "UP / DOWN select     ENTER choose     1-5 shortcuts     ESC leave" 665 1.5 +ui-dim+)))))

(defun hud-talk (g)
  "An illustrated dialogue folio with speaker identity and conversation progress."
  (when (social-menu-p g) (return-from hud-talk (hud-social-menu g)))
  (let* ((scene (game-scene g)) (lines (getf scene :lines)) (n (getf scene :line 0)) (line (nth n lines)))
    (when line
      (destructuring-bind (speaker text) line
        (let* ((id (npc-village-id (getf scene :npc))) (wrapped (dialogue-wrap text)) (visible (dialogue-visible-lines g wrapped)) (complete (dialogue-complete-p g)))
          (append (folio-card 110 458 1060 227 :r 15)
                  (petal-stamp 149 492 21)
                  (list (ui-text 188 471 3 speaker +ui-paper+)
                        (ui-text 188 495 1.4 (if id (let ((p (resident-of (getf scene :npc))))
                                                           (format nil "~A / ~A / ~A / ~A"
                                                                   (getf p :role) (getf p :temperament-label)
                                                                   (village-tradition-name id)
                                                                   (resident-activity-label (resident-activity p (world-clock (game-world g))))))
                                               "Conversation") +ui-dim+)
                        (ui-text 1063 482 1.5 (format nil "~D / ~D" (1+ n) (length lines)) +ui-gold+)
                        (rule 132 516 1016))
                  (when id (list (let ((score (social-score (game-world g) (getf scene :npc))))
                                    (ui-text 900 465 1.5 (format nil "~A ~@D" (social-rank score) score) (social-color score)))))
                  (text-block 143 536 2.3 visible +ui-white+ :line-height 25)
                  (keycap 1014 651 "ENTER" 1.4)
                  (list (ui-text 1080 655 1.55 (cond ((not complete) "Reveal") ((< (1+ n) (length lines)) "Next") (t "Done")) +ui-gold+))))))))

(defun offer-row-text (g offer)
  (let* ((world (game-world g)) (bought (times-bought world offer)))
    (cond ((>= bought (offer-limit offer)) (format nil "~A   sold out" (offer-label offer)))
          ((offer-held offer)
           (format nil "~A   ~D ~(~A~)   (bag ~D)" (offer-label offer) (effective-offer-price world offer (shop-village g)) (offer-currency offer)
                   (funcall (offer-held offer) (game-hero g))))
          (t (format nil "~A   ~D ~(~A~)" (offer-label offer) (effective-offer-price world offer (shop-village g)) (offer-currency offer))))))

(defun hud-shop (g)
  (when (shop-village g) (return-from hud-shop (hud-market g)))
  (let* ((offers (shop-offers g)) (n (max 1 (length offers))) (sel (mod (game-menu g) n)) (h (game-hero g))
         (village (shop-village g)) (score (and village (village-reputation (game-world g) village))) (offer (nth sel offers)))
    (append (list (ui-rect 0 0 1280 720 (v4 0.02 0.05 0.07 0.48)))
            (folio-card 160 86 960 550 :r 16)
            (moon-seal 205 129 24)
            (list (ui-text 244 102 3.5 (if village (format nil "~A Market" (second (village-by-id village))) "Merchant's Teapot") +ui-paper+)
                  (ui-text 244 137 1.65 (if village (format nil "~A  ~@D  /  ~D% discount" (reputation-name score) score (reputation-discount score))
                                          "Supplies and blessings") +ui-dim+)
                  (ui-text 845 120 2.0 (format nil "~D mon   ~D praise" (hero-mon h) (hero-praise h)) +ui-gold+)
                  (rule 184 166 912) (ui-text 200 181 1.5 "STOCK" +ui-dim+) (ui-text 759 181 1.5 "ITEM DETAILS" +ui-dim+))
            (loop for o in offers for i from 0
                  for y = (+ 211 (* i 58))
                  append (append (list (ui-round 184 y 542 51 9 (if (= i sel) +ui-accent+ +ui-muted+)))
                                 (if (eq (offer-id o) :rice) (list (ui-disc 207 (+ y 25) 11 +brush-ink+) (ui-disc 207 (+ y 25) 9 +paper-cream+) (ui-round 203 (+ y 25) 8 8 2 (v4 0.28 0.35 0.23 1)))
                                     (if (eq (offer-id o) :ink-pot) (ink-icon 207 (+ y 25) 16 +ui-ink-pip+)
                                         (list (diamond 207 (+ y 25) 8 +ui-gold+))))
                                 (list (ui-text 230 (+ y 8) 2 (offer-label o) +ui-white+)
                                       (ui-text 230 (+ y 28) 1.5 (if (>= (times-bought (game-world g) o) (offer-limit o)) "Sold out"
                                                                     (format nil "~D ~(~A~)~A" (effective-offer-price (game-world g) o village) (offer-currency o)
                                                                             (if (offer-held o) (format nil "  |  Bag ~D" (funcall (offer-held o) h)) ""))) +ui-gold+))))
            (folio-card 750 211 344 283 :r 10 :fill +ui-muted+)
            (when offer
              (append (list (ui-text 766 230 2.5 (clip-text (offer-label offer) 20) +ui-paper+)
                            (rule 766 264 312))
                      (text-block 766 280 1.8 (wrap-text (if (magic-balanced-p (game-world g))
                                                  (case (offer-id offer) (:rice "Restores 3 hearts. Press Q.") (:ink-pot "Restores 65% of brush capacity. Press Z.") (:inkwell "Requires Glyphcraft rank 5. +2 capacity.") (:claws "Requires Glyphcraft rank 3. +1 damage.") (otherwise (offer-doc offer)))
                                                  (offer-doc offer)) 27) +ui-white+ :line-height 20)))
            (when offer
              (let* ((price (effective-offer-price (game-world g) offer village))
                     (enough (>= (purse h (offer-currency offer)) price)))
                (append (action-button 750 509 344 40 "ENTER" (if enough "Buy selected" "Not enough funds") enough)
                        (list (ui-text 766 555 1.45 (format nil "Price: ~D ~(~A~)" price (offer-currency offer)) +ui-dim+)))))
            (list (rule 184 580 912) (centered "Click item or use arrows    ENTER buy    ESC leave" 600 1.8 +ui-dim+)))))

(defun resident-journal-rows (g)
  (let* ((w (game-world g)) (clock (world-clock w))
         (entities (stable-sort (copy-list (world-of-kind w :frontier-folk)) #'<
                          :key (lambda (e)
                                 (let ((nid (entity-prop e :npc)))
                                   (cond ((eq (social-memory w :favor nid) :accepted) 0)
                                         ((>= (social-score w nid) 25) 1)
                                         ((world-flag w (list :known-resident nid)) 2)
                                         (t 3)))))))
    (loop for e in entities for p = (resident-of (entity-prop e :npc))
          for met = (world-flag w (list :known-resident (getf p :id)))
          collect (list (format nil "~A~A / ~A"
                                       (cond ((eq (social-memory w :favor (getf p :id)) :accepted) "[!] ")
                                             ((>= (social-score w (getf p :id)) 25) "[*] ") (t ""))
                                       (resident-name p) (getf p :role))
                        (format nil "~A. ~A / ~A. ~A. Workplace: ~A. ~A. ~A ~A"
                                (second (village-by-id (getf p :village))) (getf p :temperament-label)
                                (format nil "~A, ~A (~(~A~))" (format nil "~A~@[ ~A~]" (lineage-name (getf p :lineage)) (and (getf p :office) (string-capitalize (symbol-name (getf p :office))))) (string-capitalize (symbol-name (getf p :species))) (getf p :body-form))
                                (resident-activity-label (entity-prop e :npc-activity (resident-activity p clock)))
                                (or (heritage-workplace-label p) (resident-job-label (getf p :job)))
                                (if met "You have met" "Not met yet")
                                (if met (getf p :voice) "Talk to learn more.")
                                (if met (social-journal-text w (getf p :id)) ""))
                        met))))
(defun journal-rows (g tab)
  "(title text done) rows for the journal's TAB (the ledger and the map draw themselves)."
  (case tab
    ((3 4 5) nil)
    (1 (append (heritage-journal-rows (game-world g)) (journal-list-rows g 1)))
    (6 (resident-journal-rows g))
    (7 (append (travel-journal-rows g) (elemental-journal-rows g)))
    (0 (append (journal-list-rows g 0) (unless (focused-demo-p g) (ruin-journal-rows g))))
    (t (journal-list-rows g tab))))

(defun journal-list-rows (g tab)
  (ecase tab
    (0 (mapcar (lambda (entry) (list (format nil "~:[ ~;x~] ~A~:[~; (optional)~]" (cdr entry) (localized (quest-title (car entry))) (quest-side (car entry)))
                                     (localized (quest-text (car entry))) (cdr entry)))
               (quest-list g)))
    (1 (let ((found (world-found (game-world g))))
         (mapcar (lambda (f) (list (fragment-title f) (fragment-text f) t))
                 (remove nil (mapcar (lambda (id) (registry-fragment (game-registry g) id)) found)))))
    (2 (let ((world (game-world g)))
         (mapcar (lambda (def)
                   (let ((n (defeated-count world (foe-kind def))))
                     (list (format nil "~A~:[~; (x~D)~]" (foe-title def) (plusp n) n)
                           (format nil "~A  HP ~D, hits for ~D.  ~:[Not defeated yet.~;Defeated ~:*~D time~:P.~]" (foe-lore def) (foe-hp def) (foe-damage def) (and (plusp n) n))
                           t)))
                 (remove-if #'foe-hidden (pmap-values (registry-foes (game-registry g)))))))))

(defun hud-ledger (g)
  (let* ((registry (game-registry g)) (world (game-world g)) (deeds (registry-achievements registry))
         (earned (count-if (lambda (a) (deed-earned-p world a)) deeds))
         (sel (min (game-menu g) (max 0 (1- (length deeds))))) (start (max 0 (min (- sel 5) (- (length deeds) 11)))))
    (append (folio-card 124 124 470 472 :fill +ui-muted+)
            (folio-card 610 124 546 472 :fill +ui-muted+)
            (list (ui-text 143 138 2 "YOUR JOURNEY" +ui-gold+))
            (loop for (label value) in (append (ledger-rows registry world (game-solved g) (game-time g))
                                                    (list (list "Mon / Praise" (format nil "~D / ~D" (hero-mon (game-hero g)) (hero-praise (game-hero g))))
                                                          (list "Rice / Ink pots" (format nil "~D / ~D" (hero-rice (game-hero g)) (hero-pots (game-hero g)))))) for i from 0 below 18
                  append (list (ui-text 143 (+ 173 (* i 22)) 1.55 (clip-text label 32) +ui-dim+)
                               (ui-text (- 575 (ui-text-width value 1.55)) (+ 173 (* i 22)) 1.55 value +ui-white+)))
            (list (ui-text 626 138 2 (format nil "DEEDS  ~D / ~D" earned (length deeds)) +ui-gold+))
            (loop for a in (subseq deeds start (min (length deeds) (+ start 11))) for i from start for k from 0
                  for got = (deed-earned-p world a) for y = (+ 175 (* k 30))
                  append (list (if (= i sel) (ui-round 624 y 518 27 6 +ui-accent+) (rule 636 (+ y 27) 493 (v4 0.36 0.26 0.24 0.2)))
                               (diamond 637 (+ y 13) 4 (if got +ui-gold+ +ui-edge+))
                               (ui-text 650 (+ y 6) 1.75 (achievement-title a) (if got +ui-paper+ +ui-dim+))))
            (when deeds (text-block 626 520 1.65 (wrap-text (achievement-doc (nth sel deeds)) 48) +ui-white+ :line-height 18)))))

(defun hud-chart (g)
  (when (campaign-atlas-remote-p (game-world g)) (return-from hud-chart (hud-campaign-local-map g)))
  (let* ((stops (waystones (game-registry g) (game-solved g) (game-world g))) (sel (mod (game-menu g) (length stops)))
         (start (max 0 (min (- sel 4) (- (length stops) 10)))))
    (append (folio-card 128 124 502 484 :fill +ui-muted+)
            (chart-items g 146.0 139.0 5.65)
            (folio-card 646 124 508 484 :fill +ui-muted+)
            (list (ui-text 664 139 2.4 "WAYSTONES" +ui-gold+)
                  (ui-text 664 166 1.35 "Discover villages and restore shrines to travel." +ui-dim+))
            (loop for (nil title nil nil) in (subseq stops start (min (length stops) (+ start 10))) for i from start for k from 0
                  for y = (+ 193 (* k 33))
                  append (list (if (= i sel) (ui-round 657 y 484 29 6 +ui-accent+) (rule 670 (+ y 29) 460 (v4 0.36 0.26 0.24 0.2)))
                               (diamond 670 (+ y 15) 4 (if (= i sel) +ui-gold+ +ui-edge+))
                               (ui-text 685 (+ y 6) 1.9 title (if (= i sel) +ui-paper+ +ui-dim+))))
            (action-button 657 540 484 34 "ENTER" "Travel to selected waystone" t)
            (list (ui-text 664 581 1.3 "Square: ruin | Gold: quest | Teal: treasure | Red: foe" +ui-dim+)))))

(defun tab-headings (names selected x y scale gap)
  "Tabs on a handwritten folio, marked with an ink underline."
  (let ((cursor x))
    (loop for name in names for i from 0
          append (prog1
                     (append (when (= i selected)
                               (list (brush-line cursor (+ y (* scale 8.0) 2) (ui-text-width name scale) 3.0
                                                 (v4 0.74 0.33 0.31 0.92))))
                             (list (ui-text cursor y scale name (if (= i selected) +ui-gold+ +ui-dim+))))
                   (incf cursor (+ gap (ui-text-width name scale)))))))

(defun rep-color (score)
  (cond ((< score 0) (v4 0.94 0.46 0.35 1.0))
        ((>= score 25) (v4 0.65 0.92 0.57 1.0))
        (t +ui-gold+)))

(defun hud-reputation (g)
  "Six separate standings, grouped by culture; rank changes implement actual
trade access, pricing and response to magic. Scores are not pooled."
  (let ((w (game-world g)))
    (append (list (ui-text 176 120 2 "RELATIONS OF THE FRONTIER" +ui-gold+)
                  (ui-text 176 146 2 (format nil "HUMAN ~@D      ANIMAL ~@D" (culture-reputation w :human) (culture-reputation w :animal)) +ui-white+)
                  (ui-text 176 174 1.55 "Covenant editing is lawful; witnessed Margin weaving is forbidden." +ui-dim+))
            (loop for v in +frontier-villages+ for i from 0
                  for id = (first v) for score = (village-reputation w id)
                  for y = (+ 197 (* i 57)) for col = (rep-color score)
                  append (list (ui-rect 174 y 902 54 +ui-muted+)
                               (ui-text 188 (+ y 4) 1.8 (format nil "~A / ~A" (second v) (village-tradition-name id)) +ui-white+)
                               (ui-text 718 (+ y 4) 1.8 (format nil "~A ~@D" (reputation-name score) score) col)
                               (ui-text 925 (+ y 6) 1.30 (format nil "Accord ~@D" (social-accord w id)) +ui-gold+)
                               (ui-rect 188 (+ y 23) 350 8 (v4 0.07 0.07 0.10 1.0))
                               (ui-rect (+ 188 175) (+ y 23) 2 8 +ui-white+)
                               (ui-rect (if (minusp score) (+ 188 175 (* 1.75 score)) (+ 188 175))
                                        (+ y 23) (max 1.0 (* 1.75 (abs score))) 8 col)
                               (ui-text 556 (+ y 22) 1.35 (if (or (civic-closed-p w id) (not (village-trade-allowed-p w id))) "TRADE CLOSED" (format nil "TRADE OPEN  |  ~D% OFF" (reputation-discount score))) col)
                               (ui-text 188 (+ y 37) 1.3
                                 (format nil "~A  ~D/100 | ~A: ~D" (localized "Forbidden-magic suspicion") (weaving-suspicion w id) (localized "Incidents") (school-witnessed-count w id)) +ui-dim+)))
            (list (ui-text 176 566 1.45 "Known 10 | Trusted 25 (20% off) | Honored 50 (35% off)" +ui-gold+)
                  (ui-text 176 588 1.4 "Favors and time reduce suspicion. RESIDENTS tracks personal trust." +ui-dim+)))))

(defun hud-local-reputation (g)
  (let* ((v (settlement-at (player-pos (game-player g)) +village-radius+)) (score (and v (village-reputation (game-world g) (first v)))))
    (when v
      (append (folio-card 914 98 346 72 :r 10)
              (list (ui-text 930 105 1.65 (format nil "~A / ~A" (second v) (village-tradition-name (first v))) +ui-white+)
                    (ui-text 930 127 1.5 (format nil "~A ~@D | ~A ~D" (reputation-name score) score (localized "Suspicion") (weaving-suspicion (game-world g) (first v))) (rep-color score))
                    (ui-text 930 148 1.1 (format nil "~A | F8 ledger" (civic-label (game-world g) (first v))) +ui-dim+))))))

(defun hud-journal (g)
  (let* ((tab (game-tab g)) (rows (journal-rows g tab)) (n (length rows))
         (sel (if rows (min (game-menu g) (1- n)) 0))
         (start (max 0 (min (- sel 6) (- n 13)))))
    (append (list (ui-rect 0 0 1280 720 (v4 0.02 0.05 0.07 0.52)))
            (book-spread 100 40 1080 640 :journal)
            (list (ui-text 127 53 1.25 "POKO'S FIELD JOURNAL" +ui-gold+))
            (tab-headings (journal-tabs) tab 128 79 2.1 37)
            (list (rule 124 110 1032))
            (case tab (3 (hud-ledger g)) (4 (hud-chart g)) (5 (hud-reputation g)))
            (unless (member tab '(3 4 5))
              (if (null rows) (list (ui-text 144 145 2 (if (= tab 1) "No lore found yet." "Nothing to show yet.") +ui-dim+))
                  (append (list (rule 139 128 485 (v4 .46 .29 .22 .30)))
                          (list (rule 675 128 462 (v4 .46 .29 .22 .30)))
                          (loop for row in (subseq rows start (min n (+ start 13))) for i from start for k from 0
                                for y = (+ 139 (* k 34))
                                append (list (if (= i sel) (ui-round 136 y 496 30 6 +ui-accent+) (rule 147 (+ y 30) 470 (v4 0.36 0.26 0.24 0.2)))
                                             (ui-text 147 (+ y 5) 1.95 (clip-text (first row) 40) (if (= i sel) +ui-paper+ +ui-dim+))))
                          (let ((row (nth sel rows)))
                            (append (list (ui-text 680 143 1.35 (case tab (0 "OBJECTIVE") (1 "LORE FRAGMENT") (6 "RESIDENT PROFILE") (7 "GLYPHCRAFT NOTES") (t "BESTIARY ENTRY")) +ui-gold+)
                                          (ui-text 680 171 2.3 (clip-text (first row) 32) +ui-white+)
                                          (rule 680 204 452))
                                    (text-block 680 225 2.0 (wrap-text (second row) 36) +ui-white+ :line-height 22))))))
            (when nil (journal-binding))
            (list (rule 124 620 1032)
                  (centered (if (= tab +map-tab+) "LEFT / RIGHT tab     UP / DOWN waystone     ENTER travel     M or ESC close"
                                "LEFT / RIGHT tab     UP / DOWN browse     J or ESC close") 641 1.6 +ui-dim+)))))

(defparameter +control-groups+
  '(("WALKING" ("W A S D" "move") ("SHIFT" "run") ("SPACE" "jump") ("ARROWS" "turn the camera") ("ENTER / Y" "talk / gather") ("G / R / T" "tide / wind / seek"))
    ("FIGHTING" ("F" "bite/claws combo") ("V" "coil pulse/drum") ("C" "roll") ("Q" "eat a rice ball") ("Z" "tip a pot of ink"))
    ("WRITING A SPELL" ("E" "open the mandala") ("TYPE ENTER" "find a word, write it") ("[ ]" "new ring, leave it") ("ARROWS" "move the cursor")
     ("CTRL Z Y" "undo, redo") ("SPACE" "cast"))
    ("WHILE IT RUNS" ("CTRL T" "trial cast") ("M" "pace: slow, paused") ("N" "step one beat") ("BKSP" "rewind the world")
     ("ESC" "let the spell go"))
    ("KEPT SPELLS" ("CTRL S/K" "keep word / archive page") ("1-5" "cast a kept spell") ("F1-F5" "call one onto the page") ("SHIFT F1-F5" "keep this spell"))
    ("THE VALLEY" ("J/I/K/F8" "journal/bag/book/civics") ("M" "map; ENTER travels") ("P" "photo mode") ("H" "ask Cho at a shrine") ("ESC" "the pause menu") ("F9/F10/B" "help / HUD / zoom")))
  "The Controls screen: groups of (key what-it-does), in the order the keys are met: moving, fighting, then the spell from writing to keeping, then the valley.")

(defun hud-controls ()
  (append (list (ui-rect 0 0 1280 720 (v4 0.02 0.01 0.06 0.9)) (ui-rect 140 60 1000 600 (v4 0.06 0.04 0.12 0.9)) (ui-rect 140 60 1000 3 +ui-gold+)
                (centered "CONTROLS" 74 4 +ui-gold+)
                (centered "Every key the game uses. ESC pauses at any time." 114 2 +ui-dim+))
          (loop for (title . keys) in +control-groups+ for g from 0
                append (let ((x (+ 180 (* 500 (mod g 2)))) (y (+ 150 (* 160 (floor g 2)))))
                         (cons (ui-text x y 2 title +ui-gold+)
                               (loop for (key what) in keys for i from 0
                                     append (list (ui-text x (+ y 28 (* i 17)) 2 key +ui-white+)
                                                  (ui-text (+ x 170) (+ y 28 (* i 17)) 2 what +ui-dim+))))))
          (list (centered "ENTER or ESC  back" 630 2 +ui-gold+))))

(defun mod-display-cut (string limit)
  (if (> (length string) limit) (concatenate 'string (subseq string 0 (- limit 3)) "...") string))

(defun mod-detail-wrap (text width)
  "Wrap ordinary prose and split uninterrupted URLs or identifiers."
  (loop for line in (wrap-text text width)
        append (loop for i from 0 below (length line) by width
                     collect (subseq line i (min (length line) (+ i width))))))

(defun mod-credit-lines (entry)
  (let ((metadata (cdddr entry)))
    (append
     (mod-detail-wrap (format nil "~A: ~A" (localized "Author") (or (getf metadata :author) (localized "Not declared"))) 49)
     (mod-detail-wrap (format nil "~A: ~{~A~^, ~}" (localized "Contributors")
                              (or (getf metadata :contributors) (list (localized "Not declared")))) 49)
     (mod-detail-wrap (format nil "~A: ~A" (localized "License") (or (getf metadata :license) (localized "Not declared"))) 49)
     (mod-detail-wrap (format nil "~A: ~A" (localized "Project URL") (or (getf metadata :url) (localized "Not declared"))) 49))))

(defun hud-mods (g)
  (let* ((info (mods-info g)) (sel (mods-selection g))
         (start (mods-window g)) (entry (nth sel info))
         (shown (subseq info start (min (length info) (+ start +mods-visible-rows+)))))
    (append (list (ui-rect 0 0 1280 720 (v4 0.02 0.01 0.06 0.9))
                  (ui-rect 88 42 1104 636 (v4 0.06 0.04 0.12 0.94))
                  (ui-rect 88 42 1104 3 +ui-gold+)
                  (centered "MODS" 63 4 +ui-gold+)
                  (centered "Installed mods and creator credits" 109 2 +ui-dim+)
                  (ui-rect 116 142 460 446 (v4 0.12 0.09 0.14 0.9))
                  (ui-rect 598 142 566 446 (v4 0.12 0.09 0.14 0.9)))
            (loop for item in shown for i from start for y from 153 by 47
                  for name = (first item)
                  append (list (ui-rect 127 y 437 43 (if (= i sel) (v4 0.17 0.33 0.34 1.0) (v4 0.16 0.12 0.18 0.80)))
                               (ui-text 141 (+ y 5) 2 (mod-display-cut (format nil "~A~A" (if (= i sel) "> " "") (symbol-name name)) 33) (v4 .55 .95 .78 1.0))
                               (ui-text 141 (+ y 25) 1.4 (mod-display-cut (format nil "v~A  |  ~A" (second item)
                                                   (or (getf (cdddr item) :author) (localized "Not declared"))) 49) +ui-dim+)))
            (unless info
              (list (ui-text 141 165 2 "No mods installed" +ui-gold+)
                    (ui-text 620 165 1.7 "Install a mod in the mods folder." +ui-dim+)
                    (ui-text 620 190 1.7 "Restart the game to load it." +ui-dim+)))
            (when entry
              (let* ((meta (cdddr entry)) (credits (mod-credit-lines entry))
                     (desc (mod-detail-wrap (third entry) 49))
                     (compact (> (length credits) 19))
                     (line-height (if compact 12.5 16))
                     (scale (if compact 1.35 1.7))
                     (capacity (if compact 28 22))
                     (desc-room (max 0 (- capacity (length credits))))
                     (description (subseq desc 0 (min desc-room (length desc)))))
                (append (list (ui-text 620 154 2.4 (mod-display-cut (symbol-name (first entry)) 34) +ui-gold+)
                              (ui-text 620 182 1.7 (format nil "v~A   |   API ~A   |   ~A" (second entry) (getf meta :api 1)
                                       (localized "Mod folder")) +ui-dim+))
                        (text-block 620 213 scale (subseq credits 0 (min capacity (length credits))) +ui-white+ :line-height line-height)
                        (when description
                          (text-block 620 (+ 223 (* line-height (length credits))) scale description +ui-dim+ :line-height line-height)))))
            (list (ui-text 130 600 1.7 (format nil "~D / ~D" (if info (1+ sel) 0) (length info)) +ui-dim+)
                  (centered "UP/DOWN browse   LEFT/RIGHT page   ENTER or ESC back" 630 2 +ui-gold+)))))

(defparameter +section-gap+ 28 "The height a caption takes when it stands above a group of rows.")
(defparameter +ui-caption+ (v4 0.85 0.72 0.42 0.85))

(defun rows-height (rows spacing)
  "PURE: the height ROWS take one under another: SPACING for each and room for every caption that starts a group."
  (+ (* spacing (length rows)) (* +section-gap+ (count-if #'menu-row-section rows))))

(defun menu-row-items (rows sel x y width &key (scale 3) (spacing 46))
  "Lacquered selection, clear value column, and small navigation marker."
  (loop for row in rows for i from 0
        for gaps = (if (menu-row-section row) +section-gap+ 0) then (+ gaps (if (menu-row-section row) +section-gap+ 0))
        append (let* ((yy (+ y (* i spacing) gaps)) (chosen (= i sel))
                      (bar (min (+ (* 8 scale) 14) (- spacing 2)))
                      (locked (menu-row-release-locked row))
                      (color (cond ((not (menu-row-enabled row)) (v4 0.42 0.48 0.49 1.0))
                                   (chosen +ui-paper+) (t +ui-white+)))
                      (value (and (menu-row-value row) (let ((v (localized (menu-row-value row)))) (if (and chosen (menu-row-adjust row)) (format nil "< ~A >" v) v))))
                      (label (localized (menu-row-label row)))
                      (label-scale (if (eq *ui-language* :pt-br)
                                       (min scale (/ (max 80 (- width 24 (if value (ui-text-width value 2) 0))) (max 1 (ui-text-width label 1)))) scale)))
                 (append (when (menu-row-section row) (list (ui-text x (- yy 26) 1.8 (menu-row-section row) +ui-caption+)))
                         (when (and chosen (menu-row-enabled row))
                           (list (ui-rect (- x 14) (- yy 7) (+ width 28) bar (v4 0.17 0.33 0.34 0.95))
                                 (ui-round (- x 14) (- yy 7) 4 bar 2.0 +ui-gold+)
                                 (diamond (- x 6) (+ yy (* 4 scale)) 3.4 +ui-gold+)))
                         (unless chosen (list (rule x (+ yy (* 8 scale) 7) width (v4 0.25 0.33 0.34 0.36))))
                         (list (ui-text (+ x 6) yy label-scale label color))
                         ;; A vermilion editorial strike drawn AFTER the text.
                         ;; Other disabled inventory / empty-slot rows stay gray.
                         (when locked
                           (list (ui-rect (+ x 3) (+ yy (* 4 scale)) 
                                          (+ 7 (ui-text-width label label-scale))
                                          3.4 +ui-release-strike+)))
                         (when value (list (ui-text (- (+ x width) (ui-text-width value 2)) (+ yy 4) 2 value
                                                     (if chosen +ui-paper+ +ui-dim+))))))))

(defparameter +menu-titles+
  '((:campaign-atlas . "CONTINENTAL ATLAS") (:world-generator . "WORLD GENERATOR") (:world-affairs . "WORLD AFFAIRS") (:world-chronicle . "YOUR CHRONICLE") (:history-index . "WORLD HISTORY") (:history-timeline . "HISTORICAL RECORDS") (:history-town . "LOCAL ARCHIVE") (:history-legends . "LEGENDS") (:religion . "SACRED OFFERINGS") (:war-front . "BORDER CAMP") (:rail-travel . "RAIL TICKETS") (:civilizations . "CIVILIZATIONS") (:civilization-detail . "SETTLEMENT LEDGER") (:city-districts . "DISTRICTS AND GROWTH") (:life-census . "RESIDENT CENSUS") (:ecosystem . "WILDLIFE ECOSYSTEM") (:eco-habitat . "HABITAT RECORD") (:creative-tools . "CREATIVE TOOLS") (:creative-spawn . "PLACE IN WORLD") (:creative-travel . "TRAVEL TO BIOME") (:witness-choice . "THE BELL REMEMBERS") (:witness-complete . "DEMO COMPLETE") (:new . "NEW GAME") (:load . "LOAD GAME") (:save . "SAVE GAME") (:practice . "TRAINING") (:extras . "EXTRAS") (:settings . "SETTINGS") (:graphics . "GRAPHICS") (:audio . "AUDIO") (:wardrobe . "WARDROBE") (:workshop . "WORKSHOP") (:confirm . "ARE YOU SURE?")
    (:lessons . "LESSONS") (:first-time . "WELCOME") (:lesson-done . "LESSON COMPLETE")
    (:trials . "MOON ARENA") (:trial-loadout . "CHOOSE YOUR MAGIC") (:trial-results . "ARENA RESULTS") (:duels . "THE MOON DOJO") (:duel-done . "MATCH OVER") (:chapter-complete . "CHAPTER I COMPLETE") (:demo-complete . "DEMO COMPLETE")))

(defun menu-intro-lines (g screen)
  "The words that stand between a menu's heading and its rows, if the screen has any, wrapped to the width of the column (40 characters on the
pause panel, 39 on the title's)."
  (let ((width (if (eq (getf (game-scene g) :base) :title) 39 40)))
    (case screen
      ((:confirm :first-time) (wrap-text (getf (game-scene g) :ask "") width))
      (:lessons (and (coaching-p g) (wrap-text "Start any lesson again, on a fresh grove." width)))
      (:practice (and (menu-pause-p g) (wrap-text "Your adventure waits exactly as it is." width)))
      (:chapter-complete (list "The four bells answer. Your journey continues; the valley is yours to explore."))
      (:demo-complete
       (when (pilgrimage-p (game-world g)) (return-from menu-intro-lines (wrap-text (format nil "THE COLORS OF THE COVENANT: ~D/~D restored. All four villages remember. Thank you for playing!" (pilgrimage-index (game-world g)) (length +pilgrimage-stages+)) width)))
       (append (wrap-text (format nil "THE LANTERN ACCORD: ~D/7 completed." (demo-quest-progress (game-world g) (game-solved g))) width)
               (wrap-text "Two peoples, one light. Thank you for playing!" width)
               (wrap-text (format nil "Spells cast: ~D  |  Ink foes: ~D." (world-flag (game-world g) :casts 0) (world-kills (game-world g))) width)))
      (:trials (wrap-text "Choose a challenge. Records are saved for each difficulty." width))
      (:trial-loadout (wrap-text (format nil "~A. ~A" (localized (trial-name (getf (game-scene g) :trial-kind :gauntlet))) (localized "All glyphs unlocked; five prepared spells.")) width))
      (:trial-results (mapcan (lambda (line) (wrap-text line width)) (trial-summary-lines g)))
      (:duels (wrap-text "Best of three rounds, six hearts, every spell you know. Pick your rival." width))
      (:duel-done (mapcan (lambda (line) (wrap-text line width)) (duel-summary-lines g)))
      (:lesson-done (let ((lesson (nth (getf (game-scene g) :lesson 0) (lesson-list g))))
                      (append (wrap-text (format nil "~A" (lesson-title lesson)) width)
                              (wrap-text (cond ((lesson-done-next g) "Well done. Take a breath, then go on.")
                                       ((primer-after g (getf (game-scene g) :lesson 0)) "That was the last core lesson. The valley is waiting, or go on to the Primer.")
                                       ((null (following-lesson g (getf (game-scene g) :lesson 0))) "That was the last lesson. The valley is waiting.")
                                       (t "Well done.")) width)))))))

(defun hud-title-backdrop ()
  "An illustrator's title page: leave the playable world visible on the right."
  (append (list (ui-rect 0 0 572 720 (v4 0.035 0.075 0.10 0.95))
                (ui-rect 572 0 2 720 +ui-edge+)
                (painted-banner 12 12 548 201 (v4 .45 .19 .16 1))
                (ui-text 70 45 1.6 "A   G L Y P H C R A F T   A D V E N T U R E" +ui-dim+)
                (ui-text 60 78 9.0 "TANUKI" +ui-paper+)
                (ui-text 70 158 3.4 "and the Quoted Moon" +ui-white+)
                (rule 70 202 440 +ui-gold+))
          (poko-stamp 512 101 34 :tanuki)
          (petal-stamp 540 140 9)
          (petal-stamp 522 153 6)
          (pressed-sprig 542 643 0.70)
          (list (diamond 70 202 3 +ui-gold+) (diamond 510 202 3 +ui-gold+)
                (ui-text 737 628 2.1 "A sentence wants an ending." +ui-paper+)
                (ui-text 737 657 1.35 (if *chapter-release* (if *living-sandbox-release* "THE LIVING WORLD  /  YOUR OWN HISTORY" "CHAPTER I  /  COLORS OF THE COVENANT") "STORY DEMO  /  COLORS OF THE COVENANT") +ui-dim+))))

(defun menu-window (n sel capacity)
  "The first of N rows to draw when only CAPACITY fit: the window follows SEL."
  (clampf-int (- sel (floor capacity 2)) 0 (max 0 (- n capacity))))

(defun hud-wardrobe (g rows sel)
  "The Wardrobe: the rows in a panel on the left, and the tanuki turning in the open space on the right."
  (declare (ignore g))
  (append (list (ui-rect 0 0 560 720 (v4 0.02 0.01 0.06 0.82)) (ui-rect 560 0 3 720 (v4 1.0 0.82 0.45 0.55))
                (ui-text 50 60 5 "WARDROBE" +ui-gold+)
                (ui-rect 50 112 440 2 (v4 1.0 0.82 0.45 0.6)))
          (menu-row-items rows sel 50 150 440 :scale 2 :spacing 50)
          (let ((hint (menu-row-hint (nth sel rows)))) (when (plusp (length hint)) (text-block 50 (+ 150 (* 50 (length rows)) 20) 2 (wrap-text hint 38) +ui-dim+)))
          (list (ui-text 50 676 2 "UP / DOWN choose   LEFT / RIGHT try on   ESC back" +ui-dim+))))

(defun short-path (path)
  "The last two parts of a file name, for a list of problems: tea-house/mod.lisp."
  (let ((parts (remove "" (uiop:split-string (namestring path) :separator "/") :test #'string=)))
    (format nil "~{~A~^/~}" (last parts 2))))

(defun hud-workshop (g rows sel)
  "The Workshop: the controls in a panel on the left, the subject on its stage on the right with the numbers over it, and a list of the mods that would
not load across the bottom."
  (let* ((w (game-workshop g)) (report (workshop-report w (outfit-of (game-world g)))) (stats (getf report :stats)) (size (report-size report))
         (label (first (workshop-current w))) (problems (workshop-problems w)))
    (append (list (ui-rect 0 0 560 720 (v4 0.02 0.01 0.06 0.82)) (ui-rect 560 0 3 720 (v4 1.0 0.82 0.45 0.55))
                  (ui-text 50 40 5 "WORKSHOP" +ui-gold+)
                  (ui-rect 50 92 460 2 (v4 1.0 0.82 0.45 0.6)))
            (menu-row-items rows sel 50 120 460 :scale 2 :spacing 34)
            (let ((hint (menu-row-hint (nth sel rows)))) (when (plusp (length hint)) (text-block 50 (+ 120 (rows-height rows 34) 14) 2 (wrap-text hint 40) +ui-dim+)))
            (list (ui-text 50 686 1 "UP / DOWN choose   LEFT / RIGHT change   ENTER do   ESC back" +ui-dim+))
            (when (plusp (workshop-reloads w))
              (list (ui-text 600 686 1 (format nil "mods read ~D time~:P" (workshop-reloads w)) +ui-dim+)))
            (unless (eq (workshop-overlay w) :none)
              (let* ((topology (getf report :topology))
                     (top-mode (eq (workshop-overlay w) :topology))
                     (surfaces (and (not top-mode) (getf stats :surfaces) (wrap-text (format nil "~{~(~A~)~^, ~}" (getf stats :surfaces)) 28))))
                (append (list (ui-rect 880 24 376 (+ 152 (if top-mode 108 (if surfaces (+ 8 (* 19 (length surfaces))) 0))) (v4 0.02 0.01 0.06 0.6))
                              (ui-text 896 36 2.4 (clip-text label 23) +ui-gold+)
                              (ui-text 896 74 2 (format nil "~D part~:P   ~D mesh~:[es~;~]" (getf stats :parts) (getf stats :meshes) (= 1 (getf stats :meshes))) +ui-white+)
                              (ui-text 896 98 2 (format nil "~:D triangles" (getf stats :triangles)) +ui-white+)
                              (ui-text 896 122 2 (format nil "~:D vertices" (getf stats :vertices)) +ui-white+)
                              (ui-text 896 146 2 (format nil "~,2F x ~,2F x ~,2F" (first size) (second size) (third size)) +ui-white+))
                        (cond
                          (topology
                           (list (ui-text 896 173 1.7 (if (getf topology :watertight) "WATERTIGHT" "OPEN / NONMANIFOLD")
                                          (if (getf topology :watertight) +ui-green+ +ui-warn+))
                                 (ui-text 896 195 1.65 (format nil "Boundary edges: ~D" (getf topology :boundary-edges)) +ui-white+)
                                 (ui-text 896 216 1.65 (format nil "Nonmanifold: ~D" (getf topology :nonmanifold-edges)) +ui-white+)
                                 (ui-text 896 237 1.65 (format nil "Components: ~D  Euler: ~D" (getf topology :components) (getf topology :euler)) +ui-dim+)))
                          (top-mode (list (ui-text 896 176 1.65 "Select a mesh for topology" +ui-dim+)))
                          (surfaces (text-block 896 176 2 surfaces +ui-dim+))))))
            (when (getf report :problem)
              (text-block 600 400 2 (wrap-text (format nil "This model would not draw on a plain stage: ~A" (getf report :problem)) 50) +ui-warn+))
            (when problems
              (append (list (ui-rect 580 560 680 (+ 28 (* 19 (min 5 (length problems)))) (v4 0.25 0.02 0.04 0.7))
                            (ui-text 596 566 2 "MODS THAT WOULD NOT LOAD" +ui-bad+))
                      (loop for (path . message) in (subseq problems 0 (min 4 (length problems))) for i from 0
                            collect (ui-text 596 (+ 590 (* 19 i)) 1 (subseq (format nil "~A: ~A" (short-path path) message) 0 (min 110 (+ 2 (length (short-path path)) (length message)))) +ui-bad+)))))))

(defparameter +menu-spacings+ '(50 46 41 38 36 34) "The row spacings a menu may use, widest first.")

(defun menu-layout (g screen rows)
  "PURE: where everything on a menu screen stands, so that the heading, the rows, the hint and the key line can never run into one another.
A plist: :X and :WIDTH of the column; :HEADING-Y; :Y of the first row; :SPACING between rows; :CAPACITY, how many rows fit (the rest scroll);
:HINT-Y, where the hint under the rows starts and :HINT-LINES the most it may take; :FOOTER-Y, the line of keys along the bottom.
The rows take the widest spacing at which they all fit, and only scroll when even the narrowest will not do."
  (when (eq screen :campaign-atlas)
    (return-from menu-layout (list :x 52 :width 400 :heading-y 74 :y 156 :spacing 39 :capacity 11
                                  :hint-y 600 :hint-lines 3 :footer-y 681)))
  (when (eq screen :character-room)
    (return-from menu-layout (list :x 48 :width 400 :heading-y 115 :y 260 :spacing 61 :capacity 3
                                  :hint-y 500 :hint-lines 4 :footer-y 674)))
  (let* ((title-p (and (not (eq screen :settings)) (eq (getf (game-scene g) :base) :title))) (heading (assoc screen +menu-titles+)) (intro (menu-intro-lines g screen))
         (x (if title-p 70 400)) (width (if title-p 470 480))
         (heading-y (cond ((eq screen :settings) 108) (title-p 220) (t 142)))
         (y (+ (cond (heading (+ heading-y (if (eq screen :settings) 38 56))) (title-p 242) (t 146)) (if intro (+ 10 (* 19 (length intro))) 0)))
         (footer-y (cond ((eq screen :settings) 644) (title-p 690) (t 626))) (hint-lines (case screen (:duels 5) (:settings 1) (otherwise 3)))
         (hint-limit (- footer-y 12 (* 19 hint-lines))) (bottom (- hint-limit 8))
         (preferred (cond ((member screen '(:load :save)) 50) ((eq screen :lessons) 38) (t 46)))
         (n (length rows)) (area (- bottom y)) (captions (* +section-gap+ (count-if #'menu-row-section rows)))
         (spacing (or (find-if (lambda (sp) (and (<= sp preferred) (<= (+ (* n sp) captions) area))) +menu-spacings+) (car (last +menu-spacings+)))))
    (list :x x :width width :heading-y heading-y :y y :spacing spacing :capacity (max 3 (floor (- area captions) spacing))
          :hint-y hint-limit :hint-lines hint-lines :footer-y footer-y)))

(defun menu-footer (g)
  "The line of keys under a menu. The base screen of the title has nothing to go back to; the pause menu goes back into the game."
  (let* ((base (getf (game-scene g) :base)) (top (eq (menu-screen g) (if (eq base :title) :title :pause))))
    (format nil "CLICK / ENTER select~@[   ESC ~A~]" (cond ((and top (eq base :title)) nil) (top "resume") (t "back")))))

(defun menu-scrollbar (layout total window)
  "A thin track and thumb beside a list of TOTAL rows that scrolls: the thumb is as long as the part shown and sits where the WINDOW (the first
row shown) is. NIL when every row fits."
  (let ((capacity (getf layout :capacity)))
    (when (> total capacity)
      (let* ((x (getf layout :x)) (y (getf layout :y)) (track (* (getf layout :spacing) capacity))
             (thumb (max 18.0 (* track (/ capacity total)))) (free (- track thumb))
             (top (+ y -8 (* free (/ window (max 1 (- total capacity)))))) (bx (+ x (getf layout :width) 24)))
        (list (ui-rect bx (- y 8) 4 track (v4 1.0 1.0 1.0 0.15)) (ui-rect bx top 4 thumb +ui-gold+))))))

(defun hud-character-room (g rows sel)
  (declare (ignore g))
  (append (list (ui-rect 0 0 484 720 (v4 .07 .11 .12 .94))
                (ui-rect 484 0 3 720 +ui-gold+)
                (painted-banner 18 31 446 144 (v4 .40 .19 .19 1))
                (ui-text 48 57 2 "THE HALL OF TRAVELERS" +ui-paper+)
                (ui-text 48 99 4 "CHOOSE YOUR HERO" +ui-gold+)
                (ui-text 48 185 2 "Two paths through the same world." +ui-paper+))
          (menu-row-items rows sel 48 260 400 :spacing 61)
          (text-block 48 500 2 (wrap-text (menu-row-hint (nth sel rows)) 33) +ui-paper+)
          (list (ui-text 48 674 1.8 "ENTER select  /  ESC back" +ui-dim+)
                (ui-text 740 602 3 "TANUKI" +ui-paper+)
                (ui-text 1015 602 3 "SERPENT" +ui-paper+))))
(defun hud-menu (g)
  (let* ((screen (menu-screen g)) (title-p (and (not (eq screen :settings)) (eq (getf (game-scene g) :base) :title))) (rows (menu-rows g))
         (sel (next-enabled rows (min (game-menu g) (max 0 (1- (length rows)))) 1)))
    (case screen
      (:character-room (hud-character-room g rows sel))
      (:campaign-atlas (hud-campaign-atlas g rows sel))
      (:controls (hud-controls))
      (:mods (hud-mods g))
      (:wardrobe (hud-wardrobe g rows sel))
      (:workshop (hud-workshop g rows sel))
      ((:satchel :gear-equip :gear-craft :gear-materials) (hud-gear g rows sel))
      (:skill-tree (hud-skill-tree g))
      ((:grimoire :inscribe :patterns :disciplines) (hud-grimoire g rows sel))
      (t
       (let* ((layout (menu-layout g screen rows)) (x (getf layout :x)) (width (getf layout :width)) (y (getf layout :y))
              (spacing (getf layout :spacing)) (capacity (getf layout :capacity)) (heading (cdr (assoc screen +menu-titles+)))
              (intro (menu-intro-lines g screen))
              (start (menu-window (length rows) sel capacity)) (shown (subseq rows start (min (length rows) (+ start capacity))))
              (hint (and rows (menu-row-hint (nth sel rows)))))
         (append (if title-p
                     (hud-title-backdrop)
                     (list (ui-rect 0 0 1280 720 (v4 0.0 0.0 0.04 0.62)) (ui-rect 360 (if (eq screen :settings) 45 70) 560 (if (eq screen :settings) 626 590) (v4 0.05 0.04 0.12 0.94))
                           (ui-rect 360 (if (eq screen :settings) 45 70) 560 3 +ui-gold+)
                           (centered (cond ((creative-p g) "CREATIVE") ((eq screen :pause) "PAUSED") ((coaching-p g) "TRAINING GROVE") ((dueling-p g) "DUEL") ((trial-p g) "MOON ARENA") ((eq screen :chapter-complete) "CHAPTER I COMPLETE") ((member screen '(:demo-complete :witness-complete)) "THANK YOU FOR PLAYING") (t "THE MOON WAITS")) (if (eq screen :settings) 69 94) 4 +ui-gold+)))
                 (when heading (list (ui-text x (getf layout :heading-y) 3 heading +ui-gold+)))
                 (when intro (text-block x (+ (getf layout :heading-y) 46) 2 intro +ui-white+))
                 (menu-row-items shown (- sel start) x y width :spacing spacing)
                 (menu-scrollbar layout (length rows) start)
                 (when (and hint (plusp (length hint)))
                   (text-block x (min (getf layout :hint-y) (+ y (rows-height shown spacing) 20)) 2
                               (let ((lines (wrap-text hint 38))) (subseq lines 0 (min (length lines) (getf layout :hint-lines)))) +ui-dim+))
                 (list (ui-text x (getf layout :footer-y) 2 (menu-footer g) +ui-dim+))))))))

(defun hud-defeat (g)
  (let ((age (- (game-time g) (getf (game-scene g) :since 0.0))))
    (list (ui-rect 0 0 1280 720 (v4 0.01 0.0 0.03 (* 0.92 (smoothstep 0.2 1.8 age))))
          (centered "THE INK CLOSES OVER YOU" 300 4 (v4 0.85 0.6 1.0 (smoothstep 0.8 1.6 age)))
          (centered (if (demo-respawn-position g) "You wake by Sunreed's gate." "You wake at the stone circle.") 360 2 (v4 0.9 0.9 1.0 (smoothstep 1.2 2.0 age))))))

;;; --- The Moon Dojo -----------------------------------------------------------------------------------------------------------------

(defun duel-banner (g)
  "The big words in the middle of the screen: the round, the count-in, FIGHT, and how a round ended."
  (let* ((d (game-duel g)) (age (duel-age g)) (tint (hue-rgb (rival-hue (duel-rival-def g)) :a)))
    (flet ((word (text scale color y) (list (centered text y scale color))))
      (ecase (duel-phase d)
        (:intro (cond ((< age 0.9) (append (word (format nil "ROUND ~D" (duel-round d)) 8 +ui-gold+ 250)
                                           (word (format nil "~D - ~D" (duel-wins d) (duel-losses d)) 3 +ui-white+ 330)))
                      ((< age 1.4) (word "3" 14 +ui-white+ 230)) ((< age 1.9) (word "2" 14 +ui-white+ 230))
                      (t (word "1" 14 +ui-gold+ 230))))
        (:fight (when (< age 0.8) (word "FIGHT!" 12 (v4 1.0 0.9 0.5 (- 1.0 (smoothstep 0.4 0.8 age))) 240)))
        (:ko (append (word "K.O." 16 (if (eq (duel-winner d) :you) +ui-gold+ tint) 210)
                     (word (if (eq (duel-winner d) :you) "YOU TAKE THE ROUND" (format nil "ROUND TO ~A" (string-upcase (rival-name (duel-rival-def g))))) 3 +ui-white+ 340)))
        (:over nil)))))

(defun hud-trial-banner (g)
  (let* ((r (game-trial g)) (age (trial-age g)) (phase (arena-run-phase r)))
    (cond ((eq phase :ready)
           (append (folio-card 364 266 552 152 :r 15)
                   (list (centered (format nil "WAVE ~D" (arena-run-wave r)) 284 4 +ui-paper+)
                         (centered (format nil "~D" (max 1 (ceiling (- +trial-ready+ age)))) 331 6 +ui-gold+))))
          ((eq phase :intermission)
           (append (folio-card 345 274 590 118 :r 12)
                   (list (centered "WAVE CLEARED" 286 4 +ui-gold+)
                         (centered (if (and (eq (arena-run-kind r) :waves) (zerop (mod (arena-run-cleared r) 3))) "+3 hearts / +5 ink / supplies" "+3 hearts / +5 ink") 330 2.0 +ui-paper+)
                         (centered (format nil "Next wave in ~D" (max 1 (ceiling (- +trial-rest+ age)))) 355 1.8 +ui-dim+))))
          ((and (eq phase :fight) (< age .65))
           (list (centered "FIGHT!" 265 7 (v4 1 .85 .40 (- 1.0 (smoothstep .35 .65 age))))))
          (t nil))))
(defun travel-hud (g)
  (when (and (or (not (campaign-p (game-world g))) (world-flag (game-world g) :campaign-briefed)) (travel-available-p g) (eq (game-mode g) :explore))
    (let* ((w (game-world g)) (tide (travel-left w :tidewalk)) (wind (travel-left w :windstep)))
      (when (or (plusp tide) (plusp wind) (and (settings-hints (game-settings g)) (not (guide-state g)) (not (travel-cache-known-p w :moon-islet))))
        (append (folio-card 1036 282 228 52 :r 8)
                (list (ui-text 1047 290 1.35 "G tide / R wind / T seek" +ui-paper+)
                      (ui-text 1047 310 1.35 (if (or (plusp tide) (plusp wind))
                                               (format nil "Tide ~Ds    Wind ~Ds" (ceiling tide) (ceiling wind))
                                               "T reveals hidden treasures.") +ui-gold+)))))))

(defun ruin-hud (g)
  (let* ((d (and (not (side-trip-p g)) (ruin-near g))) (w (game-world g)))
    (when d
      (let* ((boss (first (ruin-foes g d :boss)))
             (prompt (ruin-interaction g)))
        (append (folio-card 378 12 524 (if boss 75 48) :r 8)
                (list (ui-text 392 19 1.75 (getf d :name) +ui-gold+)
                      (ui-text 392 39 1.5 (ruin-objective g d) +ui-white+))
                (when boss (list (ui-text 743 19 1.35 (beast-phase-name (beast-stage boss)) +ui-gold+)
                                 (ui-text 735 40 1.2 (if (eq (foe-phase boss) :windup) (beast-attack-name (entity-prop boss :attack)) "") +ui-gold+)
                                 (ui-rect 392 63 496 9 (rgb .21 .12 .19))
                                 (ui-rect 392 63 (* 496 (saturate (/ (float (entity-prop boss :hp 0)) (max 1 (entity-prop boss :max-hp 1))))) 9 (rgb .87 .37 .43))))
                (when prompt (append (folio-card 418 558 444 40 :r 8)
                                     (keycap 430 568 "ENTER" 1.35)
                                     (list (ui-text 501 570 1.65 (fourth prompt) +ui-white+)))))))))

(defun physics-hud (g)
  "Only active physical clauses; no permanent extra HUD panel."
  (let* ((w (game-world g))
         (rows (loop for (law value until) in (physics-laws-of w nil)
                     when (> until (world-clock w))
                     collect (format nil "~A ~D% / ~Ds" law value (ceiling (- until (world-clock w))))))
         (p (physics-momentum-of w nil)))
    (when p (setf rows (append rows (list (format nil "MOMENTUM ~,1F" (sqrt (+ (expt (first p) 2) (expt (second p) 2))))))))
    (when (and rows (not (side-trip-p g)))
      (append (folio-card 1018 345 246 (+ 29 (* 19 (length rows))) :r 7)
              (list (ui-text 1029 351 1.45 "KINETIC CODEX" +ui-gold+))
              (text-block 1029 370 1.35 rows +ui-white+ :line-height 19)))))

(defun air-hud (g)
  "Local atmospheric diagnostics only while conditions are being rewritten."
  (let* ((w (game-world g)) (p (player-pos (game-player g))) (r (game-registry g))
         (v (and (air-vortex-active-p w) (world-flag w :air-vortex))))
    (when (and (not (side-trip-p g))
               (or v (air-cell-live-p (air-cell w p) (world-clock w))))
      (let* ((a (air-state r w p)) (base (air-baseline r w p)))
        (append (folio-card 16 245 285 85 :r 7 :fill +ui-muted+)
                (list (ui-text 27 251 1.45 "LOCAL ATMOSPHERE" +ui-gold+)
                      (ui-text 27 271 1.35 (format nil "P ~DhPa  Humidity ~D%" (getf a :pressure) (getf a :humidity)) +ui-white+)
                      (ui-text 27 288 1.35 (format nil "Temp ~DC  Shear ~D" (getf a :temperature) (getf a :wind-shear)) +ui-white+)
                      (ui-text 27 306 1.35 (if v
                                              (format nil "~A vortex ~Ds" (string-capitalize (symbol-name (or (vortex-dose v (world-clock w)) (getf v :kind)))) (ceiling (- (getf v :until) (world-clock w))))
                                              (format nil "Instability ~D%" (round (* 100 (air-energy base a))))) +ui-gold+)))))))

(defun hud-core (g)
  "The HUD shown while playing: status, objective, hints, notes, health bars and the mini-map.
In the training grove the coach's panel stands where the objective does."
  (let ((hints (settings-hints (game-settings g))) (coach (coaching-p g)))
    (cond ((alternate-hud-p g) (hud-alternate-core g))
          ((creative-p g) (append (hud-status g) (creative-hud g) (hud-notes g) (hud-foes g) (hud-lance-aim g)))
          ((or (trial-p g) (dueling-p g)) (hud-arena-exploration-core g))
          (t
        (append (hud-status g)
                (cond ((active-redactor g) nil) (coach (hud-coach g)) ((and (not (side-trip-p g)) (not (pilgrimage-p (game-world g))) (ruin-near g)) (ruin-hud g)) ((guide-state g) (hud-guide g)) (hints (hud-objective g)))
                (unless (or coach (active-arena (game-world g)) (not hints) (guide-state g) (combat-cue g))
                  (or (hud-chapter-tip g)
                      (when (or (not (focused-demo-p g))
                                (and (current-quest g) (eq (quest-id (current-quest g)) :demo-light)))
                        (if (compact-hud-p g) (compact-shrine g) (hud-shrine-hint g)))))
                (hud-combat-cue g)
                (hud-notes g) (hud-foes g) (hud-boss g) (hud-lance-aim g)
                (travel-hud g) (physics-hud g) (air-hud g) (hud-coach-marker g)
                (unless (side-trip-p g)
                  (let ((caravan (caravan-near g 18.0)))
                    (when (and caravan (getf (caravan-state (game-world g) (first caravan)) :active))
                      (append (folio-card 435 97 410 42 :r 7)
                              (list (centered (if (eq (getf (caravan-state (game-world g) (first caravan)) :active) :ambush)
                                                   "ROAD ENCOUNTER: Defend the caravan" "ROAD ENCOUNTER: Broken axle") 110 1.55 +ui-gold+)))))))))))

(defun hud-photo (g)
  "The photographer's panel: what the keys do and how the camera is set. Nothing at all while the interface is hidden."
  (let ((photo (game-photo g)))
    (unless (photo-clean-p photo (game-time g))
      (list (panel 16 596 1248 108)
            (ui-text 28 604 2 (format nil "PHOTO MODE     Filter: ~A     Sky: ~A     Pose: ~(~A~)     Lens: ~D deg"
                                      (photo-filter-name photo) (photo-sky-name photo) (photo-pose photo) (round (rad->deg (photo-fov photo)))) +ui-gold+)
            (ui-text 28 634 2 "ARROWS orbit   W S zoom   R F aim up/down   Z X lens   SHIFT fine" +ui-dim+)
            (ui-text 28 658 2 "TAB filter   T sky   V pose   H hide this panel   ENTER or SPACE take the picture" +ui-dim+)
            (ui-text 28 682 2 (format nil "ESC or P put the camera away~:[~;     Photographs taken: ~:*~D~]" (plusp (photo-count photo))) +ui-dim+)))))

(defun photo-clean-ui-p (g)
  "True while a photograph is being framed with the interface out of the way."
  (and (eq (game-mode g) :photo) (game-photo g) (photo-clean-p (game-photo g) (game-time g))))

(defun hud-law-alert (g)
  (let* ((w (game-world g)) (alarm (world-flag w :last-weaving-alarm)))
    (when (and alarm (> (getf alarm :until 0.0) (world-clock w))
               (member (game-mode g) '(:explore :cast :draw)))
      (append (folio-card 365 177 550 53 :r 8 :fill +paper-petal+)
              (list (centered "FORBIDDEN MAGIC WITNESSED" 184 1.8 (v4 .75 .21 .17 1))
                    (centered (format nil "~A | ~A -~D | ~A ~D" (second (village-by-id (getf alarm :village)))
                                        (localized "Trust") (getf alarm :loss) (localized "Suspicion") (getf alarm :heat)) 205 1.5 +ui-white+))))))
(defun game-ui (g)
  (let* ((*ui-language* (settings-language (game-settings g)))
         (*mod-text-catalog* (registry-mod-translations (game-registry g)))
         (leaf:*ui-text-transform* (when (eq *ui-language* :pt-br) #'localized))
         (mode (game-mode g)))
    (unless (photo-clean-ui-p g)
     (skin-legacy-panels (append (cond ((eq mode :talk) (unless (compact-hud-p g) (hud-status g))) ((member mode '(:draw :cast)) (hud-layout-code-core g)) ((not (member mode '(:story :shop :journal :menu :photo))) (hud-core g)))
            (hud-toast g)
            (hud-law-alert g)
            (ecase mode
              (:explore (cond ((eq (active-hud-layout g) :programmer) (append (programmer-spell-dock g) (unless (or (trial-p g) (dueling-p g) (creative-p g)) (hud-prompt g))))
                            ((alternate-hud-p g) (append (arena-spell-dock g) (unless (or (trial-p g) (dueling-p g) (creative-p g)) (hud-prompt g))))
                            ((or (trial-p g) (dueling-p g)) (hud-arena-exploration-dock g))
                            (t (if (and (compact-hud-p g) (not (coaching-p g)) (not (guide-state g)))
                                (compact-explore g)
                                (append (when (settings-hints (game-settings g)) (hud-explore-help)) (hud-spellbook g) (hud-minimap g) (hud-place g) (hud-local-reputation g)
                                        (unless (or (coaching-p g) (guide-state g) (active-arena (game-world g))) (hud-compass g)) (hud-prompt g))))))
              (:draw (hud-draw g))
              (:cast (hud-cast g))
              (:story (hud-story g))
              (:talk (hud-talk g))
              (:shop (hud-shop g))
              (:journal (hud-journal g))
              (:defeat (hud-defeat g))
              (:photo (hud-photo g))
              (:menu (hud-menu g)))
            (hud-ending g)) g))))

(defun creature-debug-hud (g top)
  (let* ((w (game-world g)) (pp (player-pos (game-player g)))
         (foe (eco-closest pp (living-foes (game-registry g) w) (constantly t) 12f0))
         (animal (eco-closest pp (eco-animals w) #'eco-wild-p 10f0))
         (e (or foe animal)))
    (when e
      (append (folio-card 16 top 335 112 :r 7 :fill +ui-muted+)
        (list (ui-text 28 (+ top 9) 1.65 "CREATURE MIND" +ui-gold+))
        (text-block 28 (+ top 32) 1.25
          (if foe
              (list (format nil "~A | ~A" (string-capitalize (symbol-name (entity-kind e)))
                            (string-downcase (symbol-name (or (entity-prop e :tactic) (foe-phase e)))))
                    (format nil "Experiences ~D | Last ~A" (entity-prop e :ai-experiences 0)
                            (string-downcase (symbol-name (entity-prop e :ai-last-result :none))))
                    (format nil "Observed rolls ~,1F | slashes ~,1F"
                            (ai-habit e :roll (world-clock w)) (ai-habit e :slash (world-clock w))))
              (list (format nil "Wild ~A | ~A" (eco-name e) (string-downcase (symbol-name (entity-prop e :eco-state :wander))))
                    (format nil "Memories ~D | social ~A" (length (mind-memories e (world-clock w)))
                            (string-downcase (symbol-name (or (entity-prop e :mind-social) :none))))
                    (format nil "Hunger ~D | Fear ~D" (round (eco-hunger e)) (round (entity-prop e :mind-player-fear 0f0)))))
          +ui-white+ :line-height 20)))))
(defun creative-hud (g &key (debug-top 106) (show-debug t))
  (let* ((w (game-world g)) (h (world-hero w)) (p (player-pos (game-player g)))
         (a (air-state (game-registry g) w p))
         (v (and (air-vortex-active-p w) (world-flag w :air-vortex)))
         (region (terrain-region (game-terrain g) (v3-x p) (v3-z p))))
    (append
      (folio-card 406 15 468 73 :r 9)
      (list (centered "CREATIVE SANDBOX" 24 2.1 +ui-gold+)
            (centered "K Grimoire | F3 Debug | F6 Flight | F7 Tools" 49 1.55 +ui-white+)
            (centered (if (creative-flying-p g) "FLYING: SPACE up | CTRL down | SHIFT fast" (if (creative-infinite-ink-p w) "Unlimited ink and independent world" "Finite ink test | independent world")) 66 1.3 +ui-dim+))
      (when (and show-debug (world-flag w :creative-debug))
        (append (folio-card 16 debug-top 335 223 :r 7 :fill +ui-muted+)
                (list (ui-text 28 (+ debug-top 10) 1.9 "WORLD DEBUG" +ui-gold+))
                (text-block 28 (+ debug-top 37) 1.35
                   (list (format nil "X ~,1F Y ~,1F Z ~,1F" (v3-x p) (v3-y p) (v3-z p))
                         (format nil "~A | ~,1Fs" (if region (region-title region) "Wilds") (world-clock w))
                         (format nil "Ink ~A | HP ~D" (if (creative-infinite-ink-p w) "INF" (floor (hero-ink h))) (hero-hp h))
                         (format nil "Flight ~A | AI ~A" (if (creative-flying-p g) "ON" "OFF") (if (world-flag w :creative-ai-paused) "FROZEN" "LIVE"))
                         (format nil "Entities ~D | Bodies ~D" (length (world-entity-list w)) (length (bodies-of w)))
                         (format nil "P ~DhPa | RH ~D%" (getf a :pressure) (getf a :humidity))
                         (format nil "Temp ~DC | Shear ~D" (getf a :temperature) (getf a :wind-shear))
                         (format nil "Vortex ~A | Patches ~D" (if v (or (vortex-dose v (world-clock w)) (getf v :kind)) "none") (length (ground-doses w))))
                   +ui-white+ :line-height 21)
                (creature-debug-hud g (+ debug-top 231)))))))

;;; Fixed continental road atlas, drawn as an honest regional route chart.
(defun campaign-atlas-map-point (region)
  (list (+ 880f0 (* 1.18f0 (third region))) (- 345f0 (* 1.18f0 (fourth region)))))
(defun campaign-atlas-marker-color (w id)
  (cond ((eq id (campaign-atlas-region-id w)) +ui-gold+)
        ((and (fboundp 'campaign-color-state) (eq (campaign-color-state w id) :complete)) (v4 .38 .80 .52 1))
        ((campaign-atlas-known-p w id) (v4 .44 .67 .77 1))
        (t (v4 .44 .42 .39 1))))
(defun hud-campaign-atlas (g rows sel)
  (let* ((w (game-world g)) (target (first (nth sel +campaign-atlas-regions+)))
         (route (and target (campaign-atlas-route w target))) (path (second route))
         (layout (menu-layout g :campaign-atlas rows)) (cap (getf layout :capacity))
         (start (menu-window (length rows) sel cap)) (shown (subseq rows start (min (length rows) (+ start cap))))
         (hint (and (nth sel rows) (menu-row-hint (nth sel rows)))))
    (append (list (ui-rect 0 0 1280 720 (v4 .02 .03 .07 .94)))
      (folio-card 24 24 448 672 :fill +ui-muted+)
      (folio-card 484 24 772 672 :fill (v4 .22 .23 .23 1))
      (list (ui-text 52 54 3.2 "CONTINENTAL ATLAS" +ui-gold+)
            (ui-text 52 86 1.65 "480 x 480 km | fixed authored geography" +ui-paper+)
            (ui-text 52 112 1.45 "Road travel between playable districts." +ui-dim+)
            (ui-text 504 42 2.2 "THE CONTINENT" +ui-gold+)
            (ui-text 506 66 1.4 "Route chart | north up | 230,400 km2 atlas" +ui-paper+)
            (ui-text 1174 44 2.0 "N" +ui-paper+)
            (diamond 1184 74 5 +ui-gold+))
      ;; A finite square boundary and a coarse geographic grid, not an
      ;; invented continuous heightmap. Local exploration is shown separately.
      (loop for km from -200 to 200 by 100 append
        (remove nil (list (atlas-stroke (list (+ 880 (* 1.18 km)) 62) (list (+ 880 (* 1.18 km)) 628) 1 (v4 .38 .40 .38 .42))
                          (atlas-stroke (list 597 (- 345 (* 1.18 km))) (list 1163 (- 345 (* 1.18 km))) 1 (v4 .38 .40 .38 .42)))))
      (loop for (a b road) in +campaign-atlas-roads+ append
        (let* ((aa (campaign-atlas-map-point (campaign-atlas-region a))) (bb (campaign-atlas-map-point (campaign-atlas-region b)))
               (selected (loop for (p q) on path while q thereis (or (and (eq p a) (eq q b)) (and (eq p b) (eq q a)))))
               (line (atlas-stroke aa bb (if selected 4f0 2.1f0) (if selected +ui-gold+ (v4 .71 .61 .39 .75)))))
          (declare (ignore road))
          (when line (list line))))
      (loop for region in +campaign-atlas-regions+ for id = (first region) for point = (campaign-atlas-map-point region)
            append (let ((x (first point)) (y (second point)) (color (campaign-atlas-marker-color w id)))
                     (list (diamond x y (if (eq id target) 7 5) color)
                           (ui-text (+ x 7) (- y 13) 1.3 (second region) (if (eq target id) +ui-gold+ +ui-paper+)))))
      (menu-row-items shown (- sel start) 52 156 400 :spacing 39 :scale 1.9)
      (menu-scrollbar layout (length rows) start)
      (when hint (text-block 52 601 1.45 (subseq (wrap-text hint 44) 0 (min 3 (length (wrap-text hint 44)))) +ui-paper+))
      (list (ui-text 52 681 1.45 "ENTER journey     ESC back" +ui-dim+)
            (ui-text 504 639 1.45 "Gold: you/route  Green: color restored  Blue: visited  Gray: unknown" +ui-paper+)
            (ui-text 504 664 1.45 "Regional terrain streams on arrival; the atlas is not a dense map." +ui-dim+)))))

(defun hud-campaign-local-map (g)
  (let* ((id (campaign-atlas-region-id (game-world g))) (region (campaign-atlas-region id))
         (p (player-pos (game-player g))) (w (game-world g)) (scale .15f0)
         (point (lambda (x z) (list (+ 390f0 (* scale x)) (+ 365f0 (* scale z))))))
    (append (folio-card 120 124 540 480 :fill +ui-muted+)
      (folio-card 675 124 481 480 :fill +ui-muted+)
      (list (ui-text 139 139 2.0 (campaign-atlas-title id) +ui-gold+))
      (loop for (a b) in (campaign-atlas-local-roads region)
            collect (atlas-stroke (apply point a) (apply point b) 3 +ui-gold+))
      (loop for landmark in (seventh region) for xy = (funcall point (third landmark) (fourth landmark))
            for found = (world-flag w (list :campaign-atlas-landmark id (first landmark)))
            append (list (diamond (first xy) (second xy) 5 (if found +ui-gold+ +ui-dim+))
                         (ui-text (+ 9 (first xy)) (second xy) 1.4 (second landmark) +ui-paper+)))
      (let ((xy (funcall point (v3-x p) (v3-z p)))) (list (atlas-arrow (first xy) (second xy) (player-yaw (game-player g)) 7 +ui-gold+)))
      (list (ui-text 695 140 2.2 "LOCAL DISTRICT" +ui-gold+)
            (ui-text 695 174 1.7 "3.6 x 3.6 km continuous local terrain" +ui-paper+))
      (loop for site in (seventh region) for i from 0
            append (list (ui-text 695 (+ 222 (* 36 i)) 1.8 (second site) +ui-paper+)
                         (ui-text 1090 (+ 222 (* 36 i)) 1.5
                           (if (world-flag w (list :campaign-atlas-landmark id (first site))) "Seen" "?") +ui-dim+)))
      (action-button 695 523 440 40 "ENTER" "Continental atlas" t))))
