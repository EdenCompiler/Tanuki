;;;; ui-skin.lisp — illustrated field-journal design tokens and vector widgets.
;;;; All widgets return ordinary Leaf frame data; no OpenGL dependency.
(in-package :tanuki)

(defparameter +ui-release-strike+ (v4 0.80 0.12 0.18 1.0)
  "Vermilion ink for unavailable public release menu options.")

(defparameter +ui-ink+ (v4 0.055 0.098 0.12 0.93))
(defparameter +ui-gold+ (v4 0.94 0.77 0.43 1.0))
(defparameter +ui-white+ (v4 0.97 0.93 0.83 1.0))
(defparameter +ui-dim+ (v4 0.68 0.76 0.75 1.0))
(defparameter +ui-green+ (v4 0.54 0.84 0.71 1.0))
(defparameter +ui-paper+ (v4 0.94 0.87 0.69 1.0))
(defparameter +ui-paper-ink+ (v4 0.16 0.21 0.22 1.0))
(defparameter +ui-edge+ (v4 0.34 0.39 0.32 0.90))
(defparameter +ui-accent+ (v4 0.19 0.39 0.39 0.96))
(defparameter +ui-muted+ (v4 0.10 0.18 0.21 0.96))

(defun folio-card (x y w h &key (r 13.0) (fill +ui-ink+) (edge +ui-edge+))
  "An unpainted folio descriptor, resolved once by SKIN-LEGACY-PANELS."
  (list (list :folio x y w h r fill edge)))

(defun rule (x y w &optional (color +ui-edge+)) (ui-rect x y w 1.4 color))

(defun diamond (x y size color)
  (ui-poly (list (list x (- y size)) (list (+ x size) y) (list x (+ y size)) (list (- x size) y)) color))

(defun moon-seal (x y r &optional (fg +ui-gold+) (bg +ui-ink+))
  (list (ui-disc x y r (v4 0.33 0.40 0.35 0.95))
        (ui-disc x y (- r 1.5) bg)
        (ui-disc (- x (* r 0.10)) y (* r 0.63) fg)
        (ui-disc (+ x (* r 0.25)) (- y (* r 0.22)) (* r 0.57) bg)
        (diamond (+ x (* r 0.49)) (- y (* r 0.08)) (* r 0.13) fg)))

(defun heart-icon (x y size color)
  "A filled heart composed of two arcs and a tapered base."
  (let ((r (* size 0.29)))
    (list (ui-disc (- x (* size 0.23)) (- y (* size 0.18)) r color)
          (ui-disc (+ x (* size 0.23)) (- y (* size 0.18)) r color)
          (ui-poly (list (list (- x (* size 0.51)) (- y (* size 0.17)))
                         (list (+ x (* size 0.51)) (- y (* size 0.17)))
                         (list x (+ y (* size 0.55)))) color))))
(defun ink-icon (x y s color)
  (list (ui-disc x (+ y (* s 0.18)) (* s 0.36) color)
        (ui-poly (list (list x (- y (* s 0.62))) (list (+ x (* s 0.36)) (+ y (* s 0.16)))
                       (list (- x (* s 0.36)) (+ y (* s 0.16)))) color)))
(defun coin-icon (x y r color)
  (list (ui-disc x y r color) (ui-disc x y (* r 0.72) +ui-ink+) (ui-disc x y (* r 0.48) color)
        (ui-round (- x (* r 0.20)) (- y (* r 0.20)) (* r 0.4) (* r 0.4) 1.0 +ui-ink+)))

(defun keycap (x y text &optional (scale 1.55))
  (let ((w (+ 14 (ui-text-width text scale))))
    (list (ui-round x y w (+ 8 (* 8 scale)) 5.0 +ui-muted+)
          (ui-text (+ x 7) (+ y 4) scale text +ui-gold+))))

(defun meter (x y w h fraction color)
  (append (list (ui-round x y w h (/ h 2.0) (v4 0.035 0.06 0.075 1.0)))
          (when (> fraction 0.001) (list (ui-round x y (* w (saturate fraction)) h (/ h 2.0) color)))))

