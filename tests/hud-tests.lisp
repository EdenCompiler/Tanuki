;;;; Tests for the screens: the heads-up display and the menus. A frame is a list of items, so a screen can be checked as a value: where
;;;; every piece of text stands, whether any two pieces run into each other, whether a panel hugs its words. Same style as tanuki-tests.lisp.

(in-package :tanuki-tests)

;;; --- Helpers -----------------------------------------------------------------------------------------------------------------------

(defun items-of (kind items) (remove kind items :key #'first :test-not #'eq))

(defun text-box (item)
  "(x0 y0 x1 y1) of a (:text x y scale string color) item: six pixels across and eight down for every point of scale."
  (destructuring-bind (x y scale string color) (rest item)
    (declare (ignore color))
    (list x y (+ x (* 6 scale (length string))) (+ y (* 8 scale)))))

(defun boxes-overlap-p (a b)
  (destructuring-bind (ax0 ay0 ax1 ay1) a
    (destructuring-bind (bx0 by0 bx1 by1) b
      (and (< ax0 (- bx1 1)) (< bx0 (- ax1 1)) (< ay0 (- by1 1)) (< by0 (- ay1 1))))))

(defun overlapping-texts (items)
  "Pairs of strings in ITEMS whose text boxes cover each other."
  (let ((texts (items-of :text items)))
    (loop for (a . rest) on texts
          append (loop for b in rest when (boxes-overlap-p (text-box a) (text-box b)) collect (list (fifth a) (fifth b))))))

(defun texts-in (items) (mapcar #'fifth (items-of :text items)))
(defun has-text-p (items fragment) (some (lambda (s) (search fragment s)) (texts-in items)))
(defun ui-of (g) (tk-call "GAME-UI" g))

(defun title-screen () (idle (title-game :settings (seen-tutorial)) 0.2 0.016))
(defun paused () (press (fresh-game) 256))

;;; --- Menus never run into themselves --------------------------------------------------------------------------------------------

(deftest the-title-menu-does-not-overlap-itself
  (let ((g (title-screen)))
    (check= nil (overlapping-texts (ui-of g)))))

(deftest the-pause-menu-does-not-overlap-itself
  (let ((g (paused)))
    (check= :menu (mode-of g))
    (check= nil (overlapping-texts (ui-of g)))))

(deftest every-title-and-pause-screen-keeps-its-layout-apart
  (dolist (g (list (title-screen) (paused) (choose (title-screen) "Settings") (choose (paused) "Settings")))
    (let* ((screen (screen-of g)) (rows (tk-call "MENU-ROWS" g)) (layout (tk-call "MENU-LAYOUT" g screen rows))
           (shown (min (length rows) (getf layout :capacity))))
      (check (<= (+ (getf layout :y) (tk-call "ROWS-HEIGHT" (subseq rows 0 shown) (getf layout :spacing))) (getf layout :hint-y)) (format nil "rows end above the hint on ~S" screen))
      (check (<= (+ (getf layout :hint-y) (* 19 (getf layout :hint-lines))) (getf layout :footer-y)) (format nil "the hint ends above the keys on ~S" screen))
      (check (<= 34 (getf layout :spacing)) "rows are never squeezed tighter than their own height"))))

(deftest the-first-menus-show-every-row-without-scrolling
  (dolist (g (list (title-screen) (paused)))
    (let ((layout (tk-call "MENU-LAYOUT" g (screen-of g) (tk-call "MENU-ROWS" g))))
      (check (>= (getf layout :capacity) (length (tk-call "MENU-ROWS" g)))
             (format nil "~D rows, room for ~D" (length (tk-call "MENU-ROWS" g)) (getf layout :capacity))))))

(deftest the-last-row-of-the-pause-menu-is-on-the-panel
  (let* ((g (paused)) (rows (tk-call "MENU-ROWS" g)) (last-label (tk-call "MENU-ROW-LABEL" (car (last rows)))))
    (check (has-text-p (ui-of g) last-label))
    ;; and every piece of text sits inside the panel, which ends at y = 660
    (dolist (item (items-of :text (ui-of g)))
      (check (<= (fourth (text-box item)) 660) (fifth item)))))

(deftest a-short-menu-keeps-its-roomy-spacing
  (let* ((g (choose (paused) "Training")) (layout (tk-call "MENU-LAYOUT" g (screen-of g) (tk-call "MENU-ROWS" g))))
    (check= 46 (getf layout :spacing))))

(deftest a-long-list-scrolls-with-a-scrollbar-and-a-short-one-does-not
  (let ((layout (list :x 400 :width 480 :y 150 :spacing 40 :capacity 5)))
    (check (null (tk-call "MENU-SCROLLBAR" layout 5 0)))
    (let* ((bar (tk-call "MENU-SCROLLBAR" layout 15 2)) (track (first bar)) (thumb (second bar)))
      (check= 2 (length bar))
      (check (<= (fourth track) 6))                                                         ; a thin track
      (check (and (>= (third thumb) (- (third track) 0.1)) (<= (+ (third thumb) (fifth thumb)) (+ (third track) (fifth track) 0.1)))))))

(deftest the-footer-tells-the-truth-about-escape
  (check (not (search "ESC" (tk-call "MENU-FOOTER" (title-screen)))))                    ; there is nothing to go back to
  (check (search "ESC resume" (tk-call "MENU-FOOTER" (paused))))
  (check (search "ESC back" (tk-call "MENU-FOOTER" (choose (title-screen) "Settings"))))
  (check (search "ESC back" (tk-call "MENU-FOOTER" (choose (paused) "Settings")))))

(deftest a-row-that-can-be-turned-shows-its-arrows-only-when-chosen
  (let* ((row (tk-call "MAKE-MENU-ROW" :label "Shake" :value "On" :adjust (lambda (g d) (declare (ignore d)) g)))
         (plain (tk-call "MAKE-MENU-ROW" :label "Back" :value "x"))
         (chosen (tk-call "MENU-ROW-ITEMS" (list row plain) 0 0 0 400))
         (other (tk-call "MENU-ROW-ITEMS" (list row plain) 1 0 0 400)))
    (check (has-text-p chosen "< On >"))
    (check (not (has-text-p other "< On >")))
    (check (has-text-p other "On"))
    (check (not (has-text-p chosen "< x >")))))                                              ; no arrows on a row that cannot be turned

(deftest the-chosen-bar-never-reaches-into-the-next-row
  (let* ((row (tk-call "MAKE-MENU-ROW" :label "A")) (items (tk-call "MENU-ROW-ITEMS" (list row row) 0 10 100 400 :scale 3 :spacing 34))
         (bar (first (items-of :rect items))))
    (check (<= (fifth bar) 32))))

;;; --- The heads-up display --------------------------------------------------------------------------------------------------------

(deftest the-playing-hud-does-not-overlap-itself
  (let ((g (idle (fresh-game) 0.3 0.05)))
    (check= nil (overlapping-texts (ui-of g)))))

(deftest the-playing-hud-with-a-toast-and-notes-does-not-overlap-itself
  (let ((g (idle (tk-call "GAME-SAY" (fresh-game) "Autosaved. You can quit any time without losing the moon." 5.0) 0.5 0.05)))
    (check (has-text-p (ui-of g) "Autosaved"))
    (check= nil (overlapping-texts (ui-of g)))))

(deftest the-status-panel-holds-its-words
  (let* ((items (tk-call "HUD-STATUS" (fresh-game))) (panel (first (items-of :rect items))) (right (+ (second panel) (fourth panel))) (bottom (+ (third panel) (fifth panel))))
    (check (not (has-text-p items "QUOTED MOON")))                                         ; the title is not repeated in the corner
    (check (not (has-text-p items "SHRINES")))
    (check (has-text-p (tk-call "HUD-STATUS-FULL" (fresh-game)) "SHRINES"))
    (dolist (item (items-of :text items))
      (let ((box (text-box item)))
        (check (<= (third box) (- right 8)) (fifth item))
        (check (<= (fourth box) bottom) (fifth item))))))

(deftest a-toast-hugs-its-words-and-sits-in-the-middle
  (let* ((short (idle (tk-call "GAME-SAY" (fresh-game) "Saved." 5.0) 0.5 0.05))
         (long (idle (tk-call "GAME-SAY" (fresh-game) "Cho: the moon is thinking about you, and about the sentence you left open." 5.0) 0.5 0.05)))
    (flet ((panel-of (g) (first (items-of :rect (tk-call "HUD-TOAST" g)))))
      (destructuring-bind (x y w h color) (rest (panel-of short))
        (declare (ignore y h color))
        (check-approx 640.0 (+ x (/ w 2))))
      (check (< (fourth (panel-of short)) (fourth (panel-of long))))
      (check (< (fourth (panel-of long)) 900)))))                                          ; never the old fixed 900-pixel slab

(deftest a-toast-fades-in-and-out
  (let* ((g (tk-call "GAME-SAY" (fresh-game) "Hello." 3.0)) (t0 (tk-call "GAME-TIME" g)))
    (flet ((alpha-at (dt) (tk-call "TOAST-ALPHA" (tk-call "GAME-WITH" g :time (+ t0 dt)))))
      (check-approx 0.0 (alpha-at 0.0))                                                    ; the moment it is said it has not appeared yet
      (check (< 0.0 (alpha-at 0.09) 1.0))
      (check-approx 1.0 (alpha-at 1.5))
      (check (< 0.0 (alpha-at 2.8) 1.0))
      (check-approx 0.0 (alpha-at 3.0)))))

(deftest a-chip-is-centred-on-its-panel
  (let* ((items (tk-call "CHIP" 640.0 560.0 "ENTER  talk to Cho" 2 (v4 1.0 1.0 1.0 1.0)))
         (panel (first items)) (text (second items)))
    (check-approx 640.0 (+ (second panel) (/ (fourth panel) 2)))
    (check-approx (- (second text) (second panel)) (- (+ (second panel) (fourth panel)) (third (text-box text))))))   ; as much room on the right as on the left

(deftest the-objective-and-the-compass-share-a-centre
  (let* ((g (fresh-game)) (objective (first (items-of :rect (tk-call "HUD-OBJECTIVE" g)))) (compass (first (items-of :rect (tk-call "HUD-COMPASS" g)))))
    (when objective
      (check-approx 640.0 (+ (second objective) (/ (fourth objective) 2))))
    (check-approx 640.0 (+ (second compass) (/ (fourth compass) 2)))))

(deftest the-hearts-flash-when-hit-and-beat-when-few
  (let* ((g (fresh-game)) (calm (tk-call "HEART-COLOR" g))
         (hit (tk-call "GAME-WITH" g :hurt-at (tk-call "GAME-TIME" g)))
         (later (tk-call "GAME-WITH" g :hurt-at (- (tk-call "GAME-TIME" g) 2.0)))
         (low (with-hero g :hp 1)))
    (check (> (v4-y (tk-call "HEART-COLOR" hit)) (+ 0.5 (v4-y calm))))                      ; white-hot right after a hit
    (check-approx (v4-y calm) (v4-y (tk-call "HEART-COLOR" later)))                          ; and calm again two seconds on
    (check (/= (v4-x (tk-call "HEART-COLOR" low)) (v4-x (tk-call "HEART-COLOR" (tk-call "GAME-WITH" low :time (+ 0.4 (tk-call "GAME-TIME" low)))))))))

;;; --- Moonlit Journal: native vector widgets and revised pages -------------------

(deftest illustrated-frame-protocol-supports-vector-shapes
  (let ((color (v4 0.9 0.7 0.4 1.0)))
    (check= :round (first (ui-round 10 20 100 50 12 color)))
    (check= :disc (first (ui-disc 30 40 10 color)))
    (check= :poly (first (ui-poly '((0 0) (10 0) (5 10)) color)))))

(deftest playing-frame-uses-vector-hearts-and-moon-seals
  (let ((items (ui-of (fresh-game))))
    (check (> (count :disc items :key #'first) 4))
    (check (find :poly items :key #'first))
    (check (find :round items :key #'first))
    (check (has-text-p items "Poko"))
    (check (has-text-p items "Spells"))))

(deftest revised-journal-has-no-overlapping-text-at-each-tab
  (let ((g (fresh-game)))
    (dotimes (tab 6)
      (let ((items (ui-of (tk-call "GAME-WITH" g :mode :journal :tab tab :menu 0))))
        (check= nil (overlapping-texts items))
        (dolist (item (items-of :text items))
          (destructuring-bind (x0 y0 x1 y1) (text-box item)
            (check (and (>= x0 0) (>= y0 0) (<= x1 1280) (<= y1 720)) (fifth item))))))))

(deftest map-shadows-do-not-reveal-fog
  (let* ((g (fresh-game)) (w (world-of g)) (before (tk-call "WORLD-FLAG" w :fog 0))
         (runs (tk-call "CHART-SHADOW-RUNS" w (tk-call "GAME-CHART" g) 40 0 79)))
    (check (plusp (length runs)))
    (check= before (tk-call "WORLD-FLAG" w :fog 0))))

;;; --- Painted storybook -------------------------------------------------------
(deftest painted-paper-preserves-text-layout-and-selects-readable-ink
  (let* ((paper (tk-call "FOLIO-CARD" 20 20 280 120))
         (text (ui-text 40 40 2 "A tale" (v4 0.97 0.93 0.83 1)))
         (items (tk-call "SKIN-LEGACY-PANELS" (append paper (list text)))))
    (check (> (count :poly items :key #'first) 3))
    (let ((word (first (items-of :text items))))
      (check= (subseq text 0 5) (subseq word 0 5))
      (check (< (v4-x (sixth word)) 0.4))
      (check (< (v4-y (sixth word)) 0.4)))))

(deftest storybook-ink-preserves-error-versus-healing-hue
  (let ((bad (tk-call "INK-TEXT-COLOR" (v4 1.0 0.45 0.45 1) t))
        (good (tk-call "INK-TEXT-COLOR" (v4 0.54 0.84 0.71 1) t)))
    (check (> (v4-x bad) (v4-y bad)))
    (check (> (v4-y good) (v4-x good)))))

(deftest painted-ui-resolves-every-local-descriptor
  (let ((g (fresh-game)))
    (dolist (it (ui-of g))
      (check (member (first it) '(:rect :round :disc :poly :text :gradient-triangle))))))

(deftest paper-banner-keeps-light-lettering-readable
  (let* ((folio (tk-call "FOLIO-CARD" 0 0 400 400))
         (banner (tk-call "PAINTED-BANNER" 10 10 380 150 (v4 0.43 0.25 0.4 1)))
         (items (tk-call "SKIN-LEGACY-PANELS"
                         (append folio (list banner (ui-text 40 40 3 "Poko" (v4 0.97 0.93 0.83 1)))))))
    (check (> (v4-x (sixth (first (items-of :text items)))) 0.8))))

(deftest painted-interface-reacts-to-the-current-region
  (let* ((g (fresh-game))
         (snow (tk-call "TELEPORT" g -80.0 330.0))
         (desert (tk-call "TELEPORT" g 320.0 100.0))
         (a (tk-call "PAINT-REGION" snow)) (b (tk-call "PAINT-REGION" desert)))
    (check (> (v4-z a) (v4-z b)))
    (check (< (v4-x a) (v4-x b)))))

;;; --- Clear Path: real compact HUD and mouse accessibility --------------------
(defun click-at (g x y)
  (let* ((km (tk-call "DEFAULT-KEYMAP"))
         (input (input-step (initial-input km)
                            (make-raw-input :keys (list +mouse-base+) :cursor-x (float x 1f0) :cursor-y (float y 1f0)) km)))
    (tk-call "GAME-STEP" g input 0.016)))

(deftest compact-hud-hides-empty-spell-slots-and-redundant-stats
  (let* ((g (fresh-game)) (compact (ui-of g))
         (full (ui-of (tk-call "GAME-WITH" g :settings (tk-call "MAKE-SETTINGS" :full-hud t)))))
    (check (not (has-text-p compact "Unwritten")))
    (check (not (has-text-p compact "SHRINES")))
    (check (not (has-text-p compact "TRAVEL & COMBAT")))
    (check (has-text-p full "TRAVEL & COMBAT"))
    (check (has-text-p compact "Journal"))
    (check (< (length compact) (length full)))))

(deftest compact-hud-f10-toggle-is-persistent
  (let* ((g (press (fresh-game) 299))
         (s (tk-call "GAME-SETTINGS" g))
         (roundtrip (tk-call "PLIST->SETTINGS" (tk-call "SETTINGS->PLIST" s))))
    (check (tk-call "SETTINGS-FULL-HUD" s))
    (check (tk-call "SETTINGS-FULL-HUD" roundtrip))
    (check (not (tk-call "SETTINGS-FULL-HUD" (tk-call "GAME-SETTINGS" (press g 299)))))))

(deftest click-quick-links-open-real-screens
  (let ((g (fresh-game)))
    (check= :draw (mode-of (click-at g 70 689)))
    (check= :journal (mode-of (click-at g 198 689)))
    (check= 4 (tk-call "GAME-TAB" (click-at g 300 689)))
    (check= :controls (screen-of (click-at g 410 689)))
    (check= :pause (screen-of (click-at g 525 689)))))

(deftest click-title-menu-opens-settings
  (let* ((g (title-screen)) (rows (tk-call "MENU-ROWS" g))
         (layout (tk-call "MENU-LAYOUT" g (screen-of g) rows))
         (row (position "Settings" rows :key (tk "MENU-ROW-LABEL") :test #'equal)))
    (check= :settings (screen-of (click-at g 170 (+ (getf layout :y) (* row (getf layout :spacing)) 9))))))

(deftest click-journal-tabs-and-select-rows-without-travel
  (let* ((g (click-at (fresh-game) 198 689))
         (map (click-at g 590 85)))
    (check= :journal (mode-of map))
    ;; Clicking the row is selection rather than instant travel.
    (let* ((map (tk-call "OPEN-MAP" g)) (chosen (click-at map 710 205)))
      (check= :journal (mode-of chosen))
      (check= 0 (tk-call "GAME-MENU" chosen)))
    (let ((end (press g 269)))
      (check= (1- (tk-call "JOURNAL-ROW-COUNT" g)) (tk-call "GAME-MENU" end))
      (check= (tk-call "GAME-MENU" end) (tk-call "GAME-MENU" (press end 264))))))

(deftest compact-note-is-not-permanent
  (let* ((g (fresh-game)) (w (tk-call "WORLD-NOTE" (world-of g) "New note"))
         (g (tk-call "GAME-WITH" g :world w :note-at (tk-call "GAME-TIME" g))))
    (check (has-text-p (ui-of g) "New note"))
    (check (not (has-text-p (ui-of (tk-call "GAME-WITH" g :time (+ (tk-call "GAME-TIME" g) 7.0))) "New note")))))

(deftest click-editor-test-and-cast-use-the-actual-vm
  (let* ((g (click-at (fresh-game) 70 689))
         (ed (tk-call "EDITOR-LOAD" (tk-call "GAME-EDITOR" g) '(:open :say 7 :close)))
         (g (tk-call "GAME-WITH" g :editor ed))
         (tried (click-at g 70 695)))
    (check (tk-call "EDITOR-GHOST" (tk-call "GAME-EDITOR" tried)))
    (check= :cast (mode-of (click-at tried 420 695)))))

(deftest journal-footer-close-is-mouse-accessible
  (let* ((g (click-at (fresh-game) 190 685))
         (line "LEFT / RIGHT tab     UP / DOWN browse     J or ESC close")
         (x (+ 640 (* 0.5 (ui-text-width line 1.6)) -25)))
    (check= :explore (mode-of (click-at g x 648)))))

;;; --- Moon Atlas --------------------------------------------------------------
(deftest compass-map-cardinals-and-continuous-projection
  (multiple-value-bind (x y) (tk-call "MAP-WORLD->POINT" 12.5 25.5 10 20 100 100 2.0)
    (check-approx 105.0 x) (check-approx 89.0 y)
    (multiple-value-bind (wx wz) (tk-call "MAP-POINT->WORLD" x y 10 20 100 100 2.0)
      (check-approx 12.5 wx) (check-approx 25.5 wz)))
  (multiple-value-bind (x y) (tk-call "MAP-WORLD->POINT" 5 0 0 0 100 100 1.0)
    (check (> x 100)) (check-approx 100 y))
  (multiple-value-bind (x y) (tk-call "MAP-WORLD->POINT" 0 5 0 0 100 100 1.0)
    (check-approx 100 x) (check (< y 100))))

(deftest minimap-terrain-is-a-closed-circle-with-colored-triangles
  (let* ((g (fresh-game)) (items (tk-call "ATLAS-TERRAIN" g 100 100 70.0 60.0))
         (tris (items-of :gradient-triangle items)))
    (check= 1656 (length tris))
    (dolist (tri tris)
      (check= 3 (length (second tri)))
      (check= 3 (length (third tri)))
      (dolist (p (second tri))
        (check (<= (tk-call "ATLAS-DISTANCE" (first p) (second p) 100 100) 70.01))))))

(deftest map-roads-clip-to-the-circle-and-follow-the-generated-centerline
  (let ((seg (tk-call "CLIP-TO-MAP" '(-20.0 0.0) '(20.0 0.0) 0.0 0.0 10.0)))
    (check-approx -10.0 (first (first seg))) (check-approx 10.0 (first (second seg))))
  (check (null (tk-call "CLIP-TO-MAP" '(-20.0 20.0) '(20.0 20.0) 0.0 0.0 10.0)))
  (multiple-value-bind (x z) (tk-call "FRONTIER-ROAD-POINT" 320.0 100.0 0.8)
    (check (< (abs (- x 256.0)) 1.2)) (check (< (abs (- z 80.0)) 1.2))))

(deftest atlas-reads-the-same-real-heightfield-vertices
  (let* ((terrain (tk-call "GAME-TERRAIN" (fresh-game)))
         (size (tk-call "TERRAIN-SIZE" terrain))
         (mesh (tk-call "TERRAIN-MESH" terrain))
         (verts (mesh-data-vertices mesh)))
    (multiple-value-bind (h u v) (tk-call "ATLAS-MESH-SAMPLE" terrain (- (/ size 2)) (- (/ size 2)))
      (check-approx (aref verts 1) h)
      (check-approx (aref verts 6) u)
      (check-approx (aref verts 7) v))))

(deftest minimap-zoom-key-and-click-cycle-and-persist
  (let* ((g (fresh-game)) (normal (press g #\b)) (wide (press normal #\b))
         (close (click-at wide 1074 209))
         (s (tk-call "PLIST->SETTINGS" (tk-call "SETTINGS->PLIST" (tk-call "GAME-SETTINGS" wide)))))
    (check-approx 36.0 (tk-call "MINIMAP-RANGE" g))
    (check-approx 96.0 (tk-call "MINIMAP-RANGE" wide))
    (check-approx 36.0 (tk-call "MINIMAP-RANGE" close))
    (check-approx 60.0 (tk-call "MINIMAP-RANGE" normal))
    (check= :wide (tk-call "SETTINGS-MINIMAP-RANGE" s))
    (check= :journal (mode-of (click-at normal 1150 125)))))

(deftest atlas-fog-is-read-only-and-local-pins-respect-discovery
  (let* ((g (fresh-game)) (w (world-of g)) (fog (tk-call "WORLD-FLAG" w :fog 0)))
    (check (not (find :village-new (tk-call "ATLAS-LANDMARKS" g) :key #'first)))
    (check (find :village-new (tk-call "ATLAS-LANDMARKS" g :overview t) :key #'first))
    (tk-call "MINIMAP-ILLUSTRATION" g 1150 125 70)
    (check= fog (tk-call "WORLD-FLAG" (world-of g) :fog 0))
    (let* ((p (tk-call "TELEPORT" g -310.0 -95.0))
           (w (tk-call "REVEAL-AROUND" (world-of p) -310.0 -95.0))
           (p (tk-call "GAME-WITH" p :world w)))
      (check (find :village-new (tk-call "ATLAS-LANDMARKS" p) :key #'first))
      (check (plusp (length (tk-call "ATLAS-BUILDINGS" p 1150 125 70 60)))))))

(deftest arrow-tip-rotates-east-in-the-native-vector-geometry
  (let* ((n (first (tk-call "ATLAS-ARROW" 100 100 0.0 8.0 (v4 1 1 1 1))))
         (e (first (tk-call "ATLAS-ARROW" 100 100 (float (/ pi 2) 1f0) 8.0 (v4 1 1 1 1))))
         (ntip (first (second n))) (etip (first (second e))))
    (check-approx 100 (first ntip))
    (check (< (second ntip) 100))
    (check (> (first etip) 100))
    (check-approx 100 (second etip))))

(deftest overview-atlas-uses-interpolated-terrain-triangles
  (let* ((g (fresh-game)) (w (world-of g))
         (fog (tk-call "WORLD-FLAG" w :fog 0))
         (items (tk-call "ATLAS-OVERVIEW-TERRAIN" g 380.0 360.0 452.0))
         (tris (items-of :gradient-triangle items)))
    (check= (* 2 88 88) (length tris))
    (check (eq items (tk-call "ATLAS-OVERVIEW-TERRAIN" g 380.0 360.0 452.0)))
    (check= fog (tk-call "WORLD-FLAG" w :fog 0))))

(deftest fog-wash-transitions-without-expanding-discovered-bits
  (let* ((g (fresh-game)) (w (tk-call "WORLD-SET-FLAG" (world-of g) :fog
                                       (ash 1 (tk-call "CHART-INDEX" 40 40))))
         (terrain (tk-call "GAME-TERRAIN" g)))
    (multiple-value-bind (x z) (tk-call "CHART-CENTER" 40 40)
      (let ((a (tk-call "ATLAS-FOG-FACTOR" w terrain x z))
            (b (tk-call "ATLAS-FOG-FACTOR" w terrain (+ x (* .5 (tk-call "CHART-CELL-SIZE"))) z))
            (c (tk-call "ATLAS-FOG-FACTOR" w terrain (+ x (tk-call "CHART-CELL-SIZE")) z)))
        (check-approx 1.0 a)
        (check (and (> a b) (> b c)))
        (check-approx 0.0 c)))))
