(in-package :tanuki-tests)

(deftest typewriter-is-time-based-with-punctuation-and-speeds
  (let ((text "Hello, Poko. Welcome to the valley."))
    (check= 1 (tk-call "DIALOGUE-COUNT" text 0.0 :normal))
    (check (< (tk-call "DIALOGUE-COUNT" text .2 :slow) (tk-call "DIALOGUE-COUNT" text .2 :fast)))
    (check= (length text) (tk-call "DIALOGUE-COUNT" text 0.0 :instant))
    (check= (length text) (tk-call "DIALOGUE-COUNT" text 10.0 :normal))
    (check (< (tk-call "DIALOGUE-COUNT" "A, B" .1 :normal)
              (tk-call "DIALOGUE-COUNT" "A B" .1 :normal)))))

(defun sample-dialogue ()
  (let ((g (fresh-game)))
    (tk-call "DIALOGUE-START"
      (tk-call "GAME-WITH" g :mode :talk :scene
        (list :npc :bunbuku :lines '(("Bunbuku" "Welcome, Poko. A long conversation is a chance to listen to everything your neighbors remember about the old village.")
                                     ("Poko" "I understand. Thank you for telling me.")) :line 0 :effects '((:flag :typewriter-test t)))))))

(deftest typing-preserves-wrapped-line-positions
  (let* ((g (sample-dialogue)) (text (tk-call "DIALOGUE-CURRENT-TEXT" g))
         (full (tk-call "DIALOGUE-WRAP" text))
         (early (tk-call "DIALOGUE-VISIBLE-LINES" g full))
         (later (tk-call "DIALOGUE-VISIBLE-LINES" (tk-call "GAME-WITH" g :time 2.8) full)))
    (check (> (length full) 1))
    (check= "W" (first early))
    (check (> (length (first later)) 1))
    (loop for shown in later for line in full
          do (check (eql 0 (search shown line))))
    (check= full (tk-call "DIALOGUE-VISIBLE-LINES" (tk-call "DIALOGUE-REVEAL" g) full))))

(deftest enter-reveals-one-line-before-advancing-without-applying-effects
  (let* ((g (sample-dialogue)) (skip (press g 257)))
    (check (not (tk-call "DIALOGUE-COMPLETE-P" g)))
    (check (tk-call "DIALOGUE-COMPLETE-P" skip))
    (check= 0 (getf (tk-call "GAME-SCENE" skip) :line))
    (check (not (tk-call "WORLD-FLAG" (world-of skip) :typewriter-test)))
    (let ((next (press skip 257)))
      (check= 1 (getf (tk-call "GAME-SCENE" next) :line))
      (check (not (tk-call "DIALOGUE-COMPLETE-P" next)))
      (let ((finished (press (press next 257) 257)))
        (check= :explore (mode-of finished))
        (check (tk-call "WORLD-FLAG" (world-of finished) :typewriter-test))))))

(deftest mouse-and-space-reveal-and-settings-persist
  (let* ((g (sample-dialogue)) (mouse (click-at g 520 567))
         (next (press mouse 32)))
    (check (tk-call "DIALOGUE-COMPLETE-P" mouse))
    (check= 1 (getf (tk-call "GAME-SCENE" next) :line))
    (check (not (tk-call "DIALOGUE-COMPLETE-P" next))))
  (dolist (speed '(:slow :normal :fast :instant))
    (let ((s (tk-call "PLIST->SETTINGS" (tk-call "SETTINGS->PLIST" (tk-call "MAKE-SETTINGS" :dialogue-speed speed)))))
      (check= speed (tk-call "SETTINGS-DIALOGUE-SPEED" s))))
  (check= :normal (tk-call "SETTINGS-DIALOGUE-SPEED" (tk-call "PLIST->SETTINGS" '(:dialogue-speed :invalid))))
  (let* ((g (sample-dialogue))
         (instant (tk-call "GAME-WITH" g :settings (tk-call "MAKE-SETTINGS" :dialogue-speed :instant))))
    (check (tk-call "DIALOGUE-COMPLETE-P" instant))
    (check= 1 (getf (tk-call "GAME-SCENE" (press instant 257)) :line))))

(deftest talk-clock-advances-while-adventure-clock-remains-frozen
  (let* ((g (sample-dialogue)) (w (world-of g))
         (later (idle g 1.25 .016)))
    (check= (tk-call "WORLD-CLOCK" w) (tk-call "WORLD-CLOCK" (world-of later)))
    (check (> (tk-call "GAME-TIME" later) (tk-call "GAME-TIME" g)))
    (check (> (length (first (tk-call "DIALOGUE-VISIBLE-LINES" later
                                     (tk-call "DIALOGUE-WRAP" (tk-call "DIALOGUE-CURRENT-TEXT" later))))) 20))
    (check (has-text-p (ui-of later) "Reveal"))
    (check= nil (overlapping-texts (ui-of later)))))

(deftest social-responses-use-the-same-typewriter-and-choice-menu-is-immediate
  (let* ((g (fresh-game)) (nid :petalbrook-keeper)
         (e (find nid (tk-call "WORLD-OF-KIND" (world-of g) :frontier-folk) :key (lambda (e) (tk-call "ENTITY-PROP" e :npc))))
         (talk (tk-call "BEGIN-TALK" g e)))
    (check (not (tk-call "DIALOGUE-COMPLETE-P" talk)))
    (loop repeat 18 until (tk-call "SOCIAL-MENU-P" talk) do (setf talk (press talk 257)))
    (check (tk-call "SOCIAL-MENU-P" talk))
    (let ((answer (press talk #\2)))
      (check= :response (getf (tk-call "GAME-SCENE" answer) :social-stage))
      (check (not (tk-call "DIALOGUE-COMPLETE-P" answer)))
      (check= :response (getf (tk-call "GAME-SCENE" (press answer 257)) :social-stage))
      (check (tk-call "SOCIAL-MENU-P" (press (press answer 257) 257))))))

(deftest dialogue-speed-setting-uses-real-menu-and-saves
  (let* ((screen (via (title-screen) "Settings"))
         (updated (choose screen "Dialogue speed")))
    (check= :fast (tk-call "SETTINGS-DIALOGUE-SPEED" (tk-call "GAME-SETTINGS" updated)))
    (check= '((:settings)) (outbox-of updated))))