;;; Storybook paint: use the same muted plum outlines, petal pink, moss,
;;; ochre and blue washes as the illustrated valley. All marks are geometry.
(defparameter +brush-ink+ (v4 0.24 0.14 0.20 1))
(defparameter +brush-shadow+ (v4 0.22 0.12 0.20 0.42))
(defparameter +paper-cream+ (v4 0.98 0.90 0.75 1))
(defparameter +paper-moss+ (v4 0.79 0.84 0.62 1))
(defparameter +paper-petal+ (v4 0.92 0.70 0.69 1))
(defparameter +paper-ochre+ (v4 0.95 0.79 0.52 1))
(defparameter +paper-frost+ (v4 0.78 0.86 0.91 1))
(defparameter *page-wash* +paper-petal+)

(defun brush-mix (a b t0 &optional (alpha 1.0))
  (v4 (lerpf (v4-x a) (v4-x b) t0) (lerpf (v4-y a) (v4-y b) t0)
      (lerpf (v4-z a) (v4-z b) t0) alpha))

(defun paint-region (g)
  (let* ((p (player-pos (game-player g)))
         (r (terrain-region (game-terrain g) (v3-x p) (v3-z p))))
    (case (and r (region-id r))
      ((:amber-steppe :sunreed) +paper-ochre+)
      ((:whitepine-tundra :frost :snow :whitepine) +paper-frost+)
      ((:lotus-fen :marsh :lotus-landing) +paper-moss+)
      (otherwise +paper-petal+))))

(defun same-paint (a b &optional (epsilon 0.006))
  (and (< (abs (- (v4-x a) (v4-x b))) epsilon)
       (< (abs (- (v4-y a) (v4-y b))) epsilon)
       (< (abs (- (v4-z a) (v4-z b))) epsilon)))

(defun brush-paper (x y w h c &optional (k 9.0))
  "A cut paper shape, with asymmetric edges. Deliberately not a perfect card."
  (let ((r (max 0.6 (min k (* w 0.14) (* h 0.23)))))
    (ui-poly (list (list (+ x (* r 0.35)) (+ y (* r 0.9)))
                   (list (+ x (* r 1.6)) (+ y (* r 0.18)))
                   (list (+ x w (- (* r 1.2))) y)
                   (list (+ x w (- (* r 0.12))) (+ y (* r 1.1)))
                   (list (+ x w) (+ y h (- (* r 1.2))))
                   (list (+ x w (- (* r 1.4))) (+ y h (- (* r 0.16))))
                   (list (+ x (* r 1.0)) (+ y h))
                   (list x (+ y h (- (* r 1.5)))))
             c)))

(defun brush-line (x y w h color)
  (ui-poly (list (list x (+ y (* h 0.4))) (list (+ x (* w 0.14)) y)
                 (list (+ x (* w 0.85)) (+ y (* h 0.1))) (list (+ x w) (+ y (* h 0.6)))
                 (list (+ x (* w 0.8)) (+ y h)) (list (+ x (* w 0.1)) (+ y (* h 0.85)))) color))

(defun paper-fibres (x y w h tint)
  "Stable, sparse brush/fibre marks, not noise that shimmers as the camera moves."
  (let ((c (brush-mix tint +brush-ink+ 0.35 0.14)))
    (loop for i below (min 36 (floor (/ (* w h) 6900)))
          for u = (/ (mod (+ 17 (* i 47) (floor x)) 103) 103.0)
          for v = (/ (mod (+ 29 (* i 61) (floor y)) 107) 107.0)
          for px = (+ x 9 (* u (max 0 (- w 36))))
          for py = (+ y 9 (* v (max 0 (- h 18))))
          collect (brush-line px py (+ 7 (mod (* i 11) 15)) (+ 0.55 (* 0.22 (mod i 3))) c))))

