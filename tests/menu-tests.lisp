;;;; Tests for how the menus are organised: a short title and pause menu with three doors (Practice, Extras, Settings), the groups
;;;; inside the screens behind them, and the room all of it takes on the screen. Same style as hud-tests.lisp, whose helpers it uses.

(in-package :tanuki-tests)

;;; --- Helpers ---------------------------------------------------------------------------------------------------------------------

(defun sections-of (g)
  "((label . caption) ...) for the rows of the screen that start a group."
  (loop for row in (tk-call "MENU-ROWS" g) for caption = (tk-call "MENU-ROW-SECTION" row)
        when caption collect (cons (tk-call "MENU-ROW-LABEL" row) caption)))

(defun text-item (items string)
  "The (:text ...) item of ITEMS that says exactly STRING."
  (find string (items-of :text items) :key #'fifth :test #'string=))

(defun layout-of (g) (tk-call "MENU-LAYOUT" g (screen-of g) (tk-call "MENU-ROWS" g)))

;;; --- The doors ---------------------------------------------------------------------------------------------------------------------

(deftest the-first-menus-are-short-and-have-three-doors
  (dolist (g (list (title-screen) (paused)))
    (check (<= (length (menu-labels g)) (if (eq (screen-of g) :title) 9 8)) (format nil "~D rows" (length (menu-labels g))))
    (dolist (door '("Training" "Extras" "Settings"))
      (check (member door (menu-labels g) :test #'string=) door)))
  (check= 9 (length (menu-labels (title-screen))))
  (check= 8 (length (menu-labels (paused)))))

(deftest a-door-shows-it-is-one
  (dolist (g (list (title-screen) (paused)))
    (let ((rows (tk-call "MENU-ROWS" g)))
      (dolist (label '("Training" "Extras" "Settings"))
        (check= ">" (tk-call "MENU-ROW-VALUE" (find label rows :key (tk "MENU-ROW-LABEL") :test #'string=))))
      (check (null (tk-call "MENU-ROW-VALUE" (find "Quit" rows :key (tk "MENU-ROW-LABEL") :test #'string=)))))))

(deftest everything-the-old-menus-offered-can-still-be-reached
  (let ((title (title-screen)) (paused (paused)))
    (check= :lessons (screen-of (via title "Training" "Training Grove")))
    (check= :duels (screen-of (via title "Training" "Moon Dojo")))
    (check= :workshop (screen-of (via title "Extras" "Workshop")))
    (check= :mods (screen-of (via title "Extras" "Mods")))
    (check= :controls (screen-of (via title "Settings" "Controls")))
    (check= :lessons (screen-of (via paused "Training" "Training Grove")))
    (check= :duels (screen-of (via paused "Training" "Moon Dojo")))
    (check= :wardrobe (screen-of (via paused "Extras" "Wardrobe")))
    (check= :workshop (screen-of (via paused "Extras" "Workshop")))
    (check= :mods (screen-of (via paused "Extras" "Mods")))
    (check= :photo (mode-of (via paused "Extras" "Photo Mode")))))

(deftest the-doors-hold-what-belongs-behind-them
  (check= '("Training Grove" "Moon Dojo" "Back") (menu-labels (via (title-screen) "Training")))
  (check= '("Training Grove" "Moon Dojo" "Back") (menu-labels (via (paused) "Training")))
  ;; the wardrobe and photo mode need an adventure, so only the pause menu has them
  (check= '("Arena Trials" "Waves" "Creative Sandbox" "Lantern Accord (short)" "Workshop" "Mods" "Back") (menu-labels (via (title-screen) "Extras")))
  (check= '("Arena Trials" "Waves" "Creative Sandbox" "Scribe's Satchel" "Wardrobe" "Photo Mode" "Workshop" "Mods" "Back") (menu-labels (via (paused) "Extras"))))

(deftest nothing-is-called-two-things
  (dolist (g (list (title-screen) (paused) (via (title-screen) "Training") (via (paused) "Extras") (via (paused) "Settings")))
    (dolist (old '("Options" "Tutorial" "Duel"))
      (check (not (member old (menu-labels g) :test #'string=)) old))))

(deftest escape-comes-back-to-the-row-it-went-through
  (let* ((paused (paused)) (extras (via paused "Extras")))
    (check= :extras (screen-of extras))
    (let ((back (press extras 256)))
      (check= :pause (screen-of back))
      (check= "Extras" (selected-label back))))
  (let* ((settings (via (title-screen) "Settings")) (controls (via settings "Controls")))
    (check= :controls (screen-of controls))
    (let ((back (press controls 256)))
      (check= :settings (screen-of back))
      (check= "Controls" (selected-label back))
      (let ((title (press back 256)))
        (check= :title (screen-of title))
        (check= "Settings" (selected-label title))))))

;;; --- Groups inside a screen ------------------------------------------------------------------------------------------------------

(deftest settings-stand-in-three-groups
  (dolist (g (list (via (paused) "Settings") (via (title-screen) "Settings")))
    (check= '(("Difficulty" . "GAME") ("Mini-map" . "DISPLAY") ("HUD detail" . "HELP")) (sections-of g))
    (check (tk-call "MENU-ROW-SECTION" (first (tk-call "MENU-ROWS" g))) "the first row starts a group")))

(deftest the-lessons-stand-in-groups-the-core-the-primer-and-a-mods-own
  (let ((lessons (via (title-screen) "Training" "Training Grove")))
    (check= '(("1. First Steps" . "CORE LESSONS") ("7. Many at Once" . "THE PRIMER")) (sections-of lessons)))
  (flet ((caption (lesson previous) (tk-call "LESSON-CAPTION" lesson previous))
         (lesson (primer) (tk-call "MAKE-LESSON" :id :x :primer primer)))
    (check= "CORE LESSONS" (caption (lesson nil) nil))
    (check= nil (caption (lesson nil) (lesson nil)))
    (check= "THE PRIMER" (caption (lesson t) (lesson nil)))
    (check= nil (caption (lesson t) (lesson t)))
    (check= "MORE LESSONS" (caption (lesson nil) (lesson t)))))

(deftest the-workshop-stands-in-three-groups
  (let ((g (via (paused) "Extras" "Workshop")))
    (check= '(("Group" . "SUBJECT") ("Light" . "STAGE") ("Auto reload" . "MODS")) (sections-of g))
    (check= '("Group" "Subject" "Surface" "Pose" "Outfit" "Light" "Measure" "Turn" "Auto reload" "Reload mods" "Back") (menu-labels g))))

(deftest a-caption-stands-between-the-rows-it-separates
  (let* ((items (ui-of (via (paused) "Settings")))
         (caption (text-item items "DISPLAY")) (before (text-item items "Screen shake")) (after (text-item items "Mini-map")))
    (check (and caption before after))
    (check (< (third before) (third caption) (third after)) "the caption is between the rows")
    (check (>= (- (third caption) (third before)) 24) "and clear of the row above it")
    (check (<= (+ (third caption) 16) (- (third after) 8)) "and clear of the bar of the row below it")
    (dolist (name '("GAME" "DISPLAY" "HELP")) (check (text-item items name) name))))

(deftest rows-take-room-for-their-captions
  (let ((row (tk-call "MAKE-MENU-ROW" :label "A")) (captioned (tk-call "MAKE-MENU-ROW" :label "B" :section "X")))
    (check= 80 (tk-call "ROWS-HEIGHT" (list row row) 40))
    (check= (+ 80 28) (tk-call "ROWS-HEIGHT" (list captioned row) 40))
    (check= (+ 80 56) (tk-call "ROWS-HEIGHT" (list captioned captioned) 40))))

;;; --- The room it all takes -----------------------------------------------------------------------------------------------------

(defun every-door-screen ()
  "The screens of the new organisation, from both bases."
  (let ((title (title-screen)) (paused (paused)))
    (list title paused
          (via title "Training") (via title "Extras") (via title "Settings") (via title "Training" "Training Grove") (via title "Training" "Moon Dojo")
          (via paused "Training") (via paused "Extras") (via paused "Settings") (via paused "Training" "Training Grove") (via paused "Training" "Moon Dojo"))))

(deftest no-text-on-a-menu-runs-into-another
  (dolist (g (every-door-screen))
    (check= nil (overlapping-texts (ui-of g)))))

(deftest every-hint-fits-the-room-under-its-rows
  (dolist (g (every-door-screen))
    (let ((room (getf (layout-of g) :hint-lines)))
      (dolist (row (tk-call "MENU-ROWS" g))
        (check (<= (length (tk-call "WRAP-TEXT" (tk-call "MENU-ROW-HINT" row) 38)) room)
               (format nil "~A: ~S" (screen-of g) (tk-call "MENU-ROW-LABEL" row)))))))

(deftest the-doors-show-every-row-without-scrolling
  (dolist (g (list (title-screen) (paused) (via (title-screen) "Training") (via (paused) "Training") (via (title-screen) "Extras") (via (paused) "Extras")
                   (via (title-screen) "Settings") (via (paused) "Settings")))
    (let ((layout (layout-of g)) (n (length (tk-call "MENU-ROWS" g))))
      (check (>= (getf layout :capacity) n) (format nil "~S has ~D rows, room for ~D" (screen-of g) n (getf layout :capacity)))
      (check (<= (+ (getf layout :y) (tk-call "ROWS-HEIGHT" (tk-call "MENU-ROWS" g) (getf layout :spacing))) (getf layout :hint-y))
             (format nil "~S: the rows end above the hint" (screen-of g))))))

(deftest the-controls-and-mods-pages-fit-their-panel
  (dolist (g (list (via (title-screen) "Settings" "Controls") (via (title-screen) "Extras" "Mods") (via (paused) "Settings" "Controls")))
    (let ((items (ui-of g)))
      (check= nil (overlapping-texts items))
      (dolist (item (items-of :text items))
        (destructuring-bind (x0 y0 x1 y1) (text-box item)
          (declare (ignore x0 y0))
          (check (and (<= x1 1140) (<= y1 660)) (format nil "~A runs off the panel" (fifth item))))))))

(deftest the-controls-page-groups-the-keys-by-what-they-do
  (let ((items (ui-of (via (title-screen) "Settings" "Controls"))))
    (dolist (title '("WALKING" "FIGHTING" "WRITING A SPELL" "WHILE IT RUNS" "KEPT SPELLS" "THE VALLEY"))
      (check (text-item items title) title))
    (check (has-text-p items "ask Cho") "H asks Cho")
    (check (has-text-p items "ESC pauses") "the page has its one line of introduction")
    (check (every (lambda (group) (<= (length (rest group)) 6)) (symbol-value (tk "+CONTROL-GROUPS+"))) "no group is longer than its room")))

(deftest the-mods-page-explains-the-empty-state
  (let ((g (via (title-screen) "Extras" "Mods")))
    (check (null (tk-call "MODS-INFO" g)))
    (check (has-text-p (ui-of g) "No mods installed"))
    (check (has-text-p (ui-of g) "0 / 0"))
    (check= 0 (tk-call "GAME-MENU" (press g 264)))))

(deftest internal-game-modules-stay-in-registry-not-the-mods-page
  (let* ((g (via (title-screen) "Extras" "Mods"))
         (r (tk-call "GAME-REGISTRY" g)))
    (check (member :core (tk-call "REGISTRY-MODS" r)))
    (check (member :combat (tk-call "REGISTRY-MODS" r)))
    (check (null (tk-call "MODS-INFO" g)))
    (check (not (has-text-p (ui-of g) "CORE")))
    (check (not (has-text-p (ui-of g) "COMBAT")))))

;;; --- The difficulty a new game starts on -----------------------------------------------------------------------------------------

(deftest the-title-screen-sets-the-difficulty-a-new-game-starts-on
  (let* ((settings (via (title-screen) "Settings")) (fierce (press settings 262)) (gentle (press settings 263)))
    (check= "Normal" (tk-call "MENU-ROW-VALUE" (first (tk-call "MENU-ROWS" settings))))
    (check= :fierce (tk-call "SETTINGS-DIFFICULTY" (tk-call "GAME-SETTINGS" fierce)))
    (check= :gentle (tk-call "SETTINGS-DIFFICULTY" (tk-call "GAME-SETTINGS" gentle)))
    (check= '((:settings)) (outbox-of fierce))                                         ; the program remembers it
    (check= :normal (tk-call "DIFFICULTY-OF" (world-of fierce)))                     ; there is no adventure to change yet
    ;; New Game puts its cursor on the difficulty chosen
    (check= "Fierce" (selected-label (choose (press fierce 256) "New Game")))
    (check= "Gentle" (selected-label (choose (press gentle 256) "New Game")))
    (check= "Normal" (selected-label (choose (title-screen) "New Game")))))

(deftest in-an-adventure-the-difficulty-row-changes-the-adventure-only
  (let ((fierce (press (via (paused) "Settings") 262)))
    (check= :fierce (tk-call "DIFFICULTY-OF" (world-of fierce)))
    (check= :normal (tk-call "SETTINGS-DIFFICULTY" (tk-call "GAME-SETTINGS" fierce)))))

(deftest the-usual-difficulty-is-kept-in-the-settings-file
  (let ((back (tk-call "PLIST->SETTINGS" (tk-call "SETTINGS->PLIST" (tk-call "MAKE-SETTINGS" :difficulty :fierce)))))
    (check= :fierce (tk-call "SETTINGS-DIFFICULTY" back)))
  (check= :normal (tk-call "SETTINGS-DIFFICULTY" (tk-call "PLIST->SETTINGS" '(:shake t)))))   ; an old settings file has none

;;; --- The Mods page -------------------------------------------------------------------------------------------------------------------

(deftest every-mod-the-game-ships-with-is-marked-as-its-own
  (let ((names (tk-call "BUILT-IN-MOD-NAMES")))
    (check (subsetp (mapcar #'first (tk-call "REGISTRY-MOD-INFO" (registry))) names))
    (check (not (member :lantern-moth names)))
    (check (not (has-text-p (ui-of (via (title-screen) "Extras" "Mods")) "(yours)")))))   ; with no mods of the player's there is nothing of theirs

(deftest the-mods-page-lists-a-window-and-all-credits-are-reachable
  (let* ((mods (loop for i below 13 collect
                     (tk-call "MAKE-GAME-MOD" :name (intern (format nil "EXTERNAL-~2,'0D" i) :keyword)
                              :author "Example" :license "MIT" :requires '(:core) :install #'identity)))
         (g (via (tk-call "NEW-GAME" :mods mods :cells 16 :title t) "Extras" "Mods"))
         (info (tk-call "MODS-INFO" g)) (n (length info))
         (capacity (symbol-value (tk "+MODS-VISIBLE-ROWS+"))))
    (check= 13 n)
    (check (> n capacity))
    (check (has-text-p (ui-of g) (format nil "1 / ~D" n)))
    (dotimes (i n)
      (let ((sel (tk-call "MODS-SELECTION" g)) (start (tk-call "MODS-WINDOW" g)))
        (check= i sel)
        (check (<= start sel (+ start (1- capacity))))
        (check (has-text-p (ui-of g) "Author: Example"))
        (check (has-text-p (ui-of g) "License: MIT"))
        (check= nil (overlapping-texts (ui-of g))))
      (setf g (press g 264)))
    (check= 0 (tk-call "MODS-SELECTION" g))))

(deftest graphics-profiles-and-meter-roundtrip
  (let* ((s (tk-call "MAKE-SETTINGS" :graphics :performance :performance-meter t))
         (saved (tk-call "PLIST->SETTINGS" (tk-call "SETTINGS->PLIST" s))))
    (check= :performance (tk-call "SETTINGS-GRAPHICS" saved))
    (check (tk-call "SETTINGS-PERFORMANCE-METER" saved))
    (check= :performance (tk-call "SETTINGS-GRAPHICS" (tk-call "PLIST->SETTINGS" nil)))
    (check= :performance (tk-call "SETTINGS-GRAPHICS" (tk-call "PLIST->SETTINGS" '(:graphics :invalid))))
    (let* ((g (via (title-screen) "Settings" "Graphics"))
           (next (tk-call "CYCLE-GRAPHICS" g 1)))
      (check= '("Graphics quality" "Frame-rate meter" "Weather" "Reduced flashes" "Back") (menu-labels g))
      (check= :balanced (tk-call "SETTINGS-GRAPHICS" (tk-call "GAME-SETTINGS" next)))
      (check= '((:settings)) (outbox-of next)))))

;;; Public demo contract: real title menu, mouse and keyboard, not a mock-up.

(defun release-menu-row (g name)
  (find name (tk-call "MENU-ROWS" g) :key (tk "MENU-ROW-LABEL") :test #'string=))

(defun release-row-click (g name)
  (let* ((rows (tk-call "MENU-ROWS" g))
         (layout (tk-call "MENU-LAYOUT" g (screen-of g) rows))
         (index (position name rows :key (tk "MENU-ROW-LABEL") :test #'string=)))
    (tk-call "MENU-CLICK" g (+ (getf layout :x) 35)
             (+ (getf layout :y) 8 (* index (getf layout :spacing))))))

(deftest public-demo-title-only-starts-the-current-campaign
  (let ((tanuki::*public-demo-only* t))
    (dolist (slots (list nil (fresh-slots)))
      (let* ((g (idle (title-game :slots slots) .1)) (rows (tk-call "MENU-ROWS" g)))
        (check= "Play Story Demo" (selected-label g))
        (check= '("Play Story Demo" "Training" "Extras" "Settings" "Quit")
                (mapcar (tk "MENU-ROW-LABEL") (remove-if-not (tk "MENU-ROW-ENABLED") rows)))
        (dolist (name '("Continue" "New Game" "Load Game" "Play Bell Demo"))
          (let ((row (release-menu-row g name)))
            (check row)
            (check (tk-call "MENU-ROW-RELEASE-LOCKED" row))
            (check (not (tk-call "MENU-ROW-ACTION" row)))
            (check (eq g (release-row-click g name)))
            (let* ((layout (layout-of g))
                   (i (position name rows :test #'equal :key (tk "MENU-ROW-LABEL")))
                   (clicked (click-at g (+ (getf layout :x) 35)
                                      (+ (getf layout :y) 8 (* i (getf layout :spacing))))))
              (check= :title (screen-of clicked))
              (check= "Play Story Demo" (selected-label clicked))
              (check (null (outbox-of clicked))))))
        (check= "Training" (selected-label (press g 264)))
        (check= "Quit" (selected-label (press g 265)))
        (let ((started (press g 257)) (clicked (release-row-click g "Play Story Demo")))
          (dolist (demo (list started clicked))
            (check= :story (mode-of demo))
            (check (tk-call "PILGRIMAGE-P" (world-of demo)))))))))

(deftest public-demo-crosses-out-labels-but-keeps-them-readable
  (let* ((tanuki::*public-demo-only* t)
         (g (title-screen)) (items (ui-of g))
         (color tanuki::+ui-release-strike+)
         (strikes (remove-if-not (lambda (item)
                                  (and (eq (first item) :rect) (equalp color (sixth item))))
                                items)))
    (check= 4 (length strikes))
    (dolist (name '("New Game" "Load Game" "Continue"))
      (let* ((label (text-item items name))
             (line (find-if (lambda (item)
                             (and label (<= (second item) (second label))
                                  (>= (+ (second item) (fourth item))
                                      (+ (second label) (tk-call "UI-TEXT-WIDTH" name (fourth label))))
                                  (< (third label) (third item) (+ (third label) (* 8 (fourth label))))))
                           strikes)))
        (check label)
        (check line)))
    (check (text-item items "Play Story Demo"))
    (check= nil (overlapping-texts items))))

(deftest public-demo-pause-and-ending-have-no-full-game-entry
  (let* ((tanuki::*public-demo-only* t)
         (g (paused)))
    (dolist (name '("Save Game" "Load Game"))
      (check (tk-call "MENU-ROW-RELEASE-LOCKED" (release-menu-row g name)))
      (check (eq g (release-row-click g name))))
    (check= :explore (mode-of (choose g "Resume")))
    (check= :settings (screen-of (choose g "Settings")))
    (let* ((extras (choose (title-screen) "Extras")))
      (dolist (name '("Lantern Accord (short)" "Workshop"))
        (check (tk-call "MENU-ROW-RELEASE-LOCKED" (release-menu-row extras name)))
        (check (eq extras (release-row-click extras name)))))
    (let ((ending (tk-call "OPEN-SCREEN" (fresh-game) :demo-complete)))
      (check (tk-call "MENU-ROW-RELEASE-LOCKED" (release-menu-row ending "Keep Exploring")))
      (check= :title (screen-of (press ending 256)))
      (check= :title (screen-of (press ending 257))))))

(deftest public-demo-allows-training-and-dojo-without-unlocking-the-full-game
  (let* ((tanuki::*public-demo-only* t)
         (title (title-screen)) (practice (choose title "Training"))
         (lessons (choose practice "Training Grove"))
         (grove (choose lessons "1. First Steps"))
         (dojo-menu (choose practice "Moon Dojo"))
         (dojo (choose dojo-menu (first (menu-labels dojo-menu)))))
    (check= :practice (screen-of practice))
    (check (not (member "Arena Trials" (menu-labels practice) :test #'equal)))
    (check (tk-call "MENU-ROW-ENABLED" (release-menu-row (choose title "Extras") "Arena Trials")))
    (check (tk-call "COACHING-P" grove))
    (check (tk-call "DUELING-P" dojo))
    (check= :lessons (screen-of (via (press grove 256) "Leave the Grove" "Yes")))
    (check= :duels (screen-of (via (press dojo 256) "Leave the Dojo" "Yes")))
    (let* ((last-lesson (nth (- (length (menu-labels lessons)) 2) (menu-labels lessons)))
           (finished (choose (press (choose lessons last-lesson) 256) "Skip This Lesson"))
           (demo (choose finished "Play Story Demo")))
      (check= :story (mode-of demo))
      (check (tk-call "PILGRIMAGE-P" (world-of demo))))))
