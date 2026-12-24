;;;; coach.lisp — the tutorial's coach: it watches the game and moves from step to step when the player really did it.
;;;;
;;;; The lessons themselves are data (tutorial.lisp, or a mod's ADD-LESSON). All the coach holds is a COACH record in the
;;;; game: which lesson, which step, and the MARK, the game as it was when the step began. After every frame GAME-STEP
;;;; calls COACH-TICK, which asks the step's DONE function (game mark) -> boolean. Everything here is a pure function
;;;; game -> game; leaving the tutorial just hands back the game that was kept in the coach, exactly as it was.

(in-package :tanuki)

(defparameter +step-dwell+ 0.6 "Seconds a step stays on the screen before it may be completed, so no step flashes by.")
(defparameter +default-step-modes+ '(:explore :draw :cast :talk :journal :shop))

;;; --- Where are we? ---------------------------------------------------------------------------------------------------

(defun lesson-list (g) (registry-lessons (game-registry g)))
(defun coach-lesson-of (g) (let ((c (game-coach g))) (and c (nth (coach-lesson c) (lesson-list g)))))
(defun coach-step-of (g)
  "The step the player is on, or NIL between lessons."
  (let ((c (game-coach g)) (lesson (coach-lesson-of g)))
    (and c lesson (nth (coach-step c) (lesson-steps lesson)))))
(defun step-modes (step) (or (lesson-step-modes step) +default-step-modes+))

(defun coach-marker (g)
  "(x z) where the glowing marker stands for this step, or NIL."
  (let ((step (coach-step-of g)))
    (and step (lesson-step-point step) (funcall (lesson-step-point step) g))))

;;; --- Practice things -----------------------------------------------------------------------------------------------------

(defun put-out-props (g specs)
  "Set the lesson's practice things out on the grass. SPECS are (kind x z . props); foes rise out of the ink the way a
real one would, everything else is placed as the shrines place theirs. All are tagged :practice."
  (let ((registry (game-registry g)) (clock (world-clock (game-world g))))
    (game-with g :world
               (fold (lambda (world spec)
                       (destructuring-bind (kind x z &rest props) spec
                         (if (registry-foe registry kind)
                             (apply-effects registry world (list (apply #'foe-spawn-effect registry kind x z clock :practice t props)))
                             (values (apply #'world-add world kind (v3 x 0.0 z) :practice t props)))))
                     (game-world g) specs))))

;;; --- Moving through the lessons ----------------------------------------------------------------------------------------

(defun enter-step (g lesson-index step-index)
  "Begin step STEP-INDEX of lesson LESSON-INDEX: run its BEGIN function, empty the mandala if it has a recipe, and take the MARK."
  (let* ((lesson (nth lesson-index (lesson-list g))) (step (nth step-index (lesson-steps lesson)))
         (g (game-with g :coach (coach-with (game-coach g) :lesson lesson-index :step step-index :since (float (game-time g) 1.0))))
         (g (if (lesson-step-begin step) (funcall (lesson-step-begin step) g) g))
         (g (if (lesson-step-recipe step) (game-with g :editor (make-editor)) g)))
    (game-with g :coach (coach-with (game-coach g) :mark (game-with g :coach nil)))))

(defun enter-lesson (g lesson-index)
  "Begin a lesson on a fresh grove: a new valley, the tanuki at the stone circle, the lesson's practice things put out."
  (let* ((lesson (nth lesson-index (lesson-list g)))
         (coach (coach-with (game-coach g) :lesson lesson-index :step 0))
         (fresh (game-with (game-reset g :intro nil) :coach coach)))
    (enter-step (game-say (put-out-props fresh (lesson-props lesson)) (message-format "Lesson ~D: ~A" (1+ lesson-index) (lesson-title lesson)) 3.0)
                lesson-index 0)))

(defun start-tutorial (g &key (lesson 0) (all t))
  "G taken to the training grove, to begin at LESSON. With ALL the lessons follow one another; without, only this one is played.
What G was (the title screen, or the paused adventure) is kept in the coach so that leaving gives it back untouched."
  (let ((coach (game-coach g)))
    (enter-lesson (game-with g :selected-race :tanuki :coach (make-coach :all all :back (if coach (coach-back coach) g))) lesson)))

(defun leave-tutorial (g)
  "PURE: the game the tutorial was started from, with the settings, saves-on-disk list and requests the program has
since added; the title screen again, or the adventure resumed."
  (let* ((back (coach-back (game-coach g)))
         (back (game-with back :settings (game-settings g) :outbox (game-outbox g) :slots (game-slots g) :time (game-time g))))
    (if (eq (getf (game-scene back) :base) :title)
        back
        (game-with back :mode :explore :scene '() :menu 0))))

(defun finish-tutorial (g)
  "Remember that the lessons were played to the end, so the game does not offer them again."
  (let ((s (game-settings g)))
    (if (settings-tutorial s)
        g
        (game-request (game-with g :settings (settings-with s :tutorial t)) '(:settings)))))

(defun following-lesson (g i)
  "The index of the lesson played after lesson I when the lessons go in order, or NIL at the end. The core lessons end where the
primer begins: its lessons are offered, not played unasked."
  (let ((next (1+ i)) (lessons (lesson-list g)))
    (and (< next (length lessons))
         (not (and (lesson-primer (nth next lessons)) (not (lesson-primer (nth i lessons)))))
         next)))

(defun primer-after (g i)
  "The index of the first primer lesson, if lesson I is the last core lesson and the primer comes next; otherwise NIL."
  (let ((next (1+ i)) (lessons (lesson-list g)))
    (and (< next (length lessons)) (lesson-primer (nth next lessons)) (not (lesson-primer (nth i lessons))) next)))

(defun finish-lesson (g)
  "The last step is done: a card says so and offers the next lesson, a repeat, or the way out."
  (let* ((coach (game-coach g)) (i (coach-lesson coach)) (last-p (null (following-lesson g i)))
         (g (game-with g :coach (coach-with coach :step (length (lesson-steps (coach-lesson-of g))) :done-at (float (game-time g) 1.0)))))
    (game-with (if last-p (finish-tutorial g) g) :mode :menu :menu 0 :scene (list :screen :lesson-done :base :coach :lesson i))))

(defun complete-step (g &key (cheer t))
  "The step is done: say a word about it and go on to the next one (or end the lesson)."
  (let* ((coach (game-coach g)) (lesson (coach-lesson-of g)) (step (coach-step-of g)) (next (1+ (coach-step coach)))
         (g (game-with g :coach (coach-with coach :done-at (float (game-time g) 1.0) :cheer (if cheer (lesson-step-cheer step) "")))))
    (if (< next (length (lesson-steps lesson)))
        (enter-step g (coach-lesson coach) next)
        (finish-lesson g))))

(defun skip-step (g) (if (coach-step-of g) (complete-step g :cheer nil) g))
(defun skip-lesson (g) (if (coach-step-of g) (finish-lesson g) g))

(defun coach-tick (g)
  "PURE: called after every frame. If the player has done what the current step asked, go on to the next."
  (let ((step (coach-step-of g)))
    (if (and step
             (member (game-mode g) (step-modes step))
             (>= (- (game-time g) (coach-since (game-coach g))) +step-dwell+)
             (funcall (lesson-step-done step) g (coach-mark (game-coach g))))
        (complete-step g)
        g)))

;;; --- Drawing a recipe --------------------------------------------------------------------------------------------------------

(defun recipe-progress (recipe tokens)
  "How far TOKENS have got along RECIPE: (values matched next extra-p). MATCHED is how many tokens agree with the recipe
from the start; NEXT is the token the recipe wants after them (NIL when it is complete); EXTRA-P says the mandala holds
tokens that do not belong (so BACKSPACE is needed)."
  (let ((matched (or (mismatch recipe tokens) (length recipe))))
    (values matched (nth matched recipe) (< matched (length tokens)))))

(defun recipe-target (recipe matched)
  "What to point at in the palette: the next NAME of the recipe. An opening ring needs no key of its own, since choosing a
verb opens its ring, so it is skipped over. NIL when the next thing is a bracket."
  (let ((next (nth matched recipe)))
    (cond ((null next) nil)
          ((eq next :close) nil)
          ((eq next :open) (let ((after (nth (1+ matched) recipe))) (and after (not (member after '(:open :close))) after)))
          (t next))))

(defun page-so-far (editor)
  "(values tokens extra-p): the tokens of the page before the cursor, which is how far the player has got, and whether what
comes after the cursor is anything but the closing brackets the editor put there itself."
  (let* ((tokens (editor-tokens editor)) (at (cursor-of editor)) (before (subseq tokens 0 at)) (after (subseq tokens at)))
    (values before (not (equal after (make-list (max 0 (open-depth before)) :initial-element :close))))))

(defun page-progress (recipe editor)
  "RECIPE-PROGRESS for the page of EDITOR. The rings stand closed from the moment they are opened, so only what is before the
cursor counts as written; a page that is the recipe whole is complete wherever the cursor is."
  (if (equal (editor-tokens editor) recipe)
      (values (length recipe) nil nil)
      (multiple-value-bind (before extra) (page-so-far editor)
        (multiple-value-bind (matched next more) (recipe-progress recipe before)
          (values matched next (or extra more))))))