(defvar *skin-material* :paper)
(defun screen-material (g)
  "The valley's materials, not one notebook for every interface."
  (case (game-mode g)
    (:journal :paper)
    (:menu (case (menu-screen g)
             ((:grimoire :inscribe :patterns :disciplines) :paper)
             ((:satchel :gear-equip :gear-craft :gear-materials :wardrobe) :woven)
             ((:title :pause :extras :practice :settings :graphics :audio :trials :duels :lessons :trial-loadout :controls :mods :confirm) :lacquer)
             (otherwise :lacquer)))
    ((:explore :draw :cast)
     (case (active-hud-layout g) (:programmer :inkwork) (:combat :combat) (otherwise :charm)))
    (:shop :woven)
    (otherwise :paper)))

(defun material-paper (material base)
  (case material
    (:lacquer (brush-mix (v4 .97 .85 .65 1) base .20))
    (:woven (brush-mix (v4 .89 .80 .63 1) base .25))
    (:combat (brush-mix (v4 .98 .84 .65 1) base .18))
    ((:charm :inkwork) (brush-mix (v4 .93 .91 .74 1) base .32))
    (:slate (v4 .12 .18 .25 1))
    (otherwise base)))
(defun material-rim (material selected)
  (if selected (v4 .56 .23 .20 1)
      (case material (:lacquer (v4 .37 .16 .13 1)) (:woven (v4 .32 .24 .19 1))
        (:combat (v4 .40 .19 .16 1)) ((:charm :inkwork) (v4 .33 .30 .20 1)) (:slate (v4 .24 .42 .49 1))
        (otherwise +brush-ink+))))

(defun material-detail (x y w h paper material)
  (when (and (> w 100) (> h 28))
    (case material
      (:lacquer
       (append (list (brush-line (+ x 7) (+ y 4) (- w 14) 1.6 (v4 .87 .56 .29 .70))
                     (brush-line (+ x 7) (- (+ y h) 5) (- w 14) 1.4 (v4 .48 .22 .12 .68)))
               (when (> h 85)
                 (loop for dx in '(8 16) append
                       (list (ui-disc (+ x dx) (+ y 11) 2.0 (v4 .68 .40 .18 1))
                             (ui-disc (- (+ x w) dx) (+ y 11) 2.0 (v4 .68 .40 .18 1)))))))
      (:woven
       (loop for i from 13 below (- w 10) by (max 14 (floor w 30)) append
             (list (brush-line (+ x i) (+ y 5) 6 1.2 (v4 .36 .26 .18 .50))
                   (brush-line (+ x i) (- (+ y h) 7) 6 1.2 (v4 .36 .26 .18 .50)))))
      (:slate
       (append (list (brush-line (+ x 6) (+ y 4) (- w 12) 1.3 (v4 .36 .68 .71 .72)))
               (when (> h 70)
                 (loop for yy from (+ y 27) below (- (+ y h) 10) by 20
                       collect (ui-poly (list (list (+ x 5) yy) (list (- (+ x w) 5) yy)
                                              (list (- (+ x w) 5) (+ yy .55)) (list (+ x 5) (+ yy .55)))
                                        (v4 .35 .55 .63 .13))))))
      (:combat
       (list (diamond (+ x 7) (+ y 8) 3 (v4 .73 .23 .18 .85))
             (diamond (- (+ x w) 7) (+ y 8) 3 (v4 .73 .23 .18 .85))))
      ((:charm :inkwork)
       (list (ui-disc (+ x 6) (+ y 7) 2.4 (v4 .58 .37 .21 .7))
             (ui-disc (- (+ x w) 6) (+ y 7) 2.4 (v4 .58 .37 .21 .7))))
      (otherwise nil))))

(defun book-spread (x y w h kind)
  "A physical open book. The skin renderer expands this descriptor into native geometry."
  (list (list :book x y w h kind)))

(defun painted-book (x y w h kind)
  (let* ((cx (+ x (* .5 w))) (right (+ x w)) (bottom (+ y h))
         (cover (if (eq kind :grimoire) (v4 .26 .14 .19 1) (v4 .33 .23 .15 1)))
         (edge (v4 .64 .43 .27 1)) (paper (if (eq kind :grimoire) (v4 .98 .91 .76 1) (v4 .97 .90 .72 1))))
    (append
     (list (brush-paper (+ x 4) (+ y 7) w h +brush-shadow+ 17)
           (brush-paper x y w h cover 17)
           (brush-paper (+ x 8) (+ y 8) (- w 16) (- h 17) edge 13))
     ;; Layered fore-edges, slightly different cuts, and the open leaves.
     (loop for i from 0 below 4
           append (list (brush-paper (+ x 12 (* i 2)) (+ y 9 (* i -1)) (- (* .5 w) 15 (* i 2)) (- h 23 (* i -1)) (brush-mix edge paper (+ .28 (* i .16))) 9)
                        (brush-paper (+ cx 3) (+ y 9 (* i -1)) (- (* .5 w) 15 (* i 2)) (- h 23 (* i -1)) (brush-mix edge paper (+ .28 (* i .16))) 9)))
     (list (ui-poly (list (list (+ x 18) (+ y 7)) (list (- cx 50) (+ y 12)) (list cx (+ y 25))
                          (list cx (- bottom 14)) (list (- cx 55) (- bottom 26)) (list (+ x 18) (- bottom 19))) paper)
           (ui-poly (list (list cx (+ y 25)) (list (+ cx 50) (+ y 12)) (list (- right 18) (+ y 7))
                          (list (- right 18) (- bottom 19)) (list (+ cx 55) (- bottom 26)) (list cx (- bottom 14))) paper)
           (ui-poly (list (list (- cx 25) (+ y 20)) (list cx (+ y 25)) (list cx (- bottom 14)) (list (- cx 25) (- bottom 20))) (v4 .66 .44 .28 .20))
           (ui-poly (list (list cx (+ y 25)) (list (+ cx 24) (+ y 19)) (list (+ cx 24) (- bottom 20)) (list cx (- bottom 14))) (v4 .57 .37 .27 .15))
           (brush-line (- cx 1.8) (+ y 25) 3.4 (- h 40) (v4 .41 .24 .20 .65))
           ;; a woven bookmark hangs below the central fold
           (ui-poly (list (list (+ cx 9) (- bottom 50)) (list (+ cx 24) (- bottom 51)) (list (+ cx 27) (+ bottom 8))
                          (list (+ cx 18) (+ bottom 2)) (list (+ cx 10) (+ bottom 10))) (v4 .55 .18 .25 1)))
     (loop for yy from (+ y 45) below (- bottom 30) by 43
           collect (brush-paper (- cx 4) yy 8 11 (v4 .36 .22 .18 .65) 2))
     (paper-fibres (+ x 18) (+ y 21) (- (* .5 w) 40) (- h 47) paper)
     (paper-fibres (+ cx 20) (+ y 21) (- (* .5 w) 40) (- h 47) paper)
     ;; Brass cover corners.
     (loop for xx in (list (+ x 7) (- right 17))
           append (list (diamond xx (+ y 13) 7 edge) (diamond xx (- bottom 12) 7 edge))))))

(defun painted-sheet (x y w h fill &key (selected nil) (inner nil) (r 9))
  (let* ((paper (cond (selected (brush-mix +paper-ochre+ *page-wash* 0.62))
                      (inner (brush-mix +paper-cream+ *page-wash* 0.57))
                      ((some (lambda (c) (same-paint fill c)) (list +paper-petal+ +paper-moss+ +paper-ochre+ +paper-frost+)) (brush-mix +paper-cream+ fill 0.61))
                      ((same-paint fill +ui-paper+) +paper-cream+)
                      (t (brush-mix +paper-cream+ *page-wash* 0.28))))
         (paper (if (and selected (eq *skin-material* :slate)) (v4 .20 .29 .37 1) (material-paper *skin-material* paper)))
         (rim (material-rim *skin-material* selected))
         (edge (if selected 2.0 2.5)))
    (append (list (brush-paper (+ x 2.5) (+ y 4) w h +brush-shadow+ r)
                  (brush-paper x y w h rim r)
                  (brush-paper (+ x edge) (+ y edge) (- w (* 2 edge)) (- h (* 2 edge)) paper r))
            (when (and (> h 85) (> w 180))
              (list (ui-rect (+ x 9) (+ y 14) 3 (- h 28) (brush-mix paper *page-wash* 0.75 0.46)) (brush-line (+ x 12) (+ y h -7) (- w 24) 2 (brush-mix paper +brush-ink+ 0.35 0.42))
                    (brush-line (+ x 12) (+ y 6) (- w 24) 2.4 (brush-mix paper *page-wash* 0.7 0.7))))
            (unless (eq *skin-material* :slate) (paper-fibres x y w h paper))
            (material-detail x y w h paper *skin-material*)
            (when selected
              (list (brush-line (+ x 5) (+ y h -5) (- w 10) 2.5 (brush-mix paper rim 0.50 0.7)))))))

(defun poko-stamp (x y r &optional (race :tanuki))
  "Hand-inked tanuki portrait: attached ears, cheek mask, muzzle and nose.
   The scale is kept tiny enough to fit the original HUD."
  (when (eq race :serpent)
    (let ((jade (v4 .37 .63 .48 1)) (cream (v4 .94 .79 .48 1)) (eye (v4 .98 .73 .24 1)))
      (return-from poko-stamp
        (list (ui-disc x y (* .91 r) +brush-ink+)
              (ui-disc x (+ y (* .05 r)) (* .78 r) jade)
              (ui-disc x (+ y (* .32 r)) (* .43 r) cream)
              (ui-disc (+ x (* -.36 r)) (+ y (* -.08 r)) (* .21 r) eye)
              (ui-disc (+ x (* .36 r)) (+ y (* -.08 r)) (* .21 r) eye)
              (ui-round (+ x (* -.39 r)) (+ y (* -.19 r)) (* .065 r) (* .23 r) (* .02 r) +brush-ink+)
              (ui-round (+ x (* .33 r)) (+ y (* -.19 r)) (* .065 r) (* .23 r) (* .02 r) +brush-ink+)
              (ui-disc (+ x (* -.15 r)) (+ y (* .22 r)) (* .04 r) +brush-ink+)
              (ui-disc (+ x (* .15 r)) (+ y (* .22 r)) (* .04 r) +brush-ink+)
              (ui-round (+ x (* -.11 r)) (+ y (* .51 r)) (* .22 r) (* .05 r) (* .02 r) +brush-ink+)))))
  (labels ((disc (a b rr c) (ui-disc (+ x (* a r)) (+ y (* b r)) (* rr r) c))
           (shape (points c)
             (ui-poly (mapcar (lambda (p) (list (+ x (* r (first p))) (+ y (* r (second p))))) points) c)))
    (let ((fur (v4 0.72 0.43 0.29 1)) (cream (v4 1.0 0.89 0.68 1))
          (mask (v4 0.36 0.21 0.23 1)) (blush (v4 0.93 0.49 0.45 1)))
      (list (disc -0.56 -0.55 0.37 +brush-ink+) (disc 0.56 -0.55 0.37 +brush-ink+)
            (disc -0.56 -0.55 0.25 fur) (disc 0.56 -0.55 0.25 fur)
            (disc 0 0.05 0.87 +brush-ink+) (disc 0 0.05 0.76 fur)
            (disc -0.29 0.15 0.40 mask) (disc 0.29 0.15 0.40 mask)
            (disc 0 0.39 0.40 cream) (disc -0.29 0.05 0.075 +brush-ink+)
            (disc 0.29 0.05 0.075 +brush-ink+)
            (disc -0.50 0.29 0.09 blush) (disc 0.50 0.29 0.09 blush)
            (shape '((-0.13 0.25) (0.13 0.25) (0 0.38)) +brush-ink+)
            (shape '((-0.16 0.53) (0 0.58) (0.16 0.53) (0 0.62)) +brush-ink+)))))

(defun petal-stamp (x y r &optional (color (v4 0.86 0.48 0.52 1)))
  "A small five-petal blossom, with uneven petals and a painted ink centre."
  (append (loop for i below 5 for a = (+ -1.57 (* i 1.256637))
                for px = (+ x (* 0.57 r (cos a))) for py = (+ y (* 0.57 r (sin a)))
                for pr = (* r (+ 0.47 (* 0.04 (mod i 3))))
                append (list (ui-disc px py (+ pr 1) +brush-ink+) (ui-disc px py pr color)))
          (list (ui-disc x y (* 0.27 r) +brush-ink+) (ui-disc x y (* 0.15 r) +paper-ochre+))))

(defun pressed-sprig (x y scale)
  "A tiny hand-pressed branch, layered leaves and petals, drawn entirely in Lisp."
  (labels ((point (a b) (list (+ x (* a scale)) (+ y (* b scale))))
           (patch (pts c) (ui-poly (mapcar (lambda (p) (apply #'point p)) pts) c)))
    (let ((leaf (v4 0.48 0.56 0.32 1)) (light (v4 0.70 0.73 0.40 1)))
      (append (list (patch '((0 24) (2 24) (24 2) (22 1)) +brush-ink+)
                    (patch '((6 18) (-7 17) (-13 8) (0 9) (9 15)) +brush-ink+)
                    (patch '((5 16) (-5 15) (-10 10) (0 11) (7 15)) leaf)
                    (patch '((11 13) (11 2) (18 -7) (22 0) (19 9)) +brush-ink+)
                    (patch '((13 10) (13 2) (18 -4) (20 0) (18 7)) light)
                    (patch '((16 7) (26 9) (34 3) (26 -1) (20 1)) +brush-ink+)
                    (patch '((19 6) (26 7) (31 3) (26 1) (21 3)) leaf))
              (petal-stamp (+ x (* 24 scale)) (- y (* 3 scale)) (* 5 scale))))))
 
(defun painted-banner (x y w h color)
  "A cloth-like painted cover, with a warm underpaint and irregular brush edge."
  (list :banner x y w h color))

(defun journal-binding ()
  "Narrow, hand-drawn book fold with thread stitches, outside the text."
  (append (list (ui-rect 648 124 2 472 (v4 0.45 0.28 0.27 0.35)))
          (loop for y from 139 to 594 by 36
                collect (brush-paper 646 y 7 12 (v4 0.54 0.32 0.28 0.65) 2))))

(defun talisman-seal (x y active)
  (let ((c (if active (v4 0.79 0.39 0.37 1) (v4 0.82 0.69 0.54 1))))
    (append (list (ui-disc x y 13 +brush-ink+) (ui-disc x y 11 c))
            (when active (list (diamond x y 5 +paper-cream+))))))

(defun ink-text-color (c paper-p)
  "Preserve semantic hue (error, healing, spell words) while ensuring dark ink
   on paper. Leave text over the 3D world luminous."
  (let ((a (v4-w c)) (r (v4-x c)) (g (v4-y c)) (b (v4-z c)))
    (if paper-p
        (cond ((same-paint c +ui-paper-ink+) c)
              ((same-paint c +ui-dim+) (v4 0.33 0.23 0.27 a))
              ((same-paint c (v4 0.42 0.48 0.49 1)) (v4 0.43 0.36 0.37 a))
              ((or (same-paint c +ui-white+) (same-paint c +ui-paper+)) (v4 0.22 0.12 0.18 a))
              ((same-paint c +ui-gold+) (v4 0.52 0.24 0.14 a))
              ((and (> r 0.25) (> r (* 1.25 g)) (> r (* 1.1 b))) (v4 0.59 0.16 0.20 a))
              ((and (> g (* 1.12 r)) (> g 0.35)) (v4 0.19 0.40 0.26 a))
              ((and (> b (* 1.17 r)) (> b 0.35)) (v4 0.25 0.29 0.55 a))
              ((< (max r g b) 0.44) c)
              (t (v4 (* r 0.48) (* g 0.43) (* b 0.48) a)))
        (cond ((same-paint c +ui-dim+) (v4 1.0 0.92 0.78 a))
              ((same-paint c +ui-gold+) (v4 1.0 0.81 0.48 a))
              (t c)))))

(defun paper-panel-p (w h c)
  "Legacy layout boxes that represent paper instead of map tiles or meters."
  (and (> w 80) (> h 18) (< w 1279) (> (v4-w c) 0.44)
       (or (same-paint c +ui-ink+) (same-paint c +ui-muted+)
           (same-paint c +ui-accent+)
           (and (< (v4-x c) 0.20) (< (v4-y c) 0.19) (< (v4-z c) 0.24)
                ;; The chart's field is intentionally painted separately.
                (not (same-paint c (v4 0.03 0.02 0.07 1)))))
       ;; Health and other thin bars must keep their encoded proportions.
       (> h 18)))

(defun skin-legacy-panels (items &optional g)
  "Illustrate every native UI screen in draw order, tracking the paper surface
   behind each word. No changes to input, world data, or layout metrics."
  (let ((*page-wash* (if g (paint-region g) +paper-petal+)) (*skin-material* (if g (screen-material g) :paper)) (surfaces nil) (out nil))
    (labels ((emit (xs) (dolist (it xs) (push it out)))
             (surface (x y w h paper) (push (list x y (+ x w) (+ y h) paper) surfaces))
             (paper-at (x y) (fifth (find-if (lambda (s)
               (and (<= (first s) x (third s)) (<= (second s) y (fourth s)))) surfaces)))
             (sheet (x y w h c r)
               (surface x y w h (not (eq *skin-material* :slate)))
               (emit (painted-sheet x y w h c :r r :selected (same-paint c +ui-accent+)
                                    :inner (same-paint c +ui-muted+)))))
      (dolist (item items)
        (case (first item)
          (:banner (destructuring-bind (x y w h c) (rest item)
                     (surface x y w h nil)
                     (emit (list (brush-paper x (+ y 3) w h +brush-ink+ 10)
                                 (brush-paper (+ x 2) y (- w 4) (- h 2) c 12)
                                 (brush-line (+ x 12) (+ y h -10) (- w 24) 3 (v4 0.96 0.71 0.55 0.6))))))
          (:book (destructuring-bind (x y w h kind) (rest item)
                   (surface x y w h t) (emit (painted-book x y w h kind))))
          (:folio (destructuring-bind (x y w h r c edge) (rest item)
                    (declare (ignore edge)) (sheet x y w h c r)))
          (:text (destructuring-bind (x y scale word c) (rest item)
                   (emit (list (list :text x y scale word (ink-text-color c (paper-at (+ x 2) (+ y 4))))))))
          (:rect (destructuring-bind (x y w h c) (rest item)
                   (cond
                     ((and (>= w 1279) (>= h 650))
                      (surface x y w h nil)
                      (emit (list (ui-rect x y w h (v4 0.16 0.09 0.20 (* 0.85 (v4-w c)))))))
                     ;; Selection bar in title and pause layouts, painted by hand.
                     ((same-paint c (v4 0.17 0.33 0.34 1))
                      (sheet x y w h +ui-accent+ 5))
                     ((paper-panel-p w h c) (sheet x y w h c 9))
                     ((same-paint c +ui-release-strike+) (emit (list item)))
                     ((and (<= h 3.1) (> w 30) (paper-at (+ x 2) (+ y 1)))
                      (emit (list (brush-line x y w (max h 1.6) (brush-mix +brush-ink+ *page-wash* 0.3 0.62)))))
                     ;; The legacy palette's light selection patches are warm paint.
                     ((and (>= w 40) (>= h 10) (< h 24) (paper-at (+ x 2) (+ y 2)) (> (v4-x c) 0.86) (< (v4-w c) 0.4))
                      (emit (list (brush-paper x y w h (brush-mix +paper-ochre+ *page-wash* 0.3 0.82) 3))))
                     (t (emit (list item))))))
          (:round (destructuring-bind (x y w h r c) (rest item)
                    (if (or (paper-panel-p w h c)
                            (and (> w 22) (> h 16) (<= h 28) (same-paint c +ui-muted+)))
                        (sheet x y w h c r)
                        (emit (list item)))))
          (t (emit (list item)))))
      (nreverse out))))
